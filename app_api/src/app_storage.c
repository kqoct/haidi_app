#include "app_platform.h"
#include "com_flash_boot.h"
#include "hx_drv_basic_def.h"
#include "spi_eeprom_comm.h"
#include "app_memory.h"
#include "app_storage.h"


#define MEMORY_DESCRIPTOR_SECTION_ADDR			(0)
#define MEMORY_DESCRIPTOR_SECTION_SIZE			(0x1000)
#define XIP_BASE_ADDR		FLASH1_BASE
#define SECURE_HEADER_2K_SIZE					(0x4ac)


enum _FLASH_STATUS_
{
	FLASH_OK = 0,
	FLASH_MALLOC_FAIL = -1,
	FLASH_READ_FAIL = -2,
	FLASH_WRITE_FAIL = -3,
	FLASH_ERASE_SECTOR_FAIL = -4,
	FLASH_UNDEFINED_SECTION = -5,
	FLASH_READ_MEMORY_DESCRIPTOR_FAIL = -6,
};

enum _CUST_FLASH_SECTION_TYPE_
{
	CUST_FLASH_SECTION_AREA_CONFIG = 30,

	CUST_FLASH_SECTION_SCENE_ALBUM=32,

	CUST_FLASH_SECTION_MODEL_AUDIO = 40,

	CUST_FLASH_SECTION_MODEL_FD = 50,
	CUST_FLASH_SECTION_MODEL_FR,
	CUST_FLASH_SECTION_MODEL_FO_HEAD_POSE,
	CUST_FLASH_SECTION_MODEL_GESTURE_HD,
	CUST_FLASH_SECTION_MODEL_GESTURE_HL,
	CUST_FLASH_SECTION_MODEL_SCENE,
	CUST_FLASH_SECTION_MODEL_FACIAL,

    CUST_FLASH_SECTION_POWER_ON_CONFIG = 60,
	CUST_FLASH_SECTION_FR_ALBUM,
	CUST_FLASH_SECTION_HAND_MODEL,
	CUST_FLASH_SECTION_FACE_MODEL,
	CUST_FLASH_SECTION_FACE_MODEL_LAZY
};


#pragma pack(1)
typedef struct _FLASH_SECTION_INFO
{
	unsigned int base_addr;
	unsigned int offset;
	unsigned int size;
}FLASH_SECTION_INFO;

typedef struct _FLASH_SECTION_ITEM
{
	unsigned int type;
	FLASH_SECTION_INFO info;
} FLASH_SECTION_ITEM;

typedef struct _FLASH_SECTIONS
{
	unsigned char num_sbs;
	FLASH_SECTION_ITEM *pitem;
}FLASH_SECTIONS;

typedef struct _MEMORY_DESCRIPTOR_ATTR_
{
	unsigned char format;
	unsigned char type;
	unsigned short secure_header_size;
}MEMORY_DESCRIPTOR_ATTR;
#pragma pack()



//uint8_t mem_desc[MEMORY_DESCRIPTOR_SECTION_SIZE] = {0};
//static memory_dsp_t *pMemoryDescriptor;

static uint8_t flash_init_flag = 0;
static FLASH_SECTIONS Flash_sections = {
	.num_sbs = 0,
	.pitem = NULL
};

static uint32_t storage_addr = 0, storage_size = 0;
static uint32_t hand_model_addr = 0, hand_model_size = 0;
static uint32_t face_model_addr = 0, face_model_size = 0;
static uint32_t face_lazy_model_addr = 0, face_lazy_model_size = 0;

static uint8_t sct_buf[SECTOR_SIZE] = {0};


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

