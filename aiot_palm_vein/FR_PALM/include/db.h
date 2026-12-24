#ifndef __DB__
#define __DB__

#include "pix_algokit_public_type.h"
#include "app_storage.h"
#include "algo_types.h"

/*
   FLASH Memory Map 
   (One-to-one mapping: USER_INFO base ↔ PALM_FEATURE_INFO base ↔ BITMAP base)
    
    0x3A000000  ┌──────────────────────────┐               ┌──────────────────────────┐
                │        DB INFO (4KB)     │               │        DB INFO (4KB)     │
                ├──────────────────────────┤ ALIGMENT 64B  ├──────────────────────────┤
    user[0]  ── │        USER INFO         │               │        USER INFO         │
      |         │      (USER_NUM*64B)      │               │      (USER_NUM*64B)      │
      |         ├──────────────────────────┤ ALIGMENT 4KB  ├──────────────────────────┤
    palm[0]  ── │     PALM FEATURE INFO    │               │     FACE FEATURE INFO    │
      |         │    (USER_NUM*PALM_SIZE)  │               │    (USER_NUM*FACE_SIZE)  │
      |         ├──────────────────────────┤ ALIGMENT 4KB  ├──────────────────────────┤
    bitmap[0]── │    PALM BACKUP BITMAP    │               │    FACE BACKUP BITMAP    │
      |         │          (4KB)           │               │          (4KB)           │
      |         ├──────────────────────────┤ ALIGMENT 4KB  ├──────────────────────────┤
    bitmap[0]── │    PALM PRIMARY BITMAP   │               │    FACE PRIMARY BITMAP   │
                │          (4KB)           │               │          (4KB)           │
                └──────────────────────────┘ ALIGMENT 64B  ├──────────────────────────┤
                                                           │    CRYPTO AES ECB KEY    │
                                                           │          (32B)           │
                                             ALIGMENT 64B  ├──────────────────────────┤
                                                           │    CRYPTO AES GCM KEY    │
                                                           │          (32B)           │
                                                           └──────────────────────────┘

*/

#define CACULATE_PADDING(size, align) (((align)-((size)&(align-1)))&(align-1))
#define INVALID_INDEX (-1)
#define UNUSE_4B (0xFFFFFFFF)
#define UNUSE_1B (0xFF)
#define USE (0x01)

//__________________________DB CAPACITY PROFILE__________________________//
/*
 * Per-type slot counts. palm(left+right hand) and face can differ.
 *
 * Single-modality builds (ALGO_MODE_PALM / ALGO_MODE_FACE): the count is set
 * HERE in db.h, profile-independent. Only the count matching the built
 * ALGO_MODE is used; the unused type collapses to 0. MEM_PROFILE is ignored.
 *
 * Dual build (ALGO_MODE_PALM_FACE): both partitions are co-resident, so the
 * palm:face ratio is split by MEM_PROFILE (the ONLY mode that uses it):
 *   - MEM_PROFILE_8M             : palm 200  / face 100
 *   - MEM_PROFILE_16M            : palm 2000 / face 1000
 *   - MEM_PROFILE_NORMAL(default): palm = face = NORMAL_USER_NUM
 *
 * NOTE: the single-modality counts are a CEILING bounded by the physical
 * FR_ALBUM flash partition, NOT just the bitmap cap below. Per enrolled id:
 *   face = 2KB (FACE_DATA) + 64B (USER_INFO) ~= 2112 B/id
 *   palm = 1KB (PALM_DATA) + 64B (USER_INFO) ~= 1088 B/id
 * so a face id costs 2x a palm id. Set to match your board's FR_ALBUM size:
 *   8M  flash : FACE 200  / PALM 400
 *   16M flash : FACE 1000 / PALM 2000
 */

/* ============ single-modality slot counts: EDIT per board ============ */
#define SINGLE_FACE_USER_NUM   (1000)
#define SINGLE_PALM_USER_NUM   (2000)
/* ===================================================================== */

#if defined(ALGO_MODE_PALM)
    /* single palm: profile-independent; face partition unused */
    #define MAX_PALM_USER_NUM   (SINGLE_PALM_USER_NUM)
    #define MAX_FACE_USER_NUM   (0)
