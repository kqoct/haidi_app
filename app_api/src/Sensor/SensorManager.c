#include <stddef.h>
#include "SensorTypes.h"
#include "SensorManager.h"

static SensorType_e gActiveType = SENSOR_TYPE_MAX;
static SensorDevice_t gSensorDevice[SENSOR_TYPE_MAX] __attribute__((section(".sensor_init_bypass"), aligned(32)));
static bool gSensorInit[SENSOR_TYPE_MAX] __attribute__((section(".sensor_init_bypass"), aligned(32)));
static bool gDeviceInit = false;

void SensorMgrRegDecive(const SensorDevice_t *device)
{
	if (device == NULL || device->type >= SENSOR_TYPE_MAX)
		return;

	gSensorDevice[device->type]	= *device;
	gSensorInit[device->type]	= true;
}

bool SensorHasCap(SensorType_e type, uint32_t cap)
{
	const SensorDevice_t *dev = &gSensorDevice[type];

	if (dev == NULL)
		return false;	

	return (dev->caps & cap) == cap;
}

static const SensorHandle_t *getActiveOps(SensorType_e type)
{
	const SensorDevice_t *dev;

	if (type >= SENSOR_TYPE_MAX)
		return NULL;

	dev = &gSensorDevice[type];

	return dev ? dev->handle : NULL;
}

int32_t SensorMgrInit(SensorType_e type)
{
	const SensorHandle_t *handle;

	if (!gDeviceInit)
	{
		gDeviceInit = true;
		SensorRegisterAllDevice();
	}

	handle = getActiveOps(type);
	if (handle == NULL)
		return SENSOR_ERROR;


	return handle->Init();
}

int32_t SensorMgrDeInit(SensorType_e type)
{
	const SensorHandle_t *handle = getActiveOps(type);
	if (handle == NULL)
		return SENSOR_ERROR;

	if (handle->DeInit() != SENSOR_OK)
		return SENSOR_ERROR;

	gSensorInit[type] = false;

	return SENSOR_OK;
}

int32_t SensorMgrActive(SensorType_e type)
{
	const SensorHandle_t *curHandle;
	const SensorHandle_t *newHandle;

	newHandle = getActiveOps(type);
	if (newHandle == NULL)
		return SENSOR_ERROR;

	curHandle = getActiveOps(gActiveType);

	if (!gSensorInit[type])
	{
		if (newHandle->Init() != SENSOR_OK)
			goto SWITCH_FAIL;
	}

	if (curHandle && curHandle != newHandle)
	{		
		curHandle->StrobeOff();
		curHandle->StreamOff();
	}

	gActiveType = type;

	return newHandle->StreamOn();

SWITCH_FAIL:
	return SENSOR_ERROR;
}

int32_t SensorMgrSetStream(bool isEnable)
{
	const SensorHandle_t *handle = getActiveOps(gActiveType);
	if (handle == NULL)
		return SENSOR_ERROR;

	return isEnable ? handle->StreamOn() : handle->StreamOff();
}

int32_t SensorMgrSetStrobe(bool isEnable)
{
	int32_t ret;
	const SensorHandle_t *handle = getActiveOps(gActiveType);
	if (handle == NULL)
		return SENSOR_ERROR;

	if (!SensorHasCap(gActiveType, SENSOR_CAP_STROBE))
	{
		return SENSOR_ERROR;
	}	

	if (isEnable)
	{
		ret = handle->StrobeOn();
	}
	else
	{
		ret = handle->StrobeOff();
	}

	return ret;
}

int32_t SensorMgrSetBypassMode(bool isEnable)
{
	const SensorHandle_t *handle = getActiveOps(gActiveType);
	if (handle == NULL)
		return SENSOR_ERROR;

	if (!SensorHasCap(gActiveType, SENSOR_CAP_BYPASS))
		return SENSOR_ERROR;

	return isEnable ? handle->PathThruOn() : handle->PathThruOff();
}

int32_t SensorMgrSetReg(const uint16_t reg, const uint8_t val)
{
	const SensorHandle_t *handle = getActiveOps(gActiveType);
	if (handle == NULL)
		return SENSOR_ERROR;

	return handle->SetReg(reg, val);
}

int32_t SensorMgrGetReg(uint16_t reg, uint8_t *val)
{
	const SensorHandle_t *handle = getActiveOps(gActiveType);
	if (handle == NULL)
		return SENSOR_ERROR;

	if (val == NULL)
		return SENSOR_ERROR;

	return handle->GetReg(reg, val);
}

int32_t SensorMgrGetAEParam(uint8_t *ag, float *dg, uint16_t *intg) 
{
	const SensorHandle_t *handle = getActiveOps(gActiveType);
	if (handle == NULL) return SENSOR_ERROR;

	return handle->GetAEParam(ag, dg, intg);
}

int32_t SensorMgrGetCfg(AppSensorCfg_t *cfg)
{
	const SensorHandle_t *handle = getActiveOps(gActiveType);
	if (handle == NULL)
		return SENSOR_ERROR;

	if (cfg == NULL)
		return SENSOR_ERROR;

	return handle->GetCfg(cfg);
}

int32_t SensorMgrSetCfg(const AppSensorCfg_t cfg)
{
	const SensorHandle_t *handle = getActiveOps(gActiveType);
	if (handle == NULL)
		return SENSOR_ERROR;

	return handle->SetCfg(cfg);
}

int32_t SensorMgrSetResMode(ResolutionMode_e mode)
{
	const SensorHandle_t *handle = getActiveOps(gActiveType);
	if (handle == NULL)
		return SENSOR_ERROR;

	if (mode >= RESOLUTION_MAX)
		return SENSOR_ERROR;

	if (!SensorHasCap(gActiveType, SENSOR_CAP_RESOLUTION_SWITCH))
		return SENSOR_ERROR;

	return handle->ResolutionMode(mode);
}

int32_t SensorMgrSetContext(uint8_t targetContext)
{
	const SensorHandle_t *handle = getActiveOps(gActiveType);

	if (handle == NULL)
		return SENSOR_ERROR;
	return handle->SetContext(targetContext);
}

int32_t SensorMgrGetContext(void)
{
	const SensorHandle_t *handle = getActiveOps(gActiveType);

	if (handle == NULL)
		return SENSOR_ERROR;
	return handle->GetContext();
}
