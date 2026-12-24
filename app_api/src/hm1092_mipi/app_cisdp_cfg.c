#ifdef HM1092_MIPI
//HM1092 is only mipi output,data format is raw 10 , 1-lane mipi output
#include "hx_drv_hxautoi2c_mst.h"
#include "app_mipi.h"

#include "app_datapath.h"
#include "app_cisdp_cfg.h"

#include "WE2_debug.h"

#include "hx_drv_scu_export.h"

#define HM1092_INGT_H       (0x0202)
#define HM1092_INGT_L       (0x0203)
#define HM1092_A_GAIN       (0x0205)
#define HM1092_D_GAIN_H     (0x020E)
#define HM1092_D_GAIN_L     (0x020F)
#define HM1092_A_GAIN_MASK  (0x70) //0111 0000

static HX_CIS_SensorSetting_t HM1092_init_setting[] = {
#include "HM1092_648x368_MIPI_1lane_RAW10.i"
};


static HX_CIS_SensorSetting_t HM1092_FULL_RESOLUTION[] = {
{HX_CIS_I2C_Action_W, 0x0100, 0x02},
{HX_CIS_I2C_Action_W, 0x0340, 0x05},  //  // Frame length=1500
{HX_CIS_I2C_Action_W, 0x0341, 0xDC},  //
{HX_CIS_I2C_Action_W, 0x0342, 0x05},  // // Line length(HB) 05CC=1484
{HX_CIS_I2C_Action_W, 0x0343, 0xCC},  // // Line length(LB),
{HX_CIS_I2C_Action_W, 0x0344, 0x00},  // // x start h
{HX_CIS_I2C_Action_W, 0x0345, 0x00},  // // x start l
{HX_CIS_I2C_Action_W, 0x0348, 0x05},  // // x end h
{HX_CIS_I2C_Action_W, 0x0349, 0x0F},  // // x end l
{HX_CIS_I2C_Action_W, 0x0346, 0x00},  // // y start h
{HX_CIS_I2C_Action_W, 0x0347, 0x00},  // // y start l
{HX_CIS_I2C_Action_W, 0x034A, 0x02},  // // y end h
{HX_CIS_I2C_Action_W, 0x034B, 0xDF},  // // y end l
{HX_CIS_I2C_Action_W, 0x5015, 0xB3},  //
{HX_CIS_I2C_Action_W, 0x0350, 0x53},  //
{HX_CIS_I2C_Action_W, 0x034C, 0x05},  // // Y_OUTPUT_SIZE_H 1296
{HX_CIS_I2C_Action_W, 0x034D, 0x10},  // // Y_OUTPUT_SIZE_L
{HX_CIS_I2C_Action_W, 0x034E, 0x02},  // // Y_OUTPUT_SIZE_H 736
{HX_CIS_I2C_Action_W, 0x034F, 0xE0},  // // Y_OUTPUT_SIZE_L
{HX_CIS_I2C_Action_W, 0x0390, 0x00},  // // [0]: Vbin, [1]:Hbin
{HX_CIS_I2C_Action_W, 0x0383, 0x01},  // // x odd increment -> was 01
{HX_CIS_I2C_Action_W, 0x0387, 0x01},  // // y odd increment -> was 01, [4]: Vbin2x2
{HX_CIS_I2C_Action_W, 0x5010, 0x20},  // //BLC
{HX_CIS_I2C_Action_W, 0x4132, 0x20},  // //BLC
{HX_CIS_I2C_Action_W, 0x4800, 0xAC}, 
{HX_CIS_I2C_Action_W, 0x0104, 0x01}, 
{HX_CIS_I2C_Action_W, 0x0104, 0x00}, 
{HX_CIS_I2C_Action_W, 0x4801, 0xAE},
{HX_CIS_I2C_Action_W, 0x0000, 0x00},
};

