#include "string.h"
#include "hm0360.h"
#include "hm0360cfg.h"

#include "hx_drv_scu_export.h"
#include "hx_drv_hxautoi2c_mst.h"

#include "SensorHandle.h"
#include "SensorCommon.h"

#include "app_mipi.h"
#include "WE2_debug.h"

#define HM0360_TABLE_APPLY(step, table) \
		SensorApplyRegTable("HM0360", (step), (table), HX_CIS_SIZE_N(table, HX_CIS_SensorSetting_t))

static int32_t getAEParam(uint8_t *ag, float *dg, uint16_t *intg);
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
static int32_t dummyFunc(void);
static void initAppCfg(void);
static int32_t setSensorContext(uint8_t targetContext);
static int32_t getSensorContext(void);

static AppSensorCfg_t hm0360Cfg __attribute__((section(".sensor_init_bypass"), aligned(32)));

static HX_CIS_SensorSetting_t initTable[] = 
{
	#include "hm0360sensortable.i" 
};

static HX_CIS_SensorSetting_t streamOnTable[] = 
{
	{HX_CIS_I2C_Action_W, 0x0100, 0x02},
};

static HX_CIS_SensorSetting_t streamOffTable[] =
{
	{HX_CIS_I2C_Action_W, 0x0100, 0x00},
};

static HX_CIS_SensorSetting_t strobeOnTable[] =
{
	{HX_CIS_I2C_Action_W, 0x3080, 0x03},
};

static HX_CIS_SensorSetting_t strobeOffTable[] =
{
	{HX_CIS_I2C_Action_W, 0x3080, 0x00},
};

static HX_CIS_SensorSetting_t mirrorSetting[] =
{
	{HX_CIS_I2C_Action_W, 0x0101, CIS_MIRROR_SETTING},
};

static HX_CIS_SensorSetting_t aosOn[] =
{
	{HX_CIS_I2C_Action_W, 0x0100, 0x02},
};

static HX_CIS_SensorSetting_t contextB[] =
{
	{HX_CIS_I2C_Action_W, 0x0100, 0x00},
	{HX_CIS_I2C_Action_S, 0x0005, 0x00},
	{HX_CIS_I2C_Action_W, 0x3024, 0x01},
	{HX_CIS_I2C_Action_W, 0x0104, 0x01},
	{HX_CIS_I2C_Action_W, 0x0100, 0x02},
	{HX_CIS_I2C_Action_S, 0x0005, 0x00},
};


static HX_CIS_SensorSetting_t contextA[] =
{
	{HX_CIS_I2C_Action_W, 0x0100, 0x00},
	{HX_CIS_I2C_Action_S, 0x0005, 0x00},
	{HX_CIS_I2C_Action_W, 0x3024, 0x00},
	{HX_CIS_I2C_Action_W, 0x0104, 0x01},
	{HX_CIS_I2C_Action_W, 0x0100, 0x02},
	{HX_CIS_I2C_Action_S, 0x0005, 0x00},
};

const SensorHandle_t Sensor0360 = 
{
	.Init			= sensorInit,
	.DeInit			= sensorDeinit,
	.StreamOn		= streamOn,
	.StreamOff		= streamOff,
	.StrobeOn		= strobeOn,
	.StrobeOff		= strobeOff,
	.AutoI2cOn		= dummyFunc,
	.PathThruOn		= dummyFunc,
	.PathThruOff	= dummyFunc,
	.SetReg			= setSensorReg,
	.GetReg			= getSensorReg,
	.GetCfg			= getSensorCfg,
	.SetCfg			= setSensorCfg,
	.ResolutionMode	= setResolutionMode,
	.GetAEParam 	= getAEParam,
	.SetContext		= setSensorContext,
	.GetContext		= getSensorContext,
};

const SensorHandle_t *GetHm0360Handle(void)
{
	return &Sensor0360;
}

