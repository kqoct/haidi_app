#include "dp.h"

/* The paired SDK expects the fixed 640x368 IR field of view. Do not switch
* only IR to a distance-dependent crop while the second camera stays fixed. */
DP_IMG_MODE get_dp_mode(void)
{
	return BIN_MODE;
}

void dp_reset(IMG_INFO img_info, ALGO_RESULT *algo_result)
{
	(void)algo_result;
	/* Called only after a fresh pair and restoration of the IR sensor. */
	if (img_info.raw_addr1 && img_info.img_w == 640 && img_info.img_h == 368)
		ae_init(img_info);
}

int32_t dp_mode_switch(IMG_INFO img_info, ALGO_RESULT *algo_result)
{
	(void)algo_result;
	if (img_info.img_w != 640 || img_info.img_h != 368)
		return SDK_CODE_INVALID_STATUS;
	return SDK_CODE_OK;
}
