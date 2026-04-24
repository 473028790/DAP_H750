# CherryUSB MSC 速度优化分析（STM32H750 + SDMMC1 + DWC2 HS）

## 结论摘要

当前 MSC 只有约 1.5MB/s，**主要瓶颈不在 CherryUSB 协议栈本身，而在 `MSC -> SD` 数据路径中的同步等待与额外内存拷贝**。

结合现有工程可确认：

- 你已经在 [`../USER/inc/usb_config.h`](../USER/inc/usb_config.h:79) 把 [`CONFIG_USBDEV_MSC_MAX_BUFSIZE`](../USER/inc/usb_config.h:80) 开到 `4096*8`，缓冲区并不小。
- 你已经启用了 [`CONFIG_USBDEV_MSC_THREAD`](../USER/inc/usb_config.h:99)，MSC 读写不在 USB ISR 里直接做，这方向是对的。
- CherryUSB 的 MSC 私有缓冲区 [`block_buffer`](../USER/CherryUSB/class/msc/usbd_msc.c:48) 已放在 no-cache RAM 结构体里。
- 你的 **写路径** 已经做了“USB 收包 -> 入队 -> SD DMA 后台写”，这部分比纯同步写好很多。
- 你的 **读路径** 仍然是：`HAL_SD_ReadBlocks(阻塞)` -> 读到 `sd_axi_buffer` -> `memcpy` 到 USB 的 `buffer`，见 [`usbd_msc_sector_read`](../USER/CherryDAP/dap_main.c:1144)。这是当前最明显瓶颈之一。
- 你的 **写路径** 仍然存在一次额外 `memcpy`：`buffer -> msc_write_buffers[slot]`，见 [`usbd_msc_sector_write`](../USER/CherryDAP/dap_main.c:1232)。
- 工程里 **没有启用 USB D-Cache 处理**，[`CONFIG_USB_DCACHE_ENABLE`](../USER/inc/usb_config.h:26) 被注释；虽然这避免了一类 cache 一致性问题，但说明现在更多依赖 non-cache 区和 CPU copy。
- 从工程搜索结果看，当前未直接搜到 HS PHY / ULPI / HS 低层初始化配置源码，**如果实际跑在 FS（12Mbps）不可能达到 1.5MB/s**，所以你现在大概率已经是 HS 模式，但仍建议优先再次确认枚举速度。

---

## 已识别的关键文件

### 1) MSC 配置
- [`../USER/inc/usb_config.h`](../USER/inc/usb_config.h:75)

关键点：
- [`CONFIG_USBDEV_MSC_MAX_BUFSIZE`](../USER/inc/usb_config.h:80) = `4096*8`
- [`CONFIG_USBDEV_MSC_THREAD`](../USER/inc/usb_config.h:99) 已开启

### 2) CherryUSB MSC 栈实现
- [`../USER/CherryUSB/class/msc/usbd_msc.c`](../USER/CherryUSB/class/msc/usbd_msc.c:31)

关键点：
- [`block_buffer`](../USER/CherryUSB/class/msc/usbd_msc.c:48) 是 MSC 数据搬运核心缓冲区。
- 读数据时，MSC 会调用 [`usbd_msc_sector_read`](../USER/CherryUSB/class/msc/usbd_msc.c:641)
- 写数据时，MSC 会调用 [`usbd_msc_sector_write`](../USER/CherryUSB/class/msc/usbd_msc.c:665)

### 3) 你的 MSC 后端实现
- [`../USER/CherryDAP/dap_main.c`](../USER/CherryDAP/dap_main.c:905)

关键点：
- 读：[`usbd_msc_sector_read`](../USER/CherryDAP/dap_main.c:1144)
- 写：[`usbd_msc_sector_write`](../USER/CherryDAP/dap_main.c:1191)
- flush：[`usbd_msc_write_flush`](../USER/CherryDAP/dap_main.c:1247)
- 写 DMA：[`msc_write_dma`](../USER/CherryDAP/dap_main.c:1020)

