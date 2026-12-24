#include "app_platform.h"
#include "app_api.h"
#ifdef HMX_PARKING_ENABLE
#include "hmx_algo_parking.h"
#endif
#ifdef HMX_BD_ENABLE
#include "hmx_algo_bd.h"
#endif
#ifdef HMX_FD_ENABLE
#include "hmx_algo_fd.h"
#endif
#include "app_algo.h"

#include "hx_drv_scu.h"
#include "u55_init.h"

#if defined(HMX_FD_ENABLE) && defined(HMX_BD_ENABLE)
#define MAX(a, b, c, d)		(((a > b) ? a : b) > c ? ((a > b) ? a : b) : c) > d ? (((a > b) ? a : b) > c ? ((a > b) ? a : b) : c) : d
#elif defined(HMX_FD_ENABLE)
#define MAX(a, b, c)		((a > b) ? a : b) > c ? ((a > b) ? a : b) : c
#elif defined(HMX_BD_ENABLE)
#define MAX(a)		a
#endif

#if defined(HMX_FD_ENABLE) || defined(HMX_BD_ENABLE)

#if 1

constexpr int32_t tensor_arena_size = 885680 + 1104 + 800 + 1360 + 496; //FD_V26 fd_head + fd_tail + bd_tail + head_pose_tail + fr_tail
uint8_t tensor_arena[tensor_arena_size] __attribute__((section(".bss.tensor_arena"), aligned(16)));

#else

#if defined(HMX_FD_ENABLE) && defined(HMX_BD_ENABLE)
constexpr int32_t tensor_arena_size = MAX(fd_head_size, fr_head_size, head_pose_head_size, bd_head_size);
#elif defined(HMX_FD_ENABLE)
constexpr int32_t tensor_arena_size = MAX(fd_head_size, fr_head_size, head_pose_head_size);
#elif defined(HMX_BD_ENABLE)
constexpr int32_t tensor_arena_size = MAX(bd_head_size);
#endif
uint8_t tensor_arena[tensor_arena_size];

#endif

#endif

int32_t app_algo_init()
{
    int32_t ret = 0;
    
	hx_drv_scu_set_U55_PORPL(SCU_U55_PORPL_PRIVILEGED);
	hx_drv_scu_set_u55_state(SCU_U55_STATE_RESET);
	hx_drv_scu_set_u55_state(SCU_U55_STATE_NORMAL);
	
#ifdef HMX_PARKING_ENABLE
    ret = hmx_algo_parking_init();
#endif
#ifdef HMX_BD_ENABLE
    ret = hmx_algo_bd_init((uint8_t *)tensor_arena, tensor_arena_size);
#endif
#ifdef HMX_FD_ENABLE
    ret = hmx_algo_fd_init((uint8_t *)tensor_arena, tensor_arena_size);
#endif

    return ret;
}

int32_t app_algo_run(uint32_t image_addr, uint32_t image_width, uint32_t image_height, ALGO_RESULT *algo)
{
    int32_t ret = 0;
    uint32_t ts_0, ts_1, ts_2, ts_3;

    ts_0 = app_timer_get_current_time_ms();
#ifdef HMX_PARKING_ENABLE
    ret = hmx_algo_parking_run(image_addr, image_width, image_height, algo);
#endif
    ts_1 = app_timer_get_current_time_ms();
#ifdef HMX_BD_ENABLE
    ret = hmx_algo_bd_run(image_addr, image_width, image_height, algo);
#endif
    ts_2 = app_timer_get_current_time_ms();
#ifdef HMX_FD_ENABLE
    ret = hmx_algo_fd_run(image_addr, image_width, image_height, algo);
#endif
    ts_3 = app_timer_get_current_time_ms();

    dbg_printf(DBG_LESS_INFO, "BD takes %d ms, FD takes %d ms\n", ts_2 - ts_1, ts_3 - ts_2);

	return ret;
}

void app_algo_npu_init()
{
	_arm_npu_init();
}

void app_algo_npu_deinit()
{
	_arm_npu_deinit();
}