static HX_CIS_SensorSetting_t HM1092_BINNING_MODE[] = {
{HX_CIS_I2C_Action_W, 0x0100, 0x02},
{HX_CIS_I2C_Action_W, 0x0340, 0x00}, // // Frame length & row time (184+6+2=192)
{HX_CIS_I2C_Action_W, 0x0341, 0xC0}, // //
{HX_CIS_I2C_Action_W, 0x0342, 0x06}, // // Line length(HB), Total row time (min=?)
{HX_CIS_I2C_Action_W, 0x0343, 0x50}, // // Line length(LB),
{HX_CIS_I2C_Action_W, 0x0344, 0x00}, // // x start h
{HX_CIS_I2C_Action_W, 0x0345, 0x00}, // // x start l
{HX_CIS_I2C_Action_W, 0x0348, 0x05}, // // x end h (1295-2 for Sub/Bin)
{HX_CIS_I2C_Action_W, 0x0349, 0x0D}, // // x end l 
{HX_CIS_I2C_Action_W, 0x0346, 0x00}, // // y start h 
{HX_CIS_I2C_Action_W, 0x0347, 0x00}, // // y start l
{HX_CIS_I2C_Action_W, 0x034A, 0x02}, // // y end h 
{HX_CIS_I2C_Action_W, 0x034B, 0xDD}, // // y end l (735-2=733)
{HX_CIS_I2C_Action_W, 0x5015, 0xB3}, // // [3] output dark row
{HX_CIS_I2C_Action_W, 0x0350, 0x53}, // // [1] digital crop [0] digital_win_en -> was 00; [4]:Digital Gain Enable
{HX_CIS_I2C_Action_W, 0x034C, 0x02}, // // Y_OUTPUT_SIZE_H 648
{HX_CIS_I2C_Action_W, 0x034D, 0x88}, // // Y_OUTPUT_SIZE_L
{HX_CIS_I2C_Action_W, 0x034E, 0x01}, // // Y_OUTPUT_SIZE_H 368
{HX_CIS_I2C_Action_W, 0x034F, 0x70}, // // Y_OUTPUT_SIZE_L
{HX_CIS_I2C_Action_W, 0x0390, 0x03}, // // [0]: Vbin, [1]:Hbin
{HX_CIS_I2C_Action_W, 0x0383, 0x00}, // // x odd increment -> was 01
{HX_CIS_I2C_Action_W, 0x0387, 0x10}, // // y odd increment -> was 01, [4]: Vbin2x2
{HX_CIS_I2C_Action_W, 0x4800, 0xAC}, 
{HX_CIS_I2C_Action_W, 0x0104, 0x01}, 
{HX_CIS_I2C_Action_W, 0x0104, 0x00}, 
{HX_CIS_I2C_Action_W, 0x4801, 0xAE},
{HX_CIS_I2C_Action_W, 0x0000, 0x00},
};

static HX_CIS_SensorSetting_t HM1092_mirror_setting[] = {
        {HX_CIS_I2C_Action_W, 0x0101, CIS_MIRROR_SETTING},
        {HX_CIS_I2C_Action_W, 0x0104, 0x1},
};

static HX_CIS_SensorSetting_t HM1092_stream_on[] = {
        {HX_CIS_I2C_Action_W, 0x0100, 0x01},
};

static HX_CIS_SensorSetting_t HM1092_stream_off[] = {
        {HX_CIS_I2C_Action_W, 0x0100, 0x00},
};

HX_CIS_SensorSetting_t  sensor_default_strobe_off[] = {
		{HX_CIS_I2C_Action_W, 0x50F2, 0x00},
};

#if 1 /* Always On */
HX_CIS_SensorSetting_t  sensor_default_strobe_on[] = {
		{HX_CIS_I2C_Action_W, 0x50F2, 0x33},
};
#else /* Flash Mode */
HX_CIS_SensorSetting_t  sensor_default_strobe_on[] = {
            {HX_CIS_I2C_Action_W, 0x50F2, 0x71},     //LED mode select (Flash mode : 0x71) , 
            {HX_CIS_I2C_Action_W, 0x5060, 0x03},    //trigger time(MSB)
            {HX_CIS_I2C_Action_W, 0x5061, 0x00},    //trigger time(LSB)
            {HX_CIS_I2C_Action_W, 0x5062, 0x03},    //Keep row time(MSB)
            {HX_CIS_I2C_Action_W, 0x5063, 0x40},   //Keep row time(LSB)
            {HX_CIS_I2C_Action_W, 0x5064, 0x03},   //Keep col time(MSB)  //768
            {HX_CIS_I2C_Action_W, 0x5065, 0x00},   //Keep col time(LSB)
};
#endif

