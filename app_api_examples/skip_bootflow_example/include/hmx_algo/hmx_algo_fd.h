#ifndef __HMX_ALGO_FD_H__
#define __HMX_ALGO_FD_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "algo_metadata.h"


int32_t hmx_algo_fd_init(uint8_t *tensor_arena, int32_t tensor_arena_size);
int32_t hmx_algo_fd_run(uint32_t image_addr, uint32_t image_width, uint32_t image_height, ALGO_RESULT *algoresult);

#ifdef __cplusplus
}
#endif

#endif