#elif defined(ALGO_MODE_FACE)
    /* single face: profile-independent; palm partition unused */
    #define MAX_PALM_USER_NUM   (0)
    #define MAX_FACE_USER_NUM   (SINGLE_FACE_USER_NUM)
#else /* ALGO_MODE_PALM_FACE (or profile-less host include) -> MEM_PROFILE split */
    #if defined(MEM_PROFILE_8M)
        #define MAX_PALM_USER_NUM   (200)
        #define MAX_FACE_USER_NUM   (100)
    #elif defined(MEM_PROFILE_16M)
        #define MAX_PALM_USER_NUM   (2000)
        #define MAX_FACE_USER_NUM   (1000)
    #else /* MEM_PROFILE_NORMAL */
        #ifndef NORMAL_USER_NUM
            #define NORMAL_USER_NUM (100)
        #endif
        #define MAX_PALM_USER_NUM   (NORMAL_USER_NUM)
        #define MAX_FACE_USER_NUM   (NORMAL_USER_NUM)
    #endif
#endif

/* bitmap table only has 4000 byte-slots per type (see BITMAP_TABLE.bit_map[4000]) */
#if (MAX_PALM_USER_NUM > 4000)
    #error "MAX_PALM_USER_NUM exceeds bitmap capacity (4000)"
#endif
#if (MAX_FACE_USER_NUM > 4000)
    #error "MAX_FACE_USER_NUM exceeds bitmap capacity (4000)"
#endif

/* Backward-compatible alias = max of both types.
 * Used only for shared buffer sizing / bounds in code paths not type-split. */
#define MAX_USER_NUM        (((MAX_PALM_USER_NUM) > (MAX_FACE_USER_NUM)) ? (MAX_PALM_USER_NUM) : (MAX_FACE_USER_NUM))

#define PALM_DATA_SIZE      (sizeof(PALM_DATA))
#define FACE_DATA_SIZE      (sizeof(FACE_DATA))
#define PALM_PARTITION_SIZE (MAX_PALM_USER_NUM * PALM_DATA_SIZE)
#define FACE_PARTITION_SIZE (MAX_FACE_USER_NUM * FACE_DATA_SIZE)
#define ALIGMENT_64B        (64)
#define ALIGMENT_2KB        (2048)
#define ALIGMENT_4KB        (4096)

//__________________________FLASH PALM DATA DEFINE ALLOCATED__________________________//
/* database allocated */
#define PALM_DB_INFO_OFFSET      (0)
#define PALM_DB_INFO_SIZE        (sizeof(DB_INFO))
#define PALM_DB_INFO_PADDING     CACULATE_PADDING(PALM_DB_INFO_SIZE, ALIGMENT_4KB)

/* user info allocated */
#define USER_PALM_INFO_OFFSET    (PALM_DB_INFO_OFFSET + PALM_DB_INFO_SIZE + PALM_DB_INFO_PADDING)
#define USER_PALM_INFO_SIZE      (MAX_PALM_USER_NUM*sizeof(USER_INFO))
#define USER_PALM_INFO_PADDING   CACULATE_PADDING((USER_PALM_INFO_SIZE + USER_PALM_INFO_OFFSET), ALIGMENT_4KB)

/* user palm vien info allocated */
#define PALM_FEA_OFFSET   (USER_PALM_INFO_OFFSET + USER_PALM_INFO_SIZE + USER_PALM_INFO_PADDING)
#define PALM_FEA_SIZE     (PALM_PARTITION_SIZE)
#define PALM_FEA_PADDING  CACULATE_PADDING((PALM_FEA_SIZE + PALM_FEA_OFFSET), ALIGMENT_4KB)

/* user palm data backup allocated */
#define PALM_BACKUP_BITMAP_OFFSET (PALM_FEA_OFFSET + PALM_FEA_SIZE + PALM_FEA_PADDING)
#define PALM_BACKUP_BITMAP_SIZE   (ALIGMENT_4KB)
#define PALM_BACKUP_BITMAP_PADDING CACULATE_PADDING((PALM_BACKUP_BITMAP_SIZE + PALM_BACKUP_BITMAP_OFFSET), ALIGMENT_4KB)

