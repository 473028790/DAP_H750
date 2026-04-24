#include "dap_main.h"
#include "cmsis_os.h"
#include "ls013b7dh03.h" // 包含 LCD_GRAM 定义
#include "sdmmc.h" // 包含你提供的 sdmmc 配置文件
#include "tim.h"
#include "dac.h"
/* 引入全局的 sd handle 和 卡信息结构体 */
extern SD_HandleTypeDef hsd1;
extern HAL_SD_CardInfoTypeDef g_sd_card_info_struct; // 用于保存卡的容量等信息
/* ========================================================================== */
/* 1. 描述符长度与常量定义                                                    */
/* ========================================================================== */

#define CMSIS_DAP_INTERFACE_SIZE (9 + 7 + 7)

#define USBD_WINUSB_VENDOR_CODE 0x20
#define USBD_WEBUSB_VENDOR_CODE 0x21

#define USBD_WEBUSB_ENABLE 1
#define USBD_BULK_ENABLE   1
#define USBD_WINUSB_ENABLE 1

/* WinUSB Microsoft OS 2.0 descriptor sizes */
#define WINUSB_DESCRIPTOR_SET_HEADER_SIZE  10
#define WINUSB_FUNCTION_SUBSET_HEADER_SIZE 8
#define WINUSB_FEATURE_COMPATIBLE_ID_SIZE  20

#define FUNCTION_SUBSET_LEN                160
#define DEVICE_INTERFACE_GUIDS_FEATURE_LEN 132

/* 只包含 WebUSB 和 DAP 的 WinUSB 子集 */
#define USBD_WINUSB_DESC_SET_LEN (WINUSB_DESCRIPTOR_SET_HEADER_SIZE + \
                                  USBD_WEBUSB_ENABLE * FUNCTION_SUBSET_LEN + \
                                  USBD_BULK_ENABLE * FUNCTION_SUBSET_LEN)

#define USBD_NUM_DEV_CAPABILITIES (USBD_WEBUSB_ENABLE + USBD_WINUSB_ENABLE)

#define USBD_WEBUSB_DESC_LEN 24
#define USBD_WINUSB_DESC_LEN 28

#define USBD_BOS_WTOTALLENGTH (0x05 +                                      \
                               USBD_WEBUSB_DESC_LEN * USBD_WEBUSB_ENABLE + \
                               USBD_WINUSB_DESC_LEN * USBD_WINUSB_ENABLE)

/* 接口总数：1(DAP) + 4(双CDC) + 1(MSC) + 1(WebUSB) = 7 */
#define INTF_NUM (1 + 4 + CONFIG_CHERRYDAP_USE_MSC + USBD_WEBUSB_ENABLE)

/* ==== 修改点 1: 配置描述符总长度 (WebUSB 从 9 变为 23 字节，包含了2个端点) ==== */
#define USB_CONFIG_SIZE (9 + CMSIS_DAP_INTERFACE_SIZE + CDC_ACM_DESCRIPTOR_LEN * 2 + \
                         CONFIG_CHERRYDAP_USE_MSC * MSC_DESCRIPTOR_LEN + USBD_WEBUSB_ENABLE * 23)

#define MSC_INTF_NUM     5
#define WEBUSB_INTF_NUM  6

// 对应网址: https://ultralink.473028.xyz/
#define WEBUSB_URL_STRINGS \
    'u', 'l', 't', 'r', 'a', 'l', 'i', 'n', 'k', '.', \
    '4', '7', '3', '0', '2', '8', '.', 'x', 'y', 'z'

__ALIGN_BEGIN const uint8_t USBD_WinUSBDescriptorSetDescriptor[] = {
    WBVAL(WINUSB_DESCRIPTOR_SET_HEADER_SIZE), /* wLength */
    WBVAL(WINUSB_SET_HEADER_DESCRIPTOR_TYPE), /* wDescriptorType */
    0x00, 0x00, 0x03, 0x06, /* >= Win 8.1 */  /* dwWindowsVersion*/
    WBVAL(USBD_WINUSB_DESC_SET_LEN),          /* wDescriptorSetTotalLength */
#if (USBD_WEBUSB_ENABLE)
    WBVAL(WINUSB_FUNCTION_SUBSET_HEADER_SIZE), // wLength
    WBVAL(WINUSB_SUBSET_HEADER_FUNCTION_TYPE), // wDescriptorType
    WEBUSB_INTF_NUM,                           // bFirstInterface USBD_WINUSB_IF_NUM
    0,                                         // bReserved
    WBVAL(FUNCTION_SUBSET_LEN),                // wSubsetLength
    WBVAL(WINUSB_FEATURE_COMPATIBLE_ID_SIZE),  // wLength
    WBVAL(WINUSB_FEATURE_COMPATIBLE_ID_TYPE),  // wDescriptorType
    'W', 'I', 'N', 'U', 'S', 'B', 0, 0,        // CompatibleId
    0, 0, 0, 0, 0, 0, 0, 0,                    // SubCompatibleId
    WBVAL(DEVICE_INTERFACE_GUIDS_FEATURE_LEN), // wLength
    WBVAL(WINUSB_FEATURE_REG_PROPERTY_TYPE),   // wDescriptorType
    WBVAL(WINUSB_PROP_DATA_TYPE_REG_MULTI_SZ), // wPropertyDataType
    WBVAL(42),                                 // wPropertyNameLength
    'D', 0, 'e', 0, 'v', 0, 'i', 0, 'c', 0, 'e', 0,
    'I', 0, 'n', 0, 't', 0, 'e', 0, 'r', 0, 'f', 0, 'a', 0, 'c', 0, 'e', 0,
    'G', 0, 'U', 0, 'I', 0, 'D', 0, 's', 0, 0, 0,
    WBVAL(80), // wPropertyDataLength
    '{', 0,
    '9', 0, '2', 0, 'C', 0, 'E', 0, '6', 0, '4', 0, '6', 0, '2', 0, '-', 0,
    '9', 0, 'C', 0, '7', 0, '7', 0, '-', 0,
    '4', 0, '6', 0, 'F', 0, 'E', 0, '-', 0,
    '9', 0, '3', 0, '3', 0, 'B', 0, '-',
    0, '3', 0, '1', 0, 'C', 0, 'B', 0, '9', 0, 'C', 0, '5', 0, 'A', 0, 'A', 0, '3', 0, 'B', 0, '9', 0,
    '}', 0, 0, 0, 0, 0,
#endif
#if USBD_BULK_ENABLE
    WBVAL(WINUSB_FUNCTION_SUBSET_HEADER_SIZE), /* wLength */
    WBVAL(WINUSB_SUBSET_HEADER_FUNCTION_TYPE), /* wDescriptorType */
    0,                                         /* bFirstInterface USBD_BULK_IF_NUM*/
    0,                                         /* bReserved */
    WBVAL(FUNCTION_SUBSET_LEN),                /* wSubsetLength */
    WBVAL(WINUSB_FEATURE_COMPATIBLE_ID_SIZE),  /* wLength */
    WBVAL(WINUSB_FEATURE_COMPATIBLE_ID_TYPE),  /* wDescriptorType */
    'W', 'I', 'N', 'U', 'S', 'B', 0, 0,        /* CompatibleId*/
    0, 0, 0, 0, 0, 0, 0, 0,                    /* SubCompatibleId*/
    WBVAL(DEVICE_INTERFACE_GUIDS_FEATURE_LEN), /* wLength */
    WBVAL(WINUSB_FEATURE_REG_PROPERTY_TYPE),   /* wDescriptorType */
    WBVAL(WINUSB_PROP_DATA_TYPE_REG_MULTI_SZ), /* wPropertyDataType */
    WBVAL(42),                                 /* wPropertyNameLength */
    'D', 0, 'e', 0, 'v', 0, 'i', 0, 'c', 0, 'e', 0,
    'I', 0, 'n', 0, 't', 0, 'e', 0, 'r', 0, 'f', 0, 'a', 0, 'c', 0, 'e', 0,
    'G', 0, 'U', 0, 'I', 0, 'D', 0, 's', 0, 0, 0,
    WBVAL(80), /* wPropertyDataLength */
    '{', 0,
    'C', 0, 'D', 0, 'B', 0, '3', 0, 'B', 0, '5', 0, 'A', 0, 'D', 0, '-', 0,
    '2', 0, '9', 0, '3', 0, 'B', 0, '-', 0,
    '4', 0, '6', 0, '6', 0, '3', 0, '-', 0,
    'A', 0, 'A', 0, '3', 0, '6', 0, '-',
    0, '1', 0, 'A', 0, 'A', 0, 'E', 0, '4', 0, '6', 0, '4', 0, '6', 0, '3', 0, '7', 0, '7', 0, '6', 0,
    '}', 0, 0, 0, 0, 0
#endif
};

