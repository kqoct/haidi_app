#ifndef _APP_STORAGE_H_
#define _APP_STORAGE_H_

#include "stdint.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SECTOR_SIZE (4096)

typedef struct
{
	uint32_t addr;
	uint32_t size;
} APP_STO_INFO;

int32_t app_storage_init(APP_STO_INFO *sto_info);
int32_t app_storage_erase(uint32_t write_offset, uint32_t write_length);
int32_t app_storage_read(uint32_t read_offset, uint8_t *read_buf, uint32_t read_length);
int32_t app_storage_write(uint32_t write_offset, uint8_t *write_data, uint32_t write_length);
int32_t app_storage_write_only(uint32_t write_offset, uint8_t *write_data, uint32_t write_length);
#ifdef FLASH_AS_SRAM
int32_t app_storage_get_xip_addr(uint32_t read_offset, uint32_t *xip_addr);
#endif
int32_t app_storage_deinit();
void app_get_storage_addr(uint32_t* base_addr);
void app_get_hand_model_info(uint32_t* base_addr,uint32_t* size);
void app_get_face_model_info(uint32_t* base_addr,uint32_t* size);
void app_get_face_lazy_model_info(uint32_t* base_addr,uint32_t* size);
#ifdef __cplusplus
}
#endif

#endif /* _APP_STORAGE_H_ */
