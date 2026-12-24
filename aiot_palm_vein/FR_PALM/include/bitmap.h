#ifndef _BITMAP_
#define _BITMAP_
#include <stdbool.h>
#include "app_storage.h"
#include "db.h"

/**
 * @brief		check bitmap table use or un-use on you indicate target type and index
 * @param[in]	target_type	the target type mean model detect target what type
 * @param[in]	index check index
 * @return		ture: index is un-use in target type , false : index was used in target type
 */
bool bitmap_check_available(int32_t target_type,uint32_t index);

/**
 * @brief		read bitmap table 
 * @param[in]	target_type	the target type mean model detect target what type
 * @return		return BITMAP_TABLE* pointer address
 */
BITMAP_TABLE*	bitmap_read(int32_t target_type);

/**
 * @brief	write bitmap table to flash
 * @param[in]	target_type	the target type mean model detect target what type
 * @param[in]	index write index
 */
void	bitmap_write(int32_t target_type,uint32_t index);

/**
 * @brief	erase full bitmap to default on primary and backup
 * @param[in]	target_type	the target type mean model detect target what type
 * @param[in]	index erase index , if y want erase all input UINT_MAX
 */
void	bitmap_erase(int32_t target_type,uint32_t index);

/**
 * @brief	initial bitmap table that will check validation of data
 */
void	bitmap_init(void);
#endif