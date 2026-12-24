#ifndef __PALM_FACE_DEBUG_H__
#define __PALM_FACE_DEBUG_H__


typedef enum
{
	ITEM_SHOW_MEM_LAYOUT = 0x01, //todo
	ITEM_SHOW_AE_SETTING,
	ITEM_UPLOAD_DEBUG_IMAGE,
	ITEM_CONFIG_BAUD_RATE
} DEBUG_MENU_ITEM_E;


bool hxpalm_dbg_get_upload_img_enable(void);
uint8_t hxpalm_dbg_get_upload_img_if(void);
void hxpalm_dbg_set_baud_rate(uint32_t rate);
int hxpalm_debug_menu_item(MSG_DEBUG_MENU_ITEM *item);


#endif /* __PALM_FACE_DEBUG_H__ */
