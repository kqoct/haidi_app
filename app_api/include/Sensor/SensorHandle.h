#ifndef __SENSOR_OPS_H__
#define __SENSOR_OPS_H__

#include "SensorTypes.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	int32_t (*Init)(void);
	int32_t (*DeInit)(void);
	int32_t (*StreamOn)(void);
	int32_t (*StreamOff)(void);
	int32_t (*StrobeOn)(void);
	int32_t (*StrobeOff)(void);
	int32_t (*AutoI2cOn)(void);
	int32_t (*PathThruOn)(void);
	int32_t (*PathThruOff)(void);
	int32_t (*GetReg)(uint16_t reg, uint8_t *val);
	int32_t (*SetReg)(const uint16_t reg,const uint8_t val);
	int32_t (*GetCfg)(AppSensorCfg_t *cfg);
	int32_t (*SetCfg)(const AppSensorCfg_t cfg);
	int32_t (*ResolutionMode)(const ResolutionMode_e mode);	/* switch Full/Bin2 register table -- only called by SetMgrResolutionMode, never by Acquire */
	int32_t (*GetAEParam)(uint8_t *ag, float *dg, uint16_t *intg);
	int32_t (*SetContext)(uint8_t targetContext);
	int32_t (*GetContext)(void);
} SensorHandle_t;

#ifdef __cplusplus
}
#endif

#endif /* __SENSOR_OPS_H__ */
