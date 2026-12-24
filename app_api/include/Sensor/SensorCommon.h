#ifndef SENSOR_COMMON_H
#define SENSOR_COMMON_H

#include "hx_drv_CIS_common.h"

#ifdef __cplusplus
extern "C" {
#endif

int32_t SensorApplyRegTable(const char *SensorName, const char *StepName,
	HX_CIS_SensorSetting_t *Table, uint32_t TableSize);

#ifdef __cplusplus
}
#endif

#endif /* SENSOR_COMMON_H */