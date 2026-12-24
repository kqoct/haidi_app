#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>

#include "WE2_debug.h"
#include "hx_drv_swreg_aon_export.h"
#include "sensor_dp_lib.h"

#include "HxHalDp.h"

#ifndef MIN
#define MIN(a, b) (((a) < (b)) ? (a) : (b))
#endif

#ifndef MAX
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#endif


typedef struct {
	uint32_t frame_width;	/**< image width, assigned by Himax driver */
	uint32_t frame_height;	/**< image height, assigned by Himax driver */
	uint32_t jpeg_address;	/**< JPEG image address, assigned by Himax driver */
	uint32_t jpeg_size;		/**< JPEG image size, assigned by Himax driver */
	uint32_t raw_address;	/**< RAW image address, assigned by Himax driver */
} priv_dp_frame_result_t;

static volatile uint8_t		gXdmaAbnormal = 0;
static volatile uint8_t		gRsAbnormal = 0;
static volatile uint8_t		gHogAbnormal = 0;
static volatile uint8_t		gMdDetect = 0;
static volatile uint8_t		gCdmFifoError = 0;
static volatile uint8_t		gWdt1Timeout = 0;
static volatile uint8_t		gWdt2Timeout = 0;
static volatile uint8_t		gWdt3Timeout = 0;
static volatile uint8_t		gHxAutoI2cError = 0;
static volatile int32_t		gInp1BitParerAbnormal = 0;
static volatile uint8_t		gFrameReady = 0;
static volatile uint8_t		gRsFrameReady = 0;
static volatile uint8_t		gHogFrameReady = 0;
static volatile uint32_t	gFirstFrameDone = 0;
static volatile uint8_t		gTime = 0;
static volatile uint32_t	gCurJpegEncFrame = 0;
static DpPath_e	gDpPath = DP_JPEG_RAW;
AppSensorCfg_t gSensorCfg;

static volatile SENSORDPLIB_PATH_E gDatapathCase = SENSORDPLIB_PATH_NO;

__attribute__ ((section(".cm55m_sram_data"), aligned(4))) static volatile app_dp_cfg_t gDpCurCfg = {};
__attribute__ ((section(".cm55m_sram_data"), aligned(4))) static volatile app_dp_cap_t gDpCapSet = {};
__attribute__ ((section(".cm55m_sram_data"), aligned(4))) static volatile app_dp_jpg_enc_t gDpJpgEncSet = {};
__attribute__ ((section(".cm55m_sram_data"), aligned(4))) static volatile app_dp_jpg_dec_t gDpJpgDecSet = {};

static void resetErrHandle(void)
{
	gInp1BitParerAbnormal = 0;
	gWdt1Timeout = 0;
	gWdt2Timeout = 0;
	gWdt3Timeout = 0;
	gCdmFifoError = 0;
	gXdmaAbnormal = 0;
	gHxAutoI2cError = 0;

	gMdDetect = 0;
	gFrameReady = 0;
	gTime = 0;
	gCurJpegEncFrame = 0;
	gFirstFrameDone = 0;
}

/*
 * Wait until frame ready.
 * This loop is protected by DP watchdog and error interrupts.
 * Error ISR will update corresponding flags and force this function
 * to exit with API_ERROR.
 */
