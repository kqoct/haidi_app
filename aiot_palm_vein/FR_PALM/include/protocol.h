#ifndef __PROTOCOL__
#define __PROTOCOL__

#include <stdint.h>
#include <string.h>

#include "ae.h"
#include "algo_core.h"
#include "security.h"

#include "app_api.h"
#include "app_cisdp_cfg.h"
#include "app_datapath.h"
#include "app_xdma_cfg.h"

#include "app_uart.h"
#include "app_security.h"
#include "ccitt_crc16.h"

/// @brief  SPI、UART TRANSFORM PROTOCOL ADDRESS
#define DATA_TYPE_PALM_METADATA (0x4A)
#define DATA_TYPE_PALM_REPLY  (0x4B) 

/// @brief COMMON RX FORMAT OFFSET
#define RX_SYNCWORD (0xEFAA)
#define RX_SYNCWORD0 (0xEF)
#define RX_SYNCWORD1 (0xAA)
#define RX_PROTOCOL_SIZE (2048)
#define RX_SYNCWORD_MSB_OFFSET (0)
#define RX_SYNCWORD_LSB_OFFSET (1)
#define RX_MSGID_OFFSET        (2)
#define RX_DATASIZE_MSB_OFFSET (3)
#define RX_DATASIZE_LSB_OFFSET (4)
#define RX_DATASIZE_DATA_OFFSET (5)

/// @brief COMMON TX FORMAT OFFSET
#define TX_SYNCWORD_MSB_OFFSET (0)
#define TX_SYNCWORD_LSB_OFFSET (1)
#define TX_MSGID_OFFSET        (2)
#define TX_DATASIZE_MSB_OFFSET (3)
#define TX_DATASIZE_LSB_OFFSET (4)
#define TX_MID_OFFSET          (5)
#define TX_RESULT_OFFSET       (6)
#define TX_REPLY_DATA_OFFSET   (7)

/// @brief COMMON RX SIZE
#define RX_SYNCWORD_SIZE (2)
#define RX_MSGID_SIZE    (1)
#define RX_DATA_LEN_SIZE (2)
#define RX_CHECKSUM_SIZE (1)
#define RX_HEADER_SIZE   (RX_SYNCWORD_SIZE+RX_MSGID_SIZE+RX_DATA_LEN_SIZE)

/// @brief COMMON TX SIZE
#define TX_SYNCWORD_SIZE (2)
#define TX_MSGID_SIZE    (1)
#define TX_DATA_LEN_SIZE (2)
#define TX_MID_SIZE      (1)
#define TX_RESULT_SIZE   (1)
#define TX_CHECKSUM_SIZE (1)
#define TX_NID_SIZE      (1)
#define TX_REPLY_FORMAT_SIZE (TX_SYNCWORD_SIZE+TX_MSGID_SIZE+TX_DATA_LEN_SIZE+TX_MID_SIZE+TX_RESULT_SIZE+TX_CHECKSUM_SIZE)
#define TX_CHECKSUM_FORMAT_SIZE (TX_MSGID_SIZE+TX_DATA_LEN_SIZE+TX_MID_SIZE+TX_RESULT_SIZE)

/// @brief  NOTE TX FORMAT SIZE
#define TX_NOTE_COMMON_SIZE (TX_SYNCWORD_SIZE+TX_MSGID_SIZE+TX_DATA_LEN_SIZE+TX_NID_SIZE+TX_CHECKSUM_SIZE)
#define TX_NOTE_READY_DATA_SIZE (TX_NID_SIZE)

/// @brief  NOTE TX FORMAT OFFSET
#define TX_NOTE_MSGID_OFFSET (2)
#define TX_NOTE_SIZE_MSB_OFFSET (3)
#define TX_NOTE_SIZE_LSB_OFFSET (4)
#define TX_NOTE_NID_OFFSET (5)
#define TX_NOTE_DATA_OFFSET (6)

#define TX_NOTE_READY_CHECKSUM_OFFSET (6)

/// @brief  NOTE TX PARAMETER
#define NOTE_SCALE_AREA_RATIO (0.8) 
#define AREA_MIN_X_SIZE       (128)
#define AREA_MIN_Y_SIZE       (128)

/// @brief ENROLL BY ID OFFSET
#define RX_ENROLL_BY_ID_USER_ID_OFFSET  (5)
#define RX_ENROLL_BY_ID_TIMEOUT_OFFSET  (9)
#define RX_ENROLL_BY_ID_CHECKSUM_OFFSET (10)

