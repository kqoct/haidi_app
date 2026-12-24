#ifndef __ALGO_COMMON__
#define __ALGO_COMMON__

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>

#include "WE2_device.h"
#include "app_platform.h"
#include "hx_drv_scu.h"
#include "ethosu_driver.h"

#include "pix_algokit_public_type.h"

#include "algo_core.h"
#include "algo_face.h"
#include "algo_palm.h"
#include "algo_types.h"

#include "ae.h"

#ifdef TRUSTZONE_SEC
#define U55_BASE	BASE_ADDR_APB_U55_CTRL_ALIAS
#else
#ifndef TRUSTZONE
#define U55_BASE	BASE_ADDR_APB_U55_CTRL_ALIAS
#else
#define U55_BASE	BASE_ADDR_APB_U55_CTRL
#endif
#endif

#define CURRENT_HARDWARE_INFO_BYTES PIX_WE2_HARDWARE_INFO_BYTES
#define CURRENT_LICENSE_BYTES PIX_WE2_LICENCE_BYTES

/* ------------------------------------------------------------------------
 * Compile-time algorithm modality, selected by ALGO_MODE in app_main.mk.
 *   ALGO_MODE=PALM       -> product 31, init palmkit only
 *   ALGO_MODE=FACE       -> product 33, init facekit (+lazy) only
 *   ALGO_MODE=PALM_FACE  -> product 32, init both (runtime switchable)
 * pix_set_detect_mode() can only switch within the product's capability,
 * so runtime switching is meaningful only in the PALM_FACE build.
 * ------------------------------------------------------------------------ */
#include "pix_facekit_api.h"   /* pix_set_product_id / pix_set_detect_mode / pix_get_current_detect_mode */

#if defined(ALGO_MODE_PALM)
    #define ALGO_PRODUCT_ID    pix_product_id_we2_palm        /* 31 */
    #define ALGO_INIT_PALM     1
    #define ALGO_INIT_FACE     0
#elif defined(ALGO_MODE_FACE)
    #define ALGO_PRODUCT_ID    pix_product_id_we2_face        /* 33 */
    #define ALGO_INIT_PALM     0
    #define ALGO_INIT_FACE     1
#elif defined(ALGO_MODE_PALM_FACE)
    #define ALGO_PRODUCT_ID    pix_product_id_we2_palm_face   /* 32 */
    #define ALGO_INIT_PALM     1
    #define ALGO_INIT_FACE     1
#else
    #error "ALGO_MODE not set: define ALGO_MODE_PALM / ALGO_MODE_FACE / ALGO_MODE_PALM_FACE in app_main.mk"
#endif


void    algo_common_get_lib(char* lib_info_buf, size_t buf_size);
void    algo_common_dump_coord(IMG_INFO img_info,pix_coord_info_t *coord_info, ALGO_RESULT* algo_result);
/* Available before SDK initialization. IR: 235520 bytes; second: 460800-byte
 * DMA capacity (307200-byte image). Special 20261207 SDK only: inference can
 * overwrite IR and second's first 71680 bytes. Refill both before each run. */
uint8_t *algo_sensor1_1092_buffer(void);
uint8_t *algo_sensor2_0360_buffer(void);
int32_t algo_common_init(IMG_INFO img_info);
int32_t algo_common_detect(IMG_INFO img_info,ALGO_RESULT* algo_result);
/* Consume this frame's successful face detection once, before shared images change. */
int32_t algo_common_get_face_coord(IMG_INFO img_info, pix_coord_info_t *coord);
int32_t algo_common_verify(int target_type, void* curr_feature, ALGO_RESULT* algo_result, MSG_REPLY_COMMON_RESULT *verify_data);

/* runtime: switch active detection modality.
 * type = pix_detect_target_type_face(0) / hand(3) / undefine(100 = auto).
 * Returns SDK_CODE_OK; returns an error (and leaves SDK state untouched) if the
 * compiled product does not have the requested capability. */
int32_t           algo_common_set_active_modality(uint8_t type);
pix_detect_mode_e algo_common_get_active_modality(void);
/**
 * @brief	1:N scan the DB of target_type to detect "same person already enrolled
 * 			under another id" before registering. Reuses recognition similarity.
 * @param[in]	target_type	face or hand
 * @param[in]	curr_feature	pointer to freshly extracted feature
 * 				(pix_fr_feature_info_t* for face, pix_pr_feature_info_t* for hand)
 * @param[out]	dup_id	(optional) the existing user id this person matched
 * @return	SDK_CODE_OK : not a duplicate, ok to enroll
 * 			SDK_CODE_REPEATED_ENROLL : same person already enrolled
 * 			SDK_CODE_INVALID_ARG : bad argument / type
 */
int32_t algo_common_find_duplicate(int target_type, void* curr_feature, uint32_t* dup_id);
int32_t algo_common_AE(IMG_INFO img_info,ALGO_RESULT* algo_result);
int 	algo_common_set_threshold_level(uint8_t type, uint8_t verify_level, uint8_t liveness_level);
#endif // __ALGO_COMMON__