#include "dap_main.h"
#include "usart.h"

static uint8_t uart1_rx_byte;
static uint8_t uart6_rx_byte;

static void uart_restart_rx_it(UART_HandleTypeDef *huart, uint8_t *rx_byte)
{
    if (HAL_UART_Receive_IT(huart, rx_byte, 1U) != HAL_OK) {
        (void)HAL_UART_AbortReceive_IT(huart);
        (void)HAL_UART_Receive_IT(huart, rx_byte, 1U);
    }
}

static uint32_t cdc_to_hal_parity(uint8_t parity_type)
{
    switch (parity_type) {
        case 1:
            return UART_PARITY_ODD;
        case 2:
            return UART_PARITY_EVEN;
        default:
            return UART_PARITY_NONE;
    }
}

static uint32_t cdc_to_hal_stopbits(uint8_t char_format)
{
    switch (char_format) {
        case 1:
            return UART_STOPBITS_1_5;
        case 2:
            return UART_STOPBITS_2;
        default:
            return UART_STOPBITS_1;
    }
}

static uint32_t cdc_to_hal_wordlength(uint8_t data_bits, uint32_t parity)
{
    if (parity == UART_PARITY_NONE) {
#if defined(UART_WORDLENGTH_7B)
        if (data_bits == 7U) {
            return UART_WORDLENGTH_7B;
        }
#endif
#if defined(UART_WORDLENGTH_9B)
        if (data_bits >= 9U) {
            return UART_WORDLENGTH_9B;
        }
#endif
        return UART_WORDLENGTH_8B;
    }

#if defined(UART_WORDLENGTH_9B)
    if (data_bits >= 8U) {
        return UART_WORDLENGTH_9B;
    }
#endif
    return UART_WORDLENGTH_8B;
}

static void uart_reconfig_from_cdc(UART_HandleTypeDef *huart,
                                   struct cdc_line_coding *line_coding,
                                   uint8_t *rx_byte)
{
    uint32_t parity = cdc_to_hal_parity(line_coding->bParityType);

    (void)HAL_UART_Abort(huart);

    huart->Init.BaudRate = (line_coding->dwDTERate != 0U) ? line_coding->dwDTERate : 115200U;
    huart->Init.WordLength = cdc_to_hal_wordlength(line_coding->bDataBits, parity);
    huart->Init.StopBits = cdc_to_hal_stopbits(line_coding->bCharFormat);
    huart->Init.Parity = parity;
    huart->Init.Mode = UART_MODE_TX_RX;
    huart->Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart->Init.OverSampling = UART_OVERSAMPLING_16;
    huart->Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    huart->Init.ClockPrescaler = UART_PRESCALER_DIV1;
    huart->AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;

    if (HAL_UART_Init(huart) != HAL_OK) {
        return;
    }

    (void)HAL_UARTEx_SetTxFifoThreshold(huart, UART_TXFIFO_THRESHOLD_1_8);
    (void)HAL_UARTEx_SetRxFifoThreshold(huart, UART_RXFIFO_THRESHOLD_1_8);
    (void)HAL_UARTEx_DisableFifoMode(huart);

    uart_restart_rx_it(huart, rx_byte);
}

void chry_dap_usb2uart_uart_config_callback(struct cdc_line_coding *line_coding)
{
    uart_reconfig_from_cdc(&huart1, line_coding, &uart1_rx_byte);
}

void chry_dap_usb2uart2_uart_config_callback(struct cdc_line_coding *line_coding)
{
    uart_reconfig_from_cdc(&huart6, line_coding, &uart6_rx_byte);
}

void chry_dap_usb2uart_uart_send_bydma(uint8_t *data, uint16_t len)
{
    if (HAL_UART_Transmit(&huart1, data, len, 100U) == HAL_OK) {
        chry_dap_usb2uart_uart_send_complete(len);
    } else {
        chry_dap_usb2uart_uart_send_retry();
    }
}

void chry_dap_usb2uart2_uart_send_bydma(uint8_t *data, uint16_t len)
{
    if (HAL_UART_Transmit(&huart6, data, len, 100U) == HAL_OK) {
        chry_dap_usb2uart2_uart_send_complete(len);
    } else {
        chry_dap_usb2uart2_uart_send_retry();
    }
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    (void)huart;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        (void)chry_ringbuffer_write_byte(&g_uartrx, uart1_rx_byte);
        uart_restart_rx_it(&huart1, &uart1_rx_byte);
    } else if (huart->Instance == USART6) {
        (void)chry_ringbuffer_write_byte(&g_uartrx2, uart6_rx_byte);
        uart_restart_rx_it(&huart6, &uart6_rx_byte);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1) {
        uart_restart_rx_it(&huart1, &uart1_rx_byte);
    } else if (huart->Instance == USART6) {
        uart_restart_rx_it(&huart6, &uart6_rx_byte);
    }
}
