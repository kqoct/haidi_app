#include "string.h"
#include "hm1092.h"
#include "hm1092cfg.h"

#include "hx_drv_scu_export.h"
#include "hx_drv_hxautoi2c_mst.h"


#include "SensorHandle.h"
#include "SensorCommon.h"

#include "app_mipi.h"
#include "WE2_debug.h"

#define HM1092_TABLE_APPLY(step, table) \
		SensorApplyRegTable("HM1092", (step), (table), HX_CIS_SIZE_N(table, HX_CIS_SensorSetting_t))

static int32_t setSensorReg(const uint16_t reg, uint8_t val);
static int32_t getSensorReg(const uint16_t reg, uint8_t *val);
static int32_t getSensorCfg(AppSensorCfg_t *cfg);
static int32_t setSensorCfg(const AppSensorCfg_t cfg);
static int32_t setResolutionMode(const ResolutionMode_e mode);
static int32_t sensorInit(void);
static int32_t sensorDeinit(void);
static int32_t streamOn(void);
static int32_t streamOff(void);
static int32_t strobeOn(void);
static int32_t strobeOff(void);
static int32_t autoI2cOn(void);
static int32_t pathThruOn(void);
static int32_t pathThruOff(void);
static void initAppCfg(void);
static int32_t dummySetFun(uint8_t targetContext);
static int32_t dummyGetFun(void);
static AppSensorCfg_t hm1092Cfg __attribute__((section(".sensor_init_bypass"), aligned(32)));

static HX_CIS_SensorSetting_t initTable[] = 
{
	#include "hm1092sensortable.i" 
};

static HX_CIS_SensorSetting_t fullTable[] = 
{
	#include "hm1092fullsetting.i" 
};

static HX_CIS_SensorSetting_t bin2Table[] = 
{
	#include "hm1092bin2setting.i" 
};

static HX_CIS_SensorSetting_t streamOnTable[] = 
{
	{HX_CIS_I2C_Action_W, 0x0100, 0x01},
};

static HX_CIS_SensorSetting_t streamOffTable[] =
{
	{HX_CIS_I2C_Action_W, 0x0100, 0x00},
};

static HX_CIS_SensorSetting_t strobeOffTable[] =
{
	{HX_CIS_I2C_Action_W, 0x50F2, 0x00},
	{HX_CIS_I2C_Action_W, 0x0104, 0x1},
};

static HX_CIS_SensorSetting_t strobeOnTable[] =
{
	{HX_CIS_I2C_Action_W, 0x50F2, 0x33},
	{HX_CIS_I2C_Action_W, 0x0104, 0x1},
};

static HX_CIS_SensorSetting_t mirrorSetting[] = 
{
	{HX_CIS_I2C_Action_W, 0x0101, CIS_MIRROR_SETTING},
	{HX_CIS_I2C_Action_W, 0x0104, 0x1},
};

const SensorHandle_t Sensor1092 = {
	.Init		= sensorInit,
	.DeInit		= sensorDeinit,
	.StreamOn	= streamOn,
	.StreamOff	= streamOff,
	.StrobeOn	= strobeOn,
	.StrobeOff	= strobeOff,
	.AutoI2cOn	= autoI2cOn,
	.PathThruOn	= pathThruOn,
	.PathThruOff= pathThruOff,
	.SetReg		= setSensorReg,
	.GetReg		= getSensorReg,
	.GetCfg		= getSensorCfg,
	.SetCfg		= setSensorCfg,
	.ResolutionMode	= setResolutionMode,
	.SetContext	= dummySetFun,
	.GetContext	= dummyGetFun,
};

const SensorHandle_t *GetHm1092Handle(void)
{
	return &Sensor1092;
}