static int32_t checkFrameReady(priv_dp_frame_result_t *pframe_result)
{
	while (1)
	{
		if (gInp1BitParerAbnormal == 1 || gWdt1Timeout == 1 || gWdt2Timeout == 1 || gWdt3Timeout == 1
			|| gCdmFifoError == 1 || gXdmaAbnormal == 1 || gHxAutoI2cError == 1)
		{

			dbg_printf(DBG_LESS_INFO, "gInp1BitParerAbnormal = %u \n", gInp1BitParerAbnormal);
			dbg_printf(DBG_LESS_INFO, "gWdt1Timeout = %u \n", gWdt1Timeout);
			dbg_printf(DBG_LESS_INFO, "gWdt2Timeout = %u \n", gWdt2Timeout);
			dbg_printf(DBG_LESS_INFO, "gWdt3Timeout = %u \n", gWdt3Timeout);
			dbg_printf(DBG_LESS_INFO, "gCdmFifoError = %u \n", gCdmFifoError);
			dbg_printf(DBG_LESS_INFO, "gXdmaAbnormal = %u \n", gXdmaAbnormal);
			dbg_printf(DBG_LESS_INFO, "gHxAutoI2cError = %u \n", gHxAutoI2cError);

			resetErrHandle();

			return API_ERROR;
		}

		if (gFrameReady == 1)
		{
			if ((gDatapathCase == SENSORDPLIB_PATH_INT_INP_HW5X5_JPEG) ||
				(gDatapathCase == SENSORDPLIB_PATH_INP_HW5x5_JPEG) ||
				(gDatapathCase == SENSORDPLIB_PATH_INT1))
			{
				uint8_t frame_no = 0;
				uint8_t next_frame_no = 0;
				uint8_t buffer_no = 0;
				uint32_t jpeg_enc_addr = 0;
				uint32_t jpeg_enc_filesize = 0;
				uint32_t jpeg_enc_filesize_real = 0;
				
				hx_drv_xdma_get_WDMA2_bufferNo(&buffer_no);
				hx_drv_xdma_get_WDMA2NextFrameIdx(&next_frame_no);

				gDpCapSet.frame_no = next_frame_no;
				frame_no = (buffer_no + next_frame_no - 1) % buffer_no;
				
				hx_drv_jpeg_get_EncOutRealMEMSize(&jpeg_enc_filesize_real);
				hx_drv_jpeg_get_FillFileSizeToMem(frame_no, (uint32_t)gDpCurCfg.jpeg_auto_fill_data, &jpeg_enc_filesize);
				hx_drv_jpeg_get_MemAddrByFrameNo(frame_no, (uint32_t)gDpCurCfg.wdma2, &jpeg_enc_addr);

				if (jpeg_enc_filesize_real != jpeg_enc_filesize)
				{
					dbg_printf(DBG_LESS_INFO, "jpeg_enc_filesize_real(0x%08X) != jpeg_enc_filesize(0x%08X)\n", jpeg_enc_filesize_real, jpeg_enc_filesize);

					hx_drv_jpeg_set_FillFileSizeToMem(next_frame_no, (uint32_t)gDpCurCfg.jpeg_auto_fill_data);
					hx_CleanDCache_by_Addr((volatile void *)gDpCurCfg.jpeg_auto_fill_data, 100/*JPEG_AUTOFILL_SIZE*/*sizeof(uint8_t));

					//change value
					jpeg_enc_filesize = jpeg_enc_filesize_real;
				}
				pframe_result->jpeg_address = jpeg_enc_addr;
				pframe_result->jpeg_size = jpeg_enc_filesize;
				pframe_result->raw_address = (uint32_t)gDpCurCfg.wdma3;
				if (gDatapathCase == SENSORDPLIB_PATH_INT_INP_HW5X5_JPEG || (gDatapathCase == SENSORDPLIB_PATH_INT1))
				{
					pframe_result->frame_width = gDpCapSet.hw55_in_width;
					pframe_result->frame_height = gDpCapSet.hw55_in_height;
				}
				else if (gDatapathCase == SENSORDPLIB_PATH_INP_HW5x5_JPEG)
				{
					pframe_result->frame_width = 0;
					pframe_result->frame_height = 0;
				}
			}
			else if (gDatapathCase == SENSORDPLIB_PATH_JPEGDEC)
			{
				pframe_result->jpeg_address = 0;
				pframe_result->jpeg_size = 0;
				pframe_result->raw_address = (uint32_t)gDpCurCfg.wdma3;
				pframe_result->frame_width = gDpJpgDecSet.dec_width;
				pframe_result->frame_height = gDpJpgDecSet.dec_height;
			}
			else if (gDatapathCase == SENSORDPLIB_PATH_TPG_JPEGENC)
			{
				uint8_t frame_no = 0;
				uint32_t jpeg_enc_addr = 0;
				uint32_t jpeg_enc_filesize_real = 0;

				gDpJpgEncSet.frame_no = frame_no;

				hx_drv_jpeg_get_EncOutRealMEMSize(&jpeg_enc_filesize_real);
				dbg_printf(DBG_LESS_INFO, "jpeg_enc_filesize_real=0x%x\n", jpeg_enc_filesize_real);

				hx_drv_jpeg_get_MemAddrByFrameNo(frame_no, (uint32_t)gDpCurCfg.wdma2, &jpeg_enc_addr);

				dbg_printf(DBG_LESS_INFO, "frame_no=%u, jpeg_size=0x%x,addr=0x%x\n", frame_no, jpeg_enc_filesize_real, jpeg_enc_addr);

				pframe_result->jpeg_address = jpeg_enc_addr;
				pframe_result->jpeg_size = jpeg_enc_filesize_real;
				pframe_result->raw_address = 0;
				pframe_result->frame_width = 0;
				pframe_result->frame_height = 0;
			}
			else if (gDatapathCase == SENSORDPLIB_PATH_INP_WDMA2)
			{
				uint8_t next_frame_no = 0;
				
				hx_drv_xdma_get_WDMA2NextFrameIdx(&next_frame_no);
				gDpCapSet.frame_no = next_frame_no;
				
				pframe_result->jpeg_address = 0;
				pframe_result->jpeg_size = 0;
				pframe_result->raw_address = gDpCurCfg.wdma2;
				pframe_result->frame_width = gDpCurCfg.inp_out_width;
				pframe_result->frame_height = gDpCurCfg.inp_out_height;
				
			}
			else if (gDatapathCase == SENSORDPLIB_PATH_INP_HW5x5)
			{
				pframe_result->jpeg_address = 0;
				pframe_result->jpeg_size = 0;
				pframe_result->raw_address = (uint32_t)gDpCurCfg.wdma3;
				pframe_result->frame_width = gDpCapSet.hw55_in_width;
				pframe_result->frame_height = gDpCapSet.hw55_in_height;
			}

			gFrameReady = 0;
			gFirstFrameDone = 1;
			break;
		}//gFrameReady == 1
	}
	return API_SUCC;
}