#if (CIS_ENABLE_HX_AUTOI2C != 0x00)
void app_cisdp_set_hxautoi2c(APP_INIT_TYPE_E type)
{
	//set to synopsys IP, change to Himax IP
	dbg_printf(DBG_MORE_INFO, "INIT AUTOI2C\n");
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
	dbg_printf(DBG_MORE_INFO, "icfg.stop_delay =%d\r\n", icfg.stop_delay );

	trig_cfg.cmd_num = HXAUTOI2CHC_CMD_NUM_1;
	trig_cfg.cmd1_byte_num = HXAUTOI2CHC_BYTE_NUM_3;
	trig_cfg.cmd2_byte_num = HXAUTOI2CHC_BYTE_NUM_3;
	trig_cfg.cmd3_byte_num = HXAUTOI2CHC_BYTE_NUM_3;
	trig_cfg.cmd4_byte_num = HXAUTOI2CHC_BYTE_NUM_3;

	trig_cfg.delay01 = 20000; //866us

	trig_cfg.delay12 = 0x100;
	trig_cfg.delay23 = 0x100;
	trig_cfg.delay34 = 0x100;

	dbg_printf(DBG_MORE_INFO, "trig_cfg.delay01=%d\r\n", trig_cfg.delay01);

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

	trig_cmd1.byte1 = (HM1092_stream_on[0].RegAddree >> 8 & 0xFF);
	trig_cmd1.byte2 = (HM1092_stream_on[0].RegAddree & 0xFF);
	trig_cmd1.byte3 = HM1092_stream_on[0].Value;
	trig_cmd1.byte4 = 0x00;

	trig_cmd2.byte1 = trig_cmd2.byte2 = trig_cmd2.byte3 = trig_cmd2.byte4 = 0x11;
	trig_cmd3.byte1 = trig_cmd3.byte2 = trig_cmd3.byte3 = trig_cmd3.byte4 = 0x22;
	trig_cmd4.byte1 = trig_cmd4.byte2 = trig_cmd4.byte3 = trig_cmd4.byte4 = 0x33;

	sensordplib_autoi2c_trigcmd(trig_cmd1, trig_cmd2, trig_cmd3, trig_cmd4);

	HXAUTOI2CHC_CMD_T stop_cmd1, stop_cmd2, stop_cmd3, stop_cmd4;

	stop_cmd1.byte1 = (HM1092_stream_off[0].RegAddree >> 8 & 0xFF);
	stop_cmd1.byte2 = (HM1092_stream_off[0].RegAddree & 0xFF);
	stop_cmd1.byte3 = HM1092_stream_off[0].Value;
	stop_cmd1.byte4 = 0x00;

	stop_cmd2.byte1 = stop_cmd2.byte2 = stop_cmd2.byte3 = stop_cmd2.byte4 = 0x11;
	stop_cmd3.byte1 = stop_cmd3.byte2 = stop_cmd3.byte3 = stop_cmd3.byte4 = 0x22;
	stop_cmd4.byte1 = stop_cmd4.byte2 = stop_cmd4.byte3 = stop_cmd4.byte4 = 0x33;

	sensordplib_autoi2c_stopcmd(stop_cmd1, stop_cmd2, stop_cmd3, stop_cmd4);
}
#endif

int app_cisdp_datapath_init(const app_dp_cfg_t* dp_init_cfg)
{
    if(dp_init_cfg->init_type == APP_INIT_TYPE_VIDEO_STREAM)
    {
    	sensordplib_set_sensorctrl_inp_wi_crop_bin(dp_init_cfg->sensor_type, dp_init_cfg->stream_type,
    		dp_init_cfg->sensor_width, dp_init_cfg->sensor_height, dp_init_cfg->inp_subsample_type, dp_init_cfg->crop, dp_init_cfg->inp_bin);
    }

    return 0;
}