#define TX_ENROLL_PALM_CHECKSUM_OFFSET (7)

/// @brief VERIFY OFFSET
#define RX_VERIFY_TIMEOUT_OFFSET (5)
#define RX_VERIFY_CHECKSUM_OFFSET (6)

#define TX_VERIFY_PALM_CHECKSUM_OFFSET (12)



/// @brief ENROLL A PALM FEA FILE OFFSET
#define RX_ENROLL_PALM_FEA_FILE_TYPE_OFFSET (5)
#define RX_ENROLL_PALM_FEA_FILE_ID_OFFSET (6)
#define RX_ENROLL_PALM_FEA_FILE_DATA_OFFSET (10)
#define TX_ENROLL_PALM_FEA_FILE_CHECKSUM_OFFSET (10)



/// @brief UPLOAD A PALM FEA FILE OFFSET
#define UPLOAD_FEA_TYPE_SIZE      (1)


/// @brief COMMON TYPE AND ID OFFSET
#define RX_COMMON_TYPE_OFFSET (5)
#define RX_COMMON_ID_OFFSET (6)


/// @brief ENROLL TYPE
#define FACE_ENROLL_TYPE (1)
#define PALM_ENROLL_TYPE (2)

/// @brief DEBUG MODE OFFSET
#define GET_DEBUG_INFO_CHECKSUM_OFFSET (11)

/// @brief DEBUG MODE PARAMETER
#define ENABLE_DEBUG_MODE (1)
#define DISABLE_DEBUG_MODE (0)
#define DBG_INFO_SIZE   (8000)

/// @brief POWERDOWN OFFSET
#define TX_POWERDOWN_CHECKSUM_OFFSET (7)


/// @brief DELETE ALL USER OFFSET
#define TX_DELETE_ALL_USER_CHECKSUM_OFFSET (7)


/// @brief THRESHOLD LEVEL OFFSET
#define  RX_SET_THRESHOLD_TYPE  (5)
#define  RX_VERIFY_THRESHOLD_LEVEL_OFFSET      (6)
#define  RX_LIVENESS_THRESHOLD_LEVEL_OFFSET    (7)
#define  TX_THRESHOLD_LEVEL_CHECKSUM_OFFSET    (7)

/// @brief SET ALGO MODE OFFSET
#define  RX_SET_ALGO_MODE_TYPE_OFFSET          (5)
#define  TX_SET_ALGO_MODE_CHECKSUM_OFFSET      (7)

/// @brief INIT ENCRYPTION
#define  TX_INIT_ENCRYPTION_CHECKSUM_OFFSET      (27)


/// @brief VERSION OFFSET
#define TX_VERSION_OFFSET (39)


/// @brief GET USER INFO OFFSET
#define TX_GET_USER_INFO_OFFSET (44)

/// @brief GET USER INFO OFFSET
#define TX_CHECKSUM_GET_MAX_USERS_OFFSET (9)

/// @brief SNAPSHOOT IMG
#define TRANS_JPEG_MODE (0)
#define JPEG_MODE (0)
#define RAW_MODE  (1)
#define TRANS_RAW_MODE (1)

///@brief debug img mode
#define TX_RAW_CHECKSUM_OFFSET   (235527)    
#define TX_META_CHECKSUM_OFFSET  (25)
#define TRANS_IMG_WDG_TIMER         (45000)
#define TRANS_META_WDG_TIMER        (10000)

///@brief security AES offset
#define RX_SEC_MODE_OFFSET (9)
#define RX_SEC_DATASIZE_MSB_OFFSET (2)
#define RX_SEC_DATASIZE_LSB_OFFSET (3)
#define TX_SEC_DATASIZE_MSB_OFFSET (2)
#define TX_SEC_DATASIZE_LSB_OFFSET (3)
#define TX_SEC_DATA_OFFSET         (4)

/// @brief ASSA security offset
#define ERR_STATUS_SIZE             (1)
#define RND_NUMBER_SIZE (6)
#define SALT_SIZE                   (12)
#define PERMANENT_KEY_SIZE          (32)
#define RX_KEY_TYPE_OFFSET          (5)
#define RX_KEY_VERIFY_TYPE_OFFSET   (6)

#define TX_SEC_MID_OFFSET           (2)
#define TX_SEC_DATASIZE_MSB_OFFSET  (3)
#define TX_SEC_DATASIZE_LSB_OFFSET  (4)
#define TX_SEC_ERR_STATUS           (5)
#define TX_SEC_DATA_OFFSET          (6)

