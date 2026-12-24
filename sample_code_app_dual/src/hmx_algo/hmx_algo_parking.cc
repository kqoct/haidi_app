#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "app_platform.h"
#include "app_api.h"
#include "hmx_algo_parking.h"
#include "hx_vip_parking.h"

#define PARKING_EN
#define SORT_TRACKING

#if defined(SORT_TRACKING)
const int persistant_buf_sz = 4880;
unsigned char persistant_buf[persistant_buf_sz] __attribute__((section(".bss.tensor_arena"), aligned(16)));
const int non_persistant_buf_sz = 2160;
unsigned char non_persistant_buf[non_persistant_buf_sz] __attribute__((section(".bss.tensor_arena"), aligned(16)));
#endif

using namespace hxvip;

constexpr int tensor_arena_size = 1076672 + 1136;
unsigned char tensor_arena[tensor_arena_size] __attribute__((section(".bss.tensor_arena"), aligned(16)));

#define _swap(a,b) { int x = a; a = b; b = x;}
#define _abs(x)( ( x < 0 )? (-x):( x ) )

int32_t hmx_algo_parking_init()
{
#if defined(PARKING_EN)

	HXVIP_PARKING_CFG parking_cfg;
	parking_cfg.tensor_arena          = tensor_arena;
	parking_cfg.tensor_arena_size     = tensor_arena_size;
	parking_cfg.non_persistant_buf    = non_persistant_buf;
	parking_cfg.non_persistant_buf_sz = non_persistant_buf_sz;
	parking_cfg.persistant_buf        = persistant_buf;
	parking_cfg.persistant_buf_sz     = persistant_buf_sz;

	int ret = 0;
    ret = vip_parking_init( &parking_cfg );

	if ( ret != HXVIP_PARKING_NORMAL )
	{
		xprintf("!!! HX_VIP_PARKING INIT FAILED\n");

		if ( ret == HXVIP_PARKING_MODEL_ABNORMAL )
		{
			xprintf("!!! HXVIP_PARKING_MODEL_ABNORMAL\n");
		}

		if ( ret == HXVIP_PARKING_ALLOCATE_FAILED )
		{
			xprintf("HXVIP_PARKING_ALLOCATE_FAILED\n");
		}

		if ( ret == HXVIP_PARKING_INVOKE_FAILED )
		{
			xprintf("HXVIP_PARKING_INVOKE_FAILED\n");
		}

		if ( ret == HXVIP_PARKING_INVALID_PERSISTANT_BUF_SZ )
		{
			xprintf("!!! needed persistant_buf_sz = %d\n", parking_cfg.persistant_buf_sz );
		}

		if ( ret == HXVIP_PARKING_INVALID_NON_PERSISTANT_BUF_SZ )
		{
			xprintf("!!! needed non_persistant_buf_sz = %d\n", parking_cfg.non_persistant_buf_sz );
		}
	}

	HXVIP_PARKING_GRID grid;
	grid.front_left_x = 470;
	grid.front_left_y = 275;
	grid.front_right_x = 615;
	grid.front_right_y = 300;
	grid.back_left_x = 75;
	grid.back_left_y = 375;
	grid.back_right_x = 110;
	grid.back_right_x = 480;
	vip_parking_set_grid( grid );

	HXVIP_PARKING_VERSION version;
	vip_parking_get_version( &version );
	xprintf("hxvip parking algo version = %d.%d\n", version.major, version.minor );

#endif
    return 0;
}

int32_t hmx_algo_parking_run(uint32_t image_addr, uint32_t image_width, uint32_t image_height, ALGO_RESULT *algo)
{
	HXVIP_PARKING vip_parking;

	vip_parking_run( (uint8_t *)image_addr, image_height, image_width, HXVIP_PARKING_IMG_MONO_C3, &vip_parking );

    if ( vip_parking.num > 0 ) {
        for ( int i = 0; i < vip_parking.num; i++ )
        {
            xprintf("Automobile Detected, score = %d, position (x, y, w, h) = (%d, %d, %d, %d)\n",
                                                                vip_parking.bbox[i].score,
                                                                vip_parking.bbox[i].minx,
                                                                vip_parking.bbox[i].miny,
                                                                vip_parking.bbox[i].maxx - vip_parking.bbox[i].minx + 1,
                                                                vip_parking.bbox[i].maxy - vip_parking.bbox[i].miny + 1);

            /* Fill meta to scalable meta */
            algo->bd.info[i].score = vip_parking.bbox[i].score;
            algo->bd.info[i].box.x = vip_parking.bbox[i].minx;
            algo->bd.info[i].box.y = vip_parking.bbox[i].miny;
            algo->bd.info[i].box.width = vip_parking.bbox[i].maxx - vip_parking.bbox[i].minx + 1;
            algo->bd.info[i].box.height = vip_parking.bbox[i].maxy - vip_parking.bbox[i].miny + 1;
        }
        algo->bd.num_of_detection = vip_parking.num;
        algo->humanPresence = true;
    } else {
        algo->bd.num_of_detection = 0;
        algo->humanPresence = false;
    }		

#if 0
    HXVIP_PARKING_GRID grid;
    vip_parking_get_grid( &grid );

    p_res->grid_front_left.minx  = grid.front_left_x;
    p_res->grid_front_left.miny  = grid.front_left_y;
    p_res->grid_front_right.minx = grid.front_right_x;
    p_res->grid_front_right.miny = grid.front_right_y;
    p_res->grid_back_left.minx   = grid.back_left_x;
    p_res->grid_back_left.miny   = grid.back_left_y;
    p_res->grid_back_right.minx  = grid.back_right_x;
    p_res->grid_back_right.miny  = grid.back_right_y;
#endif
    return 0;
}
