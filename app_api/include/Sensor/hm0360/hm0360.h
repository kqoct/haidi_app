#ifndef HM0360_H
#define HM0360_H

#include "SensorHandle.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HM0360_INTEGRATION_H_ADDR       (0x0202)
#define HM0360_INTEGRATION_ADDR         (0x0203)
#define HM0360_A_GLOBAL_GAIN_ADDR       (0x0205)
#define HM0360_D_GLOBAL_GAIN_H_ADDR     (0x020E)
#define HM0360_D_GLOBAL_GAIN_L_ADDR     (0x020F)
#define HM0360_MAX_A_GLOBAL_GAIN_ADDR   (0x202B)
#define HM0360_MAX_D_GLOBAL_GAIN_H_ADDR (0x202C)
#define HM0360_MAX_D_GLOBAL_GAIN_L_ADDR (0x202D)

#define HM0360_CTX_SEL_ADDR             (0x3024)

typedef enum 
{
	SENSOR_CONTEXT_A = 0,
	SENSOR_CONTEXT_B = 1
} SensorContext_t;


const SensorHandle_t *GetHm0360Handle(void);

#ifdef __cplusplus
}
#endif

#endif /* HM0360_H */
