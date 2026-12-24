#include "SensorTypes.h"
#include "SensorCommon.h"
#include "WE2_debug.h"

int32_t SensorApplyRegTable(const char *SensorName, const char *StepName,
	HX_CIS_SensorSetting_t *Table, uint32_t TableSize)
{
	if (hx_drv_cis_setRegTable(Table, TableSize) != HX_CIS_NO_ERROR)
	{
		dbg_printf(DBG_LESS_INFO, " %s %s by app fail \r\n", SensorName, StepName);
		return SENSOR_ERROR;
	}

	return SENSOR_OK;
}