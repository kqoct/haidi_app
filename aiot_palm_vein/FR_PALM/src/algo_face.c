#include "algo_face.h"
#include "algo_common.h"
#include "protocol.h"
#include "algo_utils.h"

static float g_face_recognition_threshold = 0.0f;
static float g_face_liveness_threshold    = 0.0f;
static uint8_t g_enroll_msg_dir;
static int g_enroll_reuse_id;
static int g_enroll_dir_taken;

#define FACE_DIR_MIDDLE  0x01u
#define FACE_DIR_RIGHT   0x02u
#define FACE_DIR_LEFT    0x04u
#define FACE_DIR_DOWN    0x08u
#define FACE_DIR_UP      0x10u

void algo_face_set_enroll_dir(uint8_t msg_dir, int reuse, int dir_taken)
{
	g_enroll_msg_dir = msg_dir;
	g_enroll_reuse_id = reuse ? 1 : 0;
	g_enroll_dir_taken = dir_taken ? 1 : 0;
}

int algo_face_enroll_reuse_id(void)
{
	return g_enroll_reuse_id;
}

int algo_face_enroll_dir_taken(void)
{
	return g_enroll_dir_taken;
}

/* 与 SSC372 flk_check_face_dir 相同：左右看 left_right，上下看 up_down，阈值 15 度。 */
static int face_pose_match_dir(uint8_t msg_dir, float left_right, float up_down)
{
	if (msg_dir == FACE_DIR_MIDDLE &&
	    left_right >= -15.0f && left_right <= 15.0f &&
	    up_down >= -15.0f && up_down <= 15.0f) {
		return 1;
	}
	if (msg_dir == FACE_DIR_LEFT && left_right > 15.0f) {
		return 1;
	}
	if (msg_dir == FACE_DIR_RIGHT && left_right < -15.0f) {
		return 1;
	}
	if (msg_dir == FACE_DIR_DOWN && up_down > 15.0f) {
		return 1;
	}
	if (msg_dir == FACE_DIR_UP && up_down < -15.0f) {
		return 1;
	}
	return 0;
}

int32_t init_face_model(IMG_INFO img_info){
	pix_auth_info_t pix_auth;
	uint8_t *pix_face_model_lazy_part;
	uint8_t *pix_face_model;
	int32_t pix_face_model_lazy_part_len;
	int32_t pix_face_model_len;
	int32_t ret = SDK_CODE_INVALID_STATUS;
	uint32_t addr = 0 , size = 0;

	app_get_face_model_info(&addr,&size);
	pix_face_model = (uint8_t*)addr; 
	pix_face_model_len = 2680964; // pix_face_model_538212.bin

	app_get_face_lazy_model_info(&addr,&size);
	pix_face_model_lazy_part = (uint8_t*)addr;
	pix_face_model_lazy_part_len = 501508; // pix_face_model_lazy_part_538303.bin

	pix_auth.pix_licence = NULL;
	ret = pix_init_facekit_model(&pix_auth, pix_face_model,pix_face_model_len);
	if (ret != SDK_CODE_OK)
	{
		dbg_printf(DBG_LESS_INFO,"[FR]Fail to init facekit model with %d\n", ret);
		return ret;
	}
	
	ret = pix_init_facekit_model_lazy_part(&pix_auth, pix_face_model_lazy_part,pix_face_model_lazy_part_len);
	if (ret != SDK_CODE_OK)
	{
		dbg_printf(DBG_LESS_INFO,"[FR]Fail to init facekit model lazy with %d\n", ret);
		return ret;
	}
	ret = pix_set_max_face_dp_register_num(MAX_FACE_USER_NUM);
	if (ret != SDK_CODE_OK) return ret;
	g_face_recognition_threshold = pix_get_fr_threshold();
	g_face_liveness_threshold = pix_get_liveness_threshold();
	return SDK_CODE_OK;
}

float algo_face_get_recognition_threshold(void){
	return g_face_recognition_threshold;
}

float algo_face_get_liveness_threshold(void){
    return g_face_liveness_threshold;
}

int algo_face_set_threshold_level(uint8_t verify_level, uint8_t liveness_level){
    float factor = 1 + (verify_level - 2) * 0.01f;
    g_face_recognition_threshold *= factor;

    switch (liveness_level) {
		case LOWEST:  
			g_face_liveness_threshold = MIN(85, pix_get_liveness_threshold());  
			break;
		case LOWER:
			g_face_liveness_threshold = MIN(87.5, pix_get_liveness_threshold());
			break;
		case NORMAL:
			g_face_liveness_threshold = pix_get_liveness_threshold();
			break;
		case HIGHER:  
			g_face_liveness_threshold = MAX(92.5, pix_get_liveness_threshold());
			break;
		case HIGHEST:
			g_face_liveness_threshold = MAX(95,   pix_get_liveness_threshold()); 
			break;
		default:
			dbg_printf(DBG_MORE_INFO, "Error Liveness Level Parameter\r\n");
			return SDK_CODE_INVALID_ARG;
    }

    dbg_printf(DBG_MORE_INFO, "[FACE] Updated recognition=%.3f, liveness=%.3f\n",
               g_face_recognition_threshold, g_face_liveness_threshold);
    return SDK_CODE_OK;
}