int app_cisdp_sensor_init(const app_dp_cfg_t* dp_init_cfg)
{
    dbg_printf(DBG_MORE_INFO, "cis_HM1092_init \r\n");

    /*
     * mipi rx enable
     */
	app_mipi_rx_config_t cfg = {0};
	cfg.mipi_lnno=SENDPLIB_MIPIRX_LANE_NB;
	cfg.pixel_dpp=RAW_FORMAT;
    app_mipi_set_csirx_enable(&cfg); 

    /*
     * common CIS init
     */
    hx_drv_cis_init((CIS_XHSHUTDOWN_INDEX_E)dp_init_cfg->xshutdown_pin, dp_init_cfg->mclk_div);
    	
	
    dbg_printf(DBG_MORE_INFO, "xshutdown_pin=%d, mclk_div=%d\n",dp_init_cfg->xshutdown_pin, dp_init_cfg->mclk_div);
    //hx_drv_sensorctrl_set_MCLKCtrl(SENSORCTRL_MCLKCTRL_NONAOS);
    hx_drv_sensorctrl_set_xSleepCtrl(SENSORCTRL_XSLEEP_BY_CPU);
    hx_drv_sensorctrl_set_xSleep(1);
    dbg_printf(DBG_MORE_INFO, "hx_drv_sensorctrl_set_xSleep(1)\n");
   
    hx_drv_cis_set_slaveID(CIS_I2C_ID);
    dbg_printf(DBG_MORE_INFO, "hx_drv_cis_set_slaveID(0x%02X)\n", CIS_I2C_ID);

    /*
     * off stream before init sensor
     */
    if(hx_drv_cis_setRegTable(HM1092_stream_off, HX_CIS_SIZE_N(HM1092_stream_off, HX_CIS_SensorSetting_t))!= HX_CIS_NO_ERROR)
    {
        dbg_printf(DBG_MORE_INFO, "HM1092 off by app fail \r\n");
        return -1;
    }
    else
    {
        dbg_printf(DBG_MORE_INFO, "HM1092 off by app \n");
    }

 
    if(hx_drv_cis_setRegTable(HM1092_init_setting, HX_CIS_SIZE_N(HM1092_init_setting, HX_CIS_SensorSetting_t))!= HX_CIS_NO_ERROR)
    {
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Stream by app fail \r\n");
        return -1;
    }
    else
    {
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Stream by app \n");
    }

    if(hx_drv_cis_setRegTable(HM1092_mirror_setting, HX_CIS_SIZE_N(HM1092_mirror_setting, HX_CIS_SensorSetting_t))!= HX_CIS_NO_ERROR)
    {
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Mirror 0x%02X by app fail \r\n", HM1092_mirror_setting[0].Value);
        return -1;
    }
    else
    {
        #if (CIS_MIRROR_SETTING == 0x01)
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Horizontal Mirror by app \n");
        #elif (CIS_MIRROR_SETTING == 0x02)
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Vertical Mirror by app \n");
        #elif (CIS_MIRROR_SETTING == 0x03)
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Horizontal & Vertical Mirror by app \n");
        #else
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Mirror Off by app \n");
        #endif
    }
    return 0;
}


int app_cisdp_sensor_init_passthru(const app_dp_cfg_t* dp_init_cfg)
{
 
}


void app_cisdp_sensor_start(void)
{
    /*
     * Default Stream On
     */
    if(hx_drv_cis_setRegTable(HM1092_stream_on, HX_CIS_SIZE_N(HM1092_stream_on, HX_CIS_SensorSetting_t))!= HX_CIS_NO_ERROR)
    {
    	dbg_printf(DBG_MORE_INFO, "HM1092 on by app fail \r\n");
    }
    else
    {
    	dbg_printf(DBG_MORE_INFO, "HM1092 on by app \n");
        return;
    }
}

void app_cisdp_sensor_stop()
{
    sensordplib_stop_capture();
    sensordplib_start_swreset();
    sensordplib_stop_swreset_WoSensorCtrl();

    /*
     * Default Stream On
     */
    if(hx_drv_cis_setRegTable(HM1092_stream_off, HX_CIS_SIZE_N(HM1092_stream_off, HX_CIS_SensorSetting_t))!= HX_CIS_NO_ERROR)
    {
    	dbg_printf(DBG_MORE_INFO, "HM1092 off by app fail \r\n");
    }
    else
    {
    	dbg_printf(DBG_MORE_INFO, "HM1092 off by app \n");
    }
	
	#if (CIS_ENABLE_HX_AUTOI2C != 0x00)
    //disable hxauotoi2c
    sensordplib_autoi2c_disable();
    dbg_printf(DBG_MORE_INFO, "hxauto i2c disable \n");
	#endif

    #if (CIS_ENABLE_MIPI_INF != 0x00)
        app_mipi_set_csirx_disable();
    #endif
}

/*
 * INTG: 0x0001 ~ 0x0401
 */
