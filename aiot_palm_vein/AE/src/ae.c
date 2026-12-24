#include "ae.h"

static const AE_PARAM ae_default = {
	//[IN-DOOR] NORNAL LIGHT AE SETTING
	.integration	= 0x01C7,
	.analog_gain	= 0x00,
	.digital_gain	= 0x40
};
static  uint8_t g_scenario = HX_AE_INDOOR;

/*
 * INTG: 0x0001 ~ 0x0401
 */
int32_t hm_sensor_mono_cis_get_exposure(uint16_t *p_intg)
{
    uint8_t reg_tmp_h = 0, reg_tmp_l = 0;
    int32_t ret = 0;

    if (HX_CIS_NO_ERROR != hx_drv_cis_get_reg(HM_SENSOR_INGT_H, &reg_tmp_h)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_get_reg(HM_SENSOR_INGT_H) failed!\n");
        ret = -1;
    }
    if (HX_CIS_NO_ERROR != hx_drv_cis_get_reg(HM_SENSOR_INGT_L, &reg_tmp_l)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_get_reg(HM_SENSOR_INGT_L) failed!\n");
        ret = -1;
    }

    *p_intg = (reg_tmp_h<<8) | reg_tmp_l;
    dbg_printf(DBG_MORE_INFO, "INTG = 0x%04x\n", *p_intg);

    return ret;
}

int32_t hm_sensor_mono_cis_set_exposure(uint16_t intg)
{
    uint8_t reg_tmp_h = 0, reg_tmp_l = 0;
    int32_t ret = 0;

    dbg_printf(DBG_MORE_INFO, "Set INTG to 0x%04x\n", intg);

    reg_tmp_h = (intg>>8) & 0xff;
    reg_tmp_l = (intg & 0xff);

    if (HX_CIS_NO_ERROR != hx_drv_cis_set_reg(HM_SENSOR_INGT_H, reg_tmp_h, 1)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_set_reg(HM_SENSOR_INGT_H) failed!\n");
        ret = -1;
    }
    if (HX_CIS_NO_ERROR != hx_drv_cis_set_reg(HM_SENSOR_INGT_L, reg_tmp_l, 1)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_set_reg(HM_SENSOR_INGT_L) failed!\n");
        ret = -1;
    }

    return ret;
}

/*
 * A-Gain: 0x00, 0x01, 0x02, 0x03, 0x04 = 1X, 2X, 4X, 8X, 16X
 */
int32_t hm_sensor_mono_cis_get_again(uint8_t *p_again)
{
    int32_t ret = 0;

    if (HX_CIS_NO_ERROR != hx_drv_cis_get_reg(HM_SENSOR_A_GAIN, p_again)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_get_reg(HM_SENSOR_A_GAIN) failed!\n");
        ret = -1;
    }

    dbg_printf(DBG_MORE_INFO, "A-Gain = 0x%02x\n", *p_again);
    *p_again = (*p_again & HM_SENSOR_A_GAIN_MASK)>>4;


    return ret;
}

int32_t hm_sensor_mono_cis_set_again(uint8_t again)
{
    int32_t ret = 0;

    dbg_printf(DBG_MORE_INFO, "Set A-Gain to %d\n", again);
    again = (again<<4) & HM_SENSOR_A_GAIN_MASK;
    
    if (HX_CIS_NO_ERROR != hx_drv_cis_set_reg(HM_SENSOR_A_GAIN, again, 1)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_set_reg(HM_SENSOR_A_GAIN) failed!\n");
        ret = -1;
    }

    return ret;
}

/*
 * D-Gain: 0x40 ~ 0x80 = 1X ~ 2X
 */