static void imgIsrCb(SENSORDPLIB_STATUS_E event)
{
	dbg_printf(DBG_MORE_INFO, "event = %d\n", event);

	uint32_t de0_count, de1_count, de2_count;
	uint32_t convde_count;
	uint16_t af_framecnt;
	uint16_t be_framecnt;

	hx_drv_edm_get_de_count(0, &de0_count);
	hx_drv_edm_get_conv_de_count(&convde_count);

	dbg_printf(DBG_MORE_INFO, "de0_count=%d, convde_count=%d\n", de0_count, convde_count);

	hx_drv_edm_get_de_count(1, &de1_count);
	hx_drv_edm_get_de_count(2, &de2_count);

	dbg_printf(DBG_MORE_INFO, "de1_count=%d, de2_count=%d\n", de1_count, de2_count);

	hx_drv_edm_get_frame_count(&af_framecnt, &be_framecnt);

	dbg_printf(DBG_MORE_INFO, "af_framecnt=%d,be_framecnt=%d\n",af_framecnt,be_framecnt);


	switch (event)
	{
	case SENSORDPLIB_STATUS_EDM_WDT1_TIMEOUT:
		dbg_printf(DBG_LESS_INFO, "CB WDT1 Timeout\n");
		gWdt1Timeout = 1;
		break;
	case SENSORDPLIB_STATUS_EDM_WDT2_TIMEOUT:
		dbg_printf(DBG_LESS_INFO, "CB WDT2 Timeout\n");
		gWdt2Timeout = 1;
		break;
	case SENSORDPLIB_STATUS_EDM_WDT3_TIMEOUT:
		dbg_printf(DBG_LESS_INFO, "CB WDT3 Timeout\n");
		gWdt3Timeout = 1;
		break;
	case SENSORDPLIB_STATUS_SENSORCTRL_WDT_OUT:
		/*
		* TODO error happen need check sensor
		* 1. SWRESET Sensor Control & DP
		* 2. restart streaming flow
		*/
		dbg_printf(DBG_LESS_INFO, "WDT OUT %d\n", event);
		break;

	case SENSORDPLIB_STATUS_CDM_FIFO_OVERFLOW:
	case SENSORDPLIB_STATUS_CDM_FIFO_UNDERFLOW:
		dbg_printf(DBG_LESS_INFO, "CDM_FIFO_ERROR %d\n", event);

		gXdmaAbnormal = 1;
		break;

	case SENSORDPLIB_STATUS_XDMA_WDMA1_ABNORMAL1:
	case SENSORDPLIB_STATUS_XDMA_WDMA1_ABNORMAL2:
	case SENSORDPLIB_STATUS_XDMA_WDMA1_ABNORMAL3:
	case SENSORDPLIB_STATUS_XDMA_WDMA1_ABNORMAL4:
	case SENSORDPLIB_STATUS_XDMA_WDMA1_ABNORMAL5:
	case SENSORDPLIB_STATUS_XDMA_WDMA1_ABNORMAL6:
	case SENSORDPLIB_STATUS_XDMA_WDMA1_ABNORMAL7:
	case SENSORDPLIB_STATUS_XDMA_WDMA1_ABNORMAL8:
	case SENSORDPLIB_STATUS_XDMA_WDMA1_ABNORMAL9:

	case SENSORDPLIB_STATUS_XDMA_WDMA2_ABNORMAL1:
	case SENSORDPLIB_STATUS_XDMA_WDMA2_ABNORMAL2:
	case SENSORDPLIB_STATUS_XDMA_WDMA2_ABNORMAL3:
	case SENSORDPLIB_STATUS_XDMA_WDMA2_ABNORMAL4:
	case SENSORDPLIB_STATUS_XDMA_WDMA2_ABNORMAL5:
	case SENSORDPLIB_STATUS_XDMA_WDMA2_ABNORMAL6:
	case SENSORDPLIB_STATUS_XDMA_WDMA2_ABNORMAL7:

	case SENSORDPLIB_STATUS_XDMA_WDMA3_ABNORMAL1:
	case SENSORDPLIB_STATUS_XDMA_WDMA3_ABNORMAL2:
	case SENSORDPLIB_STATUS_XDMA_WDMA3_ABNORMAL3:
	case SENSORDPLIB_STATUS_XDMA_WDMA3_ABNORMAL4:
	case SENSORDPLIB_STATUS_XDMA_WDMA3_ABNORMAL5:
	case SENSORDPLIB_STATUS_XDMA_WDMA3_ABNORMAL6:
	case SENSORDPLIB_STATUS_XDMA_WDMA3_ABNORMAL7:
	case SENSORDPLIB_STATUS_XDMA_WDMA3_ABNORMAL8:
	case SENSORDPLIB_STATUS_XDMA_WDMA3_ABNORMAL9:
		dbg_printf(DBG_LESS_INFO, "WDMA123 abnormal %d\n", event);
		gXdmaAbnormal = 1;
		break;

	case SENSORDPLIB_STATUS_XDMA_RDMA_ABNORMAL1:
	case SENSORDPLIB_STATUS_XDMA_RDMA_ABNORMAL2:
	case SENSORDPLIB_STATUS_XDMA_RDMA_ABNORMAL3:
	case SENSORDPLIB_STATUS_XDMA_RDMA_ABNORMAL4:
	case SENSORDPLIB_STATUS_XDMA_RDMA_ABNORMAL5:
		dbg_printf(DBG_LESS_INFO, "RDMA abnormal %d\n", event);
		gXdmaAbnormal = 1;
		break;

	case SENSORDPLIB_STATUS_RSDMA_ABNORMAL1:
	case SENSORDPLIB_STATUS_RSDMA_ABNORMAL2:
	case SENSORDPLIB_STATUS_RSDMA_ABNORMAL3:
	case SENSORDPLIB_STATUS_RSDMA_ABNORMAL4:
	case SENSORDPLIB_STATUS_RSDMA_ABNORMAL5:
	case SENSORDPLIB_STATUS_RSDMA_ABNORMAL6:
	case SENSORDPLIB_STATUS_RSDMA_ABNORMAL7:
		/*
		*  error happen need
		* 1. SWRESET RS & RS DMA
		* 2. Re-run flow again
		*/
		dbg_printf(DBG_LESS_INFO, "RSDMA abnormal %d\n", event);
		gRsAbnormal = 1;
		break;

	case SENSORDPLIB_STATUS_HOGDMA_ABNORMAL1:
	case SENSORDPLIB_STATUS_HOGDMA_ABNORMAL2:
	case SENSORDPLIB_STATUS_HOGDMA_ABNORMAL3:
	case SENSORDPLIB_STATUS_HOGDMA_ABNORMAL4:
	case SENSORDPLIB_STATUS_HOGDMA_ABNORMAL5:
	case SENSORDPLIB_STATUS_HOGDMA_ABNORMAL6:
	case SENSORDPLIB_STATUS_HOGDMA_ABNORMAL7:
		/*
		*  error happen need
		* 1. SWRESET HOG & HOG DMA
		* 2. Re-run flow again
		*/
		dbg_printf(DBG_LESS_INFO, "HOGDMA abnormal %d\n", event);
		gHogAbnormal = 1;
		break;

	case SENSORDPLIB_STATUS_CDM_MOTION_DETECT:
		/*
		* app anything want to do
		* */
		gMdDetect = 1;
		dbg_printf(DBG_LESS_INFO, "Motion Detect\n");
		break;
	case SENSORDPLIB_STATUS_XDMA_FRAME_READY:
		gFrameReady = 1;
		break;
	case SENSORDPLIB_STATUS_XDMA_WDMA1_FINISH:
	case SENSORDPLIB_STATUS_XDMA_WDMA2_FINISH:
	case SENSORDPLIB_STATUS_XDMA_WDMA3_FINISH:
	case SENSORDPLIB_STATUS_XDMA_RDMA_FINISH:
		break;

	case SENSORDPLIB_STATUS_RSDMA_FINISH:
		/*
		* RS Frame result ready
		*/
		gRsFrameReady = 1;
		break;
	case SENSORDPLIB_STATUS_HOGDMA_FINISH:
		/*
		* HOG Frame result ready
		*/
		gHogFrameReady = 1;
		break;
	case SENSORDPLIB_STATUS_TIMER_FIRE_APP_NOTREADY:
		gTime++;
		break;
	case SENSORDPLIB_STATUS_TIMER_FIRE_APP_READY:
		gTime++;
		break;
	default:
		dbg_printf(DBG_LESS_INFO, "event = %d\n", event);
		break;
	}
}

