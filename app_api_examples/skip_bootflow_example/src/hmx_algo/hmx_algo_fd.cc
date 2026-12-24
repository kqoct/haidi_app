#include "app_platform.h"

#include "string.h"
#include "stdio.h"
#include "xprintf.h"

#include "hx_vip_fd.h"
#include "hx_vip_head_pose.h"
#include "hx_vip_fr.h"

#if defined(HMX_FR_ENABLE)
#include "app_i2c_cmd.h"
#endif

#include "hmx_algo_fd.h"
#include "app_flash.h"
#include "app_memory.h"
//#define BD_USE_MD


using namespace hxvip;


#define          MAX_USER_NUM                        (5)
float album_data [MAX_USER_NUM][HXVIP_USER_DATA_LEN];

#if defined(HMX_FR_ENABLE)
enum
{
	FR_CMD_NONE = 0,
	FR_CMD_REG,
	FR_CMD_UNREG,
	FR_CMD_CLEAR
};

enum
{
	FR_MODE_IDENTIFICATION,
	FR_MODE_VERIFICATION
};


volatile int    g_fr_cmd          =   FR_CMD_NONE;
volatile int    g_fr_mode         =   FR_MODE_IDENTIFICATION;
volatile int    g_fr_query_id     =   0;

int app_fr_create_or_restoreAlbum();
int app_fr_saveAlbum();

/*
* i2c data[0] = I2C_CMD_CSTM_FEATURE_1 (0x81)
* i2c data[1] = CSTM_I2C_CMD (0x00 = CSTM_CMD_1, 0x01 = CSTM_CMD_2, ...)
* i2c data[2] = length of command payload (LSB)
* i2c data[3] = length of command payload (MSB)
* i2c data[4 ~ n] = payload (only present when payload length > 0)
* e.g. IR Cut enable = [0x81, 0x00, 0x01, 0x00, 0x01]
*/
static void hmx_algo_fr_i2c_cmd_handler(uint8_t cmd_id, uint8_t *cmd_payload, uint16_t cmd_payload_len)
{
    dbg_printf(DBG_LESS_INFO, "priv_i2c_cstm_cmd_handler executed. (cmd_id = 0x%02x, cmd_payload_len = %d)\n", cmd_id, cmd_payload_len);

    switch (cmd_id)
    {
        case FR_CMD_REG:
        {
            dbg_printf(DBG_LESS_INFO, "CMD: FR_CMD_REG\n");
            g_fr_cmd = FR_CMD_REG;
            break;
        }
        case FR_CMD_UNREG:
        {
            dbg_printf(DBG_LESS_INFO, "CMD: FR_CMD_UNREG\n");
            g_fr_cmd = FR_CMD_UNREG;
            break;
        }
        case FR_CMD_CLEAR:
        {
            dbg_printf(DBG_LESS_INFO, "CMD: FR_CMD_CLEAR\n");
            g_fr_cmd = FR_CMD_CLEAR;
            break;
        }
        break;
    }
}

#endif

//constexpr int tensor_arena_size = 885680 + 1104; //FD_V26 head + tail
//unsigned char tensor_arena[tensor_arena_size] __attribute__((section(".bss.tensor_arena"), aligned(16)));

#define _swap(a,b) { int x = a; a = b; b = x;}
#define _abs(x)( ( x < 0 )? (-x):( x ) )

int is_attention_decision( HXVIP_HEAD_POSE *p)
{
	/**   ex. attention = abs(yaw) < 20 && pitch > -25 && pitch < 10   */

	float nx_thd    =  0.459142; // tan(24.66184 deg)
	float ny_up_thd =  0.224917; // tan(12.67586 deg)
	float ny_dn_thd = -0.501824; // tan(-26.6486 deg)
	float margin_thd =  0.812500;

	// z-basis direction = - visual direction
	float nx = -p->nx;
	float ny = -p->ny;
	float score = p->margin_pred;

	int is_attention = 0;

	if ( score < margin_thd && _abs(nx) < nx_thd && ny < ny_up_thd && ny > ny_dn_thd )
	{
		is_attention = 1;
	}

	return is_attention;
}

