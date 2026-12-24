#ifndef __HMX_AE__
#define __HMX_AE__

#include "hx_drv_CIS_common.h"
#include "WE2_debug.h"
#include "pix_algokit_public_type.h"
#include "AEFunc.h"
#include "algo_types.h"

#define HM_SENSOR_INGT_H       (0x0202)
#define HM_SENSOR_INGT_L       (0x0203)
#define HM_SENSOR_A_GAIN       (0x0205)
#define HM_SENSOR_D_GAIN_H     (0x020E)
#define HM_SENSOR_D_GAIN_L     (0x020F)
#define HM_SENSOR_A_GAIN_MASK  (0x70) //0111 0000

//THE BBOX SIZE MIN LIMIT
#define MIN_BBOX_SIZE (1)
//THE BBOX SCALING RATIO FOR ROI CALCULATE
#define SCALING_RATIO (0.7F)
//IN OUTDOOR OVEREXPOSURE SCENARIO,NEED TO CHECK INTG TO LIMIT
#define HIGHLIGHT_INTG_CONDITION	(50)
//IN OUTDOOR OVEREXPOSURE SCENARIO,NEED TO CHECK AE MEAN TO LIMIT
#define HIGHLIGHT_MEAN_CONDITION	(100)

typedef enum {
    HX_AE_INDOOR,
    HX_AE_OUTDOOR,
} HX_AE_SCENARIO_STATUS;
    
typedef struct{
    uint8_t*    raw_img;
    uint32_t    img_w;
    uint32_t    img_h;
    uint32_t    distance;
    int32_t     bbox[4];
    int32_t     roi_box[4];
    bool*       ae_converge;
} HX_AE_PARAMETER;

typedef struct{
	uint16_t	integration;
	uint8_t		analog_gain;
	uint8_t		digital_gain;
}AE_PARAM;

void ae_const_setting();
void ae_init(IMG_INFO img_info);
void ae_get_sensor_val(int* intg, int* ag, int* dg);
uint16_t ae_get_bbox_mean(IMG_INFO img_info,int32_t bbox[4]);
uint16_t ae_algo(IMG_INFO img_info,uint32_t distance,int32_t bbox[4],int32_t roi_box[4],bool* ae_converge);

#endif //__HMX_AE__