__ALIGN_BEGIN const uint8_t USBD_BinaryObjectStoreDescriptor[] = {
    0x05,                         /* bLength */
    0x0f,                         /* bDescriptorType */
    WBVAL(USBD_BOS_WTOTALLENGTH), /* wTotalLength */
    USBD_NUM_DEV_CAPABILITIES,    /* bNumDeviceCaps */
#if (USBD_WEBUSB_ENABLE)
    USBD_WEBUSB_DESC_LEN,           /* bLength */
    0x10,                           /* bDescriptorType */
    USB_DEVICE_CAPABILITY_PLATFORM, /* bDevCapabilityType */
    0x00,                           /* bReserved */
    0x38, 0xB6, 0x08, 0x34,         /* PlatformCapabilityUUID */
    0xA9, 0x09, 0xA0, 0x47,
    0x8B, 0xFD, 0xA0, 0x76,
    0x88, 0x15, 0xB6, 0x65,
    WBVAL(0x0100), /* 1.00 */ /* bcdVersion */
    USBD_WEBUSB_VENDOR_CODE,  /* bVendorCode */
    1,                        /* iLandingPage */
#endif
#if (USBD_WINUSB_ENABLE)
    USBD_WINUSB_DESC_LEN,           /* bLength */
    0x10,                           /* bDescriptorType */
    USB_DEVICE_CAPABILITY_PLATFORM, /* bDevCapabilityType */
    0x00,                           /* bReserved */
    0xDF, 0x60, 0xDD, 0xD8,         /* PlatformCapabilityUUID */
    0x89, 0x45, 0xC7, 0x4C,
    0x9C, 0xD2, 0x65, 0x9D,
    0x9E, 0x64, 0x8A, 0x9F,
    0x00, 0x00, 0x03, 0x06, /* >= Win 8.1 */ /* dwWindowsVersion*/
    WBVAL(USBD_WINUSB_DESC_SET_LEN),         /* wDescriptorSetTotalLength */
    USBD_WINUSB_VENDOR_CODE,                 /* bVendorCode */
    0,                                       /* bAltEnumCode */
#endif
};

#define URL_DESCRIPTOR_LENGTH    (3 + 29)

const uint8_t USBD_WebUSBURLDescriptor[URL_DESCRIPTOR_LENGTH] = {
    URL_DESCRIPTOR_LENGTH,
    WEBUSB_URL_TYPE,
    WEBUSB_URL_SCHEME_HTTPS,
    WEBUSB_URL_STRINGS
};

static const uint8_t device_descriptor[] = {
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_1, 0xEF, 0x02, 0x01, USBD_VID, USBD_PID, 0x0100, 0x01),
};

