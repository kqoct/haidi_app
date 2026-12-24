#include "db.h"
#include "bitmap.h"

static USER_INFO	*user_palm_info __attribute__ ((section(".cm55m_sram_data"), aligned(4))) = NULL;
static USER_INFO	*user_face_info __attribute__ ((section(".cm55m_sram_data"), aligned(4))) = NULL;
static uint32_t		g_base_addr;

void db_init(){
	app_get_storage_addr(&g_base_addr);
	user_palm_info = (USER_INFO*)(g_base_addr+USER_PALM_INFO_OFFSET);
	user_face_info = (USER_INFO*)(g_base_addr+USER_FACE_INFO_OFFSET);

	bitmap_init();
}

uint32_t db_get_max_user(int32_t target_type){
	if (target_type == pix_detect_target_type_face) {
		return MAX_FACE_USER_NUM;
	} else if (target_type == pix_detect_target_type_hand) {
		return MAX_PALM_USER_NUM;
	}
	return 0;
}

/**
 * @brief	valid the idx slot base on bitmap table,
 * 			need to check fea have exist in biamp,if exist on bitmap need to erase fea data.
 * 			so need to check this idx mapping bitmap,if this mapping sector are un-use,
 * 			than erase bitmap mapping flash feature addr sector.
 * 			#notice: need sector base and aligment sector.  
 * @param[in]	idx	the select slot idx that will write
 * @param[in]	target_type	the select slot target type,may be hand or palm
 */
void db_valid_slot(int32_t idx,int32_t target_type){
	USER_INFO	user_info;
	USER_INFO*	flash_user_info = NULL;
	FACE_DATA*	flash_face_data = NULL;
	FACE_DATA	face_data;
	PALM_DATA*	flash_palm_data = NULL;
	PALM_DATA	palm_data;
	uint32_t	primary_addr;
	uint32_t	fea_addr;
	uint32_t	fea_size;
	uint32_t	cur_sector_idx;
	int8_t		sector_capacity;
	int8_t		is_broken;
	bool		is_use = false;

	memset(&user_info,0xFF,sizeof(USER_INFO));
	memset(&face_data,0xFF,sizeof(FACE_DATA));
	memset(&palm_data,0xFF,sizeof(PALM_DATA));

	if (target_type == pix_detect_target_type_face) {
		fea_size = FACE_DATA_SIZE;
		primary_addr = FACE_PRIMARY_BITMAP_OFFSET;
		fea_addr = FACE_FEA_OFFSET;
	} else if (target_type == pix_detect_target_type_hand) {
		fea_size = PALM_DATA_SIZE;
		primary_addr = PALM_PRIMARY_BITMAP_OFFSET;
		fea_addr = PALM_FEA_OFFSET;
	}

	//Calculate the capacity on sector 
	sector_capacity = ALIGMENT_4KB/fea_size;

	//Align to sector header
	cur_sector_idx = idx - (idx%sector_capacity);

	//Check sector available status
	for(int32_t num = 0;num<sector_capacity;num++){
		is_use |= (bitmap_check_available(target_type,cur_sector_idx+num))?(false):(true);
	}

	//If select sector is empty,then erase sector
	if (is_use == false) {
		app_storage_erase(fea_addr+cur_sector_idx*fea_size,ALIGMENT_4KB);
	}
	
	//Check flash status avoid power outage cause the flash data on unknow status.
	if (target_type == pix_detect_target_type_face) {
		flash_user_info = (uint8_t*)(g_base_addr+USER_FACE_INFO_OFFSET+idx*sizeof(USER_INFO));
		flash_face_data = (uint8_t*)(g_base_addr+FACE_FEA_OFFSET+idx*sizeof(FACE_DATA));
		is_broken = memcmp(flash_user_info,&user_info,sizeof(USER_INFO));
		if (is_broken) {
			app_storage_write(USER_FACE_INFO_OFFSET+idx*sizeof(USER_INFO),(uint8_t*)&user_info,sizeof(USER_INFO));
		}

		is_broken = memcmp(flash_face_data,&face_data,sizeof(USER_INFO));
		if (is_broken) {
			app_storage_write(FACE_FEA_OFFSET+idx*sizeof(FACE_DATA),(uint8_t*)&face_data,sizeof(FACE_DATA));
		}
	} else if (target_type == pix_detect_target_type_hand){
		flash_user_info = (uint8_t*)(g_base_addr+USER_PALM_INFO_OFFSET+idx*sizeof(USER_INFO));
		flash_palm_data = (uint8_t*)(g_base_addr+PALM_FEA_OFFSET+idx*sizeof(FACE_DATA));
		is_broken = memcmp(flash_user_info,&user_info,sizeof(USER_INFO));
		if (is_broken) {
			app_storage_write(USER_PALM_INFO_OFFSET+idx*sizeof(USER_INFO),(uint8_t*)&user_info,sizeof(USER_INFO));
		}

		is_broken = memcmp(flash_palm_data,&face_data,sizeof(USER_INFO));
		if (is_broken) {
			app_storage_write(PALM_FEA_OFFSET+idx*sizeof(PALM_DATA),(uint8_t*)&face_data,sizeof(PALM_DATA));
		}
	}

}