static void initAppCfg(void)
{
	hm0360Cfg.sensorType = SENSOR_TYPE_HM0360;
	hm0360Cfg.interface = DVP;
	hm0360Cfg.resolutionMode = RESOLUTION_BIN2;

	/* Init sensor parameter */
	hm0360Cfg.dpCfg.sensor_id = 0;
	hm0360Cfg.dpCfg.rev_id = 0;
	hm0360Cfg.dpCfg.sensor_width = SENCTRL_SENSOR_WIDTH;
	hm0360Cfg.dpCfg.sensor_height = SENCTRL_SENSOR_HEIGHT;
	hm0360Cfg.dpCfg.inp_out_width = DP_INP_OUT_WIDTH;
	hm0360Cfg.dpCfg.inp_out_height = DP_INP_OUT_HEIGHT;
	hm0360Cfg.dpCfg.init_type = CISDP_INIT_TYPE;
	hm0360Cfg.dpCfg.mclk_div = CISDP_SENSORCTRL_MCLK_DIV;
	hm0360Cfg.dpCfg.sclk_utg = SCLK_UTG;
	hm0360Cfg.dpCfg.h_fporch = RX_LBUF_INSERT_H_FPORCH;
	hm0360Cfg.dpCfg.sensor_type = SENCTRL_SENSOR_TYPE;
	hm0360Cfg.dpCfg.stream_type = SENCTRL_STREAM_TYPE;
	hm0360Cfg.dpCfg.stream_type_aos = SENCTRL_STREAM_TYPE_AOS;
	hm0360Cfg.dpCfg.stream_type_nonaos = SENCTRL_STREAM_TYPE_NONAOS;
	hm0360Cfg.dpCfg.inp_subsample_type = DP_INP_SUBSAMPLE;
	hm0360Cfg.dpCfg.xshutdown_pin = CISDP_CIS_XHSUTDOWN_PIN;
	hm0360Cfg.dpCfg.inp_bin = DP_INP_BINNING;
	hm0360Cfg.dpCfg.crop.start_x = DP_INP_CROP_START_X;
	hm0360Cfg.dpCfg.crop.start_y = DP_INP_CROP_START_Y;
	if (DP_INP_CROP_WIDTH >= 1)
		hm0360Cfg.dpCfg.crop.last_x = DP_INP_CROP_WIDTH - 1;
	else
		hm0360Cfg.dpCfg.crop.last_x = 0;

	if (DP_INP_CROP_HEIGHT >= 1)
		hm0360Cfg.dpCfg.crop.last_y = DP_INP_CROP_HEIGHT - 1;
	else
		hm0360Cfg.dpCfg.crop.last_y = 0;
	
	hm0360Cfg.dpCfg.hw22.hw2x2_path = DP_HW2X2_PATH;
	hm0360Cfg.dpCfg.hw22.hw_22_process_mode = DP_HW2X2_PROCESS_MODE;	/**< HW2x2 Subsample Mode*/
	hm0360Cfg.dpCfg.hw22.hw_22_mono_round_mode = DP_HW2X2_ROUND_MODE;	/**< HW2x2 Rounding Mode*/
	hm0360Cfg.dpCfg.hw22.hw_22_crop_stx = DP_HW2X2_CROP_START_X;		/**< HW2x2 ROI Start X Position*/
	hm0360Cfg.dpCfg.hw22.hw_22_crop_sty = DP_HW2X2_CROP_START_Y;		/**< HW2x2 ROI Start Y Position*/
	hm0360Cfg.dpCfg.hw22.hw_22_in_width = DP_HW2X2_CROP_WIDTH;			/**< HW2x2 ROI Width*/
	hm0360Cfg.dpCfg.hw22.hw_22_in_height = DP_HW2X2_CROP_HEIGHT;		/**< HW2x2 ROI Height*/

	hm0360Cfg.dpCfg.hw55.hw5x5_path = DP_HW5X5_PATH;
	hm0360Cfg.dpCfg.hw55.demos_color_mode = DP_HW5X5_DEMOS_COLORMODE;
	hm0360Cfg.dpCfg.hw55.demos_pattern_mode = DP_HW5X5_DEMOS_PATTERN;
	hm0360Cfg.dpCfg.hw55.demos_bndmode = DP_HW5X5_DEMOS_BNDMODE;
	hm0360Cfg.dpCfg.hw55.hw55_crop_stx = DP_HW5X5_CROP_START_X;
	hm0360Cfg.dpCfg.hw55.hw55_crop_sty = DP_HW5X5_CROP_START_Y;
	hm0360Cfg.dpCfg.hw55.hw55_in_width = DP_HW5X5_CROP_WIDTH;
	hm0360Cfg.dpCfg.hw55.hw55_in_height = DP_HW5X5_CROP_HEIGHT;

	hm0360Cfg.dpCfg.jpeg.jpeg_path = JPEG_PATH_ENCODER_EN;
	hm0360Cfg.dpCfg.jpeg.enc_width = DP_JPEG_ENC_WIDTH;
	hm0360Cfg.dpCfg.jpeg.enc_height = DP_JPEG_ENC_HEIGHT;
	hm0360Cfg.dpCfg.jpeg.jpeg_enctype = DP_JPEG_ENCTYPE;
	hm0360Cfg.dpCfg.jpeg.jpeg_encqtable = DP_JPEG_ENCQTABLE;

	hm0360Cfg.dpCfg.cdm.cdm_enable = DP_CDM_ENABLE;					/*!< CDM enable */
	hm0360Cfg.dpCfg.cdm.init_map_flag = DP_CDM_INIT_MAP_FLAG;		/*!< CDM initial map flag */
	hm0360Cfg.dpCfg.cdm.cpu_activeflag = DP_CDM_CPU_ACTIVEFLAG;		/*!< CDM cpu active flag */
	hm0360Cfg.dpCfg.cdm.meta_dump = DP_CDM_META_DUMP;				/*!< CDM meta data dump enable or disable */
	hm0360Cfg.dpCfg.cdm.ht_packing = DP_CDM_HT_PACKING;				/*!< CDM meta data dump packing or unpacking */
	hm0360Cfg.dpCfg.cdm.cdm_min_allow_dis = DP_CDM_MIN_ALLOW_DIS;	/*!< CDM algorithm minimum allowed distance between pixel and threshold setting*/
	hm0360Cfg.dpCfg.cdm.cdm_tolerance = DP_CDM_TOLERANCE;			/*!< CDM algorithm tolerance setting*/
	hm0360Cfg.dpCfg.cdm.cdm_reactance = DP_CDM_REACTANCE;			/*!< CDM algorithm reactance setting*/
	hm0360Cfg.dpCfg.cdm.cdm_relaxation = DP_CDM_RELAXATION;			/*!< CDM algorithm relaxation setting*/
	hm0360Cfg.dpCfg.cdm.cdm_eros_th = DP_CDM_EROS_TH;				/*!< CDM algorithm erosion threshold setting*/
	hm0360Cfg.dpCfg.cdm.cdm_num_ht_th = DP_CDM_NUM_HT_TH;			/*!< CDM algorithm number of hot pixels threshold setting*/
	hm0360Cfg.dpCfg.cdm.cdm_num_ht_vect_th_x = DP_CDM_NUM_HT_VECT_TH_X;			/*!< CDM algorithm threshold for number of hot-pixels in each bin of the x-projection vector setting*/
	hm0360Cfg.dpCfg.cdm.cdm_num_ht_vect_th_y = DP_CDM_NUM_HT_VECT_TH_Y;			/*!< CDM algorithm threshold for number of hot-pixels in each bin of the y-projection vector setting*/
	hm0360Cfg.dpCfg.cdm.cdm_num_cons_ht_bin_th_x = DP_CDM_NUM_CONS_HT_BIN_TH_X;	/*!< CDM algorithm threshold for number of consecutive hot bins of the x-projection vector setting*/
	hm0360Cfg.dpCfg.cdm.cdm_num_cons_ht_bin_th_y = DP_CDM_NUM_CONS_HT_BIN_TH_Y;	/*!< CDM algorithm threshold for number of consecutive hot bins of the y-projection vector setting*/
	hm0360Cfg.dpCfg.cdm.cdm_crop_stx = DP_CDM_IN_START_X;	/*!< CDM input ROI start x position*/
	hm0360Cfg.dpCfg.cdm.cdm_crop_sty = DP_CDM_IN_START_Y;	/*!< CDM input ROI start y position*/
	hm0360Cfg.dpCfg.cdm.cdm_in_width = DP_CDM_IN_WIDTH;		/*!< CDM input ROI width*/
	hm0360Cfg.dpCfg.cdm.cdm_in_height = DP_CDM_IN_HEIGHT;	/*!< CDM input ROI height*/
}