int32_t hm_sensor_mono_cis_get_dgain(uint8_t *p_dgain)
{
    uint8_t reg_tmp_h = 0, reg_tmp_l = 0;
    int32_t ret = 0;

    if (HX_CIS_NO_ERROR != hx_drv_cis_get_reg(HM_SENSOR_D_GAIN_H, &reg_tmp_h)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_get_reg(HM_SENSOR_D_GAIN_H) failed!\n");
        ret = -1;
    }
    dbg_printf(DBG_MORE_INFO, "HM_SENSOR_D_GAIN_H = 0x%02x\n", reg_tmp_h);
    if (HX_CIS_NO_ERROR != hx_drv_cis_get_reg(HM_SENSOR_D_GAIN_L, &reg_tmp_l)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_get_reg(HM_SENSOR_D_GAIN_L) failed!\n");
        ret = -1;
    }
    dbg_printf(DBG_MORE_INFO, "HM_SENSOR_D_GAIN_H = 0x%02x\n", reg_tmp_h);
    dbg_printf(DBG_MORE_INFO, "HM_SENSOR_D_GAIN_L = 0x%02x\n", reg_tmp_l);
    *p_dgain = ((reg_tmp_h<<6)&0xc0) | ((reg_tmp_l>>2)&0xfc);
    dbg_printf(DBG_MORE_INFO, "d-gain = 0x%04x\n", *p_dgain);

    return ret;
}

int32_t hm_sensor_mono_cis_set_dgain(uint8_t dgain)
{
    uint8_t reg_tmp_h = 0, reg_tmp_l = 0;
    int32_t ret = 0;

    dbg_printf(DBG_MORE_INFO, "Set d-gain to 0x%04x\n", dgain);
    /*unknow reason need to delay that can let power lowwer*/
    app_delay_ms(8);
    reg_tmp_h = ((dgain&0xc0)>>6);
    reg_tmp_l = ((dgain & 0xfc)<<2);

    dbg_printf(DBG_MORE_INFO, "SET HM_SENSOR_D_GAIN_H = 0x%02x\n", reg_tmp_h);
    if (HX_CIS_NO_ERROR != hx_drv_cis_set_reg(HM_SENSOR_D_GAIN_H, reg_tmp_h, 1)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_set_reg(HM_SENSOR_D_GAIN_H) failed!\n");
        ret = -1;
    }
    dbg_printf(DBG_MORE_INFO, "SET HM_SENSOR_D_GAIN_L = 0x%02x\n", reg_tmp_l);
    if (HX_CIS_NO_ERROR != hx_drv_cis_set_reg(HM_SENSOR_D_GAIN_L, reg_tmp_l, 1)) {
        dbg_printf(DBG_MORE_INFO, "hx_drv_cis_set_reg(HM_SENSOR_D_GAIN_L) failed!\n");
        ret = -1;
    }

    return ret;
}

void ae_get_sensor_val(int* intg, int* ag, int* dg)
{
    uint16_t sen_intg = 0;
    uint8_t sen_again = 0, sen_dgain = 0;
    int32_t i, retry_max = 500;
    int32_t ret;

	//Get INTG, AGain, DGain from sensor registers
    for (i = 0; i < retry_max; i++) {
        ret = hm_sensor_mono_cis_get_exposure(&sen_intg); // 16 bits
        if (0 == ret)
            break;
    }
    if (ret != 0) {
        dbg_printf(DBG_MORE_INFO, "hm_sensor_mono_cis_get_exposure FAILED!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n");
    }

    for (i = 0; i < retry_max; i++) {
        ret = hm_sensor_mono_cis_get_again(&sen_again); // 3 bits (0x01 ~ 0x04)
        if (0 == ret)
            break;
    }
    if (ret != 0) {
        dbg_printf(DBG_MORE_INFO, "hm_sensor_mono_cis_get_again FAILED!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n");
    }

    for (i = 0; i < retry_max; i++) {
        ret = hm_sensor_mono_cis_get_dgain(&sen_dgain); // 8 bits (2 bits integer, 6 bits floating)
        if (0 == ret)
            break;
    }
    if (ret != 0) {
        dbg_printf(DBG_MORE_INFO, "hm_sensor_mono_cis_get_dgain FAILED!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!\n");
    }

    *intg = (int)sen_intg;
    *ag = (int)(sen_again<<4);
    *dg = (int)(sen_dgain<<2);

    dbg_printf(DBG_MORE_INFO, "ae_get_sensor_val(INTG = %d, A-GAIN = %d, D-GAIN = %d)\n", *intg, *ag, *dg);
}