### 4) SDMMC 配置
- [`../Core/Src/sdmmc.c`](../Core/Src/sdmmc.c:31)

关键点：
- 4-bit 总线已开：[`hsd1.Init.BusWide = SDMMC_BUS_WIDE_4B`](../Core/Src/sdmmc.c:44)
- 硬件流控已开：[`HardwareFlowControl = ENABLE`](../Core/Src/sdmmc.c:45)
- [`ClockDiv = 0`](../Core/Src/sdmmc.c:46)

---

## 为什么现在只有 1.5MB/s

## 1. 读路径是“阻塞 SD + 二次拷贝”

当前读实现位于 [`usbd_msc_sector_read`](../USER/CherryDAP/dap_main.c:1144)：

1. 等卡 ready
2. [`HAL_SD_ReadBlocks`](../USER/CherryDAP/dap_main.c:1155) 阻塞读到 `sd_axi_buffer`
3. [`memcpy`](../USER/CherryDAP/dap_main.c:1161) 到 CherryUSB 提供的 `buffer`
4. USB 再把 `buffer` 发出去

这意味着每次 READ10 至少有：

- 一次 SD 阻塞等待
- 一次完整 CPU 内存拷贝
- USB 与 SD 没有流水并行

对于 H7 来说，**“先阻塞读，再 memcpy，再发 USB”** 会把吞吐明显压低，尤其在 PC 端连续大文件读取时表现很明显。

---

## 2. 写路径虽然异步，但仍有额外 copy

[`usbd_msc_sector_write`](../USER/CherryDAP/dap_main.c:1232) 中：

- USB 收到的数据先在 CherryUSB 的 [`block_buffer`](../USER/CherryUSB/class/msc/usbd_msc.c:48)
- 然后 `memcpy` 到 `msc_write_buffers[slot]`
- 后台线程再 DMA 写 SD

这样写路径比同步写已经强很多，但仍然存在：

- 一次 USB buffer -> SD staging buffer 的 CPU copy
- 队列数量只有 [`MSC_WRITE_BUFFER_COUNT = 4`](../USER/CherryDAP/dap_main.c:908)
- 单次后台写仍是“发起 DMA -> 等完成 -> 下一个”，深度有限

所以写速度不会太高，且 flush 阶段会被卡住。

---

## 3. SD 读没用 DMA，写 DMA 也没有完整双缓冲流水

- 读路径目前明确是阻塞 [`HAL_SD_ReadBlocks`](../USER/CherryDAP/dap_main.c:1155)
- 写路径是 DMA，但 worker 线程内部依旧一笔一笔串行提交，见 [`msc_sd_writer_thread`](../USER/CherryDAP/dap_main.c:1090)

也就是说，**真正的吞吐上限仍然被“单缓冲串行模型”限制住**。

---

## 4. 你当前的大缓冲并没有充分发挥作用

虽然 [`CONFIG_USBDEV_MSC_MAX_BUFSIZE`](../USER/inc/usb_config.h:80) 已经有 `32KB`，但现在收益被下面两点吃掉了：

- 读路径仍然有额外 memcpy
- 写路径仍然有额外 memcpy 和有限队列深度

所以“缓冲开大了”不等于“链路已经流水化”。

---

## 5. 需要排除“枚举虽然是 HS 控制器，但链路没有真正跑满 HS”

建议你先确认电脑设备管理器/USBTreeView 里这个设备是否确实是 **High-Speed 480Mbps**。

如果不是 HS，而是 Full-Speed：
- 速度上限本来就很低
- 那么优化软件路径意义不大，先得把 PHY / 端口模式 / 线材问题解决

不过按你 1.5MB/s 的数值判断，更像是 **HS + 软件路径低效**，不是 FS。

---

## 优化方案对比

## 方案 A：仅继续调大缓冲 / 线程优先级

