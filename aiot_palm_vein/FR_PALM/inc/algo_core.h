#ifndef __ALGO_CORE__
#define __ALGO_CORE__

#include "db.h"
#include "common_protocol.h"

int32_t algo_enroll(IMG_INFO img_info, ALGO_RESULT* algo_result, MSG_ENROLL_BY_ID* enroll_data);
int32_t algo_verify(IMG_INFO img_info, ALGO_RESULT* algo_result, MSG_REPLY_COMMON_RESULT* verify_data, int32_t forced_type);
int32_t algo_unregister_all_info(void);
int32_t algo_upload_palm_fea_file(MSG_COMMAON_HEADER* fea_data, MSG_REPLY_UPLOAD_FEA* reply_fea_data);
int32_t algo_get_all_user_id(const MSG_TYPE_HEADER *req, MSG_REPLY_ALL_USER_ID *out);
int32_t algo_unregister_user_palm_info(MSG_COMMAON_HEADER* del_data);
int32_t algo_enroll_feature(MSG_ENROLL_BY_FEA* enroll_fea_data);
int32_t algo_dbg_img_mode(DBG_IMG_t img_type);
#endif // __ALGO_CORE__