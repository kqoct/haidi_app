#include "app_platform.h"
#include "spi_eeprom_comm.h"
#include "app_storage_img.h"

#define MEMORY_DESCRIPTOR_SECTION_ADDR			(0)
#define MEMORY_DESCRIPTOR_SECTION_SIZE			(0x1000)
#define XIP_BASE_ADDR		FLASH1_BASE

#define IMG_FLASH_BASE			(0xc00000) //16M Base
// #define IMG_FLASH_BASE			(0x700000) //8M Base

#define IMG_FLASH_SLOT_SIZE		(0x40000) //256K bytes
#define IMG_FLASH_META_SHIFT	(640*368) //raw image size

#define IMG_FLASH_0		(IMG_FLASH_BASE)
#define IMG_FLASH_1		(IMG_FLASH_0+IMG_FLASH_SLOT_SIZE)
#define IMG_FLASH_2		(IMG_FLASH_1+IMG_FLASH_SLOT_SIZE)


#define SCRAMBLE_IV 0x10

enum _FLASH_STATUS_
{
	FLASH_OK = 0,
	FLASH_MALLOC_FAIL = -1,
	FLASH_READ_FAIL = -2,
	FLASH_WRITE_FAIL = -3,
	FLASH_ERASE_SECTOR_FAIL = -4,
	FLASH_UNDEFINED_SECTION = -5,
};

//static uint8_t storage_img_init_flag = 0;

static uint32_t storage_img_addr[IMG_FLASH_SLOT_NUM] = {
	IMG_FLASH_0,
	IMG_FLASH_1,
	IMG_FLASH_2,
};

#ifdef FLASH_AS_SRAM
static void flash_enable_XIP()
{
	int ret;
	
	//hx_lib_spi_eeprom_open(USE_DW_SPI_MST_Q);
	
	ret = hx_lib_spi_eeprom_enable_XIP(USE_DW_SPI_MST_Q, true, FLASH_QUAD, true);
	
	if (ret != 0) {
        dbg_printf(DBG_LESS_INFO, "hx_lib_spi_eeprom_enable_XIP failed!\n");
    } else {
        //dbg_printf(DBG_LESS_INFO, "hx_lib_spi_eeprom_enable_XIP OK.\n");
    }
}

static void flash_disable_XIP()
{
	int ret;
	
	//hx_lib_spi_eeprom_open(USE_DW_SPI_MST_Q);
	
	hx_lib_spi_eeprom_enable_XIP(USE_DW_SPI_MST_Q, false, FLASH_QUAD, false);

	if (ret != 0) {
        dbg_printf(DBG_LESS_INFO, "hx_lib_spi_eeprom_enable_XIP failed!\n");
    } else {
        //dbg_printf(DBG_LESS_INFO, "hx_lib_spi_eeprom_enable_XIP OK.\n");
    }
}
#endif

int32_t app_storage_img_read_raw(uint32_t img_raw_index, uint32_t img_raw_offset, uint8_t *read_buf, uint32_t read_length)
{
    int32_t ret = 0;
	
	hx_drv_watchdog_cm55m_update(5000);

	if(img_raw_index >= IMG_FLASH_SLOT_NUM)
	{
		dbg_printf(DBG_LESS_INFO, "img_index error\n");
		return ret;
	}

	if(read_buf == NULL)
	{
		dbg_printf(DBG_LESS_INFO, "read_buf error\n");
		return ret;
	}

	if(read_length > IMG_FLASH_SLOT_SIZE)
	{
		dbg_printf(DBG_LESS_INFO, "read_length error\n");
		return ret;
	}

    dbg_printf(DBG_MORE_INFO, "app_storage_img_read_raw(storage_img_raw_addr[%u]=%08x, offset=%08x, length=%d)\n", img_raw_index, storage_img_addr[img_raw_index], img_raw_offset, read_length);

#ifdef FLASH_AS_SRAM
    uint32_t xip_read_addr;

    xip_read_addr = (XIP_BASE_ADDR + storage_img_addr[img_raw_index] + img_raw_offset);
    memcpy(read_buf, xip_read_addr, read_length);
#else
    #error "not yet"
#endif

    return ret;
}

int32_t app_storage_img_read_meta(uint32_t img_meta_index, ALGO_RESULT* img_meta_data)
{
    int32_t ret = 0;
	
	hx_drv_watchdog_cm55m_update(5000);

	if(img_meta_index >= IMG_FLASH_SLOT_NUM)
	{
		dbg_printf(DBG_LESS_INFO, "img_meta_index error\n");
		return ret;
	}

	if(img_meta_data == NULL)
	{
		dbg_printf(DBG_LESS_INFO, "img_meta_data error\n");
		return ret;
	}

    dbg_printf(DBG_MORE_INFO, "app_storage_img_read_meta(storage_img_meta_addr[%u]=%08x, length=%d)\n", img_meta_index, storage_img_addr[img_meta_index] + IMG_FLASH_META_SHIFT, sizeof(ALGO_RESULT));

#ifdef FLASH_AS_SRAM
    uint32_t xip_read_addr;
	
    xip_read_addr = (XIP_BASE_ADDR + storage_img_addr[img_meta_index] + IMG_FLASH_META_SHIFT);
    memcpy(img_meta_data, xip_read_addr, sizeof(ALGO_RESULT));
#else
    #error "not yet"
#endif

    return ret;
}