static void initAppCfg(void)
{
	hm1092Cfg.sensorType = SENSOR_TYPE_HM1092;
	hm1092Cfg.interface = MIPI;
	hm1092Cfg.resolutionMode = RESOLUTION_BIN2;

	/* Init sensor parameter */
	hm1092Cfg.dpCfg.sensor_id = 0;
	hm1092Cfg.dpCfg.rev_id = 0;
	hm1092Cfg.dpCfg.sensor_width = SENCTRL_SENSOR_WIDTH;
	hm1092Cfg.dpCfg.sensor_height = SENCTRL_SENSOR_HEIGHT;
	hm1092Cfg.dpCfg.inp_out_width = DP_INP_OUT_WIDTH;
	hm1092Cfg.dpCfg.inp_out_height = DP_INP_OUT_HEIGHT;
	hm1092Cfg.dpCfg.init_type = CISDP_INIT_TYPE;
	hm1092Cfg.dpCfg.mclk_div = CISDP_SENSORCTRL_MCLK_DIV;
	hm1092Cfg.dpCfg.sclk_utg = SCLK_UTG;
	hm1092Cfg.dpCfg.h_fporch = RX_LBUF_INSERT_H_FPORCH;
	hm1092Cfg.dpCfg.sensor_type = SENCTRL_SENSOR_TYPE;
	hm1092Cfg.dpCfg.stream_type = SENCTRL_STREAM_TYPE;
	hm1092Cfg.dpCfg.stream_type_aos = SENCTRL_STREAM_TYPE_AOS;
	hm1092Cfg.dpCfg.stream_type_nonaos = SENCTRL_STREAM_TYPE_NONAOS;
	hm1092Cfg.dpCfg.inp_subsample_type = DP_INP_SUBSAMPLE;
	hm1092Cfg.dpCfg.xshutdown_pin = CISDP_CIS_XHSUTDOWN_PIN;
	hm1092Cfg.dpCfg.inp_bin = DP_INP_BINNING;
	hm1092Cfg.dpCfg.crop.start_x = DP_INP_CROP_START_X;
	hm1092Cfg.dpCfg.crop.start_y = DP_INP_CROP_START_Y;
	if (DP_INP_CROP_WIDTH >= 1)
		hm1092Cfg.dpCfg.crop.last_x = DP_INP_CROP_WIDTH - 1;
	else
		hm1092Cfg.dpCfg.crop.last_x = 0;

	if (DP_INP_CROP_HEIGHT >= 1)
		hm1092Cfg.dpCfg.crop.last_y = DP_INP_CROP_HEIGHT - 1;
	else
		hm1092Cfg.dpCfg.crop.last_y = 0;

	hm1092Cfg.dpCfg.hw22.hw2x2_path = DP_HW2X2_PATH;
	hm1092Cfg.dpCfg.hw22.hw_22_process_mode = DP_HW2X2_PROCESS_MODE;	/**< HW2x2 Subsample Mode*/
	hm1092Cfg.dpCfg.hw22.hw_22_mono_round_mode = DP_HW2X2_ROUND_MODE;	/**< HW2x2 Rounding Mode*/
	hm1092Cfg.dpCfg.hw22.hw_22_crop_stx = DP_HW2X2_CROP_START_X;		/**< HW2x2 ROI Start X Position*/
	hm1092Cfg.dpCfg.hw22.hw_22_crop_sty = DP_HW2X2_CROP_START_Y;		/**< HW2x2 ROI Start Y Position*/
	hm1092Cfg.dpCfg.hw22.hw_22_in_width = DP_HW2X2_CROP_WIDTH;			/**< HW2x2 ROI Width*/
	hm1092Cfg.dpCfg.hw22.hw_22_in_height = DP_HW2X2_CROP_HEIGHT;		/**< HW2x2 ROI Height*/

	hm1092Cfg.dpCfg.hw55.hw5x5_path = DP_HW5X5_PATH;
	hm1092Cfg.dpCfg.hw55.demos_color_mode = DP_HW5X5_DEMOS_COLORMODE;
	hm1092Cfg.dpCfg.hw55.demos_pattern_mode = DP_HW5X5_DEMOS_PATTERN;
	hm1092Cfg.dpCfg.hw55.demos_bndmode = DP_HW5X5_DEMOS_BNDMODE;
	hm1092Cfg.dpCfg.hw55.hw55_crop_stx = DP_HW5X5_CROP_START_X;
	hm1092Cfg.dpCfg.hw55.hw55_crop_sty = DP_HW5X5_CROP_START_Y;
	hm1092Cfg.dpCfg.hw55.hw55_in_width = DP_HW5X5_CROP_WIDTH;
	hm1092Cfg.dpCfg.hw55.hw55_in_height = DP_HW5X5_CROP_HEIGHT;

	hm1092Cfg.dpCfg.jpeg.jpeg_path = JPEG_PATH_ENCODER_EN;
	hm1092Cfg.dpCfg.jpeg.enc_width = DP_JPEG_ENC_WIDTH;
	hm1092Cfg.dpCfg.jpeg.enc_height = DP_JPEG_ENC_HEIGHT;
	hm1092Cfg.dpCfg.jpeg.jpeg_enctype = DP_JPEG_ENCTYPE;
	hm1092Cfg.dpCfg.jpeg.jpeg_encqtable = DP_JPEG_ENCQTABLE;

	hm1092Cfg.dpCfg.cdm.cdm_enable = DP_CDM_ENABLE;					/*!< CDM enable */
	hm1092Cfg.dpCfg.cdm.init_map_flag = DP_CDM_INIT_MAP_FLAG;		/*!< CDM initial map flag */
	hm1092Cfg.dpCfg.cdm.cpu_activeflag = DP_CDM_CPU_ACTIVEFLAG;		/*!< CDM cpu active flag */
	hm1092Cfg.dpCfg.cdm.meta_dump = DP_CDM_META_DUMP;				/*!< CDM meta data dump enable or disable */
	hm1092Cfg.dpCfg.cdm.ht_packing = DP_CDM_HT_PACKING;				/*!< CDM meta data dump packing or unpacking */
	hm1092Cfg.dpCfg.cdm.cdm_min_allow_dis = DP_CDM_MIN_ALLOW_DIS;	/*!< CDM algorithm minimum allowed distance between pixel and threshold setting*/
	hm1092Cfg.dpCfg.cdm.cdm_tolerance = DP_CDM_TOLERANCE;			/*!< CDM algorithm tolerance setting*/
	hm1092Cfg.dpCfg.cdm.cdm_reactance = DP_CDM_REACTANCE;			/*!< CDM algorithm reactance setting*/
	hm1092Cfg.dpCfg.cdm.cdm_relaxation = DP_CDM_RELAXATION;			/*!< CDM algorithm relaxation setting*/
	hm1092Cfg.dpCfg.cdm.cdm_eros_th = DP_CDM_EROS_TH;				/*!< CDM algorithm erosion threshold setting*/
	hm1092Cfg.dpCfg.cdm.cdm_num_ht_th = DP_CDM_NUM_HT_TH;			/*!< CDM algorithm number of hot pixels threshold setting*/
	hm1092Cfg.dpCfg.cdm.cdm_num_ht_vect_th_x = DP_CDM_NUM_HT_VECT_TH_X;			/*!< CDM algorithm threshold for number of hot-pixels in each bin of the x-projection vector setting*/
	hm1092Cfg.dpCfg.cdm.cdm_num_ht_vect_th_y = DP_CDM_NUM_HT_VECT_TH_Y;			/*!< CDM algorithm threshold for number of hot-pixels in each bin of the y-projection vector setting*/
	hm1092Cfg.dpCfg.cdm.cdm_num_cons_ht_bin_th_x = DP_CDM_NUM_CONS_HT_BIN_TH_X;	/*!< CDM algorithm threshold for number of consecutive hot bins of the x-projection vector setting*/
	hm1092Cfg.dpCfg.cdm.cdm_num_cons_ht_bin_th_y = DP_CDM_NUM_CONS_HT_BIN_TH_Y;	/*!< CDM algorithm threshold for number of consecutive hot bins of the y-projection vector setting*/
	hm1092Cfg.dpCfg.cdm.cdm_crop_stx = DP_CDM_IN_START_X;	/*!< CDM input ROI start x position*/
	hm1092Cfg.dpCfg.cdm.cdm_crop_sty = DP_CDM_IN_START_Y;	/*!< CDM input ROI start y position*/
	hm1092Cfg.dpCfg.cdm.cdm_in_width = DP_CDM_IN_WIDTH;		/*!< CDM input ROI width*/
	hm1092Cfg.dpCfg.cdm.cdm_in_height = DP_CDM_IN_HEIGHT;	/*!< CDM input ROI height*/

}