int32_t app_cisdp_sensor_get_exposure(uint16_t *p_intg)
{
    uint8_t reg_tmp_h = 0, reg_tmp_l = 0;
    int32_t ret = 0;

    if (HX_CIS_NO_ERROR != hx_drv_cis_get_reg(HM1092_INGT_H, &reg_tmp_h)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_get_reg(HM1092_INGT_H) failed!\n");
        ret = -1;
    }
    if (HX_CIS_NO_ERROR != hx_drv_cis_get_reg(HM1092_INGT_L, &reg_tmp_l)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_get_reg(HM1092_INGT_L) failed!\n");
        ret = -1;
    }
    *p_intg = (reg_tmp_h<<8) | reg_tmp_l;
    //dbg_printf(DBG_MORE_INFO, "INTG = 0x%04x\n", *p_intg);

    return ret;
}

int32_t app_cisdp_sensor_set_exposure(uint16_t intg)
{
    uint8_t reg_tmp_h = 0, reg_tmp_l = 0;
    int32_t ret = 0;

    //dbg_printf(DBG_MORE_INFO, "Set INTG to 0x%04x\n", intg);

    reg_tmp_h = (intg>>8) & 0xff;
    reg_tmp_l = (intg & 0xff);

    if (HX_CIS_NO_ERROR != hx_drv_cis_set_reg(HM1092_INGT_H, reg_tmp_h, 1)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_set_reg(HM1092_INGT_H) failed!\n");
        ret = -1;
    }
    if (HX_CIS_NO_ERROR != hx_drv_cis_set_reg(HM1092_INGT_L, reg_tmp_l, 1)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_set_reg(HM1092_INGT_L) failed!\n");
        ret = -1;
    }

    return ret;
}

/*
 * A-Gain: 0x00, 0x01, 0x02, 0x03, 0x04 = 1X, 2X, 4X, 8X, 16X
 */
int32_t app_cisdp_sensor_get_again(uint8_t *p_again)
{
    int32_t ret = 0;

    if (HX_CIS_NO_ERROR != hx_drv_cis_get_reg(HM1092_A_GAIN, p_again)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_get_reg(HM1092_A_GAIN) failed!\n");
        ret = -1;
    }

    *p_again = (*p_again & HM1092_A_GAIN_MASK)>>4;
    //dbg_printf(DBG_MORE_INFO, "A-Gain = %d\n", *p_again);

    return ret;
}

int32_t app_cisdp_sensor_set_again(uint8_t again)
{
    int32_t ret = 0;

    //dbg_printf(DBG_MORE_INFO, "Set A-Gain to %d\n", again);
    again = (again<<4) & HM1092_A_GAIN_MASK;
    
    if (HX_CIS_NO_ERROR != hx_drv_cis_set_reg(HM1092_A_GAIN, again, 1)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_set_reg(HM1092_A_GAIN) failed!\n");
        ret = -1;
    }

    return ret;
}

/*
 * D-Gain: 0x40 ~ 0x80 = 1X ~ 2X
 */
int32_t app_cisdp_sensor_get_dgain(uint8_t *p_dgain)
{
    uint8_t reg_tmp_h = 0, reg_tmp_l = 0;
    int32_t ret = 0;

    if (HX_CIS_NO_ERROR != hx_drv_cis_get_reg(HM1092_D_GAIN_H, &reg_tmp_h)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_get_reg(HM1092_D_GAIN_H) failed!\n");
        ret = -1;
    }
    //dbg_printf(DBG_MORE_INFO, "HM1092_D_GAIN_H = 0x%02x\n", reg_tmp_h);
    if (HX_CIS_NO_ERROR != hx_drv_cis_get_reg(HM1092_D_GAIN_L, &reg_tmp_l)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_get_reg(HM1092_D_GAIN_L) failed!\n");
        ret = -1;
    }
    //dbg_printf(DBG_MORE_INFO, "HM1092_D_GAIN_L = 0x%02x\n", reg_tmp_l);
    *p_dgain = ((reg_tmp_h<<6)&0xc0) | ((reg_tmp_l>>2)&0xfc);
    //dbg_printf(DBG_MORE_INFO, "d-gain = 0x%04x\n", *p_dgain);

    return ret;
}