static char *pat_type_string(unsigned int pat_type)
{
	char *p;

	switch(pat_type)
	{
		case SEC_IMAGE_TYPE_BOOTLOADER:
			p = "bootloader";
			break;
		case SEC_IMAGE_TYPE_SECOND_BOOTLOADER:
			p = "2nd bootloader";
			break;
		case SEC_IMAGE_TYPE_LAYOUT_DESCRIPTOR:
			p = "memory descriptor";
			break;
		case SEC_IMAGE_TYPE_CM55M_S_APP:
			p = "big Seucre app";
			break;
		case SEC_IMAGE_TYPE_CM55M_NS_APP:
			p = "big Non Seucre app";
			break;
		case SEC_IMAGE_TYPE_CM55S_S_APP:
			p = "LITTLE Seucre app";
			break;
		case SEC_IMAGE_TYPE_CM55S_NS_APP:
			p = "LITTLE Non Seucre app";
			break;
		case SEC_IMAGE_TYPE_CM55M_MODEL:
			p = "big Model";
			break;
		case SEC_IMAGE_TYPE_CM55S_MODEL:
			p = "LITTLE Model";
			break;
		case SEC_IMAGE_TYPE_CM55M_APPCFG:
			p = "big app config";
			break;
		case SEC_IMAGE_TYPE_CM55S_APPCFG:
			p = "LITTLE app config";
			break;
		case SEC_IMAGE_TYPE_SEC_MEM_LAYOUT:
			p = "Secure memory layout";
			break;
		case SEC_IMAGE_TYPE_SEC_DEBUG:
			p = "secure debug";
			break;
		case SEC_IMAGE_MAX:
			p = "max";
			break;

		case CUST_FLASH_SECTION_AREA_CONFIG:
			p = "cust_area_config";
			break;
		case CUST_FLASH_SECTION_FR_ALBUM:
			p = "cust_fr_album";
			break;
		case CUST_FLASH_SECTION_SCENE_ALBUM:
			p = "cust_scene_album";
			break;
		case CUST_FLASH_SECTION_MODEL_AUDIO:
			p = "cust_model_audio";
			break;
		case CUST_FLASH_SECTION_MODEL_FD:
			p = "cust_model_fd";
			break;
		case CUST_FLASH_SECTION_MODEL_FR:
			p = "cust_model_fr";
			break;
		case CUST_FLASH_SECTION_MODEL_FO_HEAD_POSE:
			p = "cust_model_head_pose";
			break;
		case CUST_FLASH_SECTION_MODEL_GESTURE_HD:
			p = "cust_model_gesture_hd";
			break;
		case CUST_FLASH_SECTION_MODEL_GESTURE_HL:
			p = "cust_model_gesture_hl";
			break;
		case CUST_FLASH_SECTION_MODEL_SCENE:
			p = "cust_model_scene";
			break;
		default:
			p = "undefined";
			break;
	}

	return p;
}

static int flash_read_memory_descriptor(unsigned char **ppData, unsigned int *pSize, unsigned char *pFlag)
{
#ifdef FLASH_AS_SRAM
	*pFlag = 0;
	*ppData = (unsigned char *)(XIP_BASE_ADDR + 0);
	*pSize = MEMORY_DESCRIPTOR_SECTION_SIZE;

	return FLASH_OK;
#else
	unsigned char *p;
	unsigned char flash_info[3];
	int ret;
	int i;
	//xprintf("\t\033[33m[%s]\033[0m, \033[33mline = %d\033[0m\n",
	//		__FUNCTION__,
	//		__LINE__);
    p = (unsigned char *)app_mem_alloc(MEMORY_DESCRIPTOR_SECTION_SIZE,32);
	if(p == NULL)
	{
		return FLASH_MALLOC_FAIL;
	}
    
	memset(p, 0x00, MEMORY_DESCRIPTOR_SECTION_SIZE);
	ret = hx_lib_spi_eeprom_read_ID(USE_DW_SPI_MST_Q, flash_info);
	if(ret == 0)
	{
		xprintf("flash info data[%x][%x][%x]\n", flash_info[0], flash_info[1], flash_info[2]);
	}

	ret = hx_lib_spi_eeprom_4read(USE_DW_SPI_MST_Q, 0, p, MEMORY_DESCRIPTOR_SECTION_SIZE);
	if(ret != 0)
	{
		xprintf("ret = %d, read memory descriptor from flash fail!!!\n", ret);
		app_mem_free((void *)p);
		return FLASH_READ_FAIL;
	}

	for(i=0; i<(MEMORY_DESCRIPTOR_SECTION_SIZE>>2); i++)
	{
		unsigned char value[4];

		value[0] = p[(i<<2) + 0];
		value[1] = p[(i<<2) + 1];
		value[2] = p[(i<<2) + 2];
		value[3] = p[(i<<2) + 3];

		p[(i<<2) + 0] = value[3];
		p[(i<<2) + 1] = value[2];
		p[(i<<2) + 2] = value[1];
		p[(i<<2) + 3] = value[0];
	}

	*pFlag = 1;
	*ppData = p;
	*pSize = MEMORY_DESCRIPTOR_SECTION_SIZE;

	return FLASH_OK;
#endif
}

