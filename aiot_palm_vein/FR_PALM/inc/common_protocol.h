#ifndef __COMMON_PROTOCOL__
#define __COMMON_PROTOCOL__

/*
 * IMPORTANT: this header defines the host<->firmware wire format.
 * The FIELD LAYOUT of every fixed struct here (MSG_ENROLL_BY_ID, MSG_VERIFY,
 * MSG_REPLY_GET_MAX_USER_NUM, MSG_REPLY_COMMON_RESULT, ...) MUST match the host
 * tool's copy. When you change such a struct, sync the change to the host too.
 *
 * Two intentional differences vs. the host copy:
 *  1) The host keeps its encryption structs in face_pv_protocol.h, so this
 *     firmware copy is NOT byte-for-byte the same file as the host's.
 *  2) MSG_REPLY_ALL_USER_ID.buf[] is sized to MAX_USER_NUM here (firmware's
 *     profile max) but to a fixed cap on the host. That is safe because the
 *     GET_ALL_USERID reply is VARIABLE length (cnt-driven), so the array size
 *     is just buffer capacity, not part of the wire layout.
 *
 * Apart from MSG_REPLY_ALL_USER_ID's capacity, keep wire structs INDEPENDENT of
 * the build memory profile (MEM_PROFILE_8M/16M); the host has no MEM_PROFILE.
 */

#include "pix_algokit_public_type.h"
#include "db.h"

#define VERSION_INFO_BUFFER_SIZE (32)
#define UPLOAD_PALM_FEA_SIZE (820)
#define UPLOAD_FACE_FEA_SIZE (1044)

/*
 * GET_ALL_USERID is returned in ONE packet (no pagination needed) and uses a
 * VARIABLE length on the wire (cnt*4 + 4 bytes). Because the wire length is
 * driven by 'cnt', the buf[] array CAPACITY does not have to match between
 * host and firmware - only the field order (cnt, then ids) must match.
 *
 * Firmware sizes buf[] to MAX_USER_NUM (this build's profile max) so it does
 * not waste SRAM. The host sizes buf[] to a fixed MAX_USER_ID_CAPACITY (4000,
 * the bitmap hard cap) because the host does not know MEM_PROFILE.
 *   - length field is 2 bytes  -> up to 65535 bytes payload
 *   - FW reply buffer is image-sized (DEBUG_IMG_BUF_SIZE = 32768)
 *   - host rx_buf is DEBUG_IMG_FILE_BUF_SIZE(32768)+8
 * Worst case 4000 ids = 4000*4 + 4 = 16004 bytes, which fits all buffers above.
 */

typedef enum{
	DISABLE_DEBUG_MODE = 0x00,
	ENABLE_DEBUG_MODE
} DBG_IMG_t;

typedef enum{
	ENROLL_SUCCESS,
	ENROLL_FAIL,
	VERIFY_FAIL
} IMG_STATUS_t;

#pragma pack(1)

typedef struct {
    int16_t state; // corresponding to FACE_STATE_* 
    // position
    int16_t box_x1; // in pixel
    int16_t box_y1;
    int16_t box_x2; 
    int16_t box_y2; 
    // pose 
    int16_t yaw;    //[PALM] Image Quality,[FACE]up and down in vertical orientation 
    int16_t pitch;  //[PALM] Liveness,[FACE]right or left turned in horizontal orientation 
    int16_t roll;   //[PALM] No decide,[FACE]slope 
    int16_t target_type; // currently detected modality: 0=face, 3=hand, 100=none/undefined
} MSG_NOTE;

//Enroll SINGLE BY ID
// type: pix_detect_target_type_face(0)/hand(3) forces a modality;
//       pix_detect_target_type_undefine(100) = auto-detect by image.
// Backward compatible: legacy host omits 'type', FW defaults to undefine.
typedef struct {
    uint32_t    user_id;
    uint8_t     timeout;
    uint8_t     type;
} MSG_ENROLL_BY_ID;

//VERIFY
// type: same semantics as MSG_ENROLL_BY_ID.type (0/3 force, 100 auto).
typedef struct {
    uint8_t     timeout;
    uint8_t     type;
} MSG_VERIFY;

//REPLY: VERIFY 
typedef struct {
	uint8_t     type; 
    uint32_t user_id;
} MSG_REPLY_COMMON_RESULT;

//REQUEST: UPLOAD FEATURE FILE / DELETE USER BY ID
typedef struct {
    uint8_t     type; 
    uint32_t    user_id;
} MSG_COMMAON_HEADER;