static const uint8_t config_descriptor[] = {
    USB_CONFIG_DESCRIPTOR_INIT(USB_CONFIG_SIZE, INTF_NUM, 0x01, USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    /* Interface 0 (DAP) */
    USB_INTERFACE_DESCRIPTOR_INIT(0x00, 0x00, 0x02, 0xFF, 0x00, 0x00, 0x02),
    USB_ENDPOINT_DESCRIPTOR_INIT(DAP_OUT_EP, USB_ENDPOINT_TYPE_BULK, DAP_PACKET_SIZE, 0x00),
    USB_ENDPOINT_DESCRIPTOR_INIT(DAP_IN_EP, USB_ENDPOINT_TYPE_BULK, DAP_PACKET_SIZE, 0x00),
    
    /* Interface 1 & 2 (CDC ACM 1) */
    CDC_ACM_DESCRIPTOR_INIT(0x01, CDC_INT_EP, CDC_OUT_EP, CDC_IN_EP, DAP_PACKET_SIZE, 0x00),

    /* Interface 3 & 4 (CDC ACM 2) */
    CDC_ACM_DESCRIPTOR_INIT(0x03, CDC2_INT_EP, CDC2_OUT_EP, CDC2_IN_EP, DAP_PACKET_SIZE, 0x00),

#if CONFIG_CHERRYDAP_USE_MSC
    /* Interface 5 (MSC) */
    MSC_DESCRIPTOR_INIT(MSC_INTF_NUM, MSC_OUT_EP, MSC_IN_EP, DAP_PACKET_SIZE, 0x00),
#endif
#if USBD_WEBUSB_ENABLE
    /* ==== 修改点 2: WebUSB 接口及端点描述符 ==== */
    USB_INTERFACE_DESCRIPTOR_INIT(WEBUSB_INTF_NUM, 0x00, 0x02, 0xff, 0x00, 0x00, 0x04),
    USB_ENDPOINT_DESCRIPTOR_INIT(WEBUSB_OUT_EP, USB_ENDPOINT_TYPE_BULK, DAP_PACKET_SIZE, 0x00),
    USB_ENDPOINT_DESCRIPTOR_INIT(WEBUSB_IN_EP, USB_ENDPOINT_TYPE_BULK, DAP_PACKET_SIZE, 0x00),
#endif
};

static const uint8_t other_speed_config_descriptor[] = {
    USB_CONFIG_DESCRIPTOR_INIT(USB_CONFIG_SIZE, INTF_NUM, 0x01, USB_CONFIG_BUS_POWERED, USBD_MAX_POWER),
    USB_INTERFACE_DESCRIPTOR_INIT(0x00, 0x00, 0x02, 0xFF, 0x00, 0x00, 0x02),
    USB_ENDPOINT_DESCRIPTOR_INIT(DAP_OUT_EP, USB_ENDPOINT_TYPE_BULK, DAP_PACKET_SIZE, 0x00),
    USB_ENDPOINT_DESCRIPTOR_INIT(DAP_IN_EP, USB_ENDPOINT_TYPE_BULK, DAP_PACKET_SIZE, 0x00),
    CDC_ACM_DESCRIPTOR_INIT(0x01, CDC_INT_EP, CDC_OUT_EP, CDC_IN_EP, DAP_PACKET_SIZE, 0x00),
    CDC_ACM_DESCRIPTOR_INIT(0x03, CDC2_INT_EP, CDC2_OUT_EP, CDC2_IN_EP, DAP_PACKET_SIZE, 0x00),
#if CONFIG_CHERRYDAP_USE_MSC
    MSC_DESCRIPTOR_INIT(MSC_INTF_NUM, MSC_OUT_EP, MSC_IN_EP, DAP_PACKET_SIZE, 0x00),
#endif
#if USBD_WEBUSB_ENABLE
    /* ==== 修改点 3: WebUSB 接口及端点描述符 (other speed) ==== */
    USB_INTERFACE_DESCRIPTOR_INIT(WEBUSB_INTF_NUM, 0x00, 0x02, 0xff, 0x00, 0x00, 0x04),
    USB_ENDPOINT_DESCRIPTOR_INIT(WEBUSB_OUT_EP, USB_ENDPOINT_TYPE_BULK, DAP_PACKET_SIZE, 0x00),
    USB_ENDPOINT_DESCRIPTOR_INIT(WEBUSB_IN_EP, USB_ENDPOINT_TYPE_BULK, DAP_PACKET_SIZE, 0x00),
#endif
};

char serial_number_dynamic[36] = "UltraLink_MultiPort_V1"; // Dynamic serial number

char *string_descriptors[] = {
    (char[]){ 0x09, 0x04 },             /* Langid */
    "Ultra_Link",                       /* Manufacturer */
    "Ultra_Link CMSIS-DAP",             /* Product (索引2) - 加上 CMSIS-DAP 魔法词 */
    "00000000000000000123456789ABCDEF", /* Serial Number (索引3) */
    "Ultra_Link WebUSB",                /* WebUSB 接口名称 (索引4) */
};

static const uint8_t device_quality_descriptor[] = {
    USB_DEVICE_QUALIFIER_DESCRIPTOR_INIT(USB_2_1, 0x00, 0x00, 0x00, 0x01),
};

__WEAK const uint8_t *device_descriptor_callback(uint8_t speed) { (void)speed; return device_descriptor; }
__WEAK const uint8_t *config_descriptor_callback(uint8_t speed) { (void)speed; return config_descriptor; }
__WEAK const uint8_t *device_quality_descriptor_callback(uint8_t speed) { (void)speed; return device_quality_descriptor; }
__WEAK const uint8_t *other_speed_config_descriptor_callback(uint8_t speed) { (void)speed; return other_speed_config_descriptor; }

__WEAK const char *string_descriptor_callback(uint8_t speed, uint8_t index)
{
    (void)speed;
    if (index == 3) {
        return serial_number_dynamic;
    }
    if (index >= (sizeof(string_descriptors) / sizeof(char *))) {
        return NULL;
    }
    return string_descriptors[index];
}

static volatile uint16_t USB_RequestIndexI = 0; 
static volatile uint16_t USB_RequestIndexO = 0; 
static volatile uint16_t USB_RequestCountI = 0; 
static volatile uint16_t USB_RequestCountO = 0; 
static volatile uint8_t USB_RequestIdle = 1;    

static volatile uint16_t USB_ResponseIndexI = 0; 
static volatile uint16_t USB_ResponseIndexO = 0; 
static volatile uint16_t USB_ResponseCountI = 0; 
static volatile uint16_t USB_ResponseCountO = 0; 
static volatile uint8_t USB_ResponseIdle = 1;    

static USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t USB_Request[DAP_PACKET_COUNT][DAP_PACKET_SIZE];  
static USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t USB_Response[DAP_PACKET_COUNT][DAP_PACKET_SIZE]; 
static uint16_t USB_RespSize[DAP_PACKET_COUNT];                                                        

/* CDC 1 */
volatile struct cdc_line_coding g_cdc_lincoding;
volatile uint8_t config_uart = 0;
volatile uint8_t config_uart_transfer = 0;

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t uartrx_ringbuffer[CONFIG_UARTRX_RINGBUF_SIZE];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t usbrx_ringbuffer[CONFIG_USBRX_RINGBUF_SIZE];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t usb_tmpbuffer[DAP_PACKET_SIZE];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t uart2usb_tmpbuffer[DAP_PACKET_SIZE];

static volatile uint8_t usbrx_idle_flag = 0;
static volatile uint8_t usbtx_idle_flag = 0;
static volatile uint8_t uarttx_idle_flag = 0;
static volatile uint32_t usbtx_pending_len = 0;

USB_NOCACHE_RAM_SECTION chry_ringbuffer_t g_uartrx;
USB_NOCACHE_RAM_SECTION chry_ringbuffer_t g_usbrx;

/* CDC 2 */
volatile struct cdc_line_coding g_cdc_lincoding2;
volatile uint8_t config_uart2 = 0;
volatile uint8_t config_uart_transfer2 = 0;

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t uartrx_ringbuffer2[CONFIG_UARTRX_RINGBUF_SIZE];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t usbrx_ringbuffer2[CONFIG_USBRX_RINGBUF_SIZE];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t usb_tmpbuffer2[DAP_PACKET_SIZE];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t uart2usb_tmpbuffer2[DAP_PACKET_SIZE];

static volatile uint8_t usbrx_idle_flag2 = 0;
static volatile uint8_t usbtx_idle_flag2 = 0;
static volatile uint8_t uarttx_idle_flag2 = 0;
static volatile uint32_t usbtx_pending_len2 = 0;

USB_NOCACHE_RAM_SECTION chry_ringbuffer_t g_uartrx2;
USB_NOCACHE_RAM_SECTION chry_ringbuffer_t g_usbrx2;

/* ==== 修改点 4: WebUSB 业务变量与回调 ==== */
#if USBD_WEBUSB_ENABLE
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t webusb_rx_buffer[DAP_PACKET_SIZE];
volatile uint8_t webusb_tx_busy = 0; // 发送忙碌标志
int cnt1=0;
int cnt2=0;
// void webusb_out_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
// {
//    cnt1++;
//    (void)busid;
   
//    // 1. 数据已存入 webusb_rx_buffer，先把收到的数据原样发回去（回环测试）
//    WebUSB_SendData(webusb_rx_buffer, nbytes);
   
//    // 2. 执行你的业务逻辑
//    if(webusb_rx_buffer[1] == 0x31)
//    {
//        OLED_MsgQueSend(msg_up);
//        OLED_MsgQueSend(msg_sub);
//    }
//    else
//    {
//        OLED_MsgQueSend(msg_down);
//        OLED_MsgQueSend(msg_add);
//    }

//    // 3. 【核心增加】业务执行完毕，彻底清空当前缓冲区，消灭残影！
//    memset(webusb_rx_buffer, 0, DAP_PACKET_SIZE);

//    // 4. 重新挂载读，准备接收下一包（此时缓冲区已经是干干净净的全 0 了）
//    usbd_ep_start_read(0, WEBUSB_OUT_EP, webusb_rx_buffer, DAP_PACKET_SIZE);
// }
extern char LCD_GRAM[LINE][LINE_SIZE]; // 假设大小为 2048 字节

// --- 🟢 状态与控制变量 ---
static uint8_t media_rx_state = 0; 
static uint32_t rx_offset = 0;

extern uint8_t User_Frame_Flag;
extern uint8_t system_display_mode;

void webusb_out_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    (void)busid;
    
    // ==========================================
    // 5 字节指令：流媒体启停控制
    // ==========================================
    if (nbytes == 5 && webusb_rx_buffer[0] == 0x80 && webusb_rx_buffer[4] == 0x7E)
    {
        if(webusb_rx_buffer[1] == USER_COMMAND_ID_VIDEO)
        {
            uint8_t cmd_type = webusb_rx_buffer[2]; // 0x01(图片) 或 0x02(视频)
            uint8_t cmd_act  = webusb_rx_buffer[3]; // 0x00(开始) 或 0x01(结束)

            if (cmd_type == 0x01 || cmd_type == 0x02)
            {
                if (cmd_act == 0x00) 
                {
                    media_rx_state = cmd_type; 
                    rx_offset = 0;
                    User_Frame_Flag = 0;
                    system_display_mode = 1;        
                    memset(LCD_GRAM, 0xFF, 2048); 
                }
                else if (cmd_act == 0x01) 
                {
                    media_rx_state = 0;        
                    rx_offset = 0;
                    User_Frame_Flag = 0; 
                    system_display_mode = 0;
                }
            }
        }
        else if(webusb_rx_buffer[1] == USER_COMMAND_ID_PWM)
        {
            pwm_ctrl.is_running = webusb_rx_buffer[3];
        }

        
        usbd_ep_start_read(0, WEBUSB_OUT_EP, webusb_rx_buffer, DAP_PACKET_SIZE);
        return;
    }

    // ==========================================
    // 9 字节指令：PWM 配置
    // ==========================================
    else if (nbytes == 9 && webusb_rx_buffer[0] == 0x80 && webusb_rx_buffer[8] == 0x7E)
    {
        uint8_t ctrl_type = webusb_rx_buffer[1]; 
        
        if (ctrl_type == 0x01) // 0x01 代表 PWM 控制
        {
            pwm_ctrl.mode     = webusb_rx_buffer[2]; 
            pwm_ctrl.volt_idx = webusb_rx_buffer[3];
            pwm_ctrl.duty     = webusb_rx_buffer[4];
            pwm_ctrl.freq_hz  = (webusb_rx_buffer[5] << 16) | 
                                (webusb_rx_buffer[6] << 8)  | 
                                 webusb_rx_buffer[7];
        }

        // 🌟 强迫症福音：处理完命令后，手动把整个接收缓存清零
        // 这样你在调试器里就绝对看不到那 3 个碍眼的旧数据了！
        //memset(webusb_rx_buffer, 0, DAP_PACKET_SIZE);

        // 重新挂载读取，准备接收下一包
        usbd_ep_start_read(0, WEBUSB_OUT_EP, webusb_rx_buffer, DAP_PACKET_SIZE);
        return;
    }

    // ==========================================
    // 2. 处理纯像素数据 (只要不是上面的命令包，一律当数据处理)
    // ==========================================
    if (media_rx_state != 0 && nbytes > 0)
    {
        if ((rx_offset + nbytes) <= 2048) 
        {
            memcpy(((uint8_t *)LCD_GRAM) + rx_offset, webusb_rx_buffer, nbytes);
            rx_offset += nbytes;
        }
        else 
        {
            uint32_t remain = 2048 - rx_offset;
            memcpy(((uint8_t *)LCD_GRAM) + rx_offset, webusb_rx_buffer, remain);
            rx_offset = 2048;
        }

        if (rx_offset >= 2048) 
        {
            rx_offset = 0;         
            User_Frame_Flag = 1;   

            if (media_rx_state == 1) 
            {
                media_rx_state = 0;
            }
        }
    }

    // 重新挂载读取
    usbd_ep_start_read(0, WEBUSB_OUT_EP, webusb_rx_buffer, DAP_PACKET_SIZE);
}
void webusb_in_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
	cnt2++;
    (void)busid;
    // WebUSB 数据发送完成，清除忙碌标志
    webusb_tx_busy = 0;
}

