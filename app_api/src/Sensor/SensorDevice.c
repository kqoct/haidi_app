
#include "SensorDevice.h"
#include "SensorManager.h"
#include "hm1092.h"
#include "hm0360.h"

void SensorRegisterAllDevice(void)
{
	SensorDevice_t hm1092Device =
	{
		.type	= SENSOR_TYPE_HM1092,
		.name	= "HM1092",
		.caps	= SENSOR_CAP_STROBE | SENSOR_CAP_BYPASS | SENSOR_CAP_RESOLUTION_SWITCH,
		.handle	= GetHm1092Handle(),
	};
	SensorMgrRegDecive(&hm1092Device);

	SensorDevice_t hm0360Device =
	{
		.type	= SENSOR_TYPE_HM0360,
		.name	= "HM0360",
		.caps	= SENSOR_CAP_STROBE,
		.handle	= GetHm0360Handle(),
	};
	SensorMgrRegDecive(&hm0360Device);
}