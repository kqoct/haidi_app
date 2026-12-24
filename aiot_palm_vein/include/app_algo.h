#ifndef __APP_ALGO_H__
#define __APP_ALGO_H__

#ifdef __cplusplus
extern "C" {
#endif

#if 0
#include "algo_metadata.h" // SDK default Metadata Format
#else
#include "algo_metadata_palm_vein.h" // Palm Vein Metadata Format
#endif

int32_t algo_common_init();
int32_t app_algo_run(uint32_t image_addr, uint32_t image_width, uint32_t image_height, ALGO_RESULT *algoresult);
void app_algo_npu_init();
void app_algo_npu_deinit();

#ifdef __cplusplus
}
#endif

#endif