// 提供给外部调用的 WebUSB 发送函数
void WebUSB_SendData(uint8_t *data, uint32_t len)
{
    if (webusb_tx_busy) {
        return; // 上一包没发完，直接返回（或者你可以做队列缓存）
    }
    webusb_tx_busy = 1;
    usbd_ep_start_write(0, WEBUSB_IN_EP, data, len);
}
#endif

void usbd_event_handler(uint8_t busid, uint8_t event)
{
    (void)busid;
    switch (event) {
        case USBD_EVENT_RESET:
            usbrx_idle_flag = 0;
            usbtx_idle_flag = 0;
            uarttx_idle_flag = 0;
            usbtx_pending_len = 0;
            config_uart_transfer = 0;

            usbrx_idle_flag2 = 0;
            usbtx_idle_flag2 = 0;
            uarttx_idle_flag2 = 0;
            usbtx_pending_len2 = 0;
            config_uart_transfer2 = 0;
            break;
        case USBD_EVENT_CONFIGURED:
            USB_RequestIdle = 0U;
            usbd_ep_start_read(0, DAP_OUT_EP, USB_Request[0], DAP_PACKET_SIZE);
            usbd_ep_start_read(0, CDC_OUT_EP, usb_tmpbuffer, DAP_PACKET_SIZE);
            usbd_ep_start_read(0, CDC2_OUT_EP, usb_tmpbuffer2, DAP_PACKET_SIZE);
            
            /* ==== 修改点 5: 上电配置后，立刻启动 WebUSB 接收 ==== */
#if USBD_WEBUSB_ENABLE
            usbd_ep_start_read(0, WEBUSB_OUT_EP, webusb_rx_buffer, DAP_PACKET_SIZE);
            webusb_tx_busy = 0;
#endif
            break;
        default:
            break;
    }
}

void dap_out_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    (void)busid;
    if (USB_Request[USB_RequestIndexI][0] == ID_DAP_TransferAbort) {
        DAP_TransferAbort = 1U;
    } else {
        USB_RequestIndexI++;
        if (USB_RequestIndexI == DAP_PACKET_COUNT) {
            USB_RequestIndexI = 0U;
        }
        USB_RequestCountI++;
    }

    if ((uint16_t)(USB_RequestCountI - USB_RequestCountO) != DAP_PACKET_COUNT) {
        usbd_ep_start_read(0, DAP_OUT_EP, USB_Request[USB_RequestIndexI], DAP_PACKET_SIZE);
    } else {
        USB_RequestIdle = 1U;
    }
}

void dap_in_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    (void)busid;
    if (USB_ResponseCountI != USB_ResponseCountO) {
        usbd_ep_start_write(0, DAP_IN_EP, USB_Response[USB_ResponseIndexO], USB_RespSize[USB_ResponseIndexO]);
        USB_ResponseIndexO++;
        if (USB_ResponseIndexO == DAP_PACKET_COUNT) {
            USB_ResponseIndexO = 0U;
        }
        USB_ResponseCountO++;
    } else {
        USB_ResponseIdle = 1U;
    }
}

static void cdc1_try_start_tx_from_uart(void)
{
    uint32_t size;

    if (!usbtx_idle_flag) {
        return;
    }

    size = chry_ringbuffer_get_used(&g_uartrx);
    if (size == 0U) {
        return;
    }

    if (size > DAP_PACKET_SIZE) {
        size = DAP_PACKET_SIZE;
    }

    size = chry_ringbuffer_peek(&g_uartrx, uart2usb_tmpbuffer, size);
    if (size == 0U) {
        return;
    }

    usbtx_idle_flag = 0;
    if (usbd_ep_start_write(0, CDC_IN_EP, uart2usb_tmpbuffer, size) == 0) {
        usbtx_pending_len = size;
    } else {
        usbtx_idle_flag = 1;
    }
}

static void cdc2_try_start_tx_from_uart(void)
{
    uint32_t size;

    if (!usbtx_idle_flag2) {
        return;
    }

    size = chry_ringbuffer_get_used(&g_uartrx2);
    if (size == 0U) {
        return;
    }

    if (size > DAP_PACKET_SIZE) {
        size = DAP_PACKET_SIZE;
    }

    size = chry_ringbuffer_peek(&g_uartrx2, uart2usb_tmpbuffer2, size);
    if (size == 0U) {
        return;
    }

    usbtx_idle_flag2 = 0;
    if (usbd_ep_start_write(0, CDC2_IN_EP, uart2usb_tmpbuffer2, size) == 0) {
        usbtx_pending_len2 = size;
    } else {
        usbtx_idle_flag2 = 1;
    }
}

