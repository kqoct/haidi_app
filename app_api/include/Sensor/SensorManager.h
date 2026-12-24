#ifndef __SENSOR_MANAGER_H__
#define __SENSOR_MANAGER_H__

#include "stdbool.h"
#include "SensorHandle.h"
#include "SensorTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SENSOR_CAP_STROBE				(1u << 0)
#define SENSOR_CAP_BYPASS				(1u << 1)
#define SENSOR_CAP_RESOLUTION_SWITCH	(1u << 2)

typedef struct
{	
	const SensorHandle_t *handle;
	SensorType_e		type;
	const char			*name;
	uint32_t			caps;
} SensorDevice_t;

void SensorMgrRegDecive(const SensorDevice_t *device);

int32_t SensorMgrInit(SensorType_e type);
int32_t SensorMgrDeInit(SensorType_e type);
int32_t SensorMgrActive(SensorType_e type);
int32_t SensorMgrSetStream(bool isEnable);
int32_t SensorMgrSetStrobe(bool isEnable);
int32_t SensorMgrSetBypassMode(bool isEnable);
int32_t SensorMgrGetReg(uint16_t reg, uint8_t *val);
int32_t SensorMgrSetReg(const uint16_t reg, const uint8_t val);
int32_t SensorMgrGetCfg(AppSensorCfg_t *cfg);	/* read-only: query current sensor cfg (wdma/crop/etc. for downstream datapath consumers) */
int32_t SensorMgrSetCfg(const AppSensorCfg_t cfg);
int32_t SensorMgrSetResMode(ResolutionMode_e mode);
int32_t SensorMgrGetAEParam(uint8_t *ag, float *dg, uint16_t *intg);
int32_t SensorMgrSetContext(uint8_t targetContext);
int32_t SensorMgrGetContext(void);

#ifdef __cplusplus
}
#endif

#endif /* __SENSOR_MANAGER_H__ */