void find_largest_bbox( ALGO_RESULT *p_res )
{
	int max_area = 0;
	int max_idx = 0;

	for ( int i = 0; i < p_res->fd.num_of_detection; ++i )
	{
		int area = p_res->fd.info[i].box.height * p_res->fd.info[i].box.width;

		if ( area > max_area )
		{
			max_idx = i;
			max_area = area;
		}
	}

	if ( max_idx != 0 )
	{
        _swap( p_res->fd.info[0].box.x, p_res->fd.info[max_idx].box.x );
        _swap( p_res->fd.info[0].box.y, p_res->fd.info[max_idx].box.y );
        _swap( p_res->fd.info[0].box.width, p_res->fd.info[max_idx].box.width );
        _swap( p_res->fd.info[0].box.height, p_res->fd.info[max_idx].box.height );
        _swap( p_res->fd.info[0].score, p_res->fd.info[max_idx].score );
	}
}

int32_t hmx_algo_fd_init(uint8_t *tensor_arena, int32_t tensor_arena_size)
{
#if defined(HMX_FD_ENABLE)
	HXVIP_FD_CFG fd_cfg;
	fd_cfg.tensor_arena = tensor_arena;
	fd_cfg.tensor_arena_size = tensor_arena_size;
	vip_fd_init( fd_cfg );
#endif

#if defined(HMX_HPOSE_ENABLE)
	HXVIP_HEAD_POSE_CFG head_pose_cfg;
	head_pose_cfg.tensor_arena = tensor_arena;
	head_pose_cfg.tensor_arena_size = tensor_arena_size;
	vip_head_pose_init( head_pose_cfg );
#endif

#if defined(HMX_FR_ENABLE)
	HXVIP_FR_CFG fr_cfg;
	fr_cfg.tensor_arena = tensor_arena;
	fr_cfg.tensor_arena_size = tensor_arena_size;
	vip_fr_init( fr_cfg );
	HXVIP_FR_THD thd;
	thd.similarity_thd = 0.7f;
	vip_fr_set_thd( thd );
	app_fr_create_or_restoreAlbum();
	vip_fr_album_init( album_data, MAX_USER_NUM );

    /* Register I2C command handler for FR register/un-register */
    app_i2c_cmd_reg_cstm_feature(I2C_CMD_CSTM_FEATURE_2, (I2C_CMD_CSTM_CB)hmx_algo_fr_i2c_cmd_handler);
#endif

    return 0;
}