/* CDC 1 callbacks */
void usbd_cdc_acm_bulk_out(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    (void)busid;
    chry_ringbuffer_write(&g_usbrx, usb_tmpbuffer, nbytes);
    if (chry_ringbuffer_get_free(&g_usbrx) >= DAP_PACKET_SIZE) {
        usbd_ep_start_read(0, CDC_OUT_EP, usb_tmpbuffer, DAP_PACKET_SIZE);
    } else {
        usbrx_idle_flag = 1;
    }
}

void usbd_cdc_acm_bulk_in(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    (void)busid;
    (void)ep;
    (void)nbytes;

    if (usbtx_pending_len) {
        chry_ringbuffer_drop(&g_uartrx, usbtx_pending_len);
        usbtx_pending_len = 0;
    }

    usbtx_idle_flag = 1;
    cdc1_try_start_tx_from_uart();
}

/* CDC 2 callbacks */
void usbd_cdc_acm_bulk_out2(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    (void)busid;
    chry_ringbuffer_write(&g_usbrx2, usb_tmpbuffer2, nbytes);
    if (chry_ringbuffer_get_free(&g_usbrx2) >= DAP_PACKET_SIZE) {
        usbd_ep_start_read(0, CDC2_OUT_EP, usb_tmpbuffer2, DAP_PACKET_SIZE);
    } else {
        usbrx_idle_flag2 = 1;
    }
}

void usbd_cdc_acm_bulk_in2(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    (void)busid;
    (void)ep;
    (void)nbytes;

    if (usbtx_pending_len2) {
        chry_ringbuffer_drop(&g_uartrx2, usbtx_pending_len2);
        usbtx_pending_len2 = 0;
    }

    usbtx_idle_flag2 = 1;
    cdc2_try_start_tx_from_uart();
}

/* Endpoint setup */
struct usbd_endpoint dap_out_ep = { .ep_addr = DAP_OUT_EP, .ep_cb = dap_out_callback };
struct usbd_endpoint dap_in_ep = { .ep_addr = DAP_IN_EP, .ep_cb = dap_in_callback };

struct usbd_endpoint cdc_out_ep = { .ep_addr = CDC_OUT_EP, .ep_cb = usbd_cdc_acm_bulk_out };
struct usbd_endpoint cdc_in_ep = { .ep_addr = CDC_IN_EP, .ep_cb = usbd_cdc_acm_bulk_in };

struct usbd_endpoint cdc2_out_ep = { .ep_addr = CDC2_OUT_EP, .ep_cb = usbd_cdc_acm_bulk_out2 };
struct usbd_endpoint cdc2_in_ep = { .ep_addr = CDC2_IN_EP, .ep_cb = usbd_cdc_acm_bulk_in2 };

/* ==== 修改点 6: 声明 WebUSB Endpoint ==== */
#if USBD_WEBUSB_ENABLE
struct usbd_endpoint webusb_out_ep = { .ep_addr = WEBUSB_OUT_EP, .ep_cb = webusb_out_callback };
struct usbd_endpoint webusb_in_ep = { .ep_addr = WEBUSB_IN_EP, .ep_cb = webusb_in_callback };
struct usbd_interface webusb_intf;
#endif

struct usbd_interface dap_intf;
struct usbd_interface intf1;
struct usbd_interface intf2;
struct usbd_interface intf_cdc2_1;
struct usbd_interface intf_cdc2_2;
#if CONFIG_CHERRYDAP_USE_MSC
struct usbd_interface intf3;
#endif

struct usb_msosv2_descriptor msosv2_desc = {
    .vendor_code = USBD_WINUSB_VENDOR_CODE,
    .compat_id = USBD_WinUSBDescriptorSetDescriptor,
    .compat_id_len = USBD_WINUSB_DESC_SET_LEN,
};

struct usb_bos_descriptor bos_desc = {
    .string = USBD_BinaryObjectStoreDescriptor,
    .string_len = USBD_BOS_WTOTALLENGTH
};

struct usb_webusb_descriptor webusb_url_desc = {
    .vendor_code = USBD_WEBUSB_VENDOR_CODE,
    .string = USBD_WebUSBURLDescriptor,
    .string_len = URL_DESCRIPTOR_LENGTH
};

const struct usb_descriptor cmsisdap_descriptor = {
    .device_descriptor_callback = device_descriptor_callback,
    .config_descriptor_callback = config_descriptor_callback,
    .device_quality_descriptor_callback = device_quality_descriptor_callback,
    .other_speed_descriptor_callback = other_speed_config_descriptor_callback,
    .string_descriptor_callback = string_descriptor_callback,
    .bos_descriptor = &bos_desc,
    .msosv2_descriptor = &msosv2_desc,
    .webusb_url_descriptor = &webusb_url_desc
};

void chry_dap_init(uint8_t busid, uint32_t reg_base)
{
    chry_ringbuffer_init(&g_uartrx, uartrx_ringbuffer, CONFIG_UARTRX_RINGBUF_SIZE);
    chry_ringbuffer_init(&g_usbrx, usbrx_ringbuffer, CONFIG_USBRX_RINGBUF_SIZE);

    chry_ringbuffer_init(&g_uartrx2, uartrx_ringbuffer2, CONFIG_UARTRX_RINGBUF_SIZE);
    chry_ringbuffer_init(&g_usbrx2, usbrx_ringbuffer2, CONFIG_USBRX_RINGBUF_SIZE);

    DAP_Setup();

    usbd_desc_register(0, &cmsisdap_descriptor);

    /*!< winusb/dap */
    usbd_add_interface(0, &dap_intf);
    usbd_add_endpoint(0, &dap_out_ep);
    usbd_add_endpoint(0, &dap_in_ep);

    /*!< cdc acm 1 */
    usbd_add_interface(0, usbd_cdc_acm_init_intf(0, &intf1));
    usbd_add_interface(0, usbd_cdc_acm_init_intf(0, &intf2));
    usbd_add_endpoint(0, &cdc_out_ep);
    usbd_add_endpoint(0, &cdc_in_ep);

    /*!< cdc acm 2 */
    usbd_add_interface(0, usbd_cdc_acm_init_intf(0, &intf_cdc2_1));
    usbd_add_interface(0, usbd_cdc_acm_init_intf(0, &intf_cdc2_2));
    usbd_add_endpoint(0, &cdc2_out_ep);
    usbd_add_endpoint(0, &cdc2_in_ep);

#if CONFIG_CHERRYDAP_USE_MSC
    /*!< msc */
    usbd_add_interface(0, usbd_msc_init_intf(0, &intf3, MSC_OUT_EP, MSC_IN_EP));
#endif

    /* ==== 修改点 7: 注册 WebUSB 接口与端点 ==== */
#if USBD_WEBUSB_ENABLE
    usbd_add_interface(0, &webusb_intf);
    usbd_add_endpoint(0, &webusb_out_ep);
    usbd_add_endpoint(0, &webusb_in_ep);
#endif

    usbd_initialize(busid, reg_base, usbd_event_handler);
}