/// @brief REPLY RESULT
#define MR_SUCCESS                  (0)
#define MR_REJECTED                 (1)
#define MR_ABORTED                  (2)
#define MR_FAILED4_CAMERA           (4)
#define MR_FAILED4_UNKNOWNREASON    (5)
#define MR_FAILED4_INVALIDPARAM     (6)
#define MR_FAILED4_NOMEMORY         (7)
#define MR_FAILED4_UNKNOWNUSER      (8)
#define MR_FAILED4_MAXUSER          (9)
#define MR_FAILED4_FACEENROLLED     (10)
#define MR_FAILED4_LIVENESSCHECK    (12)
#define MR_FAILED4_TIMEOUT          (13)
#define MR_FAILED4_AUTHORIZATION    (14)
#define MR_FAILED4_REPEATED_ID		(15)
#define MR_FAILED4_READ_FILE        (19)
#define MR_FAILED4_WRITE_FILE       (20)
#define MR_FAILED4_NO_ENCRYPT       (21)

#define REPLY_SUCCESS (0x00)
#define REPLY_FAIL    (0xFF)
#define REPLY_EMPYT_STORAGE    (0x04)

#define USER_NAME_SIZE (32)

#define SENSOR_IMG_WIDTH DP_HW5X5_OUT_WIDTH
#define SENSOR_IMG_HEIGHT DP_HW5X5_OUT_HEIGHT
#define SENSOR_IMG_SIZE (WDMA3_SIZE)
#define VERSION_INFO_BUFFER_SIZE (32)
#define LIB_VERSION_INFO_BUFFER_SIZE (20)

typedef enum
{
	BAUD_38400 = 38400,
	BAUD_115200 = 115200,
	BAUD_921600 = 921600,
	BAUD_1000000 = 1000000
} BAUD_RATE_E;

typedef enum
{
    UART = 0x01,
    SPI  = 0x10,           
} PROTOCOL_SEND;

typedef enum
{
    NO_ERROR,
    DECRYPTION_FAIL,
} ENCRYPT_ERR_STATUS;

typedef enum
{
    LOWEST = 0x00,
    LOWER        ,
    NORMAL       ,
    HIGHER       ,
    HIGHEST      ,
} THRESHOLD_LEVEL;

typedef enum
{
    NID_READY           		= 0x00,
    NID_NOTE_STATE                    ,
    MID_UNKNOWERROR                   ,
    NID_OTA_DONE                      ,
    NID_JPEG                          ,
    NID_META                          ,
    NID_AUTHORIZATION           = 0x08    
} NOTE_CMD;

typedef enum
{
    STATE_NORMAL    =0x00,
    STATE_NO_DETECT     ,
    STATE_TOO_UP        ,
    STATE_TOO_DOWN      ,
    STATE_TOO_LEFT      ,
    STATE_TOO_RIGHT     ,
    STATE_TOO_FAR       ,
    STATE_TOO_CLOSE     ,
}NOTE_DATA_STATUS;

typedef enum
{
    MID_NOTE                    = 0x01,
    MID_IMAGE                         ,
    MID_VERIFY           		= 0x12,
    MID_SNAPIMAGE               = 0x16,
    MID_GETSAVEDIMAGE                 ,
    MID_UPLOADIMAGE                   ,
    MID_ENROLL_SINGLE_BY_ID     = 0x1C,
    MID_ENROLL_SINGLE           = 0x1D,
    MID_UPLOAD_A_FEA_FILE       = 0x1E,
    MID_ENROLL_A_FEA_FILE       = 0x1F,
    MID_GET_VERSION             = 0x30,
    MID_DELUSER	              	= 0x20,
    MID_DELETE_ALL_USERS        = 0x21,
    MID_GETUSERINFO                   ,
    MID_GET_ALL_USERID          = 0x24,
    MID_GET_MAX_USERS                 ,
    MID_DELETE_ALL_USERS_IMPROVED     ,
    MID_START_OTA               = 0x40,
	MID_RESET_AUTOBAUD			= 0x41,
	MID_SET_CURRENT_AUTOBAUD	= 0x42,
    MID_INIT_ENCRYPTION         = 0x50,
    MID_SET_RELEASE_ENC_KEY     = 0x52,
	MID_SET_THRESHOLD_LEVEL     = 0xD4,
    MID_SET_ALGO_MODE           = 0xD5,
    MID_ENC_PACKET              = 0xE1,
	MID_KEY_EXCHANGE_REQUEST    = 0xE2,
    MID_ENC_KEY_VERIFICATION    = 0xE3,
    MID_KEY_UPDATE_REQUEST      = 0xE4,
	MID_POWERDOWN               = 0xED,
    MID_GET_HARDWARE_INFO       = 0xEE,
    MID_DEBUG_MODE              = 0xF0,
    MID_GET_DEBUG_INFO                ,
    MID_UPLOAD_DEBUG_INFO             ,
    MID_GETLIBRARY_VERSION            ,
    MID_DEBUG_IMG_FILE_MODE           ,
    MID_UPLOAD_DEBUG_IMG_RAW_FILE     ,
    MID_UPLOAD_DEBUG_IMG_META_FILE    ,
    MID_GET_DEBUG_IMG_FILE_INFO       ,
	MID_SHOW_DEBUG_MENU_ITEM		  ,
} COMM_CMD_E;

