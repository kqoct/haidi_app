#ifndef APP_MIPI_CSI_RX_INTF_CFG_H_
#define APP_MIPI_CSI_RX_INTF_CFG_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "hx_drv_gpio.h"
#include "hx_drv_sensorctrl.h"

#include "sensor_dp_lib.h"

#include "app_cisdp_common_def.h"

#define USE_HM0360_BAYER_MIPI_INTF_CFG
//#define USE_HM2170_BAYER_MIPI_INTF_CFG

#define CIS_MIRROR_SETTING				(0x00) //0x00: off/0x01:H-Mirror/0x02:V-Mirror/0x03:HV-Mirror

#define CISDP_INIT_TYPE                 (APP_INIT_TYPE_VIDEO_STREAM) //APP_INIT_TYPE_VIDEO_STREAM or APP_INIT_TYPE_AOS
#define CISDP_SENSORCTRL_MCLK_DIV       (SENSORCTRL_MCLK_DIV1) //dummy
#define CISDP_CIS_XHSUTDOWN_PIN         (AON_GPIO2) //dummy

/*
 * 1-bit parser setting
 */
#define SCLK_UTG				(0) //dummy

/*
* 1-bit parser setting: PACK MODE
* REG_INP_RX_LBUF_INSERT_H_FPORCH = freq(inp_cclk) * sensor_hblank_time / 2
*/
#define RX_LBUF_INSERT_H_FPORCH			(0) //dummy

#define SENCTRL_STREAM_TYPE_AOS		SENSORDPLIB_STREAM_NONEAOS //dummy
#define SENCTRL_STREAM_TYPE_NONAOS	SENSORDPLIB_STREAM_NONEAOS //dummy

#if defined(USE_HM0360_BAYER_MIPI_INTF_CFG)
/*
 * SENDPLIB PARAMETERS
 */
#define SENDPLIB_MIPIRX_LANE_NB 			1

/*
 * DP SENCTRL CFG
 */
#define SENCTRL_SENSOR_TYPE			SENSORDPLIB_SENSOR_HM2130
#define SENCTRL_STREAM_TYPE			SENSORDPLIB_STREAM_NONEAOS

#define SENCTRL_SENSOR_WIDTH 		640
#define SENCTRL_SENSOR_HEIGHT 		480

#elif define(USE_HM2170_BAYER_MIPI_INTF_CFG)
/*
 * SENDPLIB PARAMETERS
 */
#define SENDPLIB_MIPIRX_LANE_NB 	2

/*
 * DP SENCTRL CFG
 */
#define SENCTRL_SENSOR_TYPE			SENSORDPLIB_SENSOR_HM2130
#define SENCTRL_STREAM_TYPE			SENSORDPLIB_STREAM_NONEAOS

#define SENCTRL_SENSOR_WIDTH 		1928
#define SENCTRL_SENSOR_HEIGHT 		1088
#endif

#ifdef __cplusplus
}
#endif

#endif /* APP_MIPI_CSI_RX_INTF_CFG_H_ */
