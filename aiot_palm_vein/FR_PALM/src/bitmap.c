#include "bitmap.h"

static BITMAP_TABLE g_common_bitmap __attribute__ ((section(".cm55m_sram_data"), aligned(4)));
static uint32_t		g_base_addr;

bool bitmap_check_available(int32_t target_type,uint32_t index){
	BITMAP_TABLE* common_bitmap;
	uint32_t primary_addr;
	
	if (target_type == pix_detect_target_type_face) {
		primary_addr = FACE_PRIMARY_BITMAP_OFFSET;
	} else if (target_type == pix_detect_target_type_hand) {
		primary_addr = PALM_PRIMARY_BITMAP_OFFSET;
	}

	common_bitmap = (BITMAP_TABLE*)(g_base_addr+primary_addr);
	if (common_bitmap->bit_map[index] == UNUSE_1B) {
		return true;
	}
		
	return false;
}

BITMAP_TABLE* bitmap_read(int32_t target_type){
	uint32_t primary_addr;
	
	if (target_type == pix_detect_target_type_face) {
		primary_addr = FACE_PRIMARY_BITMAP_OFFSET;
	} else if (target_type == pix_detect_target_type_hand) {
		primary_addr = PALM_PRIMARY_BITMAP_OFFSET;
	}

	return (BITMAP_TABLE*)(g_base_addr+primary_addr);
}

void bitmap_write(int32_t target_type,uint32_t index){
	BITMAP_TABLE* common_bitmap;
	uint32_t primary_addr;
	uint32_t backup_addr;
	
	if (target_type == pix_detect_target_type_face) {
		backup_addr = FACE_BACKUP_BITMAP_OFFSET;
		primary_addr = FACE_PRIMARY_BITMAP_OFFSET;
	} else if (target_type == pix_detect_target_type_hand) {
		backup_addr = PALM_BACKUP_BITMAP_OFFSET;
		primary_addr = PALM_PRIMARY_BITMAP_OFFSET;
	}

	common_bitmap = (BITMAP_TABLE*)(g_base_addr+primary_addr);
	memcpy(&g_common_bitmap,common_bitmap,sizeof(BITMAP_TABLE));
	g_common_bitmap.bit_map[index] = USE;

    app_storage_write(backup_addr,(uint8_t*)&g_common_bitmap,sizeof(BITMAP_TABLE));
    app_storage_write(primary_addr,(uint8_t*)&g_common_bitmap,sizeof(BITMAP_TABLE));
}

void bitmap_erase(int32_t target_type,uint32_t index){
	BITMAP_TABLE* common_bitmap;
	uint32_t primary_addr;
	uint32_t backup_addr;

	if (target_type == pix_detect_target_type_face) {
		backup_addr = FACE_BACKUP_BITMAP_OFFSET;
		primary_addr = FACE_PRIMARY_BITMAP_OFFSET;
	} else if (target_type == pix_detect_target_type_hand) {
		backup_addr = PALM_BACKUP_BITMAP_OFFSET;
		primary_addr = PALM_PRIMARY_BITMAP_OFFSET;
	}

	if (index == UINT32_MAX) {
		memset(&g_common_bitmap,0xFF,sizeof(BITMAP_TABLE));
		g_common_bitmap.header_tag = HEADER_TAG;
		g_common_bitmap.complete_tag = COMPLETION_TAG;
	} else {
		common_bitmap = (BITMAP_TABLE*)(g_base_addr+primary_addr);
		memcpy(&g_common_bitmap,common_bitmap,sizeof(BITMAP_TABLE));
		g_common_bitmap.bit_map[index] = UNUSE_1B;
	}

	app_storage_write(backup_addr,(uint8_t*)&g_common_bitmap,sizeof(BITMAP_TABLE));
	app_storage_write(primary_addr,(uint8_t*)&g_common_bitmap,sizeof(BITMAP_TABLE));
}

void bitmap_init_sector(uint32_t backup_addr,uint32_t primary_addr){
    memset(&g_common_bitmap,0xFF,sizeof(BITMAP_TABLE));
    g_common_bitmap.header_tag = HEADER_TAG;
    g_common_bitmap.complete_tag = COMPLETION_TAG;
    app_storage_write(backup_addr,(uint8_t*)&g_common_bitmap,sizeof(BITMAP_TABLE));
    app_storage_write(primary_addr,(uint8_t*)&g_common_bitmap,sizeof(BITMAP_TABLE));
}

void bitmap_restore_from_backup(uint32_t backup_addr,uint32_t primary_addr){
	// Read the entire sector at once
	BITMAP_TABLE* common_bitmap=(BITMAP_TABLE*)(g_base_addr+backup_addr);
	
	// Write the primary area to the backup area.
    app_storage_write(primary_addr,(uint8_t*)common_bitmap,sizeof(BITMAP_TABLE));
}

void bitmap_restore_from_primary(uint32_t backup_addr,uint32_t primary_addr){
	// Read the entire sector at once
	BITMAP_TABLE* common_bitmap=(BITMAP_TABLE*)(g_base_addr+primary_addr);

	// Write the primary area to the backup area.
    app_storage_write(backup_addr,(uint8_t*)common_bitmap,sizeof(BITMAP_TABLE));
}

// Read and verify the validity of two regions at once.
void bitmap_is_valid(int32_t type) {
	BITMAP_TABLE* common_bitmap;
	bool backup_valid = false;
	bool primary_valid = false;
	uint32_t primary_addr;
	uint32_t backup_addr;
	
	if (type == pix_detect_target_type_face) {
		backup_addr = FACE_BACKUP_BITMAP_OFFSET;
		primary_addr = FACE_PRIMARY_BITMAP_OFFSET;
	} else if (type == pix_detect_target_type_hand ){
		backup_addr = PALM_BACKUP_BITMAP_OFFSET;
		primary_addr = PALM_PRIMARY_BITMAP_OFFSET;
	}

	common_bitmap = (BITMAP_TABLE*)(g_base_addr+backup_addr);

    // Valid backup area 
    backup_valid = (common_bitmap->header_tag == HEADER_TAG) &&
                    (common_bitmap->complete_tag == COMPLETION_TAG);

	common_bitmap = (BITMAP_TABLE*)(g_base_addr+primary_addr);
    
	// Valid main area 
    primary_valid = (common_bitmap->header_tag == HEADER_TAG) &&
                     (common_bitmap->complete_tag == COMPLETION_TAG);

    if (primary_valid && backup_valid) {
    } else if (primary_valid && !backup_valid) {
        bitmap_restore_from_primary(backup_addr,primary_addr);
    } else if (!primary_valid && backup_valid) {
        bitmap_restore_from_backup(backup_addr,primary_addr);
    } else {
        bitmap_init_sector(backup_addr,primary_addr);
    }
}
 
void bitmap_init(void){
	app_get_storage_addr(&g_base_addr);
    bitmap_is_valid(pix_detect_target_type_face);
    bitmap_is_valid(pix_detect_target_type_hand);
}