static int flash_parse_memory_desriptor_sections(FLASH_SECTIONS *pFlash)
{
	//memory_descriptor_section =
	//		secure header +
	//		secure memory layout +
	//		memory descriptor

	secure_memory_layout_t *pSecureMemoryLayout;
	memory_dsp_t *pMemoryDescriptor;
	MEMORY_DESCRIPTOR_ATTR *pMemoryDescriptorAttribute;
	unsigned int offset = 0;
	unsigned char num_sbs;
	int i;
	unsigned char *pData = NULL;
	unsigned int Size = 0;
	unsigned char Flag = 0;
	int ret;

	ret = flash_read_memory_descriptor(&pData, &Size, &Flag);
	if(ret != FLASH_OK)
	{
		xprintf("\t\033[33m[%s]\033[0m, ret = %d, \033[33mline = %d\033[0m\n",
				__FUNCTION__,
				ret,
				__LINE__);
		ret = FLASH_READ_MEMORY_DESCRIPTOR_FAIL;
		return ret;
	}

	offset = SECURE_HEADER_2K_SIZE;
	#ifdef PRINT_FLASH
	xprintf("\t\033[33m[%s]\033[0m, offset = 0x%x, %d, \033[33mline = %d\033[0m\n",
			__FUNCTION__,
			offset, offset,
			__LINE__);
	//print_data(pData + offset, 64);
	#endif

	pSecureMemoryLayout = (secure_memory_layout_t *) (pData + offset);
	num_sbs = pSecureMemoryLayout->num_sbs;
	offset += 4;
	offset += (num_sbs * sizeof(epii_secure_memory_item_t));
	pMemoryDescriptor = (memory_dsp_t *)(pData + offset);

	#ifdef PRINT_FLASH
	for(i=0; i<num_sbs; i++)
	{
		xprintf("\t\033[33m[%s]\033[0m, [%d], (0x%x, 0x%x) \033[33mline = %d\033[0m\n",
				__FUNCTION__,
				i, pSecureMemoryLayout->item[i].start_addr, pSecureMemoryLayout->item[i].end_addr,
				__LINE__);
	}
	xprintf("\t\033[33m[%s]\033[0m, type = 0x%x, \033[33mline = %d\033[0m\n",
			__FUNCTION__,
			pMemoryDescriptor->info.type,
			__LINE__);
	xprintf("\t\033[33m[%s]\033[0m, version = 0x%x, \033[33mline = %d\033[0m\n",
			__FUNCTION__,
			pMemoryDescriptor->info.version,
			__LINE__);
	xprintf("\t\033[33m[%s]\033[0m, crc = 0x%x, \033[33mline = %d\033[0m\n",
			__FUNCTION__,
			pMemoryDescriptor->info.crc,
			__LINE__);
	xprintf("\t\033[33m[%s]\033[0m, pid = 0x%x, \033[33mline = %d\033[0m\n",
			__FUNCTION__,
			pMemoryDescriptor->info.pid,
			__LINE__);
	xprintf("\t\033[33m[%s]\033[0m, size = %d, \033[33mline = %d\033[0m\n",
			__FUNCTION__,
			pMemoryDescriptor->info.size,
			__LINE__);
	xprintf("\t\033[33m[%s]\033[0m, fw_image_version = 0x%x, \033[33mline = %d\033[0m\n",
			__FUNCTION__,
			pMemoryDescriptor->info.fw_image_version,
			__LINE__);
	xprintf("\t\033[33m[%s]\033[0m, num_sbs = %d, \033[33mline = %d\033[0m\n",
			__FUNCTION__,
			pMemoryDescriptor->info.num_sbs,
			__LINE__);
	xprintf("\t\033[33m[%s]\033[0m, reserved1 = %d, \033[33mline = %d\033[0m\n",
			__FUNCTION__,
			pMemoryDescriptor->info.reserved1,
			__LINE__);
	xprintf("\t\033[33m[%s]\033[0m, reserved2 = %d, \033[33mline = %d\033[0m\n",
			__FUNCTION__,
			pMemoryDescriptor->info.reserved2,
			__LINE__);
	xprintf("\t\033[33m[%s]\033[0m, flash_maxsize = %d, \033[33mline = %d\033[0m\n",
			__FUNCTION__,
			pMemoryDescriptor->info.flash_maxsize,
			__LINE__);
	#endif

	num_sbs = pMemoryDescriptor->info.num_sbs;
    pFlash->pitem = (FLASH_SECTION_ITEM *)app_mem_alloc(num_sbs * sizeof(FLASH_SECTION_ITEM),32);
	if(pFlash->pitem == NULL)
	{
		if(Flag == 1)
		{
			app_mem_free((void *)pData);
		}
		return FLASH_MALLOC_FAIL;
	}
	pFlash->num_sbs = num_sbs;

	for(i=0; i<num_sbs; i++)
	{
		pMemoryDescriptorAttribute = &pMemoryDescriptor->item[i].pat_att;

		#ifdef PRINT_FLASH
		xprintf("\n\t\033[33m[%s]\033[0m, [%d], pat_type = %d (%s), \033[33mline = %d\033[0m\n",
				__FUNCTION__,
				i, pMemoryDescriptor->item[i].pat_type, pat_type_string(pMemoryDescriptor->item[i].pat_type),
				__LINE__);
		xprintf("\t\033[33m[%s]\033[0m, [%d], pat_att = 0x%x, \033[33mline = %d\033[0m\n",
				__FUNCTION__,
				i, pMemoryDescriptor->item[i].pat_att,
				__LINE__);
		xprintf("\t\t\033[33m[%s]\033[0m, [%d], pat_att->format = 0x%x, \033[33mline = %d\033[0m\n",
				__FUNCTION__,
				i, pMemoryDescriptorAttribute->format,
				__LINE__);
		xprintf("\t\t\033[33m[%s]\033[0m, [%d], pat_att->type = 0x%x, \033[33mline = %d\033[0m\n",
				__FUNCTION__,
				i, pMemoryDescriptorAttribute->type,
				__LINE__);
		xprintf("\t\t\033[33m[%s]\033[0m, [%d], pat_att->secure_header_size = 0x%x, \033[33mline = %d\033[0m\n",
				__FUNCTION__,
				i, pMemoryDescriptorAttribute->secure_header_size,
				__LINE__);
		xprintf("\t\033[33m[%s]\033[0m, [%d], pat_addr = 0x%x, \033[33mline = %d\033[0m\n",
				__FUNCTION__,
				i, pMemoryDescriptor->item[i].pat_addr,
				__LINE__);
		xprintf("\t\033[33m[%s]\033[0m, [%d], pat_size = %d, \033[33mline = %d\033[0m\n",
				__FUNCTION__,
				i, pMemoryDescriptor->item[i].pat_size,
				__LINE__);
		xprintf("\t\033[33m[%s]\033[0m, [%d], pat_exec_addr = 0x%x, \033[33mline = %d\033[0m\n",
				__FUNCTION__,
				i, pMemoryDescriptor->item[i].pat_exec_addr,
				__LINE__);
		xprintf("\t\033[33m[%s]\033[0m, [%d], pat_ccitt_crc16 = 0x%x, \033[33mline = %d\033[0m\n",
				__FUNCTION__,
				i, pMemoryDescriptor->item[i].pat_ccitt_crc16,
				__LINE__);
		#endif      
		pFlash->pitem[i].type = pMemoryDescriptor->item[i].pat_type;
		pFlash->pitem[i].info.base_addr = pMemoryDescriptor->item[i].pat_addr;
		pFlash->pitem[i].info.size = pMemoryDescriptor->item[i].pat_size;
		if(pMemoryDescriptorAttribute->format != SB_SECURE_TYPE_RAW)
		{
			pFlash->pitem[i].info.offset = pMemoryDescriptorAttribute->secure_header_size;
		}
		else
		{
			pFlash->pitem[i].info.offset = 0;
		}
	}

	if(Flag == 1)
	{
		app_mem_free((void *)pData);
	}

	return FLASH_OK;
}