//int vip_algo_run( unsigned char *img, const int img_h, const int img_w, struct_algo_res *p_res )
int32_t hmx_algo_fd_run(uint32_t image_addr, uint32_t img_w, uint32_t img_h, ALGO_RESULT *p_res)
{
    uint8_t fd_idx, fd_num;
	int ret = 0;

#if defined(_DEBUG)
	xprintf("img_h, img_w = %d, %d\n", img_h, img_w );
#endif

	//memset( p_res, 0, sizeof( struct_algo_res ) );


#if defined(HMX_FD_ENABLE)
	HXVIP_FD vip_fd;
//	xprintf("vip_fd_run()\n");
	vip_fd_run_v2( (uint8_t *)image_addr, img_h, img_w, HXVIP_FD_IMG_MONO, &vip_fd );

	p_res->fd.num_of_detection = vip_fd.num;

//	xprintf("vip_fd.num = %d\n", vip_fd.num);

	for ( int i = 0; i < vip_fd.num; ++i )
	{
        p_res->fd.info[i].box.x      = vip_fd.x[i];
        p_res->fd.info[i].box.y      = vip_fd.y[i];
        p_res->fd.info[i].box.width  = vip_fd.width[i];
        p_res->fd.info[i].box.height = vip_fd.height[i];
        p_res->fd.info[i].score  = vip_fd.score[i];
	}

    fd_num = p_res->fd.num_of_detection;
#endif

#if defined(DUT) && ( defined(HMX_FR_ENABLE) || defined(HMX_HPOSE_ENABLE)) && !defined(HMX_FD_ENABLE)
	p_res->fd.num_of_detection = 1;
#endif

	if ( fd_num > 0 )
	{
		// find the largest bbox and swap(bbox[0], bbox[i])
		find_largest_bbox( p_res );

#if defined(HMX_HPOSE_ENABLE)
		for ( fd_idx = 0; fd_idx < fd_num; fd_idx++ )
		{
			HXVIP_HEAD_POSE vip_pose;
            vip_pose.x0     = p_res->fd.info[fd_idx].box.x;
            vip_pose.y0     = p_res->fd.info[fd_idx].box.y;
            vip_pose.width  = p_res->fd.info[fd_idx].box.width;
            vip_pose.height = p_res->fd.info[fd_idx].box.height;

			vip_head_pose_run( (uint8_t *)image_addr, img_h, img_w, &vip_pose );

            p_res->fd.info[fd_idx].extra.type = EXTRA_DATA_TYPE_FR;
            p_res->fd.info[fd_idx].extra.data.fr.pose.yaw = vip_pose.yaw;
            p_res->fd.info[fd_idx].extra.data.fr.pose.roll = vip_pose.roll;
            p_res->fd.info[fd_idx].extra.data.fr.pose.pitch = vip_pose.pitch;
            p_res->fd.info[fd_idx].extra.data.fr.reserved[0] = is_attention_decision( &vip_pose );
			//p_res->bbox[i].inatt_pred      = vip_pose.inatt_pred;
			//p_res->bbox[i].inatt_decision  = vip_pose.inatt_pred >= 0.65f? 1:0;
		}
#if defined(HXVIP_DUT)
		p_res->bbox[0].reserved32f[0] = vip_pose.pitch;
		p_res->bbox[0].reserved32f[1] = vip_pose.yaw;
		p_res->bbox[0].reserved32f[2] = vip_pose.roll;
		p_res->bbox[0].reserved32f[3] = vip_pose.nx;
		p_res->bbox[0].reserved32f[4] = vip_pose.ny;
		p_res->bbox[0].reserved32f[5] = vip_pose.margin_pred;
		p_res->bbox[0].reserved32f[6] = vip_pose.inatt_pred;
#endif

#endif

#if defined(HMX_FR_ENABLE)
		HXVIP_FR vip_fr;

        vip_fr.x0	  = p_res->fd.info[0].box.x;
        vip_fr.y0	  = p_res->fd.info[0].box.y;
        vip_fr.width  = p_res->fd.info[0].box.width;
        vip_fr.height = p_res->fd.info[0].box.height;

		vip_fr_get_feature( (uint8_t *)image_addr, img_h, img_w, &vip_fr );

#if defined(HXVIP_DUT)
		if ( dut_idx < 2 )
		{
			g_fr_cmd = FR_CMD_REG;
			++dut_idx;
		}
#endif

		switch ( g_fr_cmd )
		{
		case FR_CMD_CLEAR:
			ret = vip_fr_album_clear();
			if(ret==HXVIP_FR_NORMAL)
			{
				app_fr_saveAlbum();			
			}
			break;
		case FR_CMD_UNREG:
			ret = vip_fr_album_unregister( g_fr_query_id );
			if(ret==HXVIP_FR_NORMAL)
			{
				app_fr_saveAlbum();		
			}
			break;
		case FR_CMD_REG:
			int id = -1;
			ret = vip_fr_album_register( vip_fr.user_data, &id );
			if(ret==HXVIP_FR_NORMAL)
			{
				app_fr_saveAlbum();			
			}
			break;
		}
		g_fr_cmd = FR_CMD_NONE;

		HXVIP_FR_ID fr_result;
		fr_result.id = -1;

		switch ( g_fr_mode )
		{
		case FR_MODE_IDENTIFICATION:
			ret = vip_fr_identification( &fr_result, album_data, MAX_USER_NUM, vip_fr.user_data );
			break;
		case FR_MODE_VERIFICATION:
			fr_result.id = g_fr_query_id;
			ret = vip_fr_verification( &fr_result, album_data, MAX_USER_NUM, vip_fr.user_data );
			break;
		}
		p_res->fd.info[0].extra.data.fr.register_id = fr_result.id;

#endif
	}

#if defined( HMX_FR_ENABLE )
	p_res->fd.info[0].extra.data.fr.is_registered = vip_fr_album_is_registered();
#endif

    return 0;
}