static int32_t sensorInit(void)
{
	app_mipi_rx_config_t cfg = {};
	dbg_printf(DBG_LESS_INFO, "[SENSOR] CIS HM0360 INIT \r\n");

	/*
	* common CIS init
	*/
	initAppCfg();

	board_delay_ms(1);
	hx_drv_cis_set_slaveID(CIS_I2C_ID);
	/*
	* StreamOff stream before init sensor
	*/
	if (HM0360_TABLE_APPLY("Stream Off", streamOffTable) != SENSOR_OK)
		goto INIT_ERROR;

	if (HM0360_TABLE_APPLY("Init Stream", initTable) != SENSOR_OK)
		goto INIT_ERROR;

	if (HM0360_TABLE_APPLY("Init Mirror", mirrorSetting) != SENSOR_OK)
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
	hx_drv_cis_set_slaveID(CIS_I2C_ID);

	if (HM0360_TABLE_APPLY("AOS Standby", aosOn) != SENSOR_OK)
		goto STREAM_FAIL;

	if (HM0360_TABLE_APPLY("Stream On", streamOnTable) != SENSOR_OK)
		goto STREAM_FAIL;

	return SENSOR_OK;

STREAM_FAIL:
	return SENSOR_ERROR;
}

static int32_t streamOff(void)
{
	int32_t ret;

	hx_drv_cis_set_slaveID(CIS_I2C_ID);

	/*
	* Default Stream Off
	*/
	ret = HM0360_TABLE_APPLY("Stream Off", streamOffTable);

	return ret;
}