static int get_flash_info_index(unsigned int type)
{
	int i;

	for(i=0; i<Flash_sections.num_sbs; i++)
	{
		if(type == Flash_sections.pitem[i].type)
		{
			#ifdef PRINT_FLASH
			xprintf("\t\033[1;31m[%s]\033[0m, [%d] (%d, 0x%x, %d) \033[33mline = %d\033[0m\n",
					__FUNCTION__,
					i,
					Flash_sections.pitem[i].type,
					Flash_sections.pitem[i].info.base_addr,
					Flash_sections.pitem[i].info.size,
					__LINE__);
			#endif
			return i;
		}
	}
	return FLASH_UNDEFINED_SECTION;
}

int32_t app_storage_init(APP_STO_INFO *sto_info)
{
    int32_t idx;
    int32_t ret;

	dbg_printf(DBG_LESS_INFO, "flash_init...\n");
	if(flash_init_flag == 0)
	{
		#ifdef FLASH_AS_SRAM
            unsigned char flash_info[3];
			ret = hx_lib_spi_eeprom_open(USE_DW_SPI_MST_Q);
			if (ret != 0) {
		        dbg_printf(DBG_LESS_INFO, "hx_lib_spi_eeprom_open failed!\n");
		    } else {
		        dbg_printf(DBG_LESS_INFO, "hx_lib_spi_eeprom_open OK.\n");
		    }
        	ret = hx_lib_spi_eeprom_read_ID(USE_DW_SPI_MST_Q, flash_info);
        	if(ret == 0)
        	{
        		xprintf("flash info data[%x][%x][%x]\n", flash_info[0], flash_info[1], flash_info[2]);
        	}        
			xprintf("XIP mode\n");
			flash_enable_XIP();
		#else
			ret = hx_lib_spi_eeprom_open(USE_DW_SPI_MST_Q);
		#endif

		ret = flash_parse_memory_desriptor_sections(&Flash_sections);
		if(ret != FLASH_OK)
		{
			xprintf("\t\033[33m[%s]\033[0m, ret = %d, \033[33mline = %d\033[0m\n",
					__FUNCTION__,
					ret,
					__LINE__);
		}

        //pat_addr, pat_size
        idx = get_flash_info_index(CUST_FLASH_SECTION_FR_ALBUM);

        if(idx != FLASH_UNDEFINED_SECTION) {
            // set storage addr and size
            storage_addr = Flash_sections.pitem[idx].info.base_addr;
            storage_size = Flash_sections.pitem[idx].info.size;
            if (NULL != sto_info) {
                sto_info->addr = storage_addr;
                sto_info->size = storage_size;
            }
            dbg_printf(DBG_LESS_INFO, "storage_addr = 0x%x, storage_size = 0x%x\n", storage_addr, storage_size)
        } else {
            ret = -1;
        }

        idx = get_flash_info_index(CUST_FLASH_SECTION_HAND_MODEL);
        if(idx != FLASH_UNDEFINED_SECTION) {
            // set storage addr and size
            hand_model_addr = Flash_sections.pitem[idx].info.base_addr;
            hand_model_size = Flash_sections.pitem[idx].info.size;
            dbg_printf(DBG_LESS_INFO, " hand model storage_addr = 0x%x, storage_size = 0x%x\n", hand_model_addr, hand_model_size)
        } else {
            ret = -1;
        }
	
        idx = get_flash_info_index(CUST_FLASH_SECTION_FACE_MODEL);
        if(idx != FLASH_UNDEFINED_SECTION) {
            // set storage addr and size
            face_model_addr = Flash_sections.pitem[idx].info.base_addr;
            face_model_size = Flash_sections.pitem[idx].info.size;
            dbg_printf(DBG_LESS_INFO, "face model storage_addr = 0x%x, storage_size = 0x%x\n", face_model_addr, face_model_size)
        } else {
            ret = -1;
        }

        idx = get_flash_info_index(CUST_FLASH_SECTION_FACE_MODEL_LAZY);
        if(idx != FLASH_UNDEFINED_SECTION) {
            // set storage addr and size
            face_lazy_model_addr = Flash_sections.pitem[idx].info.base_addr;
            face_lazy_model_size = Flash_sections.pitem[idx].info.size;
            dbg_printf(DBG_LESS_INFO, "face lazy model storage_addr = 0x%x, storage_size = 0x%x\n", face_lazy_model_addr, face_lazy_model_size)
        } else {
            ret = -1;
        }

		flash_init_flag = 1;
	}

    return ret;
}

