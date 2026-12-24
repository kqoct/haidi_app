#ifndef __ALGO_PALM__
#define __ALGO_PALM__

#include <stdbool.h>

#include "app_storage.h"
#include "algo_types.h"
#include "common_protocol.h"

#include "pix_palmkit_api.h"
#include "pix_algokit_public_type.h"

int32_t init_palm_model(void);
int32_t get_palm_info(IMG_INFO img_info, pix_pr_feature_info_t *hand_info, ALGO_RESULT* algo_result,bool reg);
float 	algo_palm_get_recognition_threshold(void);
float 	algo_palm_get_liveness_threshold(void);
int 	algo_set_palm_threshold_level(uint8_t verify_level, uint8_t liveness_level);
#endif  //__ALGO_PALM__