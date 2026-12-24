#ifndef __APP_CS_WIFI_CMD_H__
#define __APP_CS_WIFI_CMD_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "hx_drv_iic.h"

#define I2CCOMM_FEATURE_WIFI                    0xA0

typedef enum
{
	I2CCOMM_CMD_WIFI_SPI_SYNC_CHECKSUM = 0x01,
	I2CCOMM_CMD_WIFI_SET_SPI_STATE,
	I2CCOMM_CMD_WIFI_WAKE_UP_LPC_EVENT,
	I2CCOMM_CMD_WIFI_SET_HUMEN_STAY_TIME,
	I2CCOMM_CMD_WIFI_GET_WAKE_UP_EVENT,
	I2CCOMM_CMD_WIFI_SET_SHUTDOWN,
	I2CCOMM_CMD_WIFI_SET_WORK_MODE,
	I2CCOMM_CMD_WIFI_SET_FLIP_FLAG,
	I2CCOMM_CMD_WIFI_ENTER_FACTORY,
	I2CCOMM_CMD_WIFI_CAPTURE,
	I2CCOMM_CMD_WIFI_EXIT_FACTORY,
	I2CCOMM_CMD_WIFI_STROBE_TEST,
	I2CCOMM_CMD_WIFI_SET_SENSOR_MD_ON_OFF,
	I2CCOMM_CMD_WIFI_PIR_TEST,
	I2CCOMM_CMD_WIFI_GET_PIR_STATE,
	I2CCOMM_CMD_WIFI_GET_PIC_NUM_AND_LEN,
	I2CCOMM_CMD_WIFI_MAX
} I2CCOMM_WIFI_CMD_E;

#define WIFI_SPI_STATE_READY                    0x02
#define WIFI_SPI_NO_MEMORY                      0x03
#define WAKE_UP_WIFI_EVENT_TYPE_HUMAN           0x01
#define WAKE_UP_WIFI_EVENT_TYPE_CONTINUE        0x02
#define WAKE_UP_WIFI_EVENT_TYPE_FLAG            0x04 /* 1: static capture (WE1) */
#define WAKE_UP_WIFI_TRANS_CAP_TOG_FLAG         0x08 /* 边传：WiFi 传完一张再 HOST_INT 续传 */
/* payload of I2C 0x03, WiFi asks for the next picture */
#define WIFI_WAKE_UP_EVENT_CONTINUE_UPLOAD      0x02

extern uint8_t capture_flag;
extern uint8_t factory_mode;
extern uint8_t wifi_spi_state;
extern uint8_t wake_up_wifi_event;
extern uint8_t wifi_wake_up_event;
extern uint8_t human_stay_time;
extern uint8_t flip_flag;
extern uint8_t sensor_md_enable;

void app_wifi_cmd_handler(USE_DW_IIC_SLV_E device_id, uint8_t cmd_id, uint8_t *payload, uint16_t payload_len);
void app_wifi_cap_set_picture(int32_t pic_num, int32_t pic_len);
void app_wifi_spi_state_clear(void);

#ifdef __cplusplus
}
#endif

#endif /*__APP_CS_WIFI_CMD_H__*/