int32_t app_cisdp_sensor_set_dgain(uint8_t dgain)
{
    uint8_t reg_tmp_h = 0, reg_tmp_l = 0;
    int32_t ret = 0;

    //dbg_printf(DBG_MORE_INFO, "Set d-gain to 0x%04x\n", dgain);

    reg_tmp_h = ((dgain&0xc0)>>6);
    reg_tmp_l = ((dgain & 0xfc)<<2);

    //dbg_printf(DBG_MORE_INFO, "SET HM1092_D_GAIN_H = 0x%02x\n", reg_tmp_h);
    if (HX_CIS_NO_ERROR != hx_drv_cis_set_reg(HM1092_D_GAIN_H, reg_tmp_h, 1)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_set_reg(HM1092_D_GAIN_H) failed!\n");
        ret = -1;
    }
    //dbg_printf(DBG_MORE_INFO, "SET HM1092_D_GAIN_L = 0x%02x\n", reg_tmp_l);
    if (HX_CIS_NO_ERROR != hx_drv_cis_set_reg(HM1092_D_GAIN_L, reg_tmp_l, 1)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_set_reg(HM1092_D_GAIN_L) failed!\n");
        ret = -1;
    }

    return ret;
}

void app_cisdp_sensor_strobe_on(void)
{
    dbg_printf(DBG_MORE_INFO,"strobe on by app\n");
    hx_drv_sensorctrl_set_MCLKCtrl(SENSORCTRL_MCLKCTRL_NONAOS);
    hx_drv_sensorctrl_set_xSleepCtrl(SENSORCTRL_XSLEEP_BY_CPU);
    hx_drv_sensorctrl_set_xSleep(1);

	if(hx_drv_cis_setRegTable(sensor_default_strobe_on, HX_CIS_SIZE_N(sensor_default_strobe_on, HX_CIS_SensorSetting_t))!= HX_CIS_NO_ERROR)
	{
		dbg_printf(DBG_MORE_INFO,"strobe on by app fail\n");
	}
   
    sensordplib_set_mclkctrl_xsleepctrl_bySCMode();
    //hx_drv_pmu_set_ctrl(PMU_SEN_INIT, 0);

}
void app_cisdp_sensor_strobe_off(void)
{
	dbg_printf(DBG_MORE_INFO,"strobe off by app\n");
	hx_drv_sensorctrl_set_MCLKCtrl(SENSORCTRL_MCLKCTRL_NONAOS);
	hx_drv_sensorctrl_set_xSleepCtrl(SENSORCTRL_XSLEEP_BY_CPU);
    hx_drv_sensorctrl_set_xSleep(1);

	if(hx_drv_cis_setRegTable(sensor_default_strobe_off, HX_CIS_SIZE_N(sensor_default_strobe_off, HX_CIS_SensorSetting_t))!= HX_CIS_NO_ERROR)
	{
		dbg_printf(DBG_MORE_INFO,"strobe off by app fail\n");
	}
}

void app_cisdp_set_mirror_setting(void){
	if(hx_drv_cis_setRegTable(HM1092_mirror_setting, HX_CIS_SIZE_N(HM1092_mirror_setting, HX_CIS_SensorSetting_t))!= HX_CIS_NO_ERROR){
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Mirror 0x%02X by app fail \r\n", HM1092_mirror_setting[0].Value);
    }
    else{
        #if (CIS_MIRROR_SETTING == 0x01)
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Horizontal Mirror by app \n");
        #elif (CIS_MIRROR_SETTING == 0x02)
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Vertical Mirror by app \n");
        #elif (CIS_MIRROR_SETTING == 0x03)
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Horizontal & Vertical Mirror by app \n");
        #else
        dbg_printf(DBG_MORE_INFO, "HM1092 Init Mirror Off by app \n");
        #endif
    }
}

void app_cisdp_set_full_resolution(void){
	if(hx_drv_cis_setRegTable(HM1092_FULL_RESOLUTION, HX_CIS_SIZE_N(HM1092_FULL_RESOLUTION, HX_CIS_SensorSetting_t))!= HX_CIS_NO_ERROR){
		dbg_printf(DBG_MORE_INFO, "setting full resolution fail \r\n");
	}
	else{
		dbg_printf(DBG_MORE_INFO, "setting full resolution success\n");
	}
}

void app_cisdp_set_default_resolution(void){
	if(hx_drv_cis_setRegTable(HM1092_BINNING_MODE, HX_CIS_SIZE_N(HM1092_BINNING_MODE, HX_CIS_SensorSetting_t))!= HX_CIS_NO_ERROR){
		dbg_printf(DBG_MORE_INFO, "setting binning fail \r\n");
	}
	else{
		dbg_printf(DBG_MORE_INFO, "setting binning success\n");
	}
}
#endif //HM1092_MIPI