/**
 * @brief	get the empty slot from bitmap
 * @param[in]	target_type	input your use target type
 * @return int32_t empty slot idx,if return -1 represent no memory
 */
int32_t db_get_empty_slot_idx(int32_t target_type){
	int32_t empty_idx = UNUSE_4B;
	uint32_t max_user = db_get_max_user(target_type);

	for(int32_t i = 0; i<max_user; i++){
		if (empty_idx == UNUSE_4B && bitmap_check_available(target_type,i)) {
			empty_idx = i;
			break;
		}
	}

	return empty_idx;
}

/**
 * @brief	get the user info idx based on user_id with target_type
 * @param[in]	target_type	input your use target type
 * @param[in]	user_id		input your use id
 * @return int32_t user info idx,if return -1 represent user id not exist
 */
int32_t db_get_info_idx(int32_t target_type,uint32_t user_id){
    USER_INFO* arr = NULL;
	int32_t info_idx = INVALID_INDEX;
	uint32_t max_user = db_get_max_user(target_type);
	
	if (target_type == pix_detect_target_type_face) {
		arr = (USER_INFO*)user_face_info;
	} else if (target_type == pix_detect_target_type_hand) {
		arr = (USER_INFO*)user_palm_info;
	}

    for(int32_t idx = 0 ; idx < max_user; idx++){
        if(arr[idx].user_id == user_id && !bitmap_check_available(target_type,idx)){
            info_idx = idx;
            break;
        }
    }
	
    return info_idx;
}

int32_t db_write_data(int32_t target_type, uint32_t id, void* fea){
	USER_INFO add_user_info;
	int32_t info_idx = db_get_empty_slot_idx(target_type); 
	if (info_idx == INVALID_INDEX) {
		return SDK_CODE_MEMORY_NOMEMORY;
	}
	
	db_valid_slot(info_idx,target_type);

	memset(&add_user_info, 0, sizeof(add_user_info));
	add_user_info.user_id = id;
	add_user_info.bit_map = USE;

	if (target_type == pix_detect_target_type_face) {
		pix_fr_feature_info_t *fr_feature = (pix_fr_feature_info_t*)fea;
		FACE_DATA data = {};

		memcpy(&data.feature,fr_feature,sizeof(pix_fr_feature_info_t));
		data.bit_map = USE;

		app_storage_write_only(USER_FACE_INFO_OFFSET+info_idx*sizeof(USER_INFO),(uint8_t*)&add_user_info,sizeof(USER_INFO));
		app_storage_write_only(FACE_FEA_OFFSET+info_idx*sizeof(FACE_DATA),(uint8_t*)&data,sizeof(FACE_DATA));
		bitmap_write(target_type,info_idx);
	} else if (target_type == pix_detect_target_type_hand) {
		pix_pr_feature_info_t *pr_feature = (pix_pr_feature_info_t*)fea;
		PALM_DATA data = {};

		memcpy(&data.feature,pr_feature,sizeof(pix_pr_feature_info_t));
		data.bit_map = USE;

		app_storage_write_only(USER_PALM_INFO_OFFSET+info_idx*sizeof(USER_INFO),(uint8_t*)&add_user_info,sizeof(USER_INFO));
		app_storage_write_only(PALM_FEA_OFFSET+info_idx*sizeof(PALM_DATA),(uint8_t*)&data,sizeof(PALM_DATA));
		bitmap_write(target_type,info_idx);
	}

	return SDK_CODE_OK;
}