#ifdef FLASH_AS_SRAM
int32_t app_storage_get_xip_addr(uint32_t read_offset, uint32_t *xip_addr)
{
    //uint32_t xip_read_addr;
    int32_t ret = 0;

    dbg_printf(DBG_LESS_INFO, "app_storage_xip_read(offset=%08x)\n", read_offset);
    *xip_addr = (XIP_BASE_ADDR + storage_addr) + read_offset;
    dbg_printf(DBG_LESS_INFO, "*xip_addr = %08x\n", *xip_addr);

    return ret;
}
#endif

int32_t app_storage_read(uint32_t read_offset, uint8_t *read_buf, uint32_t read_length)
{
    int32_t ret = 0;

    //dbg_printf(DBG_LESS_INFO, "app_storage_read(offset=%08x, length=%d)\n", read_offset, read_length);

#ifdef FLASH_AS_SRAM
    uint32_t xip_read_addr;

    xip_read_addr = (XIP_BASE_ADDR + storage_addr) + read_offset;
    memcpy(read_buf, xip_read_addr, read_length);

#else
    #error "not yet"
#endif

    return ret;
}

int32_t app_storage_erase(uint32_t write_offset, uint32_t write_length)
{
    int32_t cur_writed_bytes = 0, cur_write_len = 0;
    int32_t ret = 0;
	
#ifdef FLASH_AS_SRAM
    uint32_t cur_sct_addr, xip_cur_sct_addr;

	cur_sct_addr = storage_addr + write_offset - (write_offset % SECTOR_SIZE);

    /* first/partial sector */
    if(write_offset % SECTOR_SIZE) {
        //buffer the sector data of the write_offset

		cur_write_len = SECTOR_SIZE - (write_offset % SECTOR_SIZE);

		if(cur_write_len > write_length)
			cur_write_len = write_length;

        flash_disable_XIP();
        //erase sector
        ret = hx_lib_spi_eeprom_erase_sector(USE_DW_SPI_MST_Q, cur_sct_addr, FLASH_SECTOR);

		cur_writed_bytes += cur_write_len;

        flash_enable_XIP();

		cur_sct_addr += SECTOR_SIZE;
    }

    /* middle/entire sector */
    cur_write_len = SECTOR_SIZE;
    flash_disable_XIP();
    while (cur_writed_bytes + cur_write_len <= write_length) {

        //erase sector
        ret = hx_lib_spi_eeprom_erase_sector(USE_DW_SPI_MST_Q, cur_sct_addr, FLASH_SECTOR);
        
		cur_writed_bytes += cur_write_len;

		cur_sct_addr += SECTOR_SIZE;
    }
    flash_enable_XIP();

	/*Acutly if going to this part,that mean your erase not sector base,so it will casue some error due to clean other data*/
	if(cur_writed_bytes < write_length)
	{
		/* last/partial sector */
	    cur_write_len = write_length - cur_writed_bytes;

	    flash_disable_XIP();
	    //erase sector
	    ret = hx_lib_spi_eeprom_erase_sector(USE_DW_SPI_MST_Q, cur_sct_addr, FLASH_SECTOR);
	    
		flash_enable_XIP();
	}

#else
    #error "not yet"
#endif

    return ret;
}


