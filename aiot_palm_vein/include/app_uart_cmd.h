#ifndef __APP_UART_CMD_H__
#define __APP_UART_CMD_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "app_api.h"

#define UART_API_SUCC            (0)     /**< APP API SUCCESS*/
#define UART_API_ERROR           (-1)    /**< APP API ERROR*/

typedef enum
{
    UART_CMD_CSTM_FEATURE_0 = 0x80,
    UART_CMD_CSTM_FEATURE_1 = 0x81,
    UART_CMD_CSTM_FEATURE_2 = 0x82,
    UART_CMD_CSTM_FEATURE_3 = 0x83
} UART_CMD_CSTM_FEATURE;

typedef void (*UART_CMD_CSTM_CB) (uint8_t cmd_id, uint8_t *cmd_payload, uint16_t cmd_payload_len);

/***************************************************
 * Function Declaration
 **************************************************/
int32_t app_uart_cmd_init(uint32_t rate);
int32_t app_uart_cmd_uninit(void);
void app_uart_cmd_polling();
int32_t app_uart_cmd_tx(uint32_t addr, uint32_t size, SPI_CMD_DATA_TYPE data_type);
void app_uart_cmd_reg_cstm_feature(UART_CMD_CSTM_FEATURE feature_id, UART_CMD_CSTM_CB feature_callback);
void app_uart_note_module_ready_cmd();
#ifdef __cplusplus
}
#endif

#endif /*__APP_UART_CMD_H__*/