void setSensorAEValue(aeValue_t* gNewAEValue)
{
    uint16_t sen_intg = 0, sen_dgain = 0;
    uint8_t sen_again = 0;

    //Set gNewAEValue->INTG, gNewAEValue->AGain, gNewAEValue->DGain to sensor registers
    dbg_printf(DBG_MORE_INFO, "setSensorAEValue(INTG = %d, A-GAIN = %d, D-GAIN = %d)\n", gNewAEValue->INTG, gNewAEValue->AGain, gNewAEValue->DGain);
    /*unknow reason need to delay that can let power lowwer*/
    app_delay_ms(8);
    sen_intg = (uint16_t)(gNewAEValue->INTG&0xffff);
    sen_again = (uint8_t)((gNewAEValue->AGain&HM_SENSOR_A_GAIN_MASK)>>4);
    sen_dgain = (uint16_t)(gNewAEValue->DGain>>2);

    hm_sensor_mono_cis_set_exposure(sen_intg);
    hm_sensor_mono_cis_set_again(sen_again);
    hm_sensor_mono_cis_set_dgain(sen_dgain);
}

bool have_bbox_exist(int32_t bbox[4]){
    int32_t bbox_w  =   bbox[2]-bbox[0];
    int32_t bbox_h  =   bbox[3]-bbox[1];

    return (bbox_w>=MIN_BBOX_SIZE)&&(bbox_h>=MIN_BBOX_SIZE);
}

uint16_t ae_get_bbox_mean(IMG_INFO img_info,int32_t bbox[4]) {
   int32_t x1 = bbox[0];
   int32_t y1 = bbox[1];
   int32_t x2 = bbox[2];
   int32_t y2 = bbox[3];
   int32_t sum = 0;
   int32_t count = 0;
   uint8_t *raw = (uint8_t*)img_info.raw_addr1;

   if (x2 <= x1 || y2 <= y1) return 0;

   for (int32_t y = y1; y < y2; y++) {
       for (int32_t x = x1; x < x2; x++) {
           int32_t index = y * img_info.img_w + x;
           sum += raw[index];
           count++;
       }
   }

   if (count == 0) return 0;

   return (uint16_t)(sum / count);
}

