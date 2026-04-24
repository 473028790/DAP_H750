#ifndef DAP_MAIN_H
#define DAP_MAIN_H

#include "usbd_core.h"
#include "usbd_cdc.h"
#include "usbd_msc.h"
#include "chry_ringbuffer.h"
#include "DAP_config.h"
#include "DAP.h"
#include "sdmmc_sdcard.h"

/* 重新分配端点：紧密排列，最高到 EP7 */
#define DAP_OUT_EP  0x01
#define DAP_IN_EP   0x81

#define CDC_OUT_EP  0x02
#define CDC_IN_EP   0x82
#define CDC_INT_EP  0x83

#define CDC2_OUT_EP 0x04
#define CDC2_IN_EP  0x84
#define CDC2_INT_EP 0x85

#define MSC_OUT_EP  0x06
#define MSC_IN_EP   0x86

/* ==== WebUSB 数据端点 ==== */
#define WEBUSB_OUT_EP 0x07
#define WEBUSB_IN_EP  0x87

#define USBD_VID           0x0D28
#define USBD_PID           0x0203
#define USBD_MAX_POWER     500
#define USBD_LANGID_STRING 1033

#ifdef CONFIG_USB_HS
#if DAP_PACKET_SIZE != 512
#error "DAP_PACKET_SIZE must be 512 in hs"
#endif
#else
#if DAP_PACKET_SIZE != 64
#error "DAP_PACKET_SIZE must be 64 in fs"
#endif
#endif

#define CONFIG_UARTRX_RINGBUF_SIZE (8 * 1024)
#define CONFIG_USBRX_RINGBUF_SIZE  (8 * 1024)

#ifndef CONFIG_CHERRYDAP_USE_MSC
#define CONFIG_CHERRYDAP_USE_MSC 1
#endif
/*PWM部分id及标志*/
#define USER_COMMAND_ID_VIDEO 0X00
#define USER_COMMAND_ID_PWM   0X01
#define USER_PWM_START        0X01
#define USER_PWM_STOP         0X00
#define USER_PWM_MODE_TIM     0
#define USER_PWM_MODE_DAC     1

#ifdef __cplusplus
extern "C"
{
#endif

extern char serial_number_dynamic[36];

/* 第一路 CDC 缓存 */
extern chry_ringbuffer_t g_uartrx;
extern chry_ringbuffer_t g_usbrx;

/* 第二路 CDC 缓存 */
extern chry_ringbuffer_t g_uartrx2;
extern chry_ringbuffer_t g_usbrx2;

void chry_dap_init(uint8_t busid, uint32_t reg_base);

void chry_dap_handle(void);
                                
void chry_dap_usb2uart_handle(void);

/* ================ WebUSB 用户调用接口 ================ */
/* 你可以在别的 .c 文件里调用这个函数，把数据发给网页 */
extern void WebUSB_SendData(uint8_t *data, uint32_t len);

/* ================ CDC 1 用户底层接口 ================ */
extern void chry_dap_usb2uart_uart_config_callback(struct cdc_line_coding *line_coding);
extern void chry_dap_usb2uart_uart_send_bydma(uint8_t *data, uint16_t len);
void chry_dap_usb2uart_uart_send_complete(uint32_t size);
void chry_dap_usb2uart_uart_send_retry(void);

/* ================ CDC 2 用户底层接口 ================ */
extern void chry_dap_usb2uart2_uart_config_callback(struct cdc_line_coding *line_coding);
extern void chry_dap_usb2uart2_uart_send_bydma(uint8_t *data, uint16_t len);
void chry_dap_usb2uart2_uart_send_complete(uint32_t size);
void chry_dap_usb2uart2_uart_send_retry(void);

#ifdef __cplusplus
}
#endif

#endif