static int32_t getSensorCfg(void)
{
	gDpCurCfg.init_type = gSensorCfg.dpCfg.init_type;
	gDpCurCfg.sensor_type = gSensorCfg.dpCfg.sensor_type;
	gDpCurCfg.stream_type = gSensorCfg.dpCfg.stream_type;
	gDpCurCfg.stream_type_aos = gSensorCfg.dpCfg.stream_type_aos;
	gDpCurCfg.stream_type_nonaos = gSensorCfg.dpCfg.stream_type_nonaos;
	gDpCurCfg.inp_subsample_type = gSensorCfg.dpCfg.inp_subsample_type;
	gDpCurCfg.crop.start_x = gSensorCfg.dpCfg.crop.start_x;
	gDpCurCfg.crop.start_y = gSensorCfg.dpCfg.crop.start_y;
	gDpCurCfg.crop.last_x = gSensorCfg.dpCfg.crop.last_x;
	gDpCurCfg.crop.last_y = gSensorCfg.dpCfg.crop.last_y;

	gDpCurCfg.inp_bin = gSensorCfg.dpCfg.inp_bin;
	gDpCurCfg.xshutdown_pin = gSensorCfg.dpCfg.xshutdown_pin;
	gDpCurCfg.mclk_div = gSensorCfg.dpCfg.mclk_div;
	gDpCurCfg.sclk_utg = gSensorCfg.dpCfg.sclk_utg;
	gDpCurCfg.h_fporch= gSensorCfg.dpCfg.h_fporch;
	gDpCurCfg.sensor_width = gSensorCfg.dpCfg.sensor_width;
	gDpCurCfg.sensor_height = gSensorCfg.dpCfg.sensor_height;
	gDpCurCfg.inp_out_width = gSensorCfg.dpCfg.inp_out_width;
	gDpCurCfg.inp_out_height = gSensorCfg.dpCfg.inp_out_height;

	gDpCapSet.hw55_path = gSensorCfg.dpCfg.hw55.hw5x5_path;
	gDpCapSet.hw55_crop_stx = gSensorCfg.dpCfg.hw55.hw55_crop_stx;
	gDpCapSet.hw55_crop_sty = gSensorCfg.dpCfg.hw55.hw55_crop_sty;
	gDpCapSet.hw55_in_width = gSensorCfg.dpCfg.hw55.hw55_in_width;
	gDpCapSet.hw55_in_height = gSensorCfg.dpCfg.hw55.hw55_in_height;
	gDpCapSet.enc_width = gSensorCfg.dpCfg.jpeg.enc_width;
	gDpCapSet.enc_height = gSensorCfg.dpCfg.jpeg.enc_height;
	gDpCapSet.jpeg_enctype = gSensorCfg.dpCfg.jpeg.jpeg_enctype;
	gDpCapSet.jpeg_encqtable = gSensorCfg.dpCfg.jpeg.jpeg_encqtable;

	return API_SUCC;
}

static void set2x2Cfg(HW2x2_CFG_T *hw2x2_cfg)
{
	hx_drv_hw2x2_get_defCfg(hw2x2_cfg);

	hw2x2_cfg->hw2x2_path = gSensorCfg.dpCfg.hw22.hw2x2_path;
	hw2x2_cfg->hw_22_process_mode = gSensorCfg.dpCfg.hw22.hw_22_process_mode;
	hw2x2_cfg->hw_22_mono_round_mode = gSensorCfg.dpCfg.hw22.hw_22_mono_round_mode;
	hw2x2_cfg->hw_22_crop_stx = gSensorCfg.dpCfg.hw22.hw_22_crop_stx;
	hw2x2_cfg->hw_22_crop_sty = gSensorCfg.dpCfg.hw22.hw_22_crop_sty;
	hw2x2_cfg->hw_22_in_width = gSensorCfg.dpCfg.hw22.hw_22_in_width;
	hw2x2_cfg->hw_22_in_height = gSensorCfg.dpCfg.hw22.hw_22_in_height;
}

static void set5x5Cfg(HW5x5_CFG_T *hw5x5_cfg)
{
	hx_drv_hw5x5_get_defCfg(hw5x5_cfg);

	/* HW5x5 Path */
	hw5x5_cfg->hw5x5_path = gDpCapSet.hw55_path;

	/* HW5x5 Color Mode */
	hw5x5_cfg->demos_color_mode = gSensorCfg.dpCfg.hw55.demos_color_mode;
	hw5x5_cfg->demos_pattern_mode = gSensorCfg.dpCfg.hw55.demos_pattern_mode;
	hw5x5_cfg->demos_bndmode = gSensorCfg.dpCfg.hw55.demos_bndmode;
	hw5x5_cfg->hw55_crop_stx = gDpCapSet.hw55_crop_stx;
	hw5x5_cfg->hw55_crop_sty = gDpCapSet.hw55_crop_sty;
	hw5x5_cfg->hw55_in_width = gDpCapSet.hw55_in_width;
	hw5x5_cfg->hw55_in_height = gDpCapSet.hw55_in_height;
}

static void setJpegCfg(JPEG_CFG_T *jpeg_cfg)
{
	hx_drv_jpeg_get_defCfg(jpeg_cfg);

	jpeg_cfg->jpeg_path = gSensorCfg.dpCfg.jpeg.jpeg_path;
	jpeg_cfg->enc_width = gSensorCfg.dpCfg.jpeg.enc_width;
	jpeg_cfg->enc_height = gSensorCfg.dpCfg.jpeg.enc_height;
	jpeg_cfg->jpeg_enctype = gSensorCfg.dpCfg.jpeg.jpeg_enctype;
	jpeg_cfg->jpeg_encqtable = gSensorCfg.dpCfg.jpeg.jpeg_encqtable;
}