int32_t app_storage_write_only(uint32_t write_offset, uint8_t *write_data, uint32_t write_length)
{
    int32_t cur_writed_bytes = 0, cur_write_len = 0;
    int32_t ret = 0;

    //dbg_printf(DBG_LESS_INFO, "app_storage_write(offset=%08x, length=%d)\n", write_offset, write_length);

#ifdef FLASH_AS_SRAM
    uint32_t cur_sct_addr, xip_cur_sct_addr;

	cur_sct_addr = storage_addr + write_offset - (write_offset % SECTOR_SIZE);
	xip_cur_sct_addr = XIP_BASE_ADDR + cur_sct_addr;

    /* first/partial sector */
    if(write_offset % SECTOR_SIZE) {
        //buffer the sector data of the write_offset
        
        memcpy(sct_buf, xip_cur_sct_addr, SECTOR_SIZE);

		cur_write_len = SECTOR_SIZE - (write_offset % SECTOR_SIZE);

		if(cur_write_len > write_length)
			cur_write_len = write_length;
			
        flash_disable_XIP();

        memcpy(&sct_buf[write_offset % SECTOR_SIZE], &write_data[cur_writed_bytes], cur_write_len);
		
        //write sector
        ret = hx_lib_spi_eeprom_word_write(USE_DW_SPI_MST_Q, cur_sct_addr, sct_buf, SECTOR_SIZE);
        cur_writed_bytes += cur_write_len;

        flash_enable_XIP();

		cur_sct_addr += SECTOR_SIZE;
		xip_cur_sct_addr = XIP_BASE_ADDR + cur_sct_addr;
    }

    /* middle/entire sector */
    cur_write_len = SECTOR_SIZE;
    flash_disable_XIP();
    while (cur_writed_bytes + cur_write_len <= write_length) {

        ret = hx_lib_spi_eeprom_word_write(USE_DW_SPI_MST_Q, cur_sct_addr, &write_data[cur_writed_bytes], cur_write_len);
        cur_writed_bytes += cur_write_len;

		cur_sct_addr += SECTOR_SIZE;
		xip_cur_sct_addr = XIP_BASE_ADDR + cur_sct_addr;
    }
    flash_enable_XIP();

	if(cur_writed_bytes < write_length)
	{
		/* last/partial sector */
	    cur_write_len = write_length - cur_writed_bytes;

	    memcpy(sct_buf, xip_cur_sct_addr, SECTOR_SIZE);
	    
		memcpy(sct_buf, &write_data[cur_writed_bytes], cur_write_len);
	    flash_disable_XIP();

	    ret = hx_lib_spi_eeprom_word_write(USE_DW_SPI_MST_Q, cur_sct_addr, sct_buf, SECTOR_SIZE);
	    flash_enable_XIP();
	}

#else
    #error "not yet"
#endif

    return ret;
}

