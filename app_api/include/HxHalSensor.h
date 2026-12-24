#ifndef __APP_HX_HAL_SENSOR_H__
#define __APP_HX_HAL_SENSOR_H__

#include "app_api.h"
#include "SensorManager.h"

#ifdef __cplusplus
extern "C" {
#endif

int32_t HxHalSensorInit(void);
int32_t HxHalSensorDeInit(void);
int32_t HxHalSensorActive(SensorType_e type);
int32_t HxHalSensorSetStrobe(bool enable);
int32_t HxHalSensorGetAEParam(uint8_t *ag, float *dg, uint16_t *intg);
int32_t HxHalSensorSetContext(uint8_t targetContext);
int32_t HxHalSensorGetContext(void);

#ifdef __cplusplus
}
#endif

#endif /* __APP_HX_HAL_SENSOR_H__ */