static void setCdmCfg(CDM_CFG_T *cdm_cfg)
{
	hx_drv_cdm_get_defCfg(cdm_cfg);

	cdm_cfg->cdm_enable = gSensorCfg.dpCfg.cdm.cdm_enable;
	cdm_cfg->init_map_flag = gSensorCfg.dpCfg.cdm.init_map_flag;
	cdm_cfg->cpu_activeflag = gSensorCfg.dpCfg.cdm.cpu_activeflag;
	cdm_cfg->meta_dump = gSensorCfg.dpCfg.cdm.meta_dump;
	cdm_cfg->ht_packing = gSensorCfg.dpCfg.cdm.ht_packing;
	cdm_cfg->cdm_min_allow_dis = gSensorCfg.dpCfg.cdm.cdm_min_allow_dis;
	cdm_cfg->cdm_tolerance = gSensorCfg.dpCfg.cdm.cdm_tolerance;
	cdm_cfg->cdm_reactance = gSensorCfg.dpCfg.cdm.cdm_reactance;
	cdm_cfg->cdm_relaxation = gSensorCfg.dpCfg.cdm.cdm_relaxation;
	cdm_cfg->cdm_eros_th = gSensorCfg.dpCfg.cdm.cdm_eros_th;
	cdm_cfg->cdm_num_ht_th = gSensorCfg.dpCfg.cdm.cdm_num_ht_th;
	cdm_cfg->cdm_num_ht_vect_th_x = gSensorCfg.dpCfg.cdm.cdm_num_ht_vect_th_x;
	cdm_cfg->cdm_num_ht_vect_th_y = gSensorCfg.dpCfg.cdm.cdm_num_ht_vect_th_y;
	cdm_cfg->cdm_num_cons_ht_bin_th_x = gSensorCfg.dpCfg.cdm.cdm_num_cons_ht_bin_th_x;
	cdm_cfg->cdm_num_cons_ht_bin_th_y = gSensorCfg.dpCfg.cdm.cdm_num_cons_ht_bin_th_y;
	cdm_cfg->cdm_crop_stx = gSensorCfg.dpCfg.cdm.cdm_crop_stx;
	cdm_cfg->cdm_crop_sty = gSensorCfg.dpCfg.cdm.cdm_crop_sty;
	cdm_cfg->cdm_in_width = gSensorCfg.dpCfg.cdm.cdm_in_width;
	cdm_cfg->cdm_in_height = gSensorCfg.dpCfg.cdm.cdm_in_height;
}

static int32_t dpEncodeJpegCfg(void)
{
	JPEG_CFG_T jpegenc_cfg = {0};
	uint32_t jpegenc_addr = 0;
	SENSORDPLIB_RDMA_CFG_T dplib_rdma_cfg = {0, 0, 0};

	if ((gDpJpgEncSet.enc_width % 16 != 0) || (gDpJpgEncSet.enc_height % 16 != 0))
	{
		dbg_printf(DBG_LESS_INFO, "enc_width or enc_height invalid\n");
		return API_ERROR;
	}

	if (gDpJpgEncSet.frame_no >= gDpCurCfg.wdma2_cyclic_buffer_cnt)
	{
		dbg_printf(DBG_LESS_INFO, "frame_no invalid\n");
		return API_ERROR;
	}

	sensordplib_stop_capture();
	
	hx_drv_jpeg_get_defCfg(&jpegenc_cfg);

	hx_drv_jpeg_get_MemAddrByFrameNo(gDpJpgEncSet.frame_no, (uint32_t)gDpCurCfg.wdma2, &jpegenc_addr);
	
	jpegenc_cfg.jpeg_path = JPEG_PATH_ENCODER_EN;
	jpegenc_cfg.enc_width = gDpJpgEncSet.enc_width;
	jpegenc_cfg.enc_height = gDpJpgEncSet.enc_height;
	jpegenc_cfg.jpeg_enctype = (JPEG_ENC_TYPE_T)gDpJpgEncSet.jpeg_enctype;
	jpegenc_cfg.jpeg_encqtable = (JPEG_ENC_QTABLE_T)gDpJpgEncSet.jpeg_encqtable;
	
	if (jpegenc_cfg.jpeg_enctype == JPEG_ENC_TYPE_YUV400) // YUV400
	{
		dplib_rdma_cfg.rdma_ch1_startaddr = (uint32_t)gDpCurCfg.wdma3;
	}
	else if (jpegenc_cfg.jpeg_enctype == JPEG_ENC_TYPE_YUV420) // YUV420
	{
		dplib_rdma_cfg.rdma_ch1_startaddr = (uint32_t)gDpCurCfg.wdma3;
		dplib_rdma_cfg.rdma_ch2_startaddr = dplib_rdma_cfg.rdma_ch1_startaddr+(jpegenc_cfg.enc_width*jpegenc_cfg.enc_height);
		dplib_rdma_cfg.rdma_ch3_startaddr = dplib_rdma_cfg.rdma_ch2_startaddr+((jpegenc_cfg.enc_width*jpegenc_cfg.enc_height)>>2);
	}
	else if (jpegenc_cfg.jpeg_enctype == JPEG_ENC_TYPE_YUV422) // YUV422
	{
		dplib_rdma_cfg.rdma_ch1_startaddr = (uint32_t)gDpCurCfg.wdma3;
		dplib_rdma_cfg.rdma_ch2_startaddr = dplib_rdma_cfg.rdma_ch1_startaddr+(jpegenc_cfg.enc_width*jpegenc_cfg.enc_height);
		dplib_rdma_cfg.rdma_ch3_startaddr = dplib_rdma_cfg.rdma_ch2_startaddr+((jpegenc_cfg.enc_width*jpegenc_cfg.enc_height)>>1);
	}

	//hx_dplib_evthandler_register_cb(app_dp_cb, SENSORDPLIB_CB_FUNTYPE_DP);
	sensordplib_tpg_jpegenc_wdma2(jpegenc_cfg
		, jpegenc_addr
		, 1
		, (uint32_t)(gDpCurCfg.jpeg_auto_fill_data+gDpJpgEncSet.frame_no * 4)
		, dplib_rdma_cfg
		, imgIsrCb);

	gDatapathCase = SENSORDPLIB_PATH_TPG_JPEGENC;
	
	return API_SUCC;
}