int32_t app_storage_write(uint32_t write_offset, uint8_t *write_data, uint32_t write_length)
{
    int32_t cur_writed_bytes = 0, cur_write_len = 0;
    int32_t ret = 0;

    //dbg_printf(DBG_LESS_INFO, "app_storage_write(offset=%08x, length=%d)\n", write_offset, write_length);

#ifdef FLASH_AS_SRAM
    uint32_t cur_sct_addr, xip_cur_sct_addr;

	cur_sct_addr = storage_addr + write_offset - (write_offset % SECTOR_SIZE);
	xip_cur_sct_addr = XIP_BASE_ADDR + cur_sct_addr;

    /* first/partial sector */
    if(write_offset % SECTOR_SIZE) {
        //buffer the sector data of the write_offset
        
        memcpy(sct_buf, xip_cur_sct_addr, SECTOR_SIZE);

#if 0 //dump sector buffer
        for (int32_t i = 0; i < 32; i++) {
            dbg_printf(DBG_LESS_INFO, "sector_buf[%d] = %02x\n", i, sct_buf[i]);
        }
#endif
		cur_write_len = SECTOR_SIZE - (write_offset % SECTOR_SIZE);

		if(cur_write_len > write_length)
			cur_write_len = write_length;
			
		//dbg_printf(DBG_LESS_INFO, "write first sector (addr = %x), cur_write_len = %d\n", cur_sct_addr, cur_write_len);

        flash_disable_XIP();
        //erase sector
        ret = hx_lib_spi_eeprom_erase_sector(USE_DW_SPI_MST_Q, cur_sct_addr, FLASH_SECTOR);
        //dbg_printf(DBG_LESS_INFO, "hx_lib_spi_eeprom_erase_sector(addr = %x) ret = %d\n", cur_sct_addr, ret);

        //prepare full sector data for writing
        //hx_InvalidateDCache_by_Addr((volatile void *)&write_data[cur_writed_bytes], cur_write_len);
        memcpy(&sct_buf[write_offset % SECTOR_SIZE], &write_data[cur_writed_bytes], cur_write_len);
		
#if 0 //dump sector buffer
        for (int32_t i = 0; i < 32; i++) {
            dbg_printf(DBG_LESS_INFO, "write sector_buf[%d] = %02x\n", i, sct_buf[i]);
        }
#endif

        //write sector
        ret = hx_lib_spi_eeprom_word_write(USE_DW_SPI_MST_Q, cur_sct_addr, sct_buf, SECTOR_SIZE);
        cur_writed_bytes += cur_write_len;

        flash_enable_XIP();

		cur_sct_addr += SECTOR_SIZE;
		xip_cur_sct_addr = XIP_BASE_ADDR + cur_sct_addr;
    }

    /* middle/entire sector */
    cur_write_len = SECTOR_SIZE;
    flash_disable_XIP();
    while (cur_writed_bytes + cur_write_len <= write_length) {

        //dbg_printf(DBG_LESS_INFO, "write middle/entire sector (addr = %x), cur_write_len = %d\n", cur_sct_addr, cur_write_len);
        //erase sector
        ret = hx_lib_spi_eeprom_erase_sector(USE_DW_SPI_MST_Q, cur_sct_addr, FLASH_SECTOR);
        //write sector
        //hx_InvalidateDCache_by_Addr((volatile void *)&write_data[cur_writed_bytes], cur_write_len);
        ret = hx_lib_spi_eeprom_word_write(USE_DW_SPI_MST_Q, cur_sct_addr, &write_data[cur_writed_bytes], cur_write_len);
        cur_writed_bytes += cur_write_len;

		cur_sct_addr += SECTOR_SIZE;
		xip_cur_sct_addr = XIP_BASE_ADDR + cur_sct_addr;
    }
    flash_enable_XIP();

	if(cur_writed_bytes < write_length)
	{
		/* last/partial sector */
	    cur_write_len = write_length - cur_writed_bytes;

	    //dbg_printf(DBG_LESS_INFO, "write last sector (addr = %x), cur_write_len = %d\n", cur_sct_addr, cur_write_len);
	    //copy the last sector
	    memcpy(sct_buf, xip_cur_sct_addr, SECTOR_SIZE);
	    //set the write data
	    //hx_InvalidateDCache_by_Addr((volatile void *)&write_data[cur_writed_bytes], cur_write_len);
	    memcpy(sct_buf, &write_data[cur_writed_bytes], cur_write_len);
	    flash_disable_XIP();
	    //erase sector
	    ret = hx_lib_spi_eeprom_erase_sector(USE_DW_SPI_MST_Q, cur_sct_addr, FLASH_SECTOR);
	    //write sector
	    ret = hx_lib_spi_eeprom_word_write(USE_DW_SPI_MST_Q, cur_sct_addr, sct_buf, SECTOR_SIZE);
	    flash_enable_XIP();
	}

#else
    #error "not yet"
#endif

    return ret;
}

