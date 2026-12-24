#ifndef APP_HM0360_BAYER_CFG_H_
#define APP_HM0360_BAYER_CFG_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "hx_drv_gpio.h"
#include "hx_drv_sensorctrl.h"

#include "sensor_dp_lib.h"

#include "app_cisdp_common_def.h"

#define CIS_MIRROR_SETTING				(0x00) //0x00: off/0x01:H-Mirror/0x02:V-Mirror/0x03:HV-Mirror
#define CIS_I2C_ID						(0x24)
#define CIS_ENABLE_HX_AUTOI2C			(0x00) //0x00: off/0x01: on/0x2: on and XSLEEP KEEP HIGH
#ifdef XSLEEP_TRIG_FRM
#define CIS_ENABLE_XSLEEP_TRIG_FRM		(0x01)
#endif
#define CISDP_INIT_TYPE                 (APP_INIT_TYPE_VIDEO_STREAM)
#define CISDP_SENSORCTRL_MCLK_DIV       (SENSORCTRL_MCLK_DIV3)
#define CISDP_CIS_XHSUTDOWN_PIN         (AON_GPIO2)

/*
 * HM11B1/HM2170 1-bit parser setting
 */
#define SCLK_72M_UTG 			5 	//8*24/72 if < 5, set 5
#define SCLK_36M_UTG 			6 	//8*24/36
#define SCLK_9M_UTG 			(20) //ceil(8*24/9.375 = 20.48) = 20
#define SCLK_UTG				(SCLK_9M_UTG)
/*
* HM2170 1-bit parser setting: PACK MODE
* REG_INP_RX_LBUF_INSERT_H_FPORCH = freq(inp_cclk) * sensor_hblank_time / 2
*/
#define SCLK_9M_FPORCH					(2047)
#define SCLK_72M_FPORCH					(542)
#define RX_LBUF_INSERT_H_FPORCH			(SCLK_72M_FPORCH)

#define SENCTRL_STREAM_TYPE_AOS  	SENSORDPLIB_STREAM_NONEAOS //dummy
#define SENCTRL_STREAM_TYPE_NONAOS	SENSORDPLIB_STREAM_NONEAOS //dummy

#if (CIS_ENABLE_XSLEEP_TRIG_FRM == 0x01)
/*
 * DP SENCTRL CFG
 */
#define SENCTRL_SENSOR_TYPE			SENSORDPLIB_SENSOR_HM0360_MODE1
#define SENCTRL_STREAM_TYPE			SENSORDPLIB_STREAM_HM0360_XSLEEP_ONLY

#define SENCTRL_SENSOR_WIDTH 		640
#define SENCTRL_SENSOR_HEIGHT 		480
#else
/*
 * DP SENCTRL CFG
 */

//#define CIS_AOS_MODE

#ifdef CIS_AOS_MODE
//#define CIS_IO_4BIT_LSB   /**< CIS output format 4BIT LSB*/
#define CIS_IO_8BIT_LSB     /**< CIS output format 8BIT LSB*/

#if defined(CIS_IO_8BIT_LSB)
#define SENCTRL_SENSOR_TYPE			SENSORDPLIB_SENSOR_HM0360_MODE1   /**< HM0360 CIS output format 8BIT LSB*/
#elif defined(CIS_IO_4BIT_LSB)
#define SENCTRL_SENSOR_TYPE			SENSORDPLIB_SENSOR_HM0360_MODE3   /**< HM0360 CIS output format 4BIT LSB*/
#else
#error "not define CIS IO BIT"
#endif

#define SENCTRL_STREAM_TYPE			SENSORDPLIB_STREAM_HM0360_CONT_MCLK

#else /*CIS_AOS_MODE*/
#define SENCTRL_SENSOR_TYPE			SENSORDPLIB_SENSOR_HM0360_MODE1   /**< HM0360 CIS output format 8BIT LSB*/

#if (CIS_ENABLE_HX_AUTOI2C == 0x00)
#define SENCTRL_STREAM_TYPE			SENSORDPLIB_STREAM_NONEAOS
#elif (CIS_ENABLE_HX_AUTOI2C == 0x01)
#define SENCTRL_STREAM_TYPE			SENSORDPLIB_STREAM_NONEAOS_AUTOI2C
#elif (CIS_ENABLE_HX_AUTOI2C == 0x02)
#define SENCTRL_STREAM_TYPE			SENSORDPLIB_STREAM_NONEAOS_AUTOI2C_XSLEEP_HIGH
#endif

#endif /*CIS_AOS_MODE*/

#define SENCTRL_SENSOR_WIDTH 		640
#define SENCTRL_SENSOR_HEIGHT 		480
#endif

#ifdef __cplusplus
}
#endif

#endif /* APP_HM0360_BAYER_CFG_H_ */