static int32_t sensorInit(void)
{
	dbg_printf(DBG_LESS_INFO, "CIS HM1092 INIT \r\n");

	/*
	* common CIS init
	*/
	initAppCfg();

	hx_drv_cis_set_slaveID(CIS_I2C_ID);

	if (HM1092_TABLE_APPLY("StreamOff", streamOffTable) != SENSOR_OK)
		goto INIT_ERROR;


	if (HM1092_TABLE_APPLY("Init Stream", initTable) != SENSOR_OK)
		goto INIT_ERROR;


	if (HM1092_TABLE_APPLY("Init Mirror", mirrorSetting) != SENSOR_OK)
		goto INIT_ERROR;

	return SENSOR_OK;

INIT_ERROR :
	return SENSOR_ERROR;
}

static int32_t sensorDeinit(void)
{
	return  hx_drv_cis_xshutdown_low() ? SENSOR_ERROR : SENSOR_OK;
}

static int32_t streamOn(void)
{
	/*
	 * Default Stream On
	 */
	int32_t ret;
	app_mipi_rx_config_t cfg = {};
	cfg.mipi_lnno = SENDPLIB_MIPIRX_LANE_NB;
	cfg.pixel_dpp = RAW_FORMAT;
	app_mipi_set_csirx_enable(&cfg); 

	hx_drv_cis_set_slaveID(CIS_I2C_ID);
	
	ret = HM1092_TABLE_APPLY("Stream On", streamOnTable);

	return ret;
}