可做项：
- 增大 [`CONFIG_USBDEV_MSC_MAX_BUFSIZE`](../USER/inc/usb_config.h:80)
- 增大 [`MSC_WRITE_BUFFER_COUNT`](../USER/CherryDAP/dap_main.c:908)
- 提高 MSC worker 优先级

优点：
- 改动小
- 风险低

缺点：
- **无法解决读路径阻塞 + memcpy 的根本问题**
- 提升有限，通常只是“略好一点”

结论：**只能作为辅助优化，不是主方案。**

---

## 方案 B：把读路径改成 DMA + 零拷贝/准零拷贝

思路：
- 让 [`usbd_msc_sector_read`](../USER/CherryDAP/dap_main.c:1144) 直接把 SD 数据读到 CherryUSB 的 [`block_buffer`](../USER/CherryUSB/class/msc/usbd_msc.c:48) 对应缓冲，或者至少避免中间 `sd_axi_buffer -> buffer` 的 memcpy。

优点：
- 直接解决读吞吐瓶颈
- 对连续读速度提升最明显

难点：
- 需要确认 CherryUSB 给你的 `buffer` 是否始终满足 SDMMC DMA 地址要求
- 若启用 cache，还要处理 cache 一致性
- 如果 `buffer` 不稳定，仍需保留一个 DMA-safe staging buffer

结论：**这是最值得做的优化之一。**

---

## 方案 C：双缓冲 / 环形缓冲流水化读写

思路：
- 读：当前 buffer 正在 USB 发出时，后台 DMA 预读下一块
- 写：当前 buffer 正在 DMA 落卡时，USB 继续收下一块

优点：
- 能显著提高连续大文件吞吐
- 更接近 PC U 盘的工作方式

缺点：
- 状态机会复杂不少
- 需要确保 flush / 错误恢复 / reset 路径正确

结论：**这是中期最有效的结构优化。**

---

## 方案 D：启用 D-Cache + cache 维护 + 缓冲区重新布局

思路：
- 打开 [`CONFIG_USB_DCACHE_ENABLE`](../USER/inc/usb_config.h:26)
- 对 USB/SD DMA 缓冲区使用 cache line 对齐
- 在 DMA 前后调用 clean/invalidate，CherryUSB 已提供 [`usb_dcache_clean`](../USER/CherryUSB/port/dwc2/usb_glue_st.c:610) / [`usb_dcache_invalidate`](../USER/CherryUSB/port/dwc2/usb_glue_st.c:615)

优点：
- 对系统整体性能更好
- 为后续 DMA 直通优化打基础

缺点：
- 如果处理不严谨，最容易引入玄学数据错乱
- 对当前问题不是最低成本入口

结论：**建议放在零拷贝/双缓冲之后，再做规范化整理。**

---

## 建议采用的最佳路径

结合你当前工程，推荐顺序如下：

### 第 1 优先级：确认 USB 真的是 HS 480M
检查项：
- 电脑端枚举速度是否 High-Speed
- 不是通过 HUB/劣质线材退化
- 板端是否确实用的是 HS PHY/ULPI 或芯片支持的对应 HS 方案

如果这一步不成立，后续优化都白费。

---

### 第 2 优先级：去掉读路径中的中间 memcpy
目标：
- 把 [`usbd_msc_sector_read`](../USER/CherryDAP/dap_main.c:1144) 改成优先直接读到 `buffer`
- 如果 `buffer` 不适合 SD DMA，再引入“可切换模式”：
  - 模式 1：直接 DMA 到 `buffer`
  - 模式 2：DMA 到 staging，再 copy（兼容兜底）

预期收益：
- 连续读速度通常会明显提升
- 这是你现在最容易看到收益的一步

---

### 第 3 优先级：把读路径从阻塞改成 DMA
目标：
- 用 `HAL_SD_ReadBlocks_DMA` 替代当前 [`HAL_SD_ReadBlocks`](../USER/CherryDAP/dap_main.c:1155)
- 完成后等待 `HAL_SD_GetState`/完成信号
- 先做“单缓冲 DMA 读”，稳定后再上“双缓冲预读”

