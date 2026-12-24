#include "stdbool.h"

#include "algo_core.h"
#include "algo_common.h"
#include "protocol.h"
#include "lock_uart.h"
#include "app_security.h"
#include "app_storage_img.h"

static bool dbg_img_flag = DISABLE_DEBUG_MODE;
algo_face_result_t face_info __attribute__ ((section(".cm55m_sram_data"), aligned(4)));
pix_pr_feature_info_t hand_info __attribute__ ((section(".cm55m_sram_data"), aligned(4)));
MSG_DBG_IMG dbg_img_info = {};

void algo_save_dbg_img(IMG_INFO img_info, ALGO_RESULT* algo_result, IMG_STATUS_t step)
{
	uint8_t aes_ecb_key[32]={'H','M','X'};
	MSG_COMMAON_HEADER del_data = { .type = dbg_img_info.enroll_type, .user_id = dbg_img_info.enroll_id};
	app_sec_aes256_ecb_encrypt(aes_ecb_key, sizeof(aes_ecb_key), (uint8_t *)img_info.raw_addr1, (uint8_t *)img_info.raw_addr1, img_info.img_w * img_info.img_h);

	if(step == ENROLL_SUCCESS && dbg_img_info.enroll_flag)
		algo_unregister_user_palm_info(&del_data);

	dbg_img_info.enroll_flag = true;
	dbg_img_info.enroll_id = algo_result->user_id;
	dbg_img_info.enroll_type = algo_result->target_type;
	app_storage_img_write(step, (uint8_t*)img_info.raw_addr1, img_info.img_w * img_info.img_h, algo_result);
		
}

int32_t algo_enroll(IMG_INFO img_info, ALGO_RESULT* algo_result, MSG_ENROLL_BY_ID* enroll_data){
	int32_t ret = SDK_CODE_INVALID_STATUS;
	int32_t user_slot;
	uint32_t dup_id = 0;
	bool	reg = true;

	ret = algo_common_detect(img_info,algo_result);
	if (ret!=SDK_CODE_OK) {
		return ret;
	}

	/* host can force a modality (face/hand); skip frames of the other type.
	* returning a non-terminal error keeps the enroll loop retrying. */
	if (enroll_data->type == pix_detect_target_type_face
		|| enroll_data->type == pix_detect_target_type_hand) {
		if (algo_result->target_type != enroll_data->type) {
			dbg_printf(DBG_LESS_INFO, "[ENROLL] forced type=%d but detected=%d, skip frame\n",
					enroll_data->type, algo_result->target_type);
			return SDK_CODE_DETECT_ERROR;
		}
	}

	if (algo_result->target_type == pix_detect_target_type_face) {
		ret = get_face_info(img_info,&face_info,algo_result,reg);
		if(ret!=SDK_CODE_OK){
			if(dbg_img_flag)
				algo_save_dbg_img(img_info, algo_result, ENROLL_FAIL);
			return ret;
		}

		if (algo_face_enroll_dir_taken()) {
			return SDK_CODE_REPEATED_ENROLL;
		}

		/* 自动分配id。多角度补方向时沿用已有用户号，并再写一条特征。 */
		if (enroll_data->user_id == LOCK_ID_AUTO) {
			if (lock_assign_user_id(algo_result->target_type, &enroll_data->user_id) != 0) {
				return SDK_CODE_MEMORY_NOMEMORY;
			}
		}

		user_slot = db_get_info_idx(algo_result->target_type,enroll_data->user_id);
		if (user_slot != INVALID_INDEX && !algo_face_enroll_reuse_id()) {
			return SDK_CODE_REPEATED_ID;
		}

		/* 同一用户补方向时不再按重复人脸拒绝。 */
		if (!algo_face_enroll_reuse_id()) {
			ret = algo_common_find_duplicate(algo_result->target_type, &face_info.fr_feature[0], &dup_id);
			if (ret != SDK_CODE_OK) {
				return ret; /* SDK_CODE_REPEATED_ENROLL when duplicate person */
			}
		}

		ret = db_write_data(algo_result->target_type,enroll_data->user_id,&face_info.fr_feature[0]);

	} else if (algo_result->target_type == pix_detect_target_type_hand) {

		ret = get_palm_info(img_info,&hand_info,algo_result,reg);
		if (ret!=SDK_CODE_OK) {
			if(dbg_img_flag)
				algo_save_dbg_img(img_info, algo_result, ENROLL_FAIL);
			return ret;
		}

		/* 自动分配id */
		if (enroll_data->user_id == LOCK_ID_AUTO) {
			if (lock_assign_user_id(algo_result->target_type, &enroll_data->user_id) != 0) {
				return SDK_CODE_MEMORY_NOMEMORY;
			}
		}

		user_slot = db_get_info_idx(algo_result->target_type,enroll_data->user_id);
		if (user_slot != INVALID_INDEX) {
			return SDK_CODE_REPEATED_ID;
		}

		/* reject same person enrolling under a different id */
		ret = algo_common_find_duplicate(algo_result->target_type, &hand_info, &dup_id);
		if (ret != SDK_CODE_OK) {
			return ret; /* SDK_CODE_REPEATED_ENROLL when duplicate person */
		}

		ret = db_write_data(algo_result->target_type,enroll_data->user_id,&hand_info);
	}

	if(dbg_img_flag)
		algo_save_dbg_img(img_info, algo_result, ENROLL_SUCCESS);

	return ret;
}