static int32_t dpBayerEncodeJpegCfg(void)
{
	JPEG_CFG_T jpegenc_cfg = {0};
	HW5x5_CFG_T hw5x5_cfg = {0};
	uint32_t jpegenc_addr = 0;
	SENSORDPLIB_RDMA_CFG_T dplib_rdma_cfg = {0, 0, 0};

	if((gDpJpgEncSet.enc_width % 16 != 0) || (gDpJpgEncSet.enc_height % 16 != 0))
	{
		dbg_printf(DBG_LESS_INFO, "enc_width or enc_height invalid\n");
		return API_ERROR;
	}

	if(gDpJpgEncSet.frame_no >= gDpCurCfg.wdma2_cyclic_buffer_cnt)
	{
		dbg_printf(DBG_LESS_INFO, "frame_no(%d >= %d) invalid\n", gDpJpgEncSet.frame_no, gDpCurCfg.wdma2_cyclic_buffer_cnt);
		return API_ERROR;
	}

	sensordplib_stop_capture();
	
	dbg_printf(DBG_LESS_INFO, "[app_dp_tpg_5x5_encode_jpeg]\r\n");
	
	set5x5Cfg(&hw5x5_cfg);
	
	//setup JPEG Enc block
	hx_drv_jpeg_get_defCfg(&jpegenc_cfg);

	hx_drv_jpeg_get_MemAddrByFrameNo(gDpJpgEncSet.frame_no, (uint32_t)gDpCurCfg.wdma2, &jpegenc_addr);

	jpegenc_cfg.jpeg_path = JPEG_PATH_ENCODER_EN;
	jpegenc_cfg.enc_width = gDpJpgEncSet.enc_width;
	jpegenc_cfg.enc_height = gDpJpgEncSet.enc_height;
	jpegenc_cfg.jpeg_enctype = (JPEG_ENC_TYPE_T)gDpJpgEncSet.jpeg_enctype;
	jpegenc_cfg.jpeg_encqtable = (JPEG_ENC_QTABLE_T)gDpJpgEncSet.jpeg_encqtable;
	
	if(jpegenc_cfg.jpeg_enctype == JPEG_ENC_TYPE_YUV400) // YUV400
	{
		dplib_rdma_cfg.rdma_ch1_startaddr = (uint32_t)gDpCurCfg.wdma3;
	}
	else if(jpegenc_cfg.jpeg_enctype == JPEG_ENC_TYPE_YUV420) // YUV420
	{
		dplib_rdma_cfg.rdma_ch1_startaddr = (uint32_t)gDpCurCfg.wdma3;
		dplib_rdma_cfg.rdma_ch2_startaddr = dplib_rdma_cfg.rdma_ch1_startaddr+(jpegenc_cfg.enc_width*jpegenc_cfg.enc_height);
		dplib_rdma_cfg.rdma_ch3_startaddr = dplib_rdma_cfg.rdma_ch2_startaddr+((jpegenc_cfg.enc_width*jpegenc_cfg.enc_height)>>2);
	}
	else if(jpegenc_cfg.jpeg_enctype == JPEG_ENC_TYPE_YUV422) // YUV422
	{
		dplib_rdma_cfg.rdma_ch1_startaddr = (uint32_t)gDpCurCfg.wdma3;
		dplib_rdma_cfg.rdma_ch2_startaddr = dplib_rdma_cfg.rdma_ch1_startaddr+(jpegenc_cfg.enc_width*jpegenc_cfg.enc_height);
		dplib_rdma_cfg.rdma_ch3_startaddr = dplib_rdma_cfg.rdma_ch2_startaddr+((jpegenc_cfg.enc_width*jpegenc_cfg.enc_height)>>1);
	}

	sensordplib_tpg_hw5x5_jpegenc_wdma2(hw5x5_cfg
		, jpegenc_cfg
		, jpegenc_addr
		, 1
		, (uint32_t)(gDpCurCfg.jpeg_auto_fill_data+gDpJpgEncSet.frame_no * 4)
		, dplib_rdma_cfg
		, imgIsrCb);

	gDatapathCase = SENSORDPLIB_PATH_TPG_JPEGENC;

	return API_SUCC;
}

static int32_t dpJpegCfg(void)
{
	HW5x5_CFG_T hw5x5_cfg;
	JPEG_CFG_T jpeg_cfg;

	set5x5Cfg(&hw5x5_cfg);
	
	setJpegCfg(&jpeg_cfg);

	sensordplib_set_hw5x5_jpeg_wdma2_start_no(hw5x5_cfg
		, jpeg_cfg
		, gDpCurCfg.wdma2_cyclic_buffer_cnt
		, 0
		, imgIsrCb);

	gDatapathCase = SENSORDPLIB_PATH_INP_HW5x5_JPEG;

	gFirstFrameDone = 0;
	
	sensordplib_set_mclkctrl_xsleepctrl_bySCMode();

    return API_SUCC;
}

static int32_t dpRawCfg(void)
{
	sensordplib_set_raw_wdma2_start_no(gSensorCfg.dpCfg.inp_out_width
		, gSensorCfg.dpCfg.inp_out_height
		, gDpCurCfg.wdma2_cyclic_buffer_cnt
		, 0
		, imgIsrCb);

	gDatapathCase = SENSORDPLIB_PATH_INP_WDMA2;

	gFirstFrameDone = 0;

	sensordplib_set_mclkctrl_xsleepctrl_bySCMode();

	return API_SUCC;
}

static int32_t dpJpegRawCfg(void)
{
	HW5x5_CFG_T hw5x5_cfg;
	JPEG_CFG_T jpeg_cfg;

	set5x5Cfg(&hw5x5_cfg);
	
	setJpegCfg(&jpeg_cfg);

	sensordplib_set_int_hw5x5_jpeg_wdma23_start_no(hw5x5_cfg
		, jpeg_cfg
		, gDpCurCfg.wdma2_cyclic_buffer_cnt
		, 0
		, imgIsrCb);

	gDatapathCase = SENSORDPLIB_PATH_INT_INP_HW5X5_JPEG;

	gFirstFrameDone = 0;

	sensordplib_set_mclkctrl_xsleepctrl_bySCMode();

	return API_SUCC;
}

static int32_t dpRawYuvCfg(bool gray8)
{
	HW5x5_CFG_T hw5x5_cfg;

	set5x5Cfg(&hw5x5_cfg);
	if (gray8)
	{
		hw5x5_cfg.hw5x5_path = HW5x5_PATH_THROUGH_DEMOSAIC;
		hw5x5_cfg.demos_color_mode = DEMOS_COLORMODE_YUV400;
	}

	sensordplib_set_hw5x5_wdma3(hw5x5_cfg, imgIsrCb);

	gDatapathCase = SENSORDPLIB_PATH_INP_HW5x5;

	gFirstFrameDone = 0;

	sensordplib_set_mclkctrl_xsleepctrl_bySCMode();

	return API_SUCC;
}