void chry_dap_handle(void)
{
    uint32_t n;

    while (USB_RequestCountI != USB_RequestCountO) {
        n = USB_RequestIndexO;
        while (USB_Request[n][0] == ID_DAP_QueueCommands) {
            USB_Request[n][0] = ID_DAP_ExecuteCommands;
            n++;
            if (n == DAP_PACKET_COUNT) {
                n = 0U;
            }
            if (n == USB_RequestIndexI) {
                // break;
            }
        }

        USB_RespSize[USB_ResponseIndexI] =
            (uint16_t)DAP_ExecuteCommand(USB_Request[USB_RequestIndexO], USB_Response[USB_ResponseIndexI]);

        USB_RequestIndexO++;
        if (USB_RequestIndexO == DAP_PACKET_COUNT) {
            USB_RequestIndexO = 0U;
        }
        USB_RequestCountO++;

        if (USB_RequestIdle) {
            if ((uint16_t)(USB_RequestCountI - USB_RequestCountO) != DAP_PACKET_COUNT) {
                USB_RequestIdle = 0U;
                usbd_ep_start_read(0, DAP_OUT_EP, USB_Request[USB_RequestIndexI], DAP_PACKET_SIZE);
            }
        }

        USB_ResponseIndexI++;
        if (USB_ResponseIndexI == DAP_PACKET_COUNT) {
            USB_ResponseIndexI = 0U;
        }
        USB_ResponseCountI++;

        if (USB_ResponseIdle) {
            if (USB_ResponseCountI != USB_ResponseCountO) {
                n = USB_ResponseIndexO++;
                if (USB_ResponseIndexO == DAP_PACKET_COUNT) {
                    USB_ResponseIndexO = 0U;
                }
                USB_ResponseCountO++;
                USB_ResponseIdle = 0U;
                usbd_ep_start_write(0, DAP_IN_EP, USB_Response[n], USB_RespSize[n]);
            }
        }
    }
}

void usbd_cdc_acm_set_line_coding(uint8_t busid, uint8_t intf, struct cdc_line_coding *line_coding)
{
    (void)busid;
    if (intf == 1) { // CDC1 Control Interface
        if (memcmp(line_coding, (uint8_t *)&g_cdc_lincoding, sizeof(struct cdc_line_coding)) != 0) {
            memcpy((uint8_t *)&g_cdc_lincoding, line_coding, sizeof(struct cdc_line_coding));
            config_uart = 1;
            config_uart_transfer = 0;
        }
    } else if (intf == 3) { // CDC2 Control Interface
        if (memcmp(line_coding, (uint8_t *)&g_cdc_lincoding2, sizeof(struct cdc_line_coding)) != 0) {
            memcpy((uint8_t *)&g_cdc_lincoding2, line_coding, sizeof(struct cdc_line_coding));
            config_uart2 = 1;
            config_uart_transfer2 = 0;
        }
    }
}

void usbd_cdc_acm_get_line_coding(uint8_t busid, uint8_t intf, struct cdc_line_coding *line_coding)
{
    (void)busid;
    if (intf == 1) {
        memcpy(line_coding, (uint8_t *)&g_cdc_lincoding, sizeof(struct cdc_line_coding));
    } else if (intf == 3) {
        memcpy(line_coding, (uint8_t *)&g_cdc_lincoding2, sizeof(struct cdc_line_coding));
    }
}

void chry_dap_usb2uart_handle(void)
{
    uint32_t size;
    uint8_t *buffer;

    /* CDC 1 UART 处理 */
    if (config_uart) {
        config_uart = 0;
        chry_dap_usb2uart_uart_config_callback((struct cdc_line_coding *)&g_cdc_lincoding);
        usbtx_idle_flag = 1;
        uarttx_idle_flag = 1;
        usbtx_pending_len = 0;
        config_uart_transfer = 1;
    }

    if (config_uart_transfer) {
        cdc1_try_start_tx_from_uart();
        if (uarttx_idle_flag) {
            if (chry_ringbuffer_get_used(&g_usbrx)) {
                uarttx_idle_flag = 0;
                buffer = chry_ringbuffer_linear_read_setup(&g_usbrx, &size);
                chry_dap_usb2uart_uart_send_bydma(buffer, size);
            }
        }
        if (usbrx_idle_flag) {
            if (chry_ringbuffer_get_free(&g_usbrx) >= DAP_PACKET_SIZE) {
                usbrx_idle_flag = 0;
                usbd_ep_start_read(0, CDC_OUT_EP, usb_tmpbuffer, DAP_PACKET_SIZE);
            }
        }
    }

    /* CDC 2 UART 处理 */
    if (config_uart2) {
        config_uart2 = 0;
        chry_dap_usb2uart2_uart_config_callback((struct cdc_line_coding *)&g_cdc_lincoding2);
        usbtx_idle_flag2 = 1;
        uarttx_idle_flag2 = 1;
        usbtx_pending_len2 = 0;
        config_uart_transfer2 = 1;
    }

    if (config_uart_transfer2) {
        cdc2_try_start_tx_from_uart();
        if (uarttx_idle_flag2) {
            if (chry_ringbuffer_get_used(&g_usbrx2)) {
                uarttx_idle_flag2 = 0;
                buffer = chry_ringbuffer_linear_read_setup(&g_usbrx2, &size);
                chry_dap_usb2uart2_uart_send_bydma(buffer, size);
            }
        }
        if (usbrx_idle_flag2) {
            if (chry_ringbuffer_get_free(&g_usbrx2) >= DAP_PACKET_SIZE) {
                usbrx_idle_flag2 = 0;
                usbd_ep_start_read(0, CDC2_OUT_EP, usb_tmpbuffer2, DAP_PACKET_SIZE);
            }
        }
    }
}

/* CDC 1 弱函数 */
__WEAK void chry_dap_usb2uart_uart_config_callback(struct cdc_line_coding *line_coding) {}
__WEAK void chry_dap_usb2uart_uart_send_bydma(uint8_t *data, uint16_t len) {}
void chry_dap_usb2uart_uart_send_complete(uint32_t size)
{
    chry_ringbuffer_linear_read_done(&g_usbrx, size);
    /* Continue TX in task context to avoid nested IRQ re-entry chain. */
    uarttx_idle_flag = 1;
}

void chry_dap_usb2uart_uart_send_retry(void)
{
    uarttx_idle_flag = 1;
}

/* CDC 2 弱函数 */
__WEAK void chry_dap_usb2uart2_uart_config_callback(struct cdc_line_coding *line_coding) {}
__WEAK void chry_dap_usb2uart2_uart_send_bydma(uint8_t *data, uint16_t len) {}
void chry_dap_usb2uart2_uart_send_complete(uint32_t size)
{
    chry_ringbuffer_linear_read_done(&g_usbrx2, size);
    /* Continue TX in task context to avoid nested IRQ re-entry chain. */
    uarttx_idle_flag2 = 1;
}

void chry_dap_usb2uart2_uart_send_retry(void)
{
    uarttx_idle_flag2 = 1;
}

#if CONFIG_CHERRYDAP_USE_MSC
#define BLOCK_SIZE  512
#define BLOCK_COUNT 10
#define MSC_WRITE_BUFFER_COUNT     8U
#define MSC_SYNC_WRITE_THRESHOLD   0U
#define MSC_WRITE_QUEUE_TIMEOUT_MS 1000U
#define MSC_WRITE_FLUSH_TIMEOUT_MS 10000U

typedef struct
{
    uint8_t BlockSpace[BLOCK_SIZE];
} BLOCK_TYPE;