int32_t app_storage_img_write(uint32_t img_index, uint8_t *write_data, uint32_t write_length, ALGO_RESULT* img_meta_data)
{
	uint8_t scramble_byte = SCRAMBLE_IV;
    int32_t cur_wrote_bytes = 0, cur_write_len = 0;
    int32_t ret = 0;

	uint8_t *pdata;
	uint8_t sct_buf[SECTOR_SIZE];
	
	//uint32_t row, col;

	if(img_index >= IMG_FLASH_SLOT_NUM)
	{
		dbg_printf(DBG_LESS_INFO, "img_index error\n");
		return ret;
	}

	if(write_data == NULL)
	{
		dbg_printf(DBG_LESS_INFO, "write_data error\n");
		return ret;
	}

	if(write_length > IMG_FLASH_SLOT_SIZE)
	{
		dbg_printf(DBG_LESS_INFO, "write_length error\n");
		return ret;
	}

	if(img_meta_data == NULL)
	{
		dbg_printf(DBG_LESS_INFO, "img_meta_data error\n");
		return ret;
	}

    dbg_printf(DBG_LESS_INFO, "app_storage_write(storage_img_addr[%u]=%08x, length=%d)\n", img_index, storage_img_addr[img_index], write_length);

#ifdef FLASH_AS_SRAM
    uint32_t cur_sct_addr;

	cur_sct_addr = storage_img_addr[img_index];

    /* middle/entire sector */
    cur_write_len = SECTOR_SIZE;
    flash_disable_XIP();
    while (cur_wrote_bytes + cur_write_len <= write_length)
	{
		hx_drv_watchdog_cm55m_update(5000);

        dbg_printf(DBG_MORE_INFO, "write first/middle sector (addr = %x), cur_write_len = %d\n", cur_sct_addr, cur_write_len);

        //erase sector
        ret = hx_lib_spi_eeprom_erase_sector(USE_DW_SPI_MST_Q, cur_sct_addr, FLASH_SECTOR);

        //write sector
		memset(sct_buf, 0x00, SECTOR_SIZE);

		for(uint32_t i=0;i<SECTOR_SIZE;i++)
		{
			sct_buf[i] = write_data[cur_wrote_bytes+i];
		}

        ret = hx_lib_spi_eeprom_word_write(USE_DW_SPI_MST_Q, cur_sct_addr, sct_buf, cur_write_len);

        cur_wrote_bytes += SECTOR_SIZE;
		cur_sct_addr += SECTOR_SIZE;
    }
    flash_enable_XIP();

	/* last/partial sector */
	cur_write_len = write_length - cur_wrote_bytes;
	memset(sct_buf, 0x00, SECTOR_SIZE);

	dbg_printf(DBG_LESS_INFO, "write last sector (addr = %x), cur_write_len = %d\n", cur_sct_addr, cur_write_len);

	if(cur_write_len > 0)
	{
	    //copy the last sector
		for(uint32_t i=0;i<cur_write_len;i++)
		{
			sct_buf[i] = write_data[cur_wrote_bytes+i];
		}
	}

	pdata = (uint8_t*)img_meta_data;
	for(uint32_t i=0;i<sizeof(ALGO_RESULT);i++,pdata++)
	{
		sct_buf[cur_write_len+i] = *pdata;
	}

	hx_drv_watchdog_cm55m_update(5000);

	flash_disable_XIP();
	//erase sector
	ret = hx_lib_spi_eeprom_erase_sector(USE_DW_SPI_MST_Q, cur_sct_addr, FLASH_SECTOR);
	//write sector
	ret = hx_lib_spi_eeprom_word_write(USE_DW_SPI_MST_Q, cur_sct_addr, sct_buf, SECTOR_SIZE);
	flash_enable_XIP();
#else
    #error "not yet"
#endif

    return ret;
}

#if 0
int32_t app_storage_img_deinit()
{
	DEV_SPI_PTR dev_spi_m;

    #ifdef FLASH_AS_SRAM
    flash_disable_XIP();
    #endif

	dev_spi_m = hx_drv_spi_mst_get_dev(USE_DW_SPI_MST_Q);
	if(dev_spi_m)
	{
		dev_spi_m->spi_close();
	}
    
	storage_img_init_flag = 0;
    return 0;
}
#endif