typedef struct {
    uint8_t buf[UPLOAD_FACE_FEA_SIZE];
} MSG_REPLY_UPLOAD_FEA;

//ENROLL BY FEATURE FILE
typedef struct {
    MSG_COMMAON_HEADER info;
    uint8_t buf[UPLOAD_FACE_FEA_SIZE];
} MSG_ENROLL_BY_FEA;

//TODO LIST
//GET ALL USER ID (palm or face)
typedef struct
{
    uint8_t type;
} MSG_TYPE_HEADER;

typedef struct
{
    uint32_t cnt;
    uint32_t buf[MAX_USER_NUM];   /* firmware sizes to its profile max */
} MSG_REPLY_ALL_USER_ID;

//GET VERSION + GET LIB
typedef struct {
    uint8_t version_info[VERSION_INFO_BUFFER_SIZE]; //spec >>> 32 Bytes
}MSG_REPLY_VERSION_DATA;

//GET MAX USERS
typedef struct {
    uint16_t max_palm_user_num;  // Max palm(left+right) slots that can be registered
    uint16_t max_face_user_num;  // Max face slots that can be registered
} MSG_REPLY_GET_MAX_USER_NUM;

//SET ACTIVE ALGO MODALITY (runtime)
// type: pix_detect_target_type_face(0)/hand(3)/undefine(100 = auto).
typedef struct {
    uint8_t type;
} MSG_SET_ALGO_MODE;

typedef struct {
    uint8_t key_type;
    uint8_t key_len;
    uint8_t permanent_key[32];
}MSG_ENC_PERMANENT_KEY;

typedef struct {
    uint8_t key_type;
    uint8_t key_len;
    uint8_t salt[12];
}MSG_ENC_SESSION_KEY;

typedef struct {
    uint8_t key_type;
    uint8_t verify_type;
    uint8_t verify_data[128];
}MSG_ENC_KEY_VERIFICATION;

typedef struct {
    uint8_t key_type;
}MSG_UPDATE_REQUEST;

typedef struct{
	uint8_t seed[4];
	uint8_t mode;
	uint8_t crttime[4];
	uint8_t power_mode;
	uint8_t reserved[2];
} MSG_INIT_ENCRYPTION_DATA;

typedef struct { 
    uint8_t enc_key_number[32];
} MSG_ENC_KEY_NUMBER_DATA;

typedef struct 
{
	int32_t		enroll_type;
	uint32_t	enroll_idx;
	uint32_t	verify_idx;
	uint32_t	enroll_id;
	bool		enroll_flag;
} MSG_DBG_IMG;

typedef struct
{
	uint8_t upload_image_idx[4]; // upload image inddex, int -> [o1 o2 o3 o4] 
	uint8_t upload_image_offset[4]; // upload image offset, int -> [o1 o2 o3 o4] 
	uint8_t upload_image_size[4]; // upload image size, int -> [s1 s2 s3 s4] 
} MSG_UPLOAD_DBG_IMG;

typedef struct
{
	uint8_t upload_meta_idx[4]; // upload image inddex, int -> [o1 o2 o3 o4] 
} MSG_UPLOAD_DBG_META;

typedef struct{
    int32_t         target_type;               // 4 detect target type
    int32_t         enroll_err_status;         // 4 enroll status
    int32_t         verify_err_status;         // 4 verify status
    int32_t         img_quality;               // 4 pixtalk quality value
    int32_t         bbox[4];                   // 16 bbox (x1,y1)-(x2,y2)
    int32_t         recg_box[8];               // 32 recognize bbox (x1,y1)...(x4,y4)
    int32_t         roi_box[4];                // 16 (MINx1,MINy1)-(MAXx2,MAXy2)
    uint32_t        user_id;                   // 4 enroll id
    uint32_t        timer;                     // 4 timer
    float           live_score;                // 4 palm/face liveness score
    float           pr_score;                  // 4 compare score
    float           angle;                     // 4 the angle from pixtalk lib
    uint16_t        ae_target;                 // 2 AE target value
    uint16_t        distance;                  // 2 distance from pix lib
    char            md5[33];                   // 33 md5 checksum
    uint8_t         fea[PIX_FR_FEATURE_BYTES]; // 1024 feature bytes (face/palm)
    float           face_up_down;              // 4 Face pitch angle (looking up / down)
    float           face_left_right;           // 4 Face yaw angle (turning left / right)
    float           face_roll;                 // 4	Face roll angle (tilting head))
    uint8_t         reserve[875];              // 2048 - (1161 + 12 = 1173) → 2048-1173=875
} ALGO_RESULT;

#pragma pack()

#endif // __COMMON_PROTOCOL__