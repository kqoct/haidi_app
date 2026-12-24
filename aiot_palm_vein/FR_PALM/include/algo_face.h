#ifndef __ALGO_FACE__
#define __ALGO_FACE__

#include <stdbool.h>

#include "app_storage.h"
#include "algo_types.h"
#include "common_protocol.h"

#include "pix_facekit_api.h"
#include "pix_algokit_public_type.h"

#define CARE_INSIDE_IMAGE_PERSON_NUM 1

/* Keep all detection boxes; this application analyzes only the cared-for faces. */
typedef struct {
    pix_coord_info_t coord;
    pix_liveness_info_t liveness[CARE_INSIDE_IMAGE_PERSON_NUM];
    pix_fr_feature_info_t fr_feature[CARE_INSIDE_IMAGE_PERSON_NUM];
} algo_face_result_t;
//THE PIXTALK DEFINE MASK THRESHOLD
#define MASK_THRESHOLD (0.2)

int32_t init_face_model(IMG_INFO img_info);
int32_t get_face_info(IMG_INFO img_info,algo_face_result_t *face_info, ALGO_RESULT* algo_result,bool reg);
float   get_face_distance(float face_box[4]);
float 	algo_face_get_recognition_threshold(void);
float 	algo_face_get_liveness_threshold(void);
int		algo_face_set_threshold_level(uint8_t verify_level, uint8_t liveness_level);
/* msg_dir: 0 正脸；0x01/0x02/0x04/0x08/0x10 为中右左下上。reuse=1 时同一用户号再写一条特征。 */
void	algo_face_set_enroll_dir(uint8_t msg_dir, int reuse, int dir_taken);
int		algo_face_enroll_reuse_id(void);
int		algo_face_enroll_dir_taken(void);
#endif // __ALGO_PALM__