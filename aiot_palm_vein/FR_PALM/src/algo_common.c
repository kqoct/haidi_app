#include "algo_common.h"
#include "algo_utils.h"
#include "protocol.h"
#include "fw_version.h"
#include "app_datapath.h"
#include "dp.h"
#include "md5.h"

/* Application capacity; the SDK active size follows its contiguous-layout contract. */
#define SDK_TENSOR_ARENA_SIZE (877184)
#define SENSOR1_1092_BUFFER_OFFSET    (569984)
#define SENSOR1_1092_BUFFER_SIZE      (640*368)
#define SENSOR2_0360_BUFFER_OFFSET (SENSOR1_1092_BUFFER_OFFSET + SENSOR1_1092_BUFFER_SIZE)
#define SENSOR2_0360_BUFFER_SIZE (640*480)
/* Preserve YUV420 capacity for the existing AWB capture path. */
#define SENSOR2_0360_BUFFER_CAPACITY (SENSOR2_0360_BUFFER_SIZE * 3 / 2)
#define TENSOR_ARENA_AND_SENSOR_IMAGES_STORAGE_SIZE   (SENSOR2_0360_BUFFER_OFFSET + SENSOR2_0360_BUFFER_CAPACITY)
#define TENSOR_ARENA_SIZE   (SENSOR2_0360_BUFFER_OFFSET + SENSOR2_0360_BUFFER_SIZE)
#define INPUT_ARENA_SIZE    (7*7*109*4)
#define OUTPUT_ARENA_SIZE   (7*7*109*4)

/* Enroll-time duplicate-person threshold = recognition threshold * factor.
 * 1.0f means "if it would verify as someone, it is the same person".
 * Raise (>1.0) to be stricter and reduce false duplicate rejections. */
#define ENROLL_DEDUP_FACTOR (1.0f)

static struct ethosu_driver ethosu_drv; /* Default Ethos-U device driver */

/* 20261207 contiguous test SDK: sensor2 immediately follows sensor1.
 * Images share the arena tail; inference may overwrite shared image data.
 * Refill both images each frame and stop DMA writes during inference. */
static uint8_t tensor_arena_and_sensor_images_storage[TENSOR_ARENA_AND_SENSOR_IMAGES_STORAGE_SIZE] __attribute__ ((section(".bss.tensor_arena"), aligned(32)));
uint8_t input_arena[INPUT_ARENA_SIZE] __attribute__ ((section(".bss.tensor_arena"), aligned(32)));
uint8_t output_arena[OUTPUT_ARENA_SIZE] __attribute__ ((section(".bss.tensor_arena"), aligned(32)));

_Static_assert(SENSOR1_1092_BUFFER_OFFSET % 32 == 0 && SENSOR2_0360_BUFFER_OFFSET % 32 == 0,
               "Sensor buffers must be 32-byte aligned");
_Static_assert(TENSOR_ARENA_SIZE >= SDK_TENSOR_ARENA_SIZE,
               "Arena capacity must cover the SDK working area");
_Static_assert(SENSOR2_0360_BUFFER_OFFSET <= SDK_TENSOR_ARENA_SIZE,
               "Sensor1 image must fit in the arena tail");
_Static_assert(SENSOR2_0360_BUFFER_CAPACITY >= SENSOR2_0360_BUFFER_SIZE,
               "Sensor2 buffer must hold its image");
_Static_assert(TENSOR_ARENA_AND_SENSOR_IMAGES_STORAGE_SIZE >= TENSOR_ARENA_SIZE,
               "Storage must hold the entire arena");

uint8_t *algo_sensor1_1092_buffer(void)
{
    return tensor_arena_and_sensor_images_storage + SENSOR1_1092_BUFFER_OFFSET;
}

uint8_t *algo_sensor2_0360_buffer(void)
{
    return tensor_arena_and_sensor_images_storage + SENSOR2_0360_BUFFER_OFFSET;
}

/* Published only after this frame's detect, DP and AE checks succeed.
 * Consumed once before face analysis, which may overwrite shared images. */
