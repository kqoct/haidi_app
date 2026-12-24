
#include "protocol.h"
#include "app_storage_img.h"
#include "WE2_debug.h"
#include "palm_face_debug.h"
#include "app_uart_cmd.h"


// ONLY support those baud rate
#define CHECK_INPUT_BAUD_RATE(rate) \
	((rate) == BAUD_38400 || (rate) == BAUD_115200 || (rate) == BAUD_921600 || (rate) == BAUD_1000000)

/******************************************************************************
 * Global Variable Declarations
 ******************************************************************************/
//For ITEM_UPLOAD_DEBUG_IMAGE
uint8_t u8UploadImgIf = UART;
bool bUploadImgEnable = false;


/******************************************************************************
 * Function Implement
 ******************************************************************************/
bool hxpalm_dbg_get_upload_img_enable(void)
{
	return bUploadImgEnable;
}

uint8_t hxpalm_dbg_get_upload_img_if(void)
{
	return u8UploadImgIf;
}

void hxpalm_dbg_set_baud_rate(uint32_t newBaudrate)
{
	if(app_uart_cmd_uninit() == UART_API_SUCC)
		if(app_uart_cmd_init(newBaudrate) == UART_API_SUCC)
			dbg_printf(DBG_MORE_INFO, "Set new buad rate %d success\n", newBaudrate);
}

int hxpalm_debug_menu_item(MSG_DEBUG_MENU_ITEM *item)
{
	if(!item)
		return SDK_CODE_INVALID_ARG;

	switch (item->p0)
	{

		case ITEM_CONFIG_BAUD_RATE:
		{
			if (!CHECK_INPUT_BAUD_RATE(item->p1))
			{
				dbg_printf(DBG_MORE_INFO, "Baud rate ONLY support %d/%d/%d\n",
					BAUD_38400, BAUD_115200, BAUD_921600);
				return SDK_CODE_INVALID_ARG;
			}
			hxpalm_dbg_set_baud_rate(item->p1);
			break;
		}

		case ITEM_UPLOAD_DEBUG_IMAGE:
		{
			bUploadImgEnable = false;

			if (item->p1 == 1)
				bUploadImgEnable  = true;

			if (bUploadImgEnable) {
				if (item->p2 == 1) {
					u8UploadImgIf = SPI;
				} else {
					u8UploadImgIf = UART;
				}
				dbg_printf(DBG_MORE_INFO, "Enable upload image = ON, interface = %s\n", (item->p2 ? "SPI" : "UART"));
			} else
				dbg_printf(DBG_MORE_INFO, "Enable upload image = OFF\n");
			break;
		}

		default:
			return SDK_CODE_INVALID_ARG;
	}

	return SDK_CODE_OK;
}