int32_t db_read_data(int32_t target_type, uint32_t idx, uint32_t* id, void** fea){
	FACE_DATA* face_data = NULL;
	PALM_DATA* palm_data = NULL;
	if (idx >= db_get_max_user(target_type)) {
		return SDK_CODE_INVALID_ARG;
	}
	 
	if (bitmap_check_available(target_type,idx)) {
		return SDK_CODE_MEMORY_UNUSE;
	}

	if (target_type == pix_detect_target_type_face) {
		*id = user_face_info[idx].user_id;
		face_data = (FACE_DATA*)(g_base_addr+FACE_FEA_OFFSET+idx*sizeof(FACE_DATA));
		*fea = &face_data->feature;
	} else if (target_type == pix_detect_target_type_hand) {
		*id = user_palm_info[idx].user_id;
		palm_data = (PALM_DATA*)(g_base_addr+PALM_FEA_OFFSET+idx*sizeof(PALM_DATA));
		*fea = &palm_data->feature;
	}
	
	return SDK_CODE_OK;
}

int32_t db_erase_data(DB_ERASE_DATA_TYPE erase_type,uint32_t id){
	USER_INFO user_info;
	FACE_DATA face_data;
	PALM_DATA palm_data;
	int32_t info_idx;
	
	memset(&user_info,0xFF,sizeof(USER_INFO));

	switch(erase_type){
		case ONE_FACE_DATA:{
			int erased = 0;

			memset(&face_data,0xFF,sizeof(FACE_DATA));
			/* 多角度同一用户号占多个槽，删用户时一并清掉。 */
			while ((info_idx = db_get_info_idx(pix_detect_target_type_face,id)) != INVALID_INDEX) {
				app_storage_write(USER_FACE_INFO_OFFSET+info_idx*sizeof(USER_INFO),(uint8_t*)&user_info,sizeof(USER_INFO));
				app_storage_write(FACE_FEA_OFFSET+info_idx*sizeof(FACE_DATA),(uint8_t*)&face_data,sizeof(FACE_DATA));
				bitmap_erase(pix_detect_target_type_face,info_idx);
				erased = 1;
			}
			if (!erased) {
				return SDK_CODE_UNKNOWNUSER;
			}
			break;
		}
		case ONE_PALM_DATA:{
			memset(&palm_data,0xFF,sizeof(PALM_DATA));
			info_idx = db_get_info_idx(pix_detect_target_type_hand,id);
			if (info_idx == INVALID_INDEX) {
				return SDK_CODE_UNKNOWNUSER;
			}
			app_storage_write(USER_PALM_INFO_OFFSET+info_idx*sizeof(USER_INFO),(uint8_t*)&user_info,sizeof(USER_INFO));
			app_storage_write(PALM_FEA_OFFSET+info_idx*sizeof(PALM_DATA),(uint8_t*)&palm_data,sizeof(PALM_DATA));
			bitmap_erase(pix_detect_target_type_hand,info_idx);
			break;
		}
		case ALL_FACE_DATA:{
			app_storage_erase(USER_FACE_INFO_OFFSET,sizeof(USER_INFO)*MAX_FACE_USER_NUM);
			bitmap_erase(pix_detect_target_type_face,UINT32_MAX);
			break;
		}
		case ALL_PALM_DATA:{
			app_storage_erase(USER_PALM_INFO_OFFSET,sizeof(USER_INFO)*MAX_PALM_USER_NUM);
			bitmap_erase(pix_detect_target_type_hand,UINT32_MAX);
			break;
		}
	}
	return SDK_CODE_OK;
}