static pix_coord_info_t detected_coord;
static IMG_INFO detected_image;
static bool detected_face_valid;

static void _arm_npu_irq_handler(void){
     /* Call the default interrupt handler from the NPU driver */
    ethosu_irq_handler(&ethosu_drv); 
}

static void _arm_npu_irq_init(void){
	//notice when bitfile 0608.U55_IRQn = 192
	//U55_IRQn=15 before bitfile 0608
    const IRQn_Type ethosu_irqnum = (IRQn_Type)U55_IRQn;

    /* Register the EthosU IRQ handler in our vector table.
     * Note, this handler comes from the EthosU driver */
    EPII_NVIC_SetVector(ethosu_irqnum, (uint32_t)_arm_npu_irq_handler);

    /* Enable the IRQ */
    NVIC_EnableIRQ(ethosu_irqnum);
}

static int _arm_npu_init(void){
    int err = 0;
    /* Initialise the IRQ */
    _arm_npu_irq_init();

    /* Initialise Ethos-U55 device */
    const void * ethosu_base_address = (void *)(U55_BASE);

    if (0 != (err = ethosu_init(
                            &ethosu_drv,             /* Ethos-U driver device pointer */
                            ethosu_base_address,     /* Ethos-U NPU's base address. */
                            NULL,       /* Pointer to fast mem area - NULL for U55. */
                            0, /* Fast mem region size. */
                            1,                       /* Security enable. */
                            1))) {                   /* Privilege enable. */
        return err;
    }

    /* Get Ethos-U version */
	struct ethosu_driver_version driver_version;
	struct ethosu_hw_info hw_info;

	ethosu_get_driver_version(&driver_version);
	ethosu_get_hw_info(&ethosu_drv, &hw_info);

    return 0;
}

int32_t algo_common_get_face_coord(IMG_INFO img_info, pix_coord_info_t *coord)
{
	if (!coord || !detected_face_valid
		|| img_info.raw_addr1 != detected_image.raw_addr1
		|| img_info.raw_addr2 != detected_image.raw_addr2
		|| img_info.img_w != detected_image.img_w
		|| img_info.img_h != detected_image.img_h) 
	{
		return SDK_CODE_INVALID_STATUS;
	}

	*coord = detected_coord;
	detected_face_valid = false;
	return SDK_CODE_OK;
}