typedef struct
{
    uint32_t sector[MSC_WRITE_BUFFER_COUNT];
    uint32_t length[MSC_WRITE_BUFFER_COUNT];
    volatile uint32_t pending_count;
    volatile int32_t last_error;
    volatile uint8_t dma_active;
    volatile uint8_t read_dma_active;
    uint8_t sequence_open;
    uint8_t initialized;
    osThreadId worker_thread;
    osMessageQId free_queue;
    osMessageQId job_queue;
} msc_write_state_t;

BLOCK_TYPE mass_block[BLOCK_COUNT];
static msc_write_state_t g_msc_write_state;

static void msc_sd_writer_thread(void const *argument);
static int msc_write_init_once(void);
static int msc_write_sync(uint32_t sector, uint8_t *buffer, uint32_t length);
static int msc_write_dma(uint32_t sector, uint8_t *buffer, uint32_t length);
static int msc_wait_card_ready(uint32_t timeout_ms);
static int msc_read_dma(uint32_t sector, uint8_t *buffer, uint32_t length);
static void msc_write_pending_add(void);
static void msc_write_pending_sub(void);
static uint32_t msc_write_pending_get(void);

osMessageQDef(msc_write_free_queue, MSC_WRITE_BUFFER_COUNT, uint32_t);
osMessageQDef(msc_write_job_queue, MSC_WRITE_BUFFER_COUNT, uint32_t);
osThreadDef(msc_sd_writer, msc_sd_writer_thread, osPriorityNormal, 0, 2048);

/* 纭繚鍐呭瓨瀵归綈锛?2瀛楄妭锛夛紝搴斿 D-Cache 鍜?DMA 瑕佹眰 */
#if defined(__CC_ARM) || (defined(__ARMCC_VERSION) && __ARMCC_VERSION >= 6000000)
static uint8_t sd_axi_buffer[CONFIG_USBDEV_MSC_MAX_BUFSIZE] __attribute__((section(".ARM.__at_0x24000000"), aligned(32)));
static uint8_t msc_write_buffers[MSC_WRITE_BUFFER_COUNT][CONFIG_USBDEV_MSC_MAX_BUFSIZE] __attribute__((section(".ARM.__at_0x24000000"), aligned(32)));
#else
static uint8_t sd_axi_buffer[CONFIG_USBDEV_MSC_MAX_BUFSIZE] __attribute__((section(".noncacheable"), aligned(32)));
static uint8_t msc_write_buffers[MSC_WRITE_BUFFER_COUNT][CONFIG_USBDEV_MSC_MAX_BUFSIZE] __attribute__((section(".noncacheable"), aligned(32)));
#endif

static void msc_write_pending_add(void)
{
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    g_msc_write_state.pending_count++;
    if (primask == 0U) {
        __enable_irq();
    }
}

static void msc_write_pending_sub(void)
{
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    if (g_msc_write_state.pending_count > 0U) {
        g_msc_write_state.pending_count--;
    }
    if (primask == 0U) {
        __enable_irq();
    }
}

static uint32_t msc_write_pending_get(void)
{
    uint32_t primask = __get_PRIMASK();
    uint32_t pending;

    __disable_irq();
    pending = g_msc_write_state.pending_count;
    if (primask == 0U) {
        __enable_irq();
    }

    return pending;
}

static int msc_wait_card_ready(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();

    while (HAL_SD_GetCardState(&hsd1) != HAL_SD_CARD_TRANSFER) {
        if ((HAL_GetTick() - start) > timeout_ms) {
            return -1;
        }
        osThreadYield();
    }

    return 0;
}

static int msc_write_sync(uint32_t sector, uint8_t *buffer, uint32_t length)
{
    memcpy(sd_axi_buffer, buffer, length);
    return msc_write_dma(sector, sd_axi_buffer, length);
}

static int msc_read_dma(uint32_t sector, uint8_t *buffer, uint32_t length)
{
    uint32_t num_of_blocks = length / BLOCK_SIZE;
    uint32_t start = HAL_GetTick();
    uint8_t *read_target = buffer;
    uint8_t use_staging_buffer = 0U;

    if ((length == 0U) || ((length % BLOCK_SIZE) != 0U)) {
        return -1;
    }

    if ((((uintptr_t)buffer) & 0x1FU) != 0U) {
        read_target = sd_axi_buffer;
        use_staging_buffer = 1U;
    }

    if (msc_wait_card_ready(1000U) != 0) {
        return -1;
    }

    hsd1.ErrorCode = HAL_SD_ERROR_NONE;
    g_msc_write_state.read_dma_active = 1U;
    if (HAL_SD_ReadBlocks_DMA(&hsd1, read_target, sector, num_of_blocks) != HAL_OK) {
        g_msc_write_state.read_dma_active = 0U;
        return -1;
    }

    while (HAL_SD_GetState(&hsd1) != HAL_SD_STATE_READY) {
        if ((HAL_GetTick() - start) > 1000U) {
            g_msc_write_state.read_dma_active = 0U;
            return -1;
        }
        if (hsd1.ErrorCode != HAL_SD_ERROR_NONE) {
            g_msc_write_state.read_dma_active = 0U;
            return -1;
        }
        osThreadYield();
    }

    g_msc_write_state.read_dma_active = 0U;

    if (hsd1.ErrorCode != HAL_SD_ERROR_NONE) {
        return -1;
    }

    if (msc_wait_card_ready(1000U) != 0) {
        return -1;
    }

    if (use_staging_buffer != 0U) {
        memcpy(buffer, sd_axi_buffer, length);
    }

    return 0;
}

uint8_t BSP_SD_CallbacksSuppressed(void)
{
    return (uint8_t)(g_msc_write_state.dma_active || g_msc_write_state.read_dma_active);
}

static int msc_write_dma(uint32_t sector, uint8_t *buffer, uint32_t length)
{
    uint32_t num_of_blocks = length / BLOCK_SIZE;
    uint32_t start = HAL_GetTick();
    uint8_t *write_target = buffer;
    uint8_t use_staging_buffer = 0U;

    if ((length == 0U) || ((length % BLOCK_SIZE) != 0U)) {
        return -1;
    }

    if ((((uintptr_t)buffer) & 0x1FU) != 0U) {
        if (length > sizeof(sd_axi_buffer)) {
            return -1;
        }
        memcpy(sd_axi_buffer, buffer, length);
        write_target = sd_axi_buffer;
        use_staging_buffer = 1U;
    }

    if (msc_wait_card_ready(1000U) != 0) {
        return -1;
    }

    hsd1.ErrorCode = HAL_SD_ERROR_NONE;
    g_msc_write_state.dma_active = 1U;
    if (HAL_SD_WriteBlocks_DMA(&hsd1, write_target, sector, num_of_blocks) != HAL_OK) {
        g_msc_write_state.dma_active = 0U;
        return -1;
    }

    while (HAL_SD_GetState(&hsd1) != HAL_SD_STATE_READY) {
        if ((HAL_GetTick() - start) > 1000U) {
            g_msc_write_state.dma_active = 0U;
            return -1;
        }
        if (hsd1.ErrorCode != HAL_SD_ERROR_NONE) {
            g_msc_write_state.dma_active = 0U;
            return -1;
        }
        osThreadYield();
    }

    g_msc_write_state.dma_active = 0U;

    if (hsd1.ErrorCode != HAL_SD_ERROR_NONE) {
        return -1;
    }

    if (use_staging_buffer != 0U) {
        return msc_wait_card_ready(1000U);
    }

    return 0;
}