static int32_t dpCdmCfg(void)
{
	HW5x5_CFG_T hw5x5_cfg;
	JPEG_CFG_T jpeg_cfg;
	HW2x2_CFG_T hw2x2_cfg;
	CDM_CFG_T cdm_cfg;

	set2x2Cfg(&hw2x2_cfg);
	
	set5x5Cfg(&hw5x5_cfg);

	setCdmCfg(&cdm_cfg);

	setJpegCfg(&jpeg_cfg);
	
	sensordplib_set_INT1_HWACC_start_no(hw2x2_cfg
		, cdm_cfg
		, hw5x5_cfg
		, jpeg_cfg
		, gDpCurCfg.wdma2_cyclic_buffer_cnt
		, 0
		, imgIsrCb);

	gDatapathCase = SENSORDPLIB_PATH_INT1;

	gFirstFrameDone = 0;

	sensordplib_set_mclkctrl_xsleepctrl_bySCMode();

	return API_SUCC;
}


int32_t HxHalDpGetEncJpgCfg(app_dp_jpg_enc_t* dp_jpg_enc_settings)
{
	dp_jpg_enc_settings->frame_no = 0;
	dp_jpg_enc_settings->enc_width = gSensorCfg.dpCfg.jpeg.enc_width;
	dp_jpg_enc_settings->enc_height = gSensorCfg.dpCfg.jpeg.enc_height;
	dp_jpg_enc_settings->jpeg_enctype = gSensorCfg.dpCfg.jpeg.jpeg_enctype;
	dp_jpg_enc_settings->jpeg_encqtable = gSensorCfg.dpCfg.jpeg.jpeg_encqtable;

	return API_SUCC;
}

int32_t HxHalDpSetEncJpgCfg(app_dp_jpg_enc_t* dp_jpg_enc_settings)
{
	if (dp_jpg_enc_settings == NULL)
		return API_ERROR;

	gDpJpgEncSet = *dp_jpg_enc_settings;

	return API_SUCC;
}

static int32_t wdmaValid(const volatile app_dp_cfg_t *cfg)
{
	if (cfg->wdma1 == 0 && cfg->wdma2 == 0 && cfg->wdma3 == 0)
	{
		dbg_printf(DBG_LESS_INFO, "[DATAPATH] please setup wdma address!\n");
		goto BUFFER_ERROR;
	}

	if (cfg->wdma2 != 0 && (cfg->jpeg_auto_fill_data == 0 || cfg->wdma2_cyclic_buffer_cnt == 0))
	{
		dbg_printf(DBG_LESS_INFO, "[DATAPATH] please setup jepg address!\n");
		goto BUFFER_ERROR;
	}

	return API_SUCC;

BUFFER_ERROR :
	return API_ERROR;
}

static int32_t dpConfigCrop(CropResolution_t *coord, float sensorScale)
{
	int32_t box_centerX, box_centerY;
	int32_t crop_startX, crop_startY, crop_lastX, crop_lastY;
	
	/* calculate crop coord*/
	if (coord != NULL)
	{
		box_centerX = sensorScale * (coord->x1 + coord->x2) / 2.0f;
		box_centerY = sensorScale * (coord->y1 + coord->y2) / 2.0f;

		crop_startX = box_centerX - (gSensorCfg.dpCfg.inp_out_width / 2);
		if (crop_startX < 0) 
			crop_startX = 0;

		crop_lastX = crop_startX + gSensorCfg.dpCfg.inp_out_width - 1;
		if (crop_lastX >= gSensorCfg.dpCfg.sensor_width - 1)
		{
			crop_lastX = gSensorCfg.dpCfg.sensor_width - 1;
			crop_startX = gSensorCfg.dpCfg.sensor_width - gSensorCfg.dpCfg.inp_out_width;
		}

		crop_startY = box_centerY - (gSensorCfg.dpCfg.inp_out_height / 2);
		if (crop_startY < 0) 
			crop_startY = 0;

		crop_lastY = crop_startY + gSensorCfg.dpCfg.inp_out_height - 1;
		if (crop_lastY >= gSensorCfg.dpCfg.sensor_height - 1)
		{
			crop_lastY = gSensorCfg.dpCfg.sensor_height - 1;
			crop_startY = gSensorCfg.dpCfg.sensor_height - gSensorCfg.dpCfg.inp_out_height;
		}

		gSensorCfg.dpCfg.crop.start_x = crop_startX;
		gSensorCfg.dpCfg.crop.start_y = crop_startY;
		gSensorCfg.dpCfg.crop.last_x = crop_lastX;
		gSensorCfg.dpCfg.crop.last_y = crop_lastY;
	}
	else
	{
		gSensorCfg.dpCfg.crop.start_x = 0;
		gSensorCfg.dpCfg.crop.start_y = 0;

		gSensorCfg.dpCfg.crop.last_x =
			MIN(gSensorCfg.dpCfg.sensor_width - 1,
				gSensorCfg.dpCfg.inp_out_width - 1);

		gSensorCfg.dpCfg.crop.last_y =
			MIN(gSensorCfg.dpCfg.sensor_height - 1,
				gSensorCfg.dpCfg.inp_out_height - 1);
	}

	if (SensorMgrSetCfg(gSensorCfg) != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[DP] Sensor manage set cfg error\r\n");
		goto CROP_ERROR;
	}

	return API_SUCC;
CROP_ERROR :
	return API_ERROR;
}