//algo_common_init
int32_t algo_common_init(IMG_INFO img_info){
	pix_auth_info_t pix_auth;
	int32_t ret = SDK_CODE_INVALID_STATUS;
	uint8_t pix_license_auth_key[CURRENT_LICENSE_BYTES] = {};

	detected_face_valid = false;
	hx_drv_scu_set_U55_PORPL(SCU_U55_PORPL_PRIVILEGED);
	hx_drv_scu_set_u55_state(SCU_U55_STATE_RESET);
	hx_drv_scu_set_u55_state(SCU_U55_STATE_NORMAL);
	ret = _arm_npu_init();
	if (ret != SDK_CODE_OK) return ret;

	//*********pixtalk initial*********//
	/* product_id is chosen at COMPILE TIME by ALGO_MODE (app_main.mk).
	* Must be set FIRST, before any other pix_* init: in the default
	* pix_product_id_unset state every init call fails. */
	ret = pix_set_product_id(ALGO_PRODUCT_ID);
	if (ret != SDK_CODE_OK)
	{
		dbg_printf(DBG_LESS_INFO, "[COM] pix_set_product_id(%d) fail %d\n", ALGO_PRODUCT_ID, ret);
		return ret;
	}

	pix_set_work_camera(1, 1);

	/* WE2 has no license; an empty auth key is accepted by the SDK. */
	pix_auth.pix_licence = (const char *)pix_license_auth_key;

	ret = pix_init_tensor_arena(tensor_arena_and_sensor_images_storage, SDK_TENSOR_ARENA_SIZE);
	if (ret != SDK_CODE_OK) 
	{
		dbg_printf(DBG_LESS_INFO, "Fail to init tensor arena with %d\n", ret);
		return ret;
	} 
	else 
	{
		dbg_printf(DBG_LESS_INFO,"init success pix_init_tensor_arena\n");
	}

	ret = pix_init_model_input_output_arena(input_arena, output_arena);
	if (ret != SDK_CODE_OK) 
	{
		dbg_printf(DBG_LESS_INFO, "Fail to initial input/output arena with %d\n", ret);
		return ret;
	} 
	else
	{
		dbg_printf(DBG_LESS_INFO,"init success model input/output arena\n");
	}

	/* detect model is product-driven and shared by both kits. On WE2 the pack
	* arg is ignored (hand/face detect load as the first segment of the
	* palmkit/facekit pack). Required in ALL modes and must run BEFORE
	* pix_init_palmkit_model / pix_init_facekit_model. Hoisted here out of
	* init_palm_model() so FACE-only builds initialize detection too. */
	ret = pix_init_detect_model(&pix_auth, NULL, 0);
	if (ret != SDK_CODE_OK)
	{
		dbg_printf(DBG_LESS_INFO, "[COM] Fail to init detect model with %d\n", ret);
		return ret;
	}

#if ALGO_INIT_PALM
	ret = init_palm_model();
	if (ret != SDK_CODE_OK) return ret;
#endif
#if ALGO_INIT_FACE
	ret = init_face_model(img_info);
	if (ret != SDK_CODE_OK) return ret;
#endif
	ret = pix_set_fd_param(pix_img_type_e_raw_gray8, 640, 368,
						pix_target_orientation_on_left, 0.5);
	if (ret != SDK_CODE_OK) return ret;

	db_init();

	dbg_printf(DBG_LESS_INFO, "[COM] algo init done. product=%d detect_mode=%d\n",
			ALGO_PRODUCT_ID, pix_get_current_detect_mode());

	return SDK_CODE_OK;
}

/* runtime: map host target_type -> SDK detect scheduling mode and apply it.
 * Capability is gated by the compiled product (ALGO_MODE in app_main.mk):
 *   PALM build  -> only hand_only
 *   FACE build  -> only face_only
 *   PALM_FACE   -> face_only / hand_only / choose_one all valid
 * pix_set_detect_mode() does NOT reload models; both kits stay initialized,
 * so this is a light, runtime-safe switch. Single-modality builds reject any
 * modality other than the one compiled in (clean error, SDK state untouched). */
int32_t algo_common_set_active_modality(uint8_t type){
    pix_detect_mode_e mode;
    int32_t           ret;

    switch (type) {
        case pix_detect_target_type_face:     mode = pix_detect_mode_e_face_only;            break;
        case pix_detect_target_type_hand:     mode = pix_detect_mode_e_hand_only;            break;
        case pix_detect_target_type_undefine: mode = pix_detect_mode_e_face_hand_choose_one; break;
        default:
            dbg_printf(DBG_LESS_INFO, "[COM] set modality: bad type %d\n", type);
            return SDK_CODE_INVALID_ARG;
    }

#if !ALGO_INIT_FACE
    if (mode == pix_detect_mode_e_face_only || mode == pix_detect_mode_e_face_hand_choose_one) {
        dbg_printf(DBG_LESS_INFO, "[COM] face modality not built in (ALGO_MODE)\n");
        return SDK_CODE_INVALID_STATUS;
    }
#endif
#if !ALGO_INIT_PALM
    if (mode == pix_detect_mode_e_hand_only || mode == pix_detect_mode_e_face_hand_choose_one) {
        dbg_printf(DBG_LESS_INFO, "[COM] palm modality not built in (ALGO_MODE)\n");
        return SDK_CODE_INVALID_STATUS;
    }
#endif

    ret = pix_set_detect_mode(mode);
    if (ret != SDK_CODE_OK) {
        dbg_printf(DBG_LESS_INFO, "[COM] pix_set_detect_mode(%d) fail %d\n", mode, ret);
        return ret;
    }
    dbg_printf(DBG_LESS_INFO, "[COM] active detect_mode -> %d\n", pix_get_current_detect_mode());
    return SDK_CODE_OK;
}