void app_get_storage_addr(uint32_t* base_addr)
{ 
	*base_addr = (XIP_BASE_ADDR + storage_addr);
}

int32_t app_storage_deinit()
{
	DEV_SPI_PTR dev_spi_m;

    #ifdef FLASH_AS_SRAM
    flash_disable_XIP();
    #endif

	if(Flash_sections.pitem != NULL)
	{
		app_mem_free((void *)Flash_sections.pitem);
		Flash_sections.pitem = NULL;
	}
	dev_spi_m = hx_drv_spi_mst_get_dev(USE_DW_SPI_MST_Q);
	if(dev_spi_m)
	{
		dev_spi_m->spi_close();
	}
    
	flash_init_flag = 0;
    return 0;
}

void app_get_hand_model_info(uint32_t* base_addr,uint32_t* size){ 
	*base_addr = (XIP_BASE_ADDR + hand_model_addr);
	*size = hand_model_size;
}

void app_get_face_model_info(uint32_t* base_addr,uint32_t* size){ 
	*base_addr = (XIP_BASE_ADDR + face_model_addr);
	*size = face_model_size;
}

void app_get_face_lazy_model_info(uint32_t* base_addr,uint32_t* size){ 
	*base_addr = (XIP_BASE_ADDR + face_lazy_model_addr);
	*size = face_lazy_model_size;
}
