#include "algo_palm.h"
#include "db.h"
#include "protocol.h"
#include "algo_utils.h"

static float g_palm_recognition_threshold = 0.0f;
static float g_palm_liveness_threshold    = 0.0f;

int32_t init_palm_model(void){
	pix_auth_info_t pix_auth;
	uint8_t *hand_detect_tflite_model;
	uint32_t addr = 0 , size = 0;
	int32_t hand_detect_tflite_len; 
	int32_t ret = SDK_CODE_INVALID_STATUS;

	app_get_hand_model_info(&addr,&size);
	hand_detect_tflite_model = (uint8_t*)addr;
	hand_detect_tflite_len = 2399444; // pix_palm_model_538421.bin

	pix_auth.pix_licence = NULL;

	/* pix_init_detect_model() is NO LONGER called here. With the new lib it is
	* product-driven and shared by both kits, so it is hoisted into
	* algo_common_init() and runs once, before any kit init, in every
	* ALGO_MODE (incl. FACE-only, where palm is not initialized at all). */
	ret = pix_init_palmkit_model(&pix_auth, hand_detect_tflite_model,hand_detect_tflite_len);  
	if (SDK_CODE_OK != ret)
	{
		dbg_printf(DBG_LESS_INFO, "[PALM]Fail to initial palmkit model with %d\n", ret);
		return ret;
	}

	g_palm_recognition_threshold = pix_pr_threshold();
	g_palm_liveness_threshold = pix_palm_liveness_threshold();
	dbg_printf(DBG_MORE_INFO, "[PALM] Model init done. SDK default liveness threshold = %.2f\n", g_palm_liveness_threshold);
	return SDK_CODE_OK;
}

float algo_palm_get_recognition_threshold(void){
    return g_palm_recognition_threshold;
}

float algo_palm_get_liveness_threshold(void){
    return g_palm_liveness_threshold;
}

int algo_set_palm_threshold_level(uint8_t verify_level, uint8_t liveness_level){
    // --- recognition threshold---
    float factor = 1 + (verify_level - 2) * 0.03f;
    g_palm_recognition_threshold *= factor;

    // --- liveness threshold---
	switch (liveness_level) {
		case LOWEST: 
			g_palm_liveness_threshold = MIN(50,  pix_palm_liveness_threshold());
			break;
		case LOWER:
			g_palm_liveness_threshold = MIN(80,  pix_palm_liveness_threshold());
			break;
		case NORMAL:
			g_palm_liveness_threshold = pix_palm_liveness_threshold();
			break;
		case HIGHER:
			g_palm_liveness_threshold = MAX(98,  pix_palm_liveness_threshold());
			break;
		case HIGHEST: 
			g_palm_liveness_threshold = MAX(99,  pix_palm_liveness_threshold());
			break;
		default:
			dbg_printf(DBG_MORE_INFO, "Error Liveness Level Parameter\r\n");
			return SDK_CODE_INVALID_ARG;
	}
	
    dbg_printf(DBG_MORE_INFO, "[PALM] Updated recognition=%.3f, liveness=%.3f\n",
               g_palm_recognition_threshold, g_palm_liveness_threshold);
    return SDK_CODE_OK;
}

int32_t get_palm_info(IMG_INFO img_info, pix_pr_feature_info_t *hand_info, ALGO_RESULT* algo_result,bool reg){
	int32_t ret = SDK_CODE_INVALID_STATUS;
	int32_t palm_index = 0;
	int32_t is_palm_quality_good = 0;
	int32_t is_hand_back = 0;
	int32_t register_flag = 1;
	float palm_distance = 0.0f;
	float palm_liveness_score = 0.0f;
	pix_detect_target_type_e target_type;

	memset(algo_result->fea, 0, sizeof(algo_result->fea));
	ret = pix_set_normal_analyze_image_palm((uint8_t*)img_info.raw_addr1,(uint8_t*)img_info.raw_addr1);
	if (ret != SDK_CODE_OK)
	{
		dbg_printf(DBG_LESS_INFO, "[PALM]Fail to analyze image with %d\n", ret);
		return ret;
	}

	ret = pix_get_palm_liveness_score(palm_index, &palm_liveness_score);
	algo_result->live_score = palm_liveness_score;
	if (ret != SDK_CODE_OK)
	{
		dbg_printf(DBG_LESS_INFO, "[PALM]Fail to get palm liveness score with %d\n", ret);
		return ret;
	}

	//Liveness score should stop extracting identifying features.
	if (palm_liveness_score < g_palm_liveness_threshold)
	{
		dbg_printf(DBG_LESS_INFO, "[PALM]Fail to liveness score with %d\n",palm_liveness_score);
		return SDK_CODE_DETECT_ERROR;
	}

	// Check image quality during registration/recognition;
	if (reg)
	{
		//registration
		ret = pix_is_palm_quality_good_for_register(palm_index, &is_palm_quality_good, &is_hand_back, MAX_PALM_USER_NUM);
	}
	else
	{
		//recognition
		ret = pix_is_palm_quality_good_for_recognize(palm_index, &is_palm_quality_good);
	}

	algo_result->img_quality = is_palm_quality_good;
	if (ret != SDK_CODE_OK || algo_result->img_quality == 0)
	{
		dbg_printf(DBG_LESS_INFO, "[PALM]fail to palm quality with value %d\n", algo_result->img_quality);
		return SDK_CODE_LOW_IMG_QUALITY;
	}
	
	pix_get_palm_angle(&algo_result->angle);

	ret = pix_get_palm_distance(&palm_distance);
	if (ret == SDK_CODE_OK)
	{
		algo_result->distance = (uint16_t)palm_distance;
	}
	else
	{
		algo_result->distance = 0;
	}

	dbg_printf(DBG_MORE_INFO, "[PALM]palm distance:%d\n", algo_result->distance);

	if (is_hand_back)
	{
		dbg_printf(DBG_LESS_INFO, "[PALM]cannot register back hand!\n");
		return SDK_CODE_BACK_HAND;
	}

	ret = pix_get_pr_feature(palm_index, register_flag,hand_info);
	if (ret != SDK_CODE_OK)
	{
		dbg_printf(DBG_LESS_INFO, "[PALM]fail to get pr feature with %d\n", ret);
		return ret;
	}

	if (hand_info->fea_length == 0
		|| hand_info->fea_length > sizeof(hand_info->fea)
		|| hand_info->fea_length > sizeof(algo_result->fea))
	{
		return SDK_CODE_INVALID_ARG;
	}
	memcpy(algo_result->fea, hand_info->fea, hand_info->fea_length);

	#ifdef DBG_MSG
		dbg_printf(DBG_LESS_INFO, "feature is\n");
		uint8_t *fea_8bit_ptr = (uint8_t *)(hand_info->fea);

		for(int i = 0; i < hand_info->fea_length; i++)
		{
			if(i%8==0)
				dbg_printf(DBG_LESS_INFO,"\n");
			dbg_printf(DBG_LESS_INFO, "%02x\t", fea_8bit_ptr[i]);
		}
	#endif

	return SDK_CODE_OK;
}