pix_detect_mode_e algo_common_get_active_modality(void){
    return pix_get_current_detect_mode();
}

int32_t algo_common_AE(IMG_INFO img_info,ALGO_RESULT* algo_result){
    bool ae_converge = false;

    switch (algo_result->target_type) {
        case pix_detect_target_type_face:
        case pix_detect_target_type_hand:
            algo_result->ae_target = ae_algo(img_info,algo_result->distance,algo_result->bbox,algo_result->roi_box,&ae_converge);
            break;
        default:
            ae_const_setting();
            break;
    };

    if (ae_converge == false) {
        return SDK_CODE_AE_NOT_CONVERGE;
    }

    return SDK_CODE_OK;
}

void algo_common_dump_coord(IMG_INFO img_info, pix_coord_info_t *coord_info, ALGO_RESULT* algo_result){
    float MAX_X = 0;
    float MAX_Y = 0;
    float MIN_X = img_info.img_w;
    float MIN_Y = img_info.img_h;

    for(int j = 0; j < API_PER_BOX_ELEMENTS - 1; j++){
        algo_result->bbox[j] = coord_info->box[j];
        #ifdef DBG_MORE
            printf("BBox[%d]:%f\n",j, coord_info->box[j]);
        #endif
    }
    
    algo_result->distance = (uint32_t)get_face_distance(coord_info->box);
    if (get_dp_mode() == BIN_MODE) {
        algo_result->distance /=2;
    }

    for(int j = 1; j <= 8; j++){
        algo_result->recg_box[j-1] = coord_info->max_target_corner[(j-1)];
        if (j%2 != 0) {
            if(coord_info->max_target_corner[(j-1)] > MAX_X)
                MAX_X = coord_info->max_target_corner[(j-1)];

            if(coord_info->max_target_corner[(j-1)] < MIN_X)
                MIN_X = coord_info->max_target_corner[(j-1)];
        } else {
            if(coord_info->max_target_corner[(j-1)] > MAX_Y)
            MAX_Y = coord_info->max_target_corner[(j-1)];

            if(coord_info->max_target_corner[(j-1)] < MIN_Y)
            MIN_Y = coord_info->max_target_corner[(j-1)];
        }
    }

    algo_result->roi_box[0] = (int32_t)MIN_X;
    algo_result->roi_box[1] = (int32_t)MIN_Y;
    algo_result->roi_box[2] = (int32_t)MAX_X;
    algo_result->roi_box[3] = (int32_t)MAX_Y;
}

int32_t algo_common_detect(IMG_INFO img_info,ALGO_RESULT* algo_result){
	pix_coord_info_t *coord_info = &detected_coord;
	pix_detect_target_type_e target_type = pix_detect_target_type_undefine;
	detected_face_valid = false;
	memset(coord_info, 0, sizeof(*coord_info));
	int32_t ret = SDK_CODE_INVALID_STATUS;
	int32_t dp_mode_ret = SDK_CODE_INVALID_STATUS;
	algo_result->target_type = pix_detect_target_type_undefine;

	#ifdef DBG_MORE
		printf_string_md5((uint8_t*)img_info.raw_addr1, img_info.img_w*img_info.img_h, algo_result->md5);
	#endif
	
	ret = pix_commone_detect((uint8_t*)img_info.raw_addr1, coord_info, &target_type);
	algo_result->target_type = target_type;
	if (ret != SDK_CODE_OK || coord_info->box_number <= 0
		|| coord_info->box_number > MAX_BOXES_NUM
		|| (algo_result->target_type != pix_detect_target_type_hand && algo_result->target_type!=pix_detect_target_type_face))
	{
		if (ret == SDK_CODE_OK) ret = SDK_CODE_DETECT_ERROR;
		dbg_printf(DBG_LESS_INFO,"[COM] commone detect fail\n");
		goto AE;
	}

	algo_common_dump_coord(img_info, coord_info, algo_result);

	dp_mode_ret = dp_mode_switch(img_info, algo_result);
	
	if (dp_mode_ret == SDK_CODE_REINIT_DP) 
	{
		dbg_printf(DBG_LESS_INFO,"[COM] dp switch\n");
		return SDK_CODE_REINIT_DP;
	}

	if (dp_mode_ret != SDK_CODE_OK) return dp_mode_ret;

AE:
	if (algo_common_AE(img_info, algo_result) != SDK_CODE_OK)
	{
		dbg_printf(DBG_LESS_INFO,"[COM] ae converge fail\n");
		return SDK_CODE_AE_NOT_CONVERGE;
	}

	if (ret == SDK_CODE_OK && algo_result->target_type == pix_detect_target_type_face)
	{
		detected_image = img_info;
		detected_face_valid = true;
	}
	return ret;
}

