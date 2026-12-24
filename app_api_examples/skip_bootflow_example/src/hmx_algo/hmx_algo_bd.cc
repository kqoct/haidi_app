#include "app_platform.h"

#include "string.h"
#include "stdio.h"
#include "xprintf.h"

#include "hx_vip_bd.h"
#include <hx_vip_clahe.h>
#include <hx_vip_md.h>

//#include "app_api.h"
#include "hmx_algo_bd.h"

//#define ALGO_DBG_MSG

//#define BD_USE_MD


using namespace hxvip;

#define _swap(a,b) { int x = a; a = b; b = x;}
#define min( x, y )( ( ( x ) < ( y ) )? ( x ):( y ) )
#define max( x, y )( ( ( x ) > ( y ) )? ( x ):( y ) )

//volatile int  g_hxvip_bd_cmd      =   CMD_NORMAL;
volatile int  g_bd_mode           =   HXVIP_BD_NORMAL_MODE;
//constexpr int tensor_arena_size   =   394096 + 800;
constexpr int md_buf_sz           =   54820;
constexpr int clahe_buf_sz        =   3328;

//unsigned char tensor_arena[tensor_arena_size] __attribute__((section(".bss.tensor_arena"), aligned(16)));
#ifdef BD_USE_MD
unsigned char md_buf[md_buf_sz]               __attribute__((section(".bss.tensor_arena"),       aligned(16)));
#endif
unsigned char clahe_buf[clahe_buf_sz]        __attribute__((section(".bss.tensor_arena"),    aligned(16)));

int32_t hmx_algo_bd_init(uint8_t *tensor_arena, int32_t tensor_arena_size)
{
	int head_sz                =   0;
	int tail_sz                =   0;

	vip_bd_get_arena_sz( &head_sz, &tail_sz );
	//xprintf("bd head, tail = %d, %d\n", head_sz, tail_sz);

	HXVIP_BD_CFG bd_cfg;
	bd_cfg.img_h               =   400;
	bd_cfg.img_w               =   640;
	bd_cfg.tensor_arena        =   tensor_arena;
	bd_cfg.tensor_arena_size   =   tensor_arena_size;
    //xprintf("vip_bd_init...\n");
	vip_bd_init( bd_cfg );
    //xprintf("vip_bd_init done.\n");

	HXVIP_BD_THD thd;
#if 0
	thd.conf_thd               =   0.45f;
	thd.iou_thd                =   0.45f;
	thd.iom_thd                =   0.5f;
	thd.bdr_thd                =   14;
#else
	thd.conf_thd = 0.525f;
	thd.iou_thd = 0.25f;
	thd.iom_thd = 0.525f;
	thd.bdr_thd = 14;
#endif
	vip_bd_set_thd( thd );

#ifdef BD_USE_MD
	HXVIP_MD_CFG md_cfg;
	md_cfg.img_w               =   640;
	md_cfg.img_h               =   400;
	md_cfg.crop_x              =   0;
	md_cfg.crop_y              =   8;
	md_cfg.crop_w              =   640;
	md_cfg.crop_h              =   384;
	md_cfg.ds                  =   2;
	md_cfg.buf                 =   md_buf;
	md_cfg.buf_sz              =   md_buf_sz;
	int status                 =   vip_md_init( &md_cfg );

	if ( status == HXVIP_MD_NORMAL )
	{
		xprintf("md init success\n");
	}
	else
	{
		xprintf("!!!md init failed\n");
	}
	xprintf("md needed buf sz = %d\n", md_cfg.buf_sz );

	HXVIP_MD_PARAM param;
	param.var_thd              =   25;
	param.update_rate          =   0;
	vip_md_set( &param );
#endif
    return 0;
}

int          prev_minx         =   999;
int          prev_miny         =   999;
int          prev_maxx         =   0;
int          prev_maxy         =   0;
int          md_roi_ext_pix    =   8;


CLAHE_CONFIG clahe_cfg;

