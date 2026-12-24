#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

#include "WE2_debug.h"
#include "hx_drv_swreg_aon_export.h"
#include "HxHalSensor.h"
/*
sensor initial order change,
because sensor initial would pull xshunt down pin to low, whcih make
first initaled sensor reset to its default value.
When test HM0360 for MD trigger, the fist sensor is HM1092
second sensor is HM0360. then HM0360 setting would not be clean.
*/
int32_t HxHalSensorInit(void)
{
	SWREG_AON_SENSORINIT_E init = SWREG_AON_SENSOR_INIT_NO;

	hx_lib_pm_pmu_dpdone_check(sensordplib_waitpmudmadone);
	hx_lib_pm_ctrl_fromPMUtoCPU(sensordplib_pmutocpuctrl);
	hx_drv_swreg_aon_get_sensorinit(&init);
	xprintf("===========init==========%d\n",init);
	if (init == SWREG_AON_SENSOR_INIT_NO)
	{
		hx_drv_cis_init(AON_GPIO2, SENSORCTRL_MCLK_DIV3);
		hx_drv_sensorctrl_set_MCLKCtrl(SENSORCTRL_MCLKCTRL_NONAOS);
		hx_drv_sensorctrl_set_xSleepCtrl(SENSORCTRL_XSLEEP_BY_CPU);
		hx_drv_sensorctrl_set_xSleep(1);

		if (SensorMgrInit(SENSOR_TYPE_HM1092) != API_SUCC)
		{
			dbg_printf(DBG_LESS_INFO, "[SENSOR] Sensor 1092 Init Fail\r\n");
			goto SENSOR_INIT_ERROR;
		}

		if (SensorMgrInit(SENSOR_TYPE_HM0360) != API_SUCC)
		{
			dbg_printf(DBG_LESS_INFO, "[SENSOR] Sensor 0360 Init Fail\r\n");
			goto SENSOR_INIT_ERROR;
		}

		hx_drv_swreg_aon_set_sensorinit(SWREG_AON_SENSOR_INIT_YES);
		xprintf("[SENSOR] sensor init finish\r\n");
	}
	else
	{
		xprintf("[SENSOR] sensor init bypass\r\n");
	}
	
	return API_SUCC;

SENSOR_INIT_ERROR :
	return API_ERROR;
}

int32_t HxHalSensorDeInit(void)
{
	SWREG_AON_SENSORINIT_E init = SWREG_AON_SENSOR_INIT_NO;

	hx_drv_swreg_aon_get_sensorinit(&init);

	if (init == SWREG_AON_SENSOR_INIT_YES)
	{

		if (SensorMgrDeInit(SENSOR_TYPE_HM0360) != API_SUCC)
		{
			dbg_printf(DBG_LESS_INFO, "[SENSOR] Sensor 0360 De-Init Fail\r\n");
			goto SENSOR_DEINIT_ERROR;
		}

		if (SensorMgrDeInit(SENSOR_TYPE_HM1092) != API_SUCC)
		{
			dbg_printf(DBG_LESS_INFO, "[SENSOR] Sensor 1092 De-Init Fail\r\n");
			goto SENSOR_DEINIT_ERROR;
		}

		hx_drv_swreg_aon_set_sensorinit(SWREG_AON_SENSOR_INIT_NO);
	}
	
	return API_SUCC;

SENSOR_DEINIT_ERROR :
	return API_ERROR;
}

int32_t HxHalSensorActive(SensorType_e type)
{
	if (SensorMgrActive(type) != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[SENSOR] Sensor Manager Active Fail\r\n");
		return API_ERROR;
	}

	return API_SUCC;
}

int32_t HxHalSensorSetStrobe(bool enable)
{
	if (SensorMgrSetStrobe(enable) != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[SENSOR] Sensor Manager Acquire Fail\r\n");
		return API_ERROR;
	}

	return API_SUCC;
}

int32_t HxHalSensorGetAEParam(uint8_t *ag, float *dg, uint16_t *intg) 
{
	if (SensorMgrGetAEParam(ag, dg, intg) != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[SENSOR] Sensor Manager Get AE Parameter Fail\r\n");
		return API_ERROR;
	}

	return API_SUCC;
}

int32_t HxHalSensorSetContext(uint8_t targetContext)
{
	if (SensorMgrSetContext(targetContext) != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[SENSOR] Sensor Context Set Fail\r\n");
		return API_ERROR;
	}

	return API_SUCC;
}

int32_t HxHalSensorGetContext(void)
{
	uint8_t ret = 0;

	ret = SensorMgrGetContext();
	if (ret == API_ERROR)
	{
		dbg_printf(DBG_LESS_INFO, "[SENSOR] Sensor Context Get Fail\r\n");
		return API_ERROR;
	}

	return ret;
}