int32_t algo_common_verify(int target_type, void* curr_feature, ALGO_RESULT* algo_result, MSG_REPLY_COMMON_RESULT* verify_data){
    pix_fr_feature_info_t* face_fea = NULL;
    pix_pr_feature_info_t* palm_fea = NULL;
    uint32_t    id = 0;
    int32_t ret = SDK_CODE_INVALID_STATUS;
    float pr_score = 0.0f;

    float palm_recognition_threshold = algo_palm_get_recognition_threshold();
    float face_recognition_threshold = algo_face_get_recognition_threshold();
    uint32_t max_user = db_get_max_user(target_type);

    for (int idx = 0; idx < max_user; idx++) {
        pr_score = 0.0f;
        face_fea = NULL;
        palm_fea = NULL;

        if (target_type == pix_detect_target_type_face) {
            ret = db_read_data(target_type, idx, &id, &face_fea);
            if (ret != SDK_CODE_OK || face_fea == NULL)
                continue;

            ret = pix_cal_fea_sim((pix_fr_feature_info_t*)curr_feature, face_fea, &pr_score);
            if (ret != SDK_CODE_OK) {
                dbg_printf(DBG_LESS_INFO, "[VERIFY][FACE] feature sim fail, ret=%d\n", ret);
                continue;
            }

            /* 原打印 %f 不能打印，此打印暂时留着 */
            printf("\n[FACE] PR_SCORE = ");
            printf_f3(pr_score);
            printf(" (threshold = ");
            printf_f3(face_recognition_threshold);
            printf(")\n");
            algo_result->pr_score = pr_score;

            if (pr_score > face_recognition_threshold) {
                algo_result->verify_err_status = IMG_ERR_STATUS_PASS;
                algo_result->user_id = id;
                verify_data->user_id = id;
				verify_data->type = pix_detect_target_type_face;
                dbg_printf(DBG_LESS_INFO, "[VERIFY][FACE] success, id=%d\n", id);
                return SDK_CODE_OK;
            }
        } else if (target_type == pix_detect_target_type_hand) {
            ret = db_read_data(target_type, idx, &id, &palm_fea);
            if (ret != SDK_CODE_OK || palm_fea == NULL)
                continue;

            ret = pix_cal_fea_sim_palm((pix_pr_feature_info_t*)curr_feature, palm_fea, &pr_score);
            if (ret != SDK_CODE_OK) {
                dbg_printf(DBG_LESS_INFO, "[VERIFY][PALM] feature sim fail, ret=%d\n", ret);
                continue;
            }

			/* 原打印 %f 不能打印，此打印暂时留着 */
            printf("\n[PALM] PR_SCORE = ");
            printf_f3(pr_score);
            printf(" (threshold = ");
            printf_f3(palm_recognition_threshold);
            printf(")\n");
            algo_result->pr_score = pr_score;

            if (pr_score > palm_recognition_threshold) {
                algo_result->verify_err_status = IMG_ERR_STATUS_PASS;
                algo_result->user_id = id;
                verify_data->user_id = id;
				verify_data->type = pix_detect_target_type_hand;
                dbg_printf(DBG_LESS_INFO, "[VERIFY][PALM] success, id=%d\n", id);
                return SDK_CODE_OK;
            }
        } else {
            // unexpected type
            dbg_printf(DBG_MORE_INFO, "[VERIFY] Unknown target_type = %d\n", target_type);
            continue;
        }
    }

    dbg_printf(DBG_LESS_INFO, "[VERIFY] match failed for all users\n");
    return SDK_CODE_MATCH_ERROR;
}

