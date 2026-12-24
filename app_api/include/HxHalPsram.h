#ifndef __APP_HX_HAL_PSRAM_H__
#define __APP_HX_HAL_PSRAM_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "spi_psram_comm.h"

typedef enum
{
	PSRAM_OK = 0,
	PSRAM_FAIL
} PSRAM_STATUS_E;

PSRAM_STATUS_E HxHalPsramOpen(void);

PSRAM_STATUS_E HxHalPsramClose(void);

PSRAM_STATUS_E HxHalPsramXipSet(bool endable);

PSRAM_STATUS_E HxHalPsramQuadWrite(uint32_t addr, uint32_t *data, uint32_t len);

PSRAM_STATUS_E HxHalPsramQuadRead(uint32_t addr, uint8_t *data, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif //End of __APP_HX_HAL_PSRAM_H__