int32_t HxHalDpGetFrame(uint32_t *pRawAddr, uint32_t *pFrameWidth, uint32_t *pFrameHeight,
	uint32_t *pJpgAddr, uint32_t *pJpgSize)
{
	priv_dp_frame_result_t frame_result = {};
	
	if (pRawAddr && pFrameWidth && pFrameHeight)
	{
		*pRawAddr = 0;
		*pFrameWidth = 0;
		*pFrameHeight = 0;
	}

	if (pJpgAddr && pJpgSize)
	{
		*pJpgAddr = 0;
		*pJpgSize = 0;
	}

	if (checkFrameReady(&frame_result) != API_SUCC)
	{
		return API_ERROR;
	}

	if (pRawAddr && pFrameWidth && pFrameHeight)
	{
		*pRawAddr = frame_result.raw_address;
		*pFrameWidth = frame_result.frame_width;
		*pFrameHeight = frame_result.frame_height;
	}

	if (pJpgAddr && pJpgSize)
	{
		*pJpgAddr = frame_result.jpeg_address;
		*pJpgSize = frame_result.jpeg_size;
	}

	return API_SUCC;
}

int32_t HxHalDpActivePath(void)
{
	sensordplib_stop_capture();
	sensordplib_start_swreset();
	sensordplib_stop_swreset_WoSensorCtrl();

	sensordplib_set_xDMA_baseaddrbyapp((uint32_t)gDpCurCfg.wdma1, (uint32_t)gDpCurCfg.wdma2, (uint32_t)gDpCurCfg.wdma3);
	sensordplib_set_jpegfilesize_addrbyapp((uint32_t)gDpCurCfg.jpeg_auto_fill_data);

	/* Get hw sensor setting*/
	if (SensorMgrGetCfg(&gSensorCfg) != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[DP] Sensor manage get cfg error\r\n");
		return API_ERROR;
	}

	if (getSensorCfg() != API_SUCC)
		return API_ERROR;

	sensordplib_set_sensorctrl_inp_wi_crop_bin(gDpCurCfg.sensor_type, gDpCurCfg.stream_type,
			gDpCurCfg.sensor_width, gDpCurCfg.sensor_height, gDpCurCfg.inp_subsample_type, gDpCurCfg.crop, gDpCurCfg.inp_bin);

	resetErrHandle();

	return API_SUCC;
}

int32_t HxHalDpSelectPath(DpPath_e path)
{
	if (path < DP_JPEG || path >= DP_TYPE_MAX)
		return API_ERROR;
	gDpPath = path;
	return API_SUCC;
}

int32_t HxHalDpSetPath(DpPath_e path)
{
	if (HxHalDpSelectPath(path) != API_SUCC)
		return API_ERROR;

	switch (path)
	{
		case DP_JPEG:
			return dpJpegCfg();
		case DP_ENC_JPEG:
			return dpEncodeJpegCfg();
		case DP_BAYER_ENC_JPEG:
			return dpBayerEncodeJpegCfg();
		case DP_RAW:
			return dpRawCfg();
		case DP_JPEG_RAW:
			return dpJpegRawCfg();
		case DP_RAW_YUV:
			return dpRawYuvCfg(false);
		case DP_RAW_GRAY8:
			return dpRawYuvCfg(true);
		case DP_CDM:
			return dpCdmCfg();
		default:
			return API_ERROR;
	}

	return API_ERROR;
}

int32_t HxHalDpCaptureFrame(void)
{
	static volatile DpPath_e curDp = DP_TYPE_MAX;
		
	if (gFirstFrameDone == 0 || curDp != gDpPath)
	{ 
		sensordplib_stop_capture();
		
		if (HxHalDpSetPath(gDpPath) != API_SUCC)
		{
			dbg_printf(DBG_LESS_INFO, "[DP] Set Dp Path Fail\r\n");
			return API_ERROR;
		}

		curDp = gDpPath;
	}

	if (gFirstFrameDone == 0)
	{
		sensordplib_set_sensorctrl_start();
	}
	else
	{
		sensordplib_retrigger_capture();
	}
	
	return API_SUCC;
}

int32_t HxHalDpInit(app_dp_cfg_t* cfg)
{
	if (wdmaValid(cfg) != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[DP] WDMA Valid Fail\r\n");
		goto DP_FAIL;
	}
	
	gDpCurCfg.wdma1 = cfg->wdma1;
	gDpCurCfg.wdma2 = cfg->wdma2;
	gDpCurCfg.wdma3 = cfg->wdma3;
	gDpCurCfg.jpeg_auto_fill_data = cfg->jpeg_auto_fill_data;
	gDpCurCfg.wdma2_cyclic_buffer_cnt = cfg->wdma2_cyclic_buffer_cnt;

	if (HxHalDpActivePath() != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[DP] DataPath Set Inp Fail\r\n");
		goto DP_FAIL;
	}

	return API_SUCC;
	
DP_FAIL :
	return API_ERROR;
}

int32_t HxHalDpGetCfg(app_dp_cfg_t* cfg)
{
	if (cfg == NULL)
		return API_ERROR;

	memcpy(cfg, &gDpCurCfg, sizeof(app_dp_cfg_t));
	return API_SUCC;
}

int32_t HxHalDpSetCfg(const app_dp_cfg_t* cfg)
{
	if (cfg == NULL)
		return API_ERROR;

	gDpCurCfg = *cfg;

	return API_SUCC;
}

int32_t HxHalDpGetCaptureCfg(app_dp_cap_t* cfg)
{
	if (cfg == NULL)
		return API_ERROR;

	memcpy(cfg, &gDpCapSet, sizeof(app_dp_cap_t));
	return API_SUCC;
}

int32_t HxHalDpSetCaptureCfg(const app_dp_cap_t* cfg)
{
	if (cfg == NULL)
		return API_ERROR;

	gDpCapSet = *cfg;

	return API_SUCC;
}

int32_t HxHalDpSetResMode(ResolutionMode_e mode, CropResolution_t *coord)
{
	float sensorScale = 0;

	sensorScale = (float)gSensorCfg.resolutionMode / mode;

	if (SensorMgrSetResMode(mode) != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[DP] Sensor resolution set mode error\r\n");
		goto SET_ERROR;
	}

	/* Get hw sensor setting*/
	if (SensorMgrGetCfg(&gSensorCfg) != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[DP] Sensor manage get cfg error\r\n");
		goto SET_ERROR;
	}

	if (dpConfigCrop(coord, sensorScale) != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[DP] Cal Crop region error\r\n");
		goto SET_ERROR;
	}

	if (HxHalDpActivePath() != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[DP] DataPath Set Inp Fail\r\n");
		goto SET_ERROR;
	}
	
	return API_SUCC;

SET_ERROR :
	return API_ERROR;
}