static int32_t streamOff(void)
{
	int32_t ret;

	hx_drv_cis_set_slaveID(CIS_I2C_ID);

	/*
	* Default Stream Off
	*/
	
	ret = HM1092_TABLE_APPLY("Stream Off", streamOffTable);


	app_mipi_set_csirx_disable();

	return ret;
}

static int32_t setSensorReg(const uint16_t reg, uint8_t val)
{
	int32_t ret;

	hx_drv_cis_set_slaveID(CIS_I2C_ID);

	if ((ret = hx_drv_cis_set_reg(reg, val, 1)) != HX_CIS_NO_ERROR)
	{
		dbg_printf(DBG_LESS_INFO, "CIS Set Reg(0x%x) Failed!\n",reg);
	}

	return ret;
}

static int32_t getSensorReg(const uint16_t reg, uint8_t *val)
{
	int32_t ret;

	hx_drv_cis_set_slaveID(CIS_I2C_ID);

	if ((ret = hx_drv_cis_get_reg(reg, val)) != HX_CIS_NO_ERROR) 
	{
		dbg_printf(DBG_LESS_INFO, "CIS Get Reg(0x%x) Failed!\n",reg);
	}

	return ret;
}

static int32_t getSensorCfg(AppSensorCfg_t *cfg)
{
	memcpy(cfg, &hm1092Cfg, sizeof(AppSensorCfg_t));

	return SENSOR_OK;
}

static int32_t setSensorCfg(const AppSensorCfg_t cfg)
{
	memcpy(&hm1092Cfg, &cfg , sizeof(AppSensorCfg_t));

	return SENSOR_OK;
}

/*
 * Only the Full/Bin2 register table switch over I2C. Datapath rewiring
 * (xDMA/crop/etc.) is no longer this module's job -- it lives in the
 * external datapath module now, called independently by the application.
 */