预期收益：
- 降低 CPU 占用
- 为后续读流水化做准备

---

### 第 4 优先级：写路径减少一次 memcpy
当前问题在 [`usbd_msc_sector_write`](../USER/CherryDAP/dap_main.c:1232)

建议两种实现方向：

1. **保守版**：保留现有架构，只增大：
   - [`MSC_WRITE_BUFFER_COUNT`](../USER/CherryDAP/dap_main.c:908) 到 `8`
   - worker 线程优先级略提高
   - flush 只在真正需要时等待

2. **进阶版**：让后台线程直接消费 CherryUSB 接收缓冲，减少 `memcpy`
   - 但这要求你完全掌握 USB 栈对该 buffer 生命周期的约束
   - 风险高于保守版

建议先做保守版。

---

### 第 5 优先级：读写都做成双缓冲流水
这是把速度从“能用”拉到“比较快”的核心结构优化。

目标：
- 读：A buffer 发 USB，B buffer 从 SD 预读
- 写：A buffer DMA 写卡，B buffer 接下一包 USB

预期收益：
- 对连续大文件吞吐提升最大
- 更可能把速度拉到数 MB/s 以上

---

## 你的工程里可直接先改的参数

这些属于低风险先手项：

### 1) 增大写队列深度
文件：[`../USER/CherryDAP/dap_main.c`](../USER/CherryDAP/dap_main.c:908)

建议：
- [`MSC_WRITE_BUFFER_COUNT`](../USER/CherryDAP/dap_main.c:908) 从 `4` 调到 `8`

效果：
- 写入连续性更好
- PC 突发写时不容易阻塞在 free_queue

---

### 2) 调整 MSC 线程栈和优先级
文件：[`../USER/inc/usb_config.h`](../USER/inc/usb_config.h:101)

建议：
- [`CONFIG_USBDEV_MSC_PRIO`](../USER/inc/usb_config.h:102) 适当提高
- [`CONFIG_USBDEV_MSC_STACKSIZE`](../USER/inc/usb_config.h:106) 保守增大到 `4096`

效果：
- 避免线程切换/堆栈不足造成隐性性能损耗

---

### 3) 保持 MSC 缓冲为 32KB 或视 RAM 调到 64KB
文件：[`../USER/inc/usb_config.h`](../USER/inc/usb_config.h:79)

建议：
- 当前 `32KB` 可以先保留
- 若 AXI SRAM 足够，可试 `64KB`
- 但前提是先解决读路径 copy 问题，否则收益有限

---

## 预期速度区间

在 **USB HS 真实生效** 的前提下，粗略预期：

- 当前实现：约 `1~2 MB/s`
- 去掉读 copy + 改 DMA 读：通常可到 `3~6 MB/s`
- 再加双缓冲/预读预写：常见可到 `6~10+ MB/s`

最终取决于：
- SD 卡品质
- SDMMC 时钟与信号质量
- 是否真 HS
- PC 端文件系统缓存策略

---

## 推荐执行顺序

1. 确认 PC 端枚举为 HS 480M
2. 先改读路径，消除 [`memcpy`](../USER/CherryDAP/dap_main.c:1161)
3. 再把读路径切 DMA
4. 增大写队列深度并调线程优先级
5. 最后做双缓冲流水化

---

## 直接结论

你现在 1.5MB/s 的核心原因，大概率是：

- **读路径阻塞 SD 读取**
- **读路径多一次 memcpy**
- **写路径也多一次 memcpy**
- **整体没有形成真正的双缓冲流水线**

不是单纯把 [`CONFIG_USBDEV_MSC_MAX_BUFSIZE`](../USER/inc/usb_config.h:80) 再调大就能解决。

最有效的第一刀是：**先把 [`usbd_msc_sector_read`](../USER/CherryDAP/dap_main.c:1144) 改成 DMA 友好的直读路径，优先去掉中间拷贝。**
