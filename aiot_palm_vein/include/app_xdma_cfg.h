#ifndef APP_XDMA_CFG_H_
#define APP_XDMA_CFG_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "app_cisdp_cfg.h"

#define JPEG_AUTOFILL_SIZE (100)

#define WDMA2_CYCLIC_BUF_CNT (1)

#define WDMA1_SIZE (0)

#define WDMA2_SLOT_SIZE (0x25A90)

#if (DP_HW5X5_DEMOS_COLORMODE == DEMOS_COLORMODE_YUV420)
#define WDMA3_SIZE ((640 * 480 * 3) / 2)
#elif (DP_HW5X5_DEMOS_COLORMODE == DEMOS_COLORMODE_YUV400)
#define WDMA3_SIZE (640 * 480)
#elif (DP_HW5X5_DEMOS_COLORMODE == DEMOS_COLORMODE_YUV422)
#define WDMA3_SIZE (640 * 480 * 2)
#else
#error "color format you choese have no support WDMA3_SIZE!"
#endif

#ifdef __cplusplus
}
#endif

#endif /* APP_XDMA_CFG_H_ */