static int32_t setResolutionMode(const ResolutionMode_e mode)
{
	hx_drv_cis_set_slaveID(CIS_I2C_ID);

	streamOff();

	switch (mode)
	{
		case RESOLUTION_FULL:
			if (HM1092_TABLE_APPLY("Full Resolution", fullTable) == SENSOR_OK)
			{
				hm1092Cfg.resolutionMode = RESOLUTION_FULL;
				hm1092Cfg.dpCfg.sensor_width = SENSOR_FULL_RESOLUTION_WIDTH;
				hm1092Cfg.dpCfg.sensor_height = SENSOR_FULL_RESOLUTION_HEIGHT;
			}
			break;
		case RESOLUTION_BIN2:
			if (HM1092_TABLE_APPLY("Bin2 Resolution", bin2Table) == SENSOR_OK)
			{
				hm1092Cfg.resolutionMode = RESOLUTION_BIN2;
				hm1092Cfg.dpCfg.sensor_width = SENCTRL_SENSOR_WIDTH;
				hm1092Cfg.dpCfg.sensor_height = SENCTRL_SENSOR_HEIGHT;
			}
			break;
		default:
			dbg_printf(DBG_LESS_INFO, "Not support this inp mode\r\n");
			return SENSOR_ERROR;
	}

	streamOn();

	return SENSOR_OK;
}

static int32_t strobeOn(void)
{
	hx_drv_cis_set_slaveID(CIS_I2C_ID);

	return HM1092_TABLE_APPLY("Strobe On", strobeOnTable);
}

static int32_t strobeOff(void)
{
	hx_drv_cis_set_slaveID(CIS_I2C_ID);
	
	return HM1092_TABLE_APPLY("Strobe Off", strobeOffTable);
}