/* user palm data primary allocated */
#define PALM_PRIMARY_BITMAP_OFFSET (PALM_BACKUP_BITMAP_OFFSET + PALM_BACKUP_BITMAP_SIZE + PALM_BACKUP_BITMAP_PADDING)
#define PALM_PRIMARY_BITMAP_SIZE   (ALIGMENT_4KB)
#define PALM_PRIMARY_BITMAP_PADDING CACULATE_PADDING((PALM_PRIMARY_BITMAP_SIZE + PALM_PRIMARY_BITMAP_OFFSET), ALIGMENT_4KB)

/* user palm data checking tag */
#define HEADER_TAG              (0x5AA55AA5)
#define COMPLETION_TAG          (0xAA55AA55)
#define PALM_BACKUP_ADDRESS     (PALM_BACKUP_BITMAP_OFFSET)
#define PALM_PRIMARY_ADDRESS    (PALM_PRIMARY_BITMAP_OFFSET)
#define BITMAP_FIELD_OFFSET     (sizeof(uint32_t))  // access FACE_DATA's bitmap field

//__________________________FLASH FACE DATA DEFINE ALLOCATED__________________________//
/* database allocated */
#define FACE_DB_INFO_OFFSET      (PALM_PRIMARY_BITMAP_OFFSET + PALM_PRIMARY_BITMAP_SIZE + PALM_PRIMARY_BITMAP_PADDING)
#define FACE_DB_INFO_SIZE        (sizeof(DB_INFO))
#define FACE_DB_INFO_PADDING     CACULATE_PADDING(FACE_DB_INFO_SIZE + FACE_DB_INFO_OFFSET, ALIGMENT_4KB)

/* user face info allocated */
#define USER_FACE_INFO_OFFSET    (FACE_DB_INFO_OFFSET + FACE_DB_INFO_SIZE + FACE_DB_INFO_PADDING)
#define USER_FACE_INFO_SIZE      (MAX_FACE_USER_NUM*sizeof(USER_INFO))
#define USER_FACE_INFO_PADDING   CACULATE_PADDING((USER_FACE_INFO_SIZE + USER_FACE_INFO_OFFSET), ALIGMENT_4KB)

/* user face info allocated */
#define FACE_FEA_OFFSET   (USER_FACE_INFO_OFFSET + USER_FACE_INFO_SIZE + USER_FACE_INFO_PADDING)
#define FACE_FEA_SIZE     (FACE_PARTITION_SIZE)
#define FACE_FEA_PADDING  CACULATE_PADDING((FACE_FEA_SIZE + FACE_FEA_OFFSET), ALIGMENT_4KB)

/* user face backup allocated */
#define FACE_BACKUP_BITMAP_OFFSET (FACE_FEA_OFFSET + FACE_FEA_SIZE + FACE_FEA_PADDING)
#define FACE_BACKUP_BITMAP_SIZE   (ALIGMENT_4KB)
#define FACE_BACKUP_BITMAP_PADDING CACULATE_PADDING((FACE_BACKUP_BITMAP_SIZE + FACE_BACKUP_BITMAP_OFFSET), ALIGMENT_4KB)

/* user face primary allocated */
#define FACE_PRIMARY_BITMAP_OFFSET (FACE_BACKUP_BITMAP_OFFSET + FACE_BACKUP_BITMAP_SIZE + FACE_BACKUP_BITMAP_PADDING)
#define FACE_PRIMARY_BITMAP_SIZE   (ALIGMENT_4KB)
#define FACE_PRIMARY_BITMAP_PADDING CACULATE_PADDING((FACE_PRIMARY_BITMAP_SIZE + FACE_PRIMARY_BITMAP_OFFSET), ALIGMENT_4KB)

/* user face data checking tag */
#define FACE_BACKUP_ADDRESS     (FACE_BACKUP_BITMAP_OFFSET)
#define FACE_PRIMARY_ADDRESS    (FACE_PRIMARY_BITMAP_OFFSET)

/* crypto ecb key store on flash,this is tmp address before use otp*/
#define ECB_KEY_OFFSET    (FACE_PRIMARY_BITMAP_OFFSET+FACE_PRIMARY_BITMAP_SIZE+FACE_PRIMARY_BITMAP_PADDING)
#define ECB_KEY_SIZE      (32)
#define ECB_KEY_PADDING   CACULATE_PADDING(ECB_KEY_OFFSET+ECB_KEY_OFFSET, ALIGMENT_64B)

