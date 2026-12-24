#ifndef SENSOR_TYPES_H
#define SENSOR_TYPES_H

#include <stdint.h>
#include "string.h"
#include "stdbool.h"
#include "sensor_dp_lib.h"
#include "app_cisdp_common_def.h"
#include "hx_drv_inp.h"
#include "hx_drv_gpio.h"
#include "hx_drv_hw2x2.h"
#include "hx_drv_hw5x5.h"
#include "hx_drv_jpeg.h"
#include "hx_drv_cdm.h"


/* Common */
#define SENSOR_OK				(0)
#define SENSOR_ERROR			(-1)

typedef enum {
	SENSOR_TYPE_HM1092 = 0,
	SENSOR_TYPE_HM0360,
	SENSOR_TYPE_MAX,
} SensorType_e;

typedef enum {
	MIPI = 0,
	DVP,
} SensorInterface_e;

typedef enum {
	RESOLUTION_FULL = 1,
	RESOLUTION_BIN2 = 2,
	RESOLUTION_BIN4 = 4,
	RESOLUTION_BIN8 = 8,
	RESOLUTION_MAX,
} ResolutionMode_e;

typedef struct {

	APP_INIT_TYPE_E			init_type;
	SENSORDPLIB_SENSOR_E	sensor_type;
	SENSORDPLIB_STREAM_E	stream_type;
	SENSORDPLIB_STREAM_E	stream_type_aos;
	SENSORDPLIB_STREAM_E	stream_type_nonaos;
	INP_SUBSAMPLE_E			inp_subsample_type;
	INP_CROP_T				crop;
	INP_BINNING_E			inp_bin;
	GPIO_INDEX_E			xshutdown_pin;

	HW2x2_CFG_T				hw22;
	HW5x5_CFG_T				hw55;
	JPEG_CFG_T				jpeg;
	CDM_CFG_T				cdm;

	uint8_t					mclk_div;
	uint16_t				sclk_utg;
	uint16_t				h_fporch;
	uint16_t				sensor_id;
	uint16_t				rev_id;
	uint32_t				sensor_width;
	uint32_t				sensor_height;
	uint32_t				inp_out_width;
	uint32_t				inp_out_height;
} SensorInfo_t;

typedef struct {
	SensorType_e		sensorType;
	SensorInterface_e	interface;
	ResolutionMode_e	resolutionMode;
	SensorInfo_t		dpCfg;
} AppSensorCfg_t;

#endif /* SENSOR_TYPES_H */