static int32_t autoI2cOn(void)
{
	HXAUTOI2CHC_STATIC_CFG_T scfg;
	HXAUTOI2CHC_INT_CFG_T icfg;
	HXAUTOI2CHC_CMD_CFG_T trig_cfg;
	HXAUTOI2CHC_CMD_CFG_T stop_cfg;

	scfg.slaveid = CIS_I2C_ID;

	scfg.clkdiv = HXAUTOI2C_SCL_CLK_DIV_60;

#if (CIS_ENABLE_MIPI_INF != 0x00)
		scfg.cmdtype = HXAUTOI2CHC_CMD_TRIG_STOP;
#else
		scfg.cmdtype = HXAUTOI2CHC_CMD_TRIG;
#endif

	scfg.trig_ctrl_sw = HXAUTOI2CHC_CMD_CTRL_BY_HW;
	scfg.stop_ctrl_sw = HXAUTOI2CHC_CMD_CTRL_BY_HW;

	icfg.trig_int_loc = HXAUTOI2CHC_INT_LOC_AFT_CMD1;
	icfg.stop_int_loc = HXAUTOI2CHC_INT_LOC_AFT_CMD1;
	icfg.trig_delay = 0;
	icfg.stop_delay = 1680;// delay for MCLK extends, 24 = 1us

	trig_cfg.cmd_num = HXAUTOI2CHC_CMD_NUM_1;
	trig_cfg.cmd1_byte_num = HXAUTOI2CHC_BYTE_NUM_3;
	trig_cfg.cmd2_byte_num = HXAUTOI2CHC_BYTE_NUM_3;
	trig_cfg.cmd3_byte_num = HXAUTOI2CHC_BYTE_NUM_3;
	trig_cfg.cmd4_byte_num = HXAUTOI2CHC_BYTE_NUM_3;

	trig_cfg.delay01 = 20000; //866us

	trig_cfg.delay12 = 0x100;
	trig_cfg.delay23 = 0x100;
	trig_cfg.delay34 = 0x100;

	stop_cfg.cmd_num = HXAUTOI2CHC_CMD_NUM_1;
	stop_cfg.cmd1_byte_num = HXAUTOI2CHC_BYTE_NUM_3;
	stop_cfg.cmd2_byte_num = HXAUTOI2CHC_BYTE_NUM_3;
	stop_cfg.cmd3_byte_num = HXAUTOI2CHC_BYTE_NUM_3;
	stop_cfg.cmd4_byte_num = HXAUTOI2CHC_BYTE_NUM_3;
	stop_cfg.delay01 = 0;
	stop_cfg.delay12 = 0x100;
	stop_cfg.delay23 = 0x100;
	stop_cfg.delay34 = 0x100;

	sensordplib_autoi2c_cfg(scfg, icfg, trig_cfg, stop_cfg);

	HXAUTOI2CHC_CMD_T trig_cmd1, trig_cmd2, trig_cmd3, trig_cmd4;

	trig_cmd1.byte1 = (streamOnTable[0].RegAddree >> 8 & 0xFF);
	trig_cmd1.byte2 = (streamOnTable[0].RegAddree & 0xFF);
	trig_cmd1.byte3 = streamOnTable[0].Value;
	trig_cmd1.byte4 = 0x00;

	trig_cmd2.byte1 = trig_cmd2.byte2 = trig_cmd2.byte3 = trig_cmd2.byte4 = 0x11;
	trig_cmd3.byte1 = trig_cmd3.byte2 = trig_cmd3.byte3 = trig_cmd3.byte4 = 0x22;
	trig_cmd4.byte1 = trig_cmd4.byte2 = trig_cmd4.byte3 = trig_cmd4.byte4 = 0x33;

	sensordplib_autoi2c_trigcmd(trig_cmd1, trig_cmd2, trig_cmd3, trig_cmd4);

	HXAUTOI2CHC_CMD_T stop_cmd1, stop_cmd2, stop_cmd3, stop_cmd4;

	stop_cmd1.byte1 = (streamOffTable[0].RegAddree >> 8 & 0xFF);
	stop_cmd1.byte2 = (streamOffTable[0].RegAddree & 0xFF);
	stop_cmd1.byte3 = streamOffTable[0].Value;
	stop_cmd1.byte4 = 0x00;

	stop_cmd2.byte1 = stop_cmd2.byte2 = stop_cmd2.byte3 = stop_cmd2.byte4 = 0x11;
	stop_cmd3.byte1 = stop_cmd3.byte2 = stop_cmd3.byte3 = stop_cmd3.byte4 = 0x22;
	stop_cmd4.byte1 = stop_cmd4.byte2 = stop_cmd4.byte3 = stop_cmd4.byte4 = 0x33;

	sensordplib_autoi2c_stopcmd(stop_cmd1, stop_cmd2, stop_cmd3, stop_cmd4);

	return SENSOR_OK;
}


/* Bypass/MIPI-TX passthrough is unused. Keep the ops slot, drop the CSI-TX path. */
static int32_t pathThruOn(void)
{
	app_mipi_passthrough_config_t cfg = {};

	app_mipi_change_to_pll();
	/*mipi passthru config for hm2170*/
	cfg.bitrate_1lane = SENSOR_MCLK;
	cfg.mipi_lnno = SENDPLIB_MIPIRX_LANE_NB;
	cfg.pixel_dpp = RAW_FORMAT;
	cfg.line_length = SENCTRL_SENSOR_WIDTH;
	cfg.frame_length = SENCTRL_SENSOR_HEIGHT;
	cfg.continuousout = true;
	cfg.deskew_en = false;
	app_mipi_passthrough_init(&cfg);

	return SENSOR_OK;
}

static int32_t pathThruOff(void)
{
	app_mipi_set_paththrough_off();

	return SENSOR_OK;
}

static int32_t dummySetFun(uint8_t targetContext)
{
	xprintf("HM1092 no support Context Set\n");
	return SENSOR_ERROR;
}

static int32_t dummyGetFun(void)
{
	xprintf("HM1092 no support Context Get\n");
	return SENSOR_ERROR;
}
