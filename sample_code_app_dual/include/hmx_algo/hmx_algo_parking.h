#ifndef __HMX_ALGO_PARKING_H__
#define __HMX_ALGO_PARKING_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "app_algo.h"

int32_t hmx_algo_parking_init();
int32_t hmx_algo_parking_run(uint32_t image_addr, uint32_t image_width, uint32_t image_height, ALGO_RESULT *algoresult);

#ifdef __cplusplus
}
#endif

#endif