static int msc_write_init_once(void)
{
    uint32_t slot;

    if (g_msc_write_state.initialized) {
        return 0;
    }

    g_msc_write_state.free_queue = osMessageCreate(osMessageQ(msc_write_free_queue), NULL);
    g_msc_write_state.job_queue = osMessageCreate(osMessageQ(msc_write_job_queue), NULL);
    if ((g_msc_write_state.free_queue == NULL) || (g_msc_write_state.job_queue == NULL)) {
        return -1;
    }

    for (slot = 0; slot < MSC_WRITE_BUFFER_COUNT; slot++) {
        if (osMessagePut(g_msc_write_state.free_queue, slot, 0) != osOK) {
            return -1;
        }
    }

    g_msc_write_state.worker_thread = osThreadCreate(osThread(msc_sd_writer), NULL);
    if (g_msc_write_state.worker_thread == NULL) {
        return -1;
    }

    g_msc_write_state.last_error = 0;
    g_msc_write_state.dma_active = 0U;
    g_msc_write_state.read_dma_active = 0U;
    g_msc_write_state.pending_count = 0;
    g_msc_write_state.sequence_open = 0;
    g_msc_write_state.initialized = 1;

    return 0;
}

static void msc_sd_writer_thread(void const *argument)
{
    (void)argument;

    for (;;) {
        osEvent evt = osMessageGet(g_msc_write_state.job_queue, osWaitForever);
        uint32_t slot;
        uint32_t sector;
        uint32_t length;

        if (evt.status != osEventMessage) {
            continue;
        }

        slot = evt.value.v;
        if (slot >= MSC_WRITE_BUFFER_COUNT) {
            continue;
        }

        sector = g_msc_write_state.sector[slot];
        length = g_msc_write_state.length[slot];

        if ((length == 0U) || ((length % BLOCK_SIZE) != 0U) || (length > CONFIG_USBDEV_MSC_MAX_BUFSIZE)) {
            g_msc_write_state.last_error = -1;
        } else if (msc_write_dma(sector, msc_write_buffers[slot], length) != 0) {
            g_msc_write_state.last_error = -1;
        }

        msc_write_pending_sub();
        osMessagePut(g_msc_write_state.free_queue, slot, 0);
    }
}

void usbd_msc_get_cap(uint8_t busid, uint8_t lun, uint32_t *block_num, uint32_t *block_size)
{
    (void)busid;
    (void)lun;
    (void)msc_write_init_once();
    *block_num  = g_sd_card_info_struct.LogBlockNbr;
    *block_size = g_sd_card_info_struct.LogBlockSize;
}

#if 0

/* 确保内存对齐（32字节），应对 D-Cache 和 DMA 要求 */
#if defined(__CC_ARM) || (defined(__ARMCC_VERSION) && __ARMCC_VERSION >= 6000000)
static uint8_t sd_axi_buffer[CONFIG_USBDEV_MSC_MAX_BUFSIZE] __attribute__((section(".ARM.__at_0x24000000"), aligned(32)));
static uint8_t msc_write_buffers[MSC_WRITE_BUFFER_COUNT][CONFIG_USBDEV_MSC_MAX_BUFSIZE] __attribute__((section(".ARM.__at_0x24000000"), aligned(32)));
#else
static uint8_t sd_axi_buffer[CONFIG_USBDEV_MSC_MAX_BUFSIZE] __attribute__((section(".noncacheable"), aligned(32)));
static uint8_t msc_write_buffers[MSC_WRITE_BUFFER_COUNT][CONFIG_USBDEV_MSC_MAX_BUFSIZE] __attribute__((section(".noncacheable"), aligned(32)));
#endif
/* 扇区读取：SD 卡 -> AXI Buffer -> USB Buffer */
#endif
int usbd_msc_sector_read(uint8_t busid, uint8_t lun, uint32_t sector, uint8_t *buffer, uint32_t length)
{
    (void)busid;
    (void)lun;

    return msc_read_dma(sector, buffer, length);
}

/* 扇区写入：USB Buffer -> AXI Buffer -> SD 卡 */
static int usbd_msc_sector_write_sync_legacy(uint8_t busid, uint8_t lun, uint32_t sector, uint8_t *buffer, uint32_t length)
{
    (void)busid;
    (void)lun;
    return msc_write_sync(sector, buffer, length);
#if 0

    // 1. 将电脑通过 USB 传来的数据先拷贝到我们的 AXI 缓冲区
    memcpy(sd_axi_buffer, buffer, length);

    // 2. 确保 SD 卡处于空闲就绪状态
    while (HAL_SD_GetCardState(&hsd1) != HAL_SD_CARD_TRANSFER) {
    }

    // 3. 调用 HAL 库将 AXI 缓冲区的数据写入物理 SD 卡
    if (HAL_SD_WriteBlocks(&hsd1, sd_axi_buffer, sector, num_of_blocks, 1000) != HAL_OK)
    {
        return -1; // 写错误
    }

    return 0;
#endif
}

int usbd_msc_sector_write(uint8_t busid, uint8_t lun, uint32_t sector, uint8_t *buffer, uint32_t length)
{
    osEvent evt;
    uint32_t slot;

    (void)busid;
    (void)lun;

    if ((length == 0U) || ((length % BLOCK_SIZE) != 0U) || (length > CONFIG_USBDEV_MSC_MAX_BUFSIZE)) {
        return -1;
    }

    if (msc_write_init_once() != 0) {
        return usbd_msc_sector_write_sync_legacy(busid, lun, sector, buffer, length);
    }

    if ((!g_msc_write_state.sequence_open) && (length <= MSC_SYNC_WRITE_THRESHOLD)) {
        return usbd_msc_sector_write_sync_legacy(busid, lun, sector, buffer, length);
    }

    if (!g_msc_write_state.sequence_open) {
        g_msc_write_state.sequence_open = 1;
        g_msc_write_state.last_error = 0;
    }

    if (g_msc_write_state.last_error != 0) {
        return -1;
    }

    evt = osMessageGet(g_msc_write_state.free_queue, MSC_WRITE_QUEUE_TIMEOUT_MS);
    if (evt.status != osEventMessage) {
        g_msc_write_state.last_error = -1;
        return -1;
    }

    slot = evt.value.v;
    if (slot >= MSC_WRITE_BUFFER_COUNT) {
        g_msc_write_state.last_error = -1;
        return -1;
    }

    memcpy(msc_write_buffers[slot], buffer, length);
    g_msc_write_state.sector[slot] = sector;
    g_msc_write_state.length[slot] = length;
    msc_write_pending_add();

    if (osMessagePut(g_msc_write_state.job_queue, slot, 0) != osOK) {
        msc_write_pending_sub();
        osMessagePut(g_msc_write_state.free_queue, slot, 0);
        g_msc_write_state.last_error = -1;
        return -1;
    }

    return 0;
}

int usbd_msc_write_flush(uint8_t busid, uint8_t lun)
{
    uint32_t start = HAL_GetTick();

    (void)busid;
    (void)lun;

    if (!g_msc_write_state.sequence_open) {
        return 0;
    }

    while (msc_write_pending_get() != 0U) {
        if (g_msc_write_state.last_error != 0) {
            g_msc_write_state.sequence_open = 0;
            return -1;
        }
        if ((HAL_GetTick() - start) > MSC_WRITE_FLUSH_TIMEOUT_MS) {
            g_msc_write_state.sequence_open = 0;
            g_msc_write_state.last_error = -1;
            return -1;
        }
        osThreadYield();
    }

    if ((g_msc_write_state.last_error != 0) || (msc_wait_card_ready(1000U) != 0)) {
        g_msc_write_state.sequence_open = 0;
        g_msc_write_state.last_error = -1;
        return -1;
    }

    g_msc_write_state.sequence_open = 0;
    return 0;
}

#endif