#if defined(HMX_FR_ENABLE)
#define PRINT_FR
void print_data(unsigned char *p, int Size)
{
	int i;
	int j;
	int Len;
	int limit = 32;

	if(Size > limit)
	{
		Len = limit;
	}
	else
	{
		Len = Size;
	}
	printf("\n--------------------------------------- (0x%x, %d, %d) \n", (int)p, Len, Size);
	for(i=0; i<Len; i++)
	{
		if((i!=0) && ((i&0x7)==0))
		{
			if((i&0xf) == 0)
			{
				printf("\n");
			}
			else
			{
				printf(" ");
			}
		}
		printf("%02x ", p[i]);
	}
	printf("\n---------------------------------------\n");
	j = Size - Len;
	j &= 0xf;
	for(i=0; i<j; i++)
	{
		if((i!=0) && ((i&0x7)==0))
		{
			printf(" ");
		}
		printf("   ");
	}
	for(i=(Size - Len); i<Size; i++)
	{
		if((i!=0) && ((i&0x7)==0))
		{
			if((i&0xf) == 0)
			{
				printf("\n");
			}
			else
			{
				printf(" ");
			}
		}
		printf("%02x ", p[i]);
	}
	printf("\n---------------------------------------\n");
}

int app_fr_create_or_restoreAlbum()
{
	unsigned char *pAddr = NULL;
	int Size;
	int ret = 0;
	int nError;
	unsigned char Flag = 0;

	ret = app_flash_restore_album_data(&pAddr,&Size,&Flag);

	#ifdef PRINT_FR
	print_data(pAddr, Size);
	#endif

	if(ret < 0)
	{
		xprintf("algo_fr_create_or_restoreAlbum() failed:%d\n",ret);
	}
	else
	{
		xprintf("Restore Data Size = %d\n", Size);

		if (Size > 0)
		{
			memcpy(album_data, pAddr + 4, sizeof(album_data));
		}
		else
		{	 
			memset(album_data, 0, sizeof(album_data));
		}

		#ifdef PRINT_FR
		print_data((unsigned char *)album_data, sizeof(album_data));
		#endif

		ret = vip_fr_album_init( album_data, MAX_USER_NUM );

		if(ret == HXVIP_FR_ALBUM_UNKNOWN_FORMAT)
		{
			xprintf("vip_fr_album_init UNKNOWN_FORMAT, restore to default and re-init again\n");
			memset(album_data, 0, sizeof(album_data));
			ret = vip_fr_album_init( album_data, MAX_USER_NUM );

			if(ret == HXVIP_FR_NORMAL)
			{
				app_fr_saveAlbum();
			}
		}
		
		if(ret != HXVIP_FR_NORMAL)
		{
			xprintf("vip_fr_album_init failed\n");	 
		}
	}

	if(Flag == 1)
	{
		app_mem_free((void *)pAddr);
	}

	return ret;

}

int app_fr_saveAlbum()
{
	int ret = 0;
	unsigned char *pbyBuffer = NULL;
	int AlbumSize = 0;

	xprintf("app_fr_saveAlbum()\n");
	AlbumSize = sizeof(album_data);

	pbyBuffer = (unsigned char *)app_mem_alloc(AlbumSize + 4,32);
	if(pbyBuffer == NULL)
	{
		return -1;
	}
	pbyBuffer[0] = (AlbumSize & 0xff000000) >> 24;
	pbyBuffer[1] = (AlbumSize & 0xff0000) >> 16;
	pbyBuffer[2] = (AlbumSize & 0xff00) >> 8;
	pbyBuffer[3] = (AlbumSize & 0xff);

	memcpy(pbyBuffer + 4, album_data, AlbumSize);
	ret = app_flash_save_album_data(pbyBuffer, AlbumSize + 4);
	if(pbyBuffer!=NULL)
	{
		app_mem_free((void *)pbyBuffer);
	}
	return ret;
}

void app_set_fr_thd(uint16_t fr_thd)
{
	HXVIP_FR_THD thd;
	vip_fr_get_thd(&thd);
	thd.similarity_thd=(float(fr_thd)/1000);
	printf("set fr.similarity_thd:%f\n",thd.similarity_thd);
	vip_fr_set_thd(thd);
}

uint16_t app_get_fr_thd(void)
{
	HXVIP_FR_THD thd;
	vip_fr_get_thd(&thd);
	printf("get fr.similarity_thd:%f\n",thd.similarity_thd);
	return (uint16_t(thd.similarity_thd*1000));
}
#endif