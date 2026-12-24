#ifndef APP_HM01B0_MONO_CFG_H_
#define APP_HM01B0_MONO_CFG_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "hx_drv_gpio.h"
#include "hx_drv_sensorctrl.h"

#include "sensor_dp_lib.h"

#include "app_cisdp_common_def.h"

#define CIS_MIRROR_SETTING		        (0x00) //0x00: off/0x01:H-Mirror/0x02:V-Mirror/0x03:HV-Mirror
#define CIS_I2C_ID				        (0x24)
#define CIS_ENABLE_HX_AUTOI2C			(0x00) //0x00: off/0x01: on/0x2: on and XSLEEP KEEP HIGH

#define CISDP_INIT_TYPE                 (APP_INIT_TYPE_VIDEO_STREAM)
#define CISDP_SENSORCTRL_MCLK_DIV       (SENSORCTRL_MCLK_DIV2)
#define CISDP_CIS_XHSUTDOWN_PIN         (CIS_XHSUTDOWN_IOMUX_NONE)

/*
 * HM01B0 AOS Mode
 */
//#define CIS_AOS_MODE

/*
 * HM01B0 Bit Depth Option
 */
//#define CIS_IO_1BIT_LSB
#define CIS_IO_4BIT_LSB
//#define CIS_IO_8BIT_LSB

/*
 * HM11B1/HM2170 1-bit parser setting
 */
#define SCLK_72M_UTG  					(5) 		//8*24/72 if < 5, set 5
#define SCLK_36M_UTG  					(6) 		//8*24/36
#define SCLK_9M_UTG  					(20) 	    //ceil(8*24/9.375 = 20.48) = 20
#define SCLK_UTG	 					(SCLK_72M_UTG)
/*
* HM2170 1-bit parser setting: PACK MODE
* REG_INP_RX_LBUF_INSERT_H_FPORCH = freq(inp_cclk) * sensor_hblank_time / 2
*/
#define SCLK_9M_FPORCH					(2047)
#define SCLK_72M_FPORCH					(542)
#define RX_LBUF_INSERT_H_FPORCH			(SCLK_72M_FPORCH)

#define SENCTRL_STREAM_TYPE_AOS  	SENSORDPLIB_STREAM_NONEAOS //dummy
#define SENCTRL_STREAM_TYPE_NONAOS	SENSORDPLIB_STREAM_NONEAOS //dummy
/*
 * DP SENCTRL CFG
 */
#if defined(CIS_IO_1BIT_LSB)
#define SENCTRL_SENSOR_TYPE                 SENSORDPLIB_SENSOR_HM01B0_1BITIO_LSB
#elif defined(CIS_IO_4BIT_LSB)
#define SENCTRL_SENSOR_TYPE                 SENSORDPLIB_SENSOR_HM01B0_4BITIO_LSB
#elif defined(CIS_IO_8BIT_LSB)
#define SENCTRL_SENSOR_TYPE                 SENSORDPLIB_SENSOR_HM01B0_8BITIO
#else
#error "not define CIS IO BIT"
#endif

#ifdef CIS_AOS_MODE
#define SENCTRL_STREAM_TYPE					SENSORDPLIB_STREAM_HM01B0_CONT
#else
#define SENCTRL_STREAM_TYPE					SENSORDPLIB_STREAM_NONEAOS
#endif

#if (CIS_ENABLE_HX_AUTOI2C == 0x01)
#define SENCTRL_STREAM_TYPE					SENSORDPLIB_STREAM_NONEAOS_AUTOI2C
#elif (CIS_ENABLE_HX_AUTOI2C == 0x02)
#define SENCTRL_STREAM_TYPE					SENSORDPLIB_STREAM_NONEAOS_AUTOI2C_XSLEEP_HIGH
#endif

#define SENCTRL_SENSOR_WIDTH 				324
#define SENCTRL_SENSOR_HEIGHT 				244

#ifdef __cplusplus
}
#endif

#endif /* APP_HM01B0_MONO_CFG_H_ */
