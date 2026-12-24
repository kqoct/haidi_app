#ifndef __APP_HX_HAL_DP_H__
#define __APP_HX_HAL_DP_H__

#include "app_api.h"
#include "app_datapath.h"
#include "SensorManager.h"

typedef enum
{
	DP_JPEG = 0,
	DP_ENC_JPEG,
	DP_BAYER_ENC_JPEG,
	DP_RAW,
	DP_JPEG_RAW,
	DP_RAW_YUV,
	DP_CDM,
	DP_RAW_GRAY8,
	DP_TYPE_MAX,
} DpPath_e;

typedef enum {
	SCALE_1X = 1,
	SCALE_2X = 2,
	SCALE_4X = 4,
	SCALE_8X = 8,
	SCALE_16X = 16,
} ScaleFactor_e;

typedef struct
{
	int32_t x1;
	int32_t y1;
	int32_t x2;
	int32_t y2;
} CropResolution_t;

#ifdef __cplusplus
extern "C" {
#endif

int32_t HxHalDpInit(app_dp_cfg_t* cfg);
int32_t HxHalDpCaptureFrame(void);
int32_t HxHalDpGetFrame(uint32_t *pRawAddr, uint32_t *pFrameWidth, uint32_t *pFrameHeight, uint32_t *pJpgAddr, uint32_t *pJpgSize);
int32_t HxHalDpSetPath(DpPath_e path);
/* Select the next capture path without configuring or starting DMA. */
int32_t HxHalDpSelectPath(DpPath_e path);
int32_t HxHalDpActivePath(void);
int32_t HxHalDpSetResMode(ResolutionMode_e mode, CropResolution_t *coord);
int32_t HxHalDpGetCfg(app_dp_cfg_t* cfg);
int32_t HxHalDpSetCfg(const app_dp_cfg_t* cfg);
int32_t HxHalDpGetCaptureCfg(app_dp_cap_t* cfg);
int32_t HxHalDpSetCaptureCfg(const app_dp_cap_t* cfg);
int32_t HxHalDpGetEncJpgCfg(app_dp_jpg_enc_t* dp_jpg_enc_settings);
int32_t HxHalDpSetEncJpgCfg(app_dp_jpg_enc_t* dp_jpg_enc_settings);
#ifdef __cplusplus
}
#endif

#endif /* __APP_HX_HAL_DP_H__ */