int32_t get_face_info(IMG_INFO img_info, algo_face_result_t *face_info, ALGO_RESULT* algo_result, bool reg){
	pix_face_attr_info_t face_attr;
	int32_t ret = SDK_CODE_INVALID_STATUS;
	int is_register_flag = 0;
	int is_face_quality_good = false;
	float mask_score = 0;
	
	memset(algo_result->fea, 0, sizeof(algo_result->fea));
	ret = algo_common_get_face_coord(img_info, &face_info->coord);
	if (SDK_CODE_OK != ret) return ret;

	ret = pix_set_normal_analyze_image((uint8_t*)img_info.raw_addr1,(uint8_t*)img_info.raw_addr2);
	if (SDK_CODE_OK != ret)
	{
		dbg_printf(DBG_LESS_INFO,"[FR]Fail to analyze image with  %d\n", ret);
		return ret;
	}

	if (face_info->coord.box_number > CARE_INSIDE_IMAGE_PERSON_NUM)
	{
		dbg_printf(DBG_LESS_INFO,"[FR]Detect %d person, but only care %d(order by pixel area)\n",
			face_info->coord.box_number, CARE_INSIDE_IMAGE_PERSON_NUM);

		face_info->coord.box_number = CARE_INSIDE_IMAGE_PERSON_NUM;
	}
	
	ret = pix_liveness_check(0, &face_info->liveness[0].score1);
	if (SDK_CODE_OK != ret)
	{
		dbg_printf(DBG_LESS_INFO,"[FR]Fail to get liveness check with %d\n", ret);
		return ret;
	}

	algo_result->live_score = face_info->liveness[0].score1;
	/* 原打印 %f 不能打印，此打印暂时留着 */
    printf("face liveness score:");
	printf_f3(face_info->liveness[0].score1);
	printf("\n");

	if (face_info->liveness[0].score1 < g_face_liveness_threshold)
	{ 
		return HX_CODE_3D_LIVENESS_ERROR;
	} 
	
	ret = pix_with_mask_confidence(0, &mask_score);
	if (SDK_CODE_OK != ret)
	{
		dbg_printf(DBG_LESS_INFO,"[FR]Fail to get mask check with %d\n", ret);
		return ret;
	}

	if (mask_score > MASK_THRESHOLD)
	{
		dbg_printf(DBG_LESS_INFO,"[FR]Fail to get mask score with %d\n", mask_score);
		return HX_CODE_MASK_ERROR;
	}
	
	// Check image quality during registration/recognition;
	if (reg)
	{
		//registration
		ret = pix_is_face_quality_good_for_register(0,&is_face_quality_good);
	}
	else
	{
		//recognition
		ret = pix_is_face_quality_good_for_verify(0,&is_face_quality_good);
	}

	algo_result->img_quality = is_face_quality_good;
	if (SDK_CODE_OK != ret || algo_result->img_quality == 0)
	{
		dbg_printf(DBG_LESS_INFO, "[FR]fail to palm quality with value %d\n", algo_result->img_quality);
		return SDK_CODE_LOW_IMG_QUALITY;
	}

	ret = pix_get_face_attr_info(0, &face_attr);
	if (SDK_CODE_OK == ret)
	{
		algo_result->face_up_down    = face_attr.up_down;
		algo_result->face_left_right = face_attr.left_right;
		algo_result->face_roll       = face_attr.roll;
	}
	else
	{
		dbg_printf(DBG_LESS_INFO,"[FR]Fail to get face attr info with %d\n", ret);
		return ret;
	}

	if (reg)
	{
		if ((algo_result->distance < 300) || (algo_result->distance > 1050))
		{
			dbg_printf(DBG_LESS_INFO,"[FR]Fail face distance\n");
			return HX_CODE_ANGLE_DIS_FAIL;
		}
		if (g_enroll_msg_dir)
		{
			if (!face_pose_match_dir(g_enroll_msg_dir, face_attr.left_right, face_attr.up_down))
			{
				dbg_printf(DBG_LESS_INFO,"[FR]Fail face dir=0x%02X lr=%d ud=%d\n",
					g_enroll_msg_dir, (int)face_attr.left_right, (int)face_attr.up_down);
				return HX_CODE_ANGLE_DIS_FAIL;
			}
		}
		else if (fabs(face_attr.up_down) > 10 || fabs(face_attr.left_right) > 20
			|| fabs(face_attr.roll) > 20)
		{
			dbg_printf(DBG_LESS_INFO,"[FR]Fail face angle\n");
			return HX_CODE_ANGLE_DIS_FAIL;
		}
	}

	ret = pix_get_face_fr_feature(0, is_register_flag, &face_info->fr_feature[0]);
	if (SDK_CODE_OK != ret)
	{
		dbg_printf(DBG_LESS_INFO,"[FR]Fail to pix_get_face_fr_feature with %d\n", ret);
		return ret;
	}

	if (face_info->fr_feature[0].fea_length == 0
		|| face_info->fr_feature[0].fea_length > sizeof(face_info->fr_feature[0].fea)
		|| face_info->fr_feature[0].fea_length > sizeof(algo_result->fea))
	{
		return SDK_CODE_INVALID_ARG;
	}
	memcpy(algo_result->fea, face_info->fr_feature[0].fea,face_info->fr_feature[0].fea_length);

	#ifdef DBG_MSG
		dbg_printf(DBG_LESS_INFO, "feature is\n");
		uint8_t *fea_8bit_ptr = (uint8_t *)(face_info->fr_feature[0].fea);

		for(int i = 0; i < face_info->fr_feature[0].fea_length; i ++)
		{
			if(i%8==0)
				dbg_printf(DBG_LESS_INFO,"\n");
			dbg_printf(DBG_LESS_INFO, "%02x\t",fea_8bit_ptr[i]);
		}
	#endif

	return SDK_CODE_OK;
}

float get_face_distance(float face_box[4]){
    float fx = 290.506; // pixtalk define number
    float ref_distance = sqrt(
        (face_box[2] - face_box[0]) * (face_box[2] - face_box[0]) +
        (face_box[3] - face_box[1]) * (face_box[3] - face_box[1])
    );

    float face_distance = fx * 315 * 2 / (ref_distance);

    return face_distance;
}