static int32_t getSensorContext(void)
{
	int32_t ret;
	uint8_t contextVal = 0;

	hx_drv_cis_set_slaveID(CIS_I2C_ID);

	ret = getSensorReg(HM0360_CTX_SEL_ADDR, &contextVal);
	if (ret != HX_CIS_NO_ERROR)
	{
		return ret;
	}
	return contextVal;
}

static int32_t setSensorContext(uint8_t targetContext)
{
	int32_t ret;

	hx_drv_cis_set_slaveID(CIS_I2C_ID);

	ret = (targetContext == SENSOR_CONTEXT_B) ? HM0360_TABLE_APPLY("Context switch", contextB) : HM0360_TABLE_APPLY("Context switch", contextA);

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
	memcpy(cfg, &hm0360Cfg, sizeof(AppSensorCfg_t));

	return SENSOR_OK;
}

static int32_t setSensorCfg(const AppSensorCfg_t cfg)
{
	memcpy(&hm0360Cfg, &cfg , sizeof(AppSensorCfg_t));

	return SENSOR_OK;
}

/* HM0360 doesn't support switching resolution (no SENSOR_CAP_RESOLUTION_SWITCH) -- SetMgrResolutionMode is blocked by the capability check before this is ever reached. */
static int32_t setResolutionMode(const ResolutionMode_e mode)
{
	(void)mode;

	return SENSOR_ERROR;
}


static int32_t strobeOn(void)
{
	hx_drv_cis_set_slaveID(CIS_I2C_ID);

	return HM0360_TABLE_APPLY("Strobe On", strobeOnTable);

}

static int32_t strobeOff(void)
{
	hx_drv_cis_set_slaveID(CIS_I2C_ID);
	
	return HM0360_TABLE_APPLY("Strobe Off", strobeOffTable);
}

static int32_t dummyFunc(void)
{
	return SENSOR_OK;
}

static int32_t getAEParam(uint8_t *ag, float *dg, uint16_t *intg) 
{
	uint16_t addr;
	uint8_t val;

	addr = HM0360_INTEGRATION_H_ADDR;
	if (hx_drv_cis_get_reg(addr, &val) != SENSOR_OK)
	{
		dbg_printf(DBG_LESS_INFO,"get sensor intg H fail\n");
		goto GET_PARA_FAIL;
	}
	*intg = (val << 8);

	addr = HM0360_INTEGRATION_ADDR;
	if (hx_drv_cis_get_reg(addr, &val) != SENSOR_OK)
	{
		dbg_printf(DBG_LESS_INFO,"get sensor intg fail\n");
		goto GET_PARA_FAIL;
	}
	*intg = *intg | val;

	addr= HM0360_A_GLOBAL_GAIN_ADDR;
	if(hx_drv_cis_get_reg(addr, &val)!= SENSOR_OK)
	{
		dbg_printf(DBG_LESS_INFO,"get sensor Again fail\n");
		goto GET_PARA_FAIL;
	}
	*ag = (val >> 4);

	*dg = 0;
	addr = HM0360_D_GLOBAL_GAIN_H_ADDR;
	if (hx_drv_cis_get_reg(addr, &val) != SENSOR_OK)
	{
		dbg_printf(DBG_LESS_INFO,"get sensor Dgain H fail\n");
		goto GET_PARA_FAIL;
	}
	*dg = val;

	addr = HM0360_D_GLOBAL_GAIN_L_ADDR;
	if (hx_drv_cis_get_reg(addr, &val) != SENSOR_OK)
	{
		dbg_printf(DBG_LESS_INFO,"get sensor Dgain L fail\n");
		goto GET_PARA_FAIL;
	}
	*dg = *dg + (float)((val >> 2) / 64.0f);

	return SENSOR_OK;

GET_PARA_FAIL:
	return SENSOR_ERROR;
}