int32_t hmx_algo_bd_run(uint32_t image_addr, uint32_t image_width, uint32_t image_height, ALGO_RESULT *algoresult)
{
	clahe_cfg.img              =   (uint8_t *)image_addr;
	clahe_cfg.img_h            =   image_height;
	clahe_cfg.img_w            =   image_width;
	clahe_cfg.roi_x            =   0;
	clahe_cfg.roi_y            =   0;
	clahe_cfg.roi_w            =   image_width;
	clahe_cfg.roi_h            =   image_height;
	clahe_cfg.tile_x_num       =   8;
	clahe_cfg.tile_y_num       =   4;
	clahe_cfg.clip_limit       =   8;
	clahe_cfg.weight           =   7;
	clahe_cfg.phist_buf        =   clahe_buf;
	clahe_cfg.hist_buf_len     =   (int*)&clahe_buf_sz;

	int ret                    =   weighted_clahe( &clahe_cfg );
#ifdef ALGO_DBG_MSG
	xprintf("ret = %d\n", ret);
	xprintf("clahe_buf_sz = %d\n", *clahe_cfg.hist_buf_len);



	xprintf("switch ( g_hxvip_bd_cmd )\n");
#endif
	/** body detection command
	 *  0: HXVIP_BD_CMD_NONE
	 *  1: HXVIP_BD_NORMAL_MODE
	 *  2: HXVIP_BD_ROI_MODE
	 * */
#if 0
	switch ( g_hxvip_bd_cmd )
	{
	case CMD_NORMAL:
		vip_bd_set_mode( HXVIP_BD_NORMAL_MODE );
		g_bd_mode = HXVIP_BD_NORMAL_MODE;
		xprintf("HXVIP_BD_NORMAL_MODE\n");
		break;
	case CMD_ROI:
		vip_bd_set_mode( HXVIP_BD_ROI_MODE );
		g_bd_mode = HXVIP_BD_ROI_MODE;
		xprintf("HXVIP_BD_ROI_MODE\n");
		break;
	case CMD_2CROP:
		vip_bd_set_mode( HXVIP_BD_2CROP_MODE );
		g_bd_mode = HXVIP_BD_2CROP_MODE;
		xprintf("HXVIP_BD_2CROP_MODE\n");
		break;
	case CMD_MIX:
		vip_bd_set_mode( HXVIP_BD_MIX_MODE );
		g_bd_mode = HXVIP_BD_MIX_MODE;
		xprintf("HXVIP_BD_MIX_MODE\n");
		break;
	}

    g_hxvip_bd_cmd = CMD_NONE;
#else
    g_bd_mode = HXVIP_BD_NORMAL_MODE;
#endif

#ifdef BD_USE_MD
	HXVIP_MD vip_md;
	vip_md_run( (uint8_t *)image_addr, image_height, image_width, &vip_md );
#ifdef ALGO_DBG_MSG
	xprintf("vip_md.activate = %d\n", vip_md.activate );
	xprintf("vip_md.minx, vip_md.miny, vip_md.maxx, vip_md.maxy = %d, %d, %d, %d\n",
			vip_md.minx, vip_md.miny, vip_md.maxx, vip_md.maxy );
#endif
	if ( vip_md.activate )
	{
		prev_minx = min( prev_minx, vip_md.minx );
		prev_miny = min( prev_miny, vip_md.miny );
		prev_maxx = max( prev_maxx, vip_md.maxx );
		prev_maxy = max( prev_maxy, vip_md.maxy );
	}
	else
	{
		prev_minx = 0;
		prev_miny = 0;
		prev_maxx = image_width - 1;
		prev_maxy = image_height - 1;
	}
#else
    prev_minx = 0;
    prev_miny = 0;
    prev_maxx = image_width - 1;
    prev_maxy = image_height - 1;
#endif




	HXVIP_BD vip_bd = {0};

	if ( g_bd_mode == HXVIP_BD_ROI_MODE || g_bd_mode == HXVIP_BD_MIX_MODE )
	{
		vip_bd.roi.minx   = prev_minx;
		vip_bd.roi.miny   = prev_miny;
		vip_bd.roi.width  = prev_maxx - prev_minx + 1;
		vip_bd.roi.height = prev_maxy - prev_miny + 1;
		vip_bd.roi.ext    = 8;
	}
#ifdef ALGO_DBG_MSG
	xprintf("prev_minx, prev_miny, prev_maxx, prev_maxy = %d, %d, %d, %d\n",
			prev_minx, prev_miny, prev_maxx, prev_maxy);
#endif
	vip_bd_run( (uint8_t *)image_addr, image_height, image_width, &vip_bd );
#ifdef ALGO_DBG_MSG
	xprintf("vip_bd.roi.minx, vip_bd.roi.miny, vip_bd.roi.maxx, vip_bd.roi.maxy = %d, %d, %d, %d\n",
			vip_bd.roi.minx, vip_bd.roi.miny, vip_bd.roi.maxx, vip_bd.roi.maxy);
#endif
	if ( g_bd_mode == HXVIP_BD_ROI_MODE || g_bd_mode == HXVIP_BD_MIX_MODE )
	{
		if ( vip_bd.num )
		{
		   	prev_minx = vip_bd.roi.minx;
		   	prev_miny = vip_bd.roi.miny;
		   	prev_maxx = vip_bd.roi.maxx;
		   	prev_maxy = vip_bd.roi.maxy;
		}
		else
		{
		   	prev_minx = image_width - 1;
		   	prev_miny = image_height - 1;
		   	prev_maxx = 0;
		   	prev_maxy = 0;
		}
	}


    if (vip_bd.num > 0) {
    	for ( int i = 0; i < vip_bd.num; ++i )
    	{
            /* Fill meta to scalable meta */
            algoresult->bd.info[i].score = vip_bd.box[i].score;
            algoresult->bd.info[i].box.x = vip_bd.box[i].minx;
            algoresult->bd.info[i].box.y = vip_bd.box[i].miny;
            algoresult->bd.info[i].box.width =  vip_bd.box[i].width;
            algoresult->bd.info[i].box.height = vip_bd.box[i].height;
    	}

        algoresult->bd.num_of_detection = vip_bd.num;
        algoresult->humanPresence = true;
    }

    return 0;
}