uint16_t ae_algo(IMG_INFO img_info,uint32_t distance,int32_t bbox[4],int32_t roi_box[4],bool* ae_converge){   
    int intg, ag, dg;
    int32_t scale_roi_x1,scale_roi_x2,scale_roi_y1,scale_roi_y2; 
    float scale_ratio = 0;
    float box_width,box_high;
    float centerX,centerY;
    aeParameters_t ae_param;
    aeValue_t *ae_results = NULL;

    getAEParameters(&ae_param);
    if(have_bbox_exist(bbox)||have_bbox_exist(roi_box)){   

        if(have_bbox_exist(roi_box)){
            box_width   = (roi_box[2]-roi_box[0]);
            box_high    = (roi_box[3]-roi_box[1]); 
            centerX     = roi_box[0]+(box_width)/2;
            centerY     = roi_box[1]+(box_high)/2;
        }else{
            box_width   = (bbox[2]-bbox[0]);
            box_high    = (bbox[3]-bbox[1]); 
            centerX     = bbox[0]+(box_width)/2;
            centerY     = bbox[1]+(box_high)/2;
        }

        scale_ratio = SCALING_RATIO;//FOR roi bbox scale
        scale_roi_x1 = centerX - box_width*scale_ratio/2.0;
        scale_roi_y1 = centerY - box_high*scale_ratio/2.0;
        scale_roi_x2 = (box_width*scale_ratio)/5.0;
        scale_roi_y2 = (box_high*scale_ratio)/5.0;

        ae_param.black_lv = 0x20;
        ae_param.ROI_mode = 1;
        ae_param.maxINTG = 0x410;
        ae_param.maxAGain = 0x40;
        ae_param.maxDGain = 0x200;
        ae_param.ROI_Start_x = scale_roi_x1;
        ae_param.ROI_Start_y = scale_roi_y1;
        ae_param.ROI_width = scale_roi_x2*5;
        ae_param.ROI_height = scale_roi_y2*5;
        ae_param.statis_step_x = scale_roi_x2/40;
        ae_param.statis_step_y = scale_roi_y2/40;
    }
    else{
        ae_param.ROI_Start_x = 0;
        ae_param.ROI_Start_y = 0;
        ae_param.ROI_width = img_info.img_w;
        ae_param.ROI_height = img_info.img_h;
        ae_param.statis_step_x = (img_info.img_w / 5) / 40;
        ae_param.statis_step_y = (img_info.img_h / 5) /40;
        ae_param.ROI_mode = 0;
        ae_param.maxINTG = 0x2E0;
        ae_param.maxAGain = 0x00;
        ae_param.maxDGain =  0x100;
    }
    
    /* set AE parameters */
    setAEParameters(&ae_param);

    /* Get INTG/AGain/DGain from sensor */
    ae_get_sensor_val(&intg, &ag, &dg);

    /* Execute ROI_AE to get new AEValues */
    ae_results = RunAE((uint8_t*)img_info.raw_addr1, img_info.img_w, img_info.img_h, intg, ag, dg);

    /* Set new INTG/AGain/DGain to sensor if AE is not converged */
    if (ae_results && !ae_results->converged) {
        setSensorAEValue(ae_results);
    }

    *ae_converge = false;
    if (ae_results)
        *ae_converge = ae_results->converged;
    
    dbg_printf(DBG_MORE_INFO,"AE Target:%d\n",ae_results->meanDN);

    return ae_results->meanDN;
}

void ae_const_setting(){
    hm_sensor_mono_cis_set_exposure(ae_default.integration);
    hm_sensor_mono_cis_set_again(ae_default.analog_gain);
    hm_sensor_mono_cis_set_dgain(ae_default.digital_gain);
}

void ae_init(IMG_INFO img_info){
    aeParameters_t ae_param;
    int32_t box_centerX,box_centerY,box_width,box_high;
    int32_t box[4];
    int32_t intg,ag,dg;
    uint16_t ae_mean = 0;
    bool ae_converge = false;

    box_width   = img_info.img_w/4;
    box_high    = img_info.img_h/4;
    box_centerX = img_info.img_w/2;
    box_centerY = img_info.img_h/2;
    box[0] = box_centerX-box_width; //x1
    box[1] = box_centerY-box_high;  //y1
    box[2] = box_centerX+box_width; //x2
    box[3] = box_centerY+box_high;  //y2

    ae_get_sensor_val(&intg,&ag,&dg);

    ae_mean = ae_get_bbox_mean(img_info,box);
    
    if(intg>HIGHLIGHT_INTG_CONDITION&&ae_mean>HIGHLIGHT_MEAN_CONDITION){
        getAEParameters(&ae_param);
        ae_param.targetDN = 90;
        ae_param.converge_out_ratio = 15;
        ae_param.converge_in_ratio = 15;
        setAEParameters(&ae_param);
        memset(box,0x00,sizeof(box));
        ae_algo(img_info,0,box,box,&ae_converge);
    }else{
		/*init: on the cmd start or the dp switch need init AE*/
    	ae_const_setting();
	}
}
