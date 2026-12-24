#ifndef _APP_STORAGE_IMG_H_
#define _APP_STORAGE_IMG_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "common_protocol.h"

#define SECTOR_SIZE (4096)
#define IMG_FLASH_SLOT_NUM	(3)

int32_t app_storage_img_read_raw(uint32_t img_raw_index, uint32_t img_raw_offset, uint8_t *read_buf, uint32_t read_length);
int32_t app_storage_img_read_meta(uint32_t img_meta_index, ALGO_RESULT* img_meta_data);
int32_t app_storage_img_write(uint32_t raw_index, uint8_t *write_data, uint32_t write_length, ALGO_RESULT* img_meta_data);

#ifdef __cplusplus
}
#endif

#endif /* _APP_STORAGE_IMG_H_ */