int32_t algo_verify(IMG_INFO img_info, ALGO_RESULT* algo_result, MSG_REPLY_COMMON_RESULT* verify_data, int32_t forced_type) {
	bool reg = false;
	int32_t ret = SDK_CODE_INVALID_STATUS;

	ret = algo_common_detect(img_info, algo_result);
	if (ret != SDK_CODE_OK) return ret;

	/* host can force a modality (face/hand); skip frames of the other type. */
	if (forced_type == pix_detect_target_type_face
		|| forced_type == pix_detect_target_type_hand) {
		if (algo_result->target_type != forced_type) {
			dbg_printf(DBG_LESS_INFO, "[VERIFY] forced type=%d but detected=%d, skip frame\n",
					forced_type, algo_result->target_type);
			return SDK_CODE_DETECT_ERROR;
		}
	}

	if (algo_result->target_type == pix_detect_target_type_face) {
		ret = get_face_info(img_info, &face_info, algo_result, reg);
		if (ret != SDK_CODE_OK)
		{
			if(dbg_img_flag)
				algo_save_dbg_img(img_info, algo_result, VERIFY_FAIL);
			return ret;
		}
		return algo_common_verify(pix_detect_target_type_face, &face_info.fr_feature[0], algo_result, verify_data);
	}

	if (algo_result->target_type == pix_detect_target_type_hand) {
		ret = get_palm_info(img_info, &hand_info, algo_result, reg);
		if (ret != SDK_CODE_OK)
		{
			if(dbg_img_flag)
				algo_save_dbg_img(img_info, algo_result, VERIFY_FAIL);
			return ret;
		} 

		return algo_common_verify(pix_detect_target_type_hand,&hand_info, algo_result, verify_data);
	}

	return SDK_CODE_DETECT_ERROR;
}

int32_t algo_unregister_all_info(void){	
	int32_t user_id;
	db_erase_data(ALL_FACE_DATA,user_id);
	db_erase_data(ALL_PALM_DATA,user_id);
    return SDK_CODE_OK;
}

int32_t algo_upload_palm_fea_file(MSG_COMMAON_HEADER* fea_data, MSG_REPLY_UPLOAD_FEA* reply_fea_data){
    uint32_t id = 0;
    void* fea_ptr = NULL;
    uint16_t fea_size = 0;    
	
	if (!fea_data || !reply_fea_data) {
        return SDK_CODE_INVALID_ARG;
	}

    if (fea_data->type != pix_detect_target_type_hand 
		&& fea_data->type != pix_detect_target_type_face) {
        return SDK_CODE_INVALID_ARG;
	}

    uint32_t max_user = db_get_max_user(fea_data->type);
    for (int idx = 0; idx < max_user; idx++) {

        int32_t ret = db_read_data(fea_data->type, idx, &id, &fea_ptr);

        if (ret != SDK_CODE_OK) {
            continue;
		}

        if (id == fea_data->user_id) {
			fea_size = (fea_data->type == pix_detect_target_type_hand) ? UPLOAD_PALM_FEA_SIZE : UPLOAD_FACE_FEA_SIZE;
            memcpy(reply_fea_data->buf, fea_ptr, fea_size);
            return SDK_CODE_OK;
        }
    }
    return SDK_CODE_MATCH_ERROR;
}

