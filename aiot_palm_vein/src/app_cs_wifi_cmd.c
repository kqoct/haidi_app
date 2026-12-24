#include "app_cs_wifi_cmd.h"
#include "app_cs_cateye.h"
#include "app_i2c_cmd.h"
#include "hx_drv_CIS_common.h"
#include "xprintf.h"
#include <string.h>

/* HM0360 CIS 7-bit addr, same as CIS_I2C_ID in hm0360cfg.h */
#define HM0360_CIS_I2C_ID (0x25)
extern uint8_t wifi_cfg_seen;

uint8_t capture_flag = 0;
uint8_t factory_mode = 0;
uint8_t wifi_spi_state = 0;
uint8_t wake_up_wifi_event = 0;
uint8_t wifi_wake_up_event = 0;
uint8_t human_stay_time = 10;
uint8_t flip_flag = 0;
uint8_t sensor_md_enable = 1;

static void hm0360_cis_set_reg(uint16_t reg, uint8_t val)
{
	hx_drv_cis_set_slaveID(HM0360_CIS_I2C_ID);
	hx_drv_cis_set_reg(reg, val, 1);
}

static volatile int32_t g_wifi_pic_num;
static volatile int32_t g_wifi_pic_len;

void app_wifi_cmd_handler(USE_DW_IIC_SLV_E device_id, uint8_t cmd_id, uint8_t *payload, uint16_t payload_len)
{
    uint8_t wake;
    uint8_t pic_info[8];

    /* Shutdown is not a "WiFi is present" grant for capture/MD/send. */
    if (cmd_id != I2CCOMM_CMD_WIFI_SET_SHUTDOWN)
        wifi_cfg_seen = 1;

    switch (cmd_id)
    {
        case I2CCOMM_CMD_WIFI_SET_HUMEN_STAY_TIME:
            if (payload_len >= 1 && payload != NULL)
                human_stay_time = payload[0];
            xprintf("[SNAP] i2c stay=%u\r\n", human_stay_time);
            break;
        case I2CCOMM_CMD_WIFI_SET_SHUTDOWN:
            xprintf("[SNAP] i2c shutdown\r\n");
            app_enter_shutdown();
            break;
        case I2CCOMM_CMD_WIFI_SET_FLIP_FLAG:
            if (payload_len >= 1 && payload != NULL)
            {
                flip_flag = payload[0];
                if (flip_flag == 0)
                    hm0360_cis_set_reg(0x0101, 0x00);
                else
                    hm0360_cis_set_reg(0x0101, 0x03);
                hm0360_cis_set_reg(0x0104, 0x01);
            }
            xprintf("[SNAP] i2c flip=%u\r\n", flip_flag);
            break;
        case I2CCOMM_CMD_WIFI_SET_SENSOR_MD_ON_OFF:
            if (payload_len >= 1 && payload != NULL)
                sensor_md_enable = payload[0];
            /* Apply now; CapPic also calls md_opt each session. */
            hm0360_md_opt(sensor_md_enable ? 1 : 0);
            xprintf("[SNAP] i2c md=%u applied\r\n", sensor_md_enable);
            break;
        case I2CCOMM_CMD_WIFI_ENTER_FACTORY:
            factory_mode = 1;
            xprintf("[SNAP] i2c enter factory\r\n");
            break;
        case I2CCOMM_CMD_WIFI_CAPTURE:
            capture_flag = 1;
            xprintf("[SNAP] i2c capture\r\n");
            break;
        case I2CCOMM_CMD_WIFI_EXIT_FACTORY:
            factory_mode = 0;
            capture_flag = 0;
            xprintf("[SNAP] i2c exit factory\r\n");
            break;
        case I2CCOMM_CMD_WIFI_SET_SPI_STATE:
            if (payload_len >= 1 && payload != NULL)
                wifi_spi_state = payload[0];
            xprintf("[SNAP] i2c spi state=0x%02x\r\n", wifi_spi_state);
            break;
        case I2CCOMM_CMD_WIFI_WAKE_UP_LPC_EVENT:
            if (payload_len >= 1 && payload != NULL)
                wifi_wake_up_event = payload[0];
            xprintf("[SNAP] i2c wake lpc=0x%02x\r\n", wifi_wake_up_event);
            break;
        case I2CCOMM_CMD_WIFI_GET_WAKE_UP_EVENT:
            wake = wake_up_wifi_event;
            wake_up_wifi_event &= ~WAKE_UP_WIFI_EVENT_TYPE_HUMAN;
            app_i2c_cmd_write(device_id, I2CCOMM_FEATURE_WIFI, I2CCOMM_CMD_WIFI_GET_WAKE_UP_EVENT, &wake, 1);
            xprintf("[SNAP] i2c wake=0x%02x\r\n", wake);
            break;
        case I2CCOMM_CMD_WIFI_GET_PIC_NUM_AND_LEN:
            memcpy(&pic_info[0], (const void *)&g_wifi_pic_num, 4);
            memcpy(&pic_info[4], (const void *)&g_wifi_pic_len, 4);
            app_i2c_cmd_write(device_id, I2CCOMM_FEATURE_WIFI, I2CCOMM_CMD_WIFI_GET_PIC_NUM_AND_LEN, pic_info, sizeof(pic_info));
            xprintf("[SNAP] i2c pic num=%d len=%d\r\n", (int)g_wifi_pic_num, (int)g_wifi_pic_len);
            break;
        default:
            xprintf("[SNAP] i2c cmd=0x%02x len=%u\r\n", cmd_id, payload_len);
            break;
    }
}

void app_wifi_cap_set_picture(int32_t pic_num, int32_t pic_len)
{
    g_wifi_pic_num = pic_num;
    g_wifi_pic_len = pic_len;
    if (pic_num > 0)
        wake_up_wifi_event |= WAKE_UP_WIFI_EVENT_TYPE_CONTINUE;
    else
        wake_up_wifi_event &= ~WAKE_UP_WIFI_EVENT_TYPE_CONTINUE;
    wifi_spi_state = 0;
}

void app_wifi_spi_state_clear(void)
{
    wifi_spi_state = 0;
    wake_up_wifi_event &= ~WAKE_UP_WIFI_EVENT_TYPE_CONTINUE;
    g_wifi_pic_num = 0;
    g_wifi_pic_len = 0;
}
