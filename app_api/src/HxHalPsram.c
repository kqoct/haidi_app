
#include "HxHalPsram.h"

static SPI_INFO spiInfo;

PSRAM_STATUS_E HxHalPsramOpen(void)
{
	if (hx_lib_spi_psram_open() != E_OK)
	{
		xprintf("[%s] Open failed\n", __FUNCTION__);
		return PSRAM_FAIL;
	}
	if (hx_lib_qspi_psram_read_ID() == E_ID)
	{
		xprintf("[%s] readID failed\n", __FUNCTION__);
		return PSRAM_FAIL;
	}
	if (hx_lib_spi_psram_get_setting(&spiInfo) != E_OK)
	{
		xprintf("[%s] Get Setting failed\n", __FUNCTION__);
		return PSRAM_FAIL;
	}
	return PSRAM_OK;
}

PSRAM_STATUS_E HxHalPsramClose(void)
{
	if (hx_lib_spi_psram_close() != E_OK)
	{
		xprintf("[%s] failed\n", __FUNCTION__);
		return PSRAM_FAIL;
	}
	return PSRAM_OK;
}

PSRAM_STATUS_E HxHalPsramXipSet(bool enable)
{
	(enable == true) ? xprintf("Xip Enable\n") : xprintf("Xip Disable\n");

	hx_lib_qspi_psram_enable_XIP(enable, FLASH_QUAD, enable);

	if (enable)
	{
		return (hx_lib_spi_psram_getXip_mode() == XIP_DISABLE) ? PSRAM_FAIL : PSRAM_OK;
	}
	else
	{
		return (hx_lib_spi_psram_getXip_mode() == XIP_ENABLE) ? PSRAM_FAIL : PSRAM_OK;
	}
}

PSRAM_STATUS_E HxHalPsramQuadWrite(uint32_t addr, uint32_t *data, uint32_t len)
{
	PSRAM_STATUS_E ret = PSRAM_OK;

	if (hx_lib_qspi_psram_4write(addr, data, len) != E_OK)
	{
		xprintf("[%s] failed\n", __FUNCTION__);
		ret = PSRAM_FAIL;
	}
	return ret;
}

PSRAM_STATUS_E HxHalPsramQuadRead(uint32_t addr, uint8_t *data, uint32_t len)
{
	PSRAM_STATUS_E ret = PSRAM_OK;

	if (hx_lib_spi_psram_getXip_mode() == XIP_ENABLE)
	{
		if (spiInfo.spiBaseAddr == 0)
		{
			xprintf("[%s] spi base addr is invaild \n", __FUNCTION__);
			return PSRAM_FAIL;
		}
		memcpy(data, (uint8_t *)(spiInfo.spiBaseAddr + addr),sizeof(uint8_t) * len);
	}
	else
	{
		if (hx_lib_qspi_psram_4read(addr, data, len) != E_OK)
		{
			xprintf("[%s] failed\n", __FUNCTION__);
			ret = PSRAM_FAIL;
		}
		else
		{
			uint32_t word_cnt = len >> 2;

			for (uint32_t i = 0; i < word_cnt; i++)
			{
				uint8_t *p = &data[i << 2];
				uint8_t tmp;

				tmp  = p[0];
				p[0] = p[3];
				p[3] = tmp;

				tmp  = p[1];
				p[1] = p[2];
				p[2] = tmp;
			}
			ret = PSRAM_OK;
		}
	}

	return ret;
}

