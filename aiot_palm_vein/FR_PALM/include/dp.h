#ifndef __DP__
#define __DP__

#include "app_datapath.h"
#include "algo_common.h"

#define SENSOR_FULL_RESOLUTION_W (1296)
#define SENSOR_FULL_RESOLUTION_H (736)

typedef enum{
    BIN_MODE,
    CROP_MODE
}DP_IMG_MODE;

DP_IMG_MODE get_dp_mode();
void	dp_reset(IMG_INFO img_info,ALGO_RESULT* algo_result);
int32_t	dp_mode_switch(IMG_INFO img_info,ALGO_RESULT* algo_result);

#endif  //__DP__