int32_t algo_get_all_user_id(const MSG_TYPE_HEADER *req, MSG_REPLY_ALL_USER_ID *out){
    uint32_t count = 0;
	
	if (!req || !out) {
        return SDK_CODE_INVALID_ARG;
	}

    if (req->type != pix_detect_target_type_face 
		&& req->type != pix_detect_target_type_hand) {
        return SDK_CODE_INVALID_ARG;
	}

    memset(out, 0, sizeof(*out));
    dbg_printf(DBG_MORE_INFO, "\n[GET_ALL_USER_ID] Start scanning user IDs (type=%d)\n", req->type);

    uint32_t max_user = db_get_max_user(req->type);
    for (uint32_t idx = 0; idx < max_user; idx++) {
        uint32_t id = 0;
        void *fea = NULL;
        int32_t ret = db_read_data(req->type, idx, &id, &fea);

        if (ret == SDK_CODE_OK) {
            out->buf[count++] = id;
            dbg_printf(DBG_MORE_INFO, "[GET_ALL_USER_ID] Found user_id[%u] = 0x%08X\n", idx, id);
        } else if (ret != SDK_CODE_MEMORY_UNUSE) {
            dbg_printf(DBG_LESS_INFO, "[GET_ALL_USER_ID] db_read_data error at idx=%u, ret=%d\n", idx, ret);
            return ret;
        }

        /* buf capacity = MAX_USER_NUM (this build's profile max) */
        if (count >= MAX_USER_NUM) {
			break;
		}
    }

    out->cnt = count;

    return SDK_CODE_OK;
}

int32_t algo_unregister_user_palm_info(MSG_COMMAON_HEADER* del_data){
	
	uint32_t base_addr = 0;
    app_get_storage_addr(&base_addr);
    uint32_t info_offset = 0;
    uint32_t fea_offset = 0;
    uint32_t fea_size = 0;
	int32_t ret = SDK_CODE_INVALID_STATUS;

    if (del_data == NULL) {
        return SDK_CODE_INVALID_ARG;
	}

    if (del_data->type != pix_detect_target_type_hand 
		&& del_data->type != pix_detect_target_type_face) {
        return SDK_CODE_INVALID_ARG;
	}
    
    if (del_data->type == pix_detect_target_type_hand) {
		ret = db_erase_data(ONE_PALM_DATA,del_data->user_id);
    } else if (del_data->type == pix_detect_target_type_face) {
		ret = db_erase_data(ONE_FACE_DATA,del_data->user_id);
    }

    return ret;
}

int32_t algo_enroll_feature(MSG_ENROLL_BY_FEA* enroll_fea_data){
    int32_t user_slot;
	int32_t ret = SDK_CODE_INVALID_STATUS;
 
    dbg_printf(DBG_MORE_INFO, "[ALGO ENROLL] Receive data -> type=%d, user_id=%u\r\n",enroll_fea_data->info.type, enroll_fea_data->info.user_id);
 
	user_slot = db_get_info_idx(enroll_fea_data->info.type,enroll_fea_data->info.user_id);
	if (user_slot != INVALID_INDEX) {
		return SDK_CODE_REPEATED_ID;
	}

    if (enroll_fea_data->info.type == pix_detect_target_type_face 
		|| enroll_fea_data->info.type == pix_detect_target_type_hand) {
		/* feature-file enroll does NOT run duplicate-person detection on purpose:
		 * fea files are offline/tool-generated imports/test data. Only the
		 * camera path (algo_enroll) rejects same-person-different-id. */
        ret = db_write_data(enroll_fea_data->info.type, enroll_fea_data->info.user_id, enroll_fea_data->buf);
    } else {
        dbg_printf(DBG_LESS_INFO, "[ALGO ENROLL] Unknown type=%d\r\n", enroll_fea_data->info.type);
        ret = SDK_CODE_INVALID_ARG;
    }
 
    return ret;
}

int32_t algo_dbg_img_mode(DBG_IMG_t img_type)
{
	MSG_COMMAON_HEADER del_data = { .type = dbg_img_info.enroll_type, .user_id = dbg_img_info.enroll_id};

	if (img_type == ENABLE_DEBUG_MODE)
	{

		if (dbg_img_flag && dbg_img_info.enroll_flag)
			algo_unregister_user_palm_info(&del_data);

		dbg_img_flag = ENABLE_DEBUG_MODE;
		
		memset(&dbg_img_info, 0x00, sizeof(dbg_img_info));
	}
	else
	{
		if(dbg_img_flag && dbg_img_info.enroll_flag)
		{
			algo_unregister_user_palm_info(&del_data);
			memset(&dbg_img_info, 0x00, sizeof(dbg_img_info));
		}
		dbg_img_flag = DISABLE_DEBUG_MODE;
	}
	dbg_printf(DBG_MORE_INFO, "DBG IMG Mode:%d(ENABLE_DEBUG_MODE(0x01)、DISABLE_DEBUG_MODE(0x00))\r\n", dbg_img_flag);
	return SDK_CODE_OK;
}