/* crypto gcm key store on flash,this is tmp address before use otp*/
#define GCM_KEY_OFFSET  (ECB_KEY_OFFSET+ECB_KEY_SIZE+ECB_KEY_PADDING)
#define GCM_KEY_SIZE    (32)
#define GCM_KEY_PADDING CACULATE_PADDING(GCM_KEY_OFFSET+GCM_KEY_SIZE, ALIGMENT_4KB)

#ifdef AUTO_BAUD_RATE
#define	AUTO_BUARD_RATE_OFFSET	(GCM_KEY_OFFSET + GCM_KEY_SIZE + GCM_KEY_PADDING)
#define AUTO_BUARD_RATE_SIZE    (64)
#define AUTO_BUARD_RATE_PADDING CACULATE_PADDING(AUTO_BUARD_RATE_OFFSET+AUTO_BUARD_RATE_SIZE, ALIGMENT_64B)
#endif

typedef enum{
	ONE_FACE_DATA,
	ONE_PALM_DATA,
	ALL_FACE_DATA,
	ALL_PALM_DATA
}DB_ERASE_DATA_TYPE;

typedef struct{
  uint8_t     reserved[4096];
}DB_INFO;

typedef struct{
  uint32_t    user_id;
  uint32_t    admin;
  uint32_t    bit_map;
  uint8_t     reserved[52];
}USER_INFO;

typedef struct{
  pix_pr_feature_info_t feature;
  uint32_t    bit_map;
  uint8_t     reserved[200];
}PALM_DATA;

typedef struct{
  pix_fr_feature_info_t feature;
  uint32_t    bit_map;
  uint8_t     reserved[997];
}FACE_DATA;

typedef struct {
  uint32_t header_tag;		// const header flag (0x5AA55AA5)
  uint8_t bit_map[4000];		// bitmap data
  uint8_t reserved[88];		// reserve 
  uint32_t complete_tag;	// const tail flag (0xAA55AA55)
}BITMAP_TABLE;		// total size：4096 byte

/**
 * @brief	init data base data , include access album addr、user info addr and init bimap 
 */
void	db_init();

/**
 * @brief		get the max slot count of the given target type
 * @param[in]	target_type	face -> MAX_FACE_USER_NUM, hand -> MAX_PALM_USER_NUM
 * @return		max slot count for that type, 0 if type invalid
 */
uint32_t db_get_max_user(int32_t target_type);

/**
 * @brief	按 user_id 查找槽位
 * @return	槽位下标，不存在时返回 INVALID_INDEX
 */
int32_t db_get_info_idx(int32_t target_type, uint32_t user_id);

/**
 * @brief		read data from flash
 * @param[in]	target_type	the select slot target type,may be hand or palm
 * @param[in]	idx	read idx from select type
 * @param[out]	id	id is read from flash with target type
 * @param[out]	fea	feature data is read from flash with target type
 * @return		int32_t result:
 * - `SDK_CODE_OK` (0): read db success
 * - `SDK_CODE_INVALID_ARG` (-4): read db fail,due to arg out of max user 
 * - `SDK_CODE_MEMORY_UNUSE` (-7005): read db fail,due to memory not use
 */
int32_t	db_read_data(int32_t target_type, uint32_t idx, uint32_t* id, void** fea);

/**
 * @brief		write feature and data base to flash
 * @param[in]	target_type	the select slot target type,may be hand or palm
 * @param[in]	id	the user id you want write to flash
 * @param[in]	fea	the feature data with (hand/face)type write to flash
 * @return		int32_t result:
 * - `SDK_CODE_OK` (0): write user related flash data success
 * - `SDK_CODE_MEMORY_NOMEMORY` (-7000): write fail,due to no memory can use 
 */
int32_t	db_write_data(int32_t target_type, uint32_t id, void* fea);

/**
 * @brief		erase data on flash ,determine your select erase data type
 * @param[in]	erase_type	the select erase data type,have four type can use
 * @param[in]	id	the user id you want write to flash
 * @return		int32_t result:
 * - `SDK_CODE_OK` (0): erase user related flash data success
 * - `SDK_CODE_UNKNOWNUSER` (-7008): read erase fail,due to not find this user id 
 */
int32_t db_erase_data(DB_ERASE_DATA_TYPE erase_type,uint32_t id);

#endif  //__DB__