int32_t algo_common_find_duplicate(int target_type, void* curr_feature, uint32_t* dup_id){
    pix_fr_feature_info_t* face_fea = NULL;
    pix_pr_feature_info_t* palm_fea = NULL;
    uint32_t id = 0;
    int32_t  ret = SDK_CODE_INVALID_STATUS;
    float    pr_score = 0.0f;
    uint32_t max_user = db_get_max_user(target_type);

    float face_dedup_threshold = algo_face_get_recognition_threshold() * ENROLL_DEDUP_FACTOR;
    float palm_dedup_threshold = algo_palm_get_recognition_threshold() * ENROLL_DEDUP_FACTOR;

    if (curr_feature == NULL) {
        return SDK_CODE_INVALID_ARG;
    }

    for (uint32_t idx = 0; idx < max_user; idx++) {
        pr_score = 0.0f;

        if (target_type == pix_detect_target_type_face) {
            face_fea = NULL;
            ret = db_read_data(target_type, idx, &id, &face_fea);
            if (ret != SDK_CODE_OK || face_fea == NULL)
                continue;

            ret = pix_cal_fea_sim((pix_fr_feature_info_t*)curr_feature, face_fea, &pr_score);
            if (ret != SDK_CODE_OK)
                continue;

            if (pr_score > face_dedup_threshold) {
                if (dup_id) *dup_id = id;
                dbg_printf(DBG_LESS_INFO, "[ENROLL][FACE] duplicate person, matched id=%u score=%f\n", id, pr_score);
                return SDK_CODE_REPEATED_ENROLL;
            }
        } else if (target_type == pix_detect_target_type_hand) {
            palm_fea = NULL;
            ret = db_read_data(target_type, idx, &id, &palm_fea);
            if (ret != SDK_CODE_OK || palm_fea == NULL)
                continue;

            ret = pix_cal_fea_sim_palm((pix_pr_feature_info_t*)curr_feature, palm_fea, &pr_score);
            if (ret != SDK_CODE_OK)
                continue;

            if (pr_score > palm_dedup_threshold) {
                if (dup_id) *dup_id = id;
                dbg_printf(DBG_LESS_INFO, "[ENROLL][PALM] duplicate person, matched id=%u score=%f\n", id, pr_score);
                return SDK_CODE_REPEATED_ENROLL;
            }
        } else {
            return SDK_CODE_INVALID_ARG;
        }
    }

    return SDK_CODE_OK;
}

//TODO: GET LIB
void algo_common_get_lib(char* lib_info_buf, size_t buf_size){
	const char *palm = pix_palmkit_version();
    const char *face = pix_facekit_version();
	//snprintf(lib_info_buf, buf_size, SVN_VER,VERSION_FORMAT, palm, face);
	snprintf(lib_info_buf, buf_size, VERSION_FORMAT, palm, face, SVN_VER);
	dbg_printf(DBG_LESS_INFO, "Version Info = %s\n", lib_info_buf);
}


int algo_common_set_threshold_level(uint8_t type, uint8_t verify_level, uint8_t liveness_level){
    if (type == pix_detect_target_type_hand){
        return algo_set_palm_threshold_level(verify_level, liveness_level);
	} else if (type == pix_detect_target_type_face){
        return algo_face_set_threshold_level(verify_level, liveness_level);
    } else {
        dbg_printf(DBG_MORE_INFO, "[COMMON] Unknown TYPE Parameter: %d\r\n", type);
        return SDK_CODE_INVALID_ARG;
    }
}