/**
 * \enum UARTCOMM DBG CMD
 * \brief 
 */
typedef enum
{
	DBG_IR_LED_ON	     	  	= 0xA0,
	DBG_IR_LED_OFF 	  	              ,
    DBG_SEND_PROTOCOL_MODE            ,
} DBG_CMD;

typedef enum{
    MODE_PLAINTEXT,
    MODE_ECB_ENCRYPTED,
    MODE_CBC_ENCRYPTED,
    MODE_GCM_ENCRYPTED,
}ENCRYPT_MODE;

typedef struct {
    uint32_t p0; // select menu index
    uint32_t p1;
    uint32_t p2;
} MSG_DEBUG_MENU_ITEM;

/* Shared with the lock UART path. Keep AE targets next to the capture API. */
#define ENROLL_AE_TARGET (0x6E)
#define VERIFY_AE_TARGET (0x6E)

/* HM1092 then HM0360. image->raw_addr1 is IR 640x368, raw_addr2 is the second camera. */
int32_t protocol_capture_pair(IMG_INFO *image, uint32_t *jpg_addr, uint32_t *jpg_size);

int32_t protocol_generate_xorchecksum(uint8_t *aBuf, uint32_t aSize, uint8_t *checksum);
uint16_t protocol_reply_upload_a_fea_file(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_bufsize);
void    protocol_reply_enroll_by_id(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void    protocol_reply_verify(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void    protocol_reply_delete_all_user(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void    protocol_reply_firmware_version(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void    protocol_reply_start_ota(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void    protocol_reply_key_exchange_request(uint8_t *header_buf, uint32_t header_buf_size, uint8_t *reply_packet, uint32_t* reply_packet_size,ENCRYPT_MODE* security_mode);
void    protocol_reply_enc_key_verification(uint8_t *header_buf, uint32_t header_buf_size, uint8_t *reply_packet, uint32_t* reply_packet_size);
void    protocol_send_update_request(uint8_t *reply_packet, uint32_t *reply_packet_size);
void    protocol_send_decrypt_fail(uint8_t *reply_packet, uint32_t *reply_packet_size);
void    protocol_reply_checksum_error(uint8_t *header_buf, uint32_t header_buf_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void    protocol_reply_init_encryption(uint8_t *header_buf, uint32_t header_buf_size, uint8_t *reply_packet, uint32_t reply_packet_size,ENCRYPT_MODE* security_mode);
void    protocol_reply_set_threshold_level(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void    protocol_reply_set_algo_mode(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void    protocol_reply_get_max_users(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void    protocol_reply_delete_user(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void 	protocol_reply_enroll_a_fea_file(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void 	protocol_reply_get_all_user_id(uint8_t *recv_packet, uint32_t recv_packet_size,uint8_t *reply_packet, uint32_t *reply_packet_size);
void 	protocol_reply_lib_version(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void	protocol_check_debug_image(uint32_t raw_img_addr, uint32_t img_w, uint32_t img_h,uint32_t jpg_addr, uint32_t jpg_size, ALGO_RESULT *p_algo_result);
void 	protocol_reply_debug_menu_item(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void	protocol_note_module_ready(uint8_t *reply_packet, uint32_t reply_packet_size);
void	protocol_reply_debug_img_mode(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void	protocol_reply_upload_img_file(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);
void	protocol_reply_upload_meta_file(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size);

#endif /* __PROTOCOL__ */