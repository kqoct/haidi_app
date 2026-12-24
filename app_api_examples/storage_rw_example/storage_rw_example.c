#include "app_platform.h"
#include "app_api.h"
#include "app_sys_info_cmd.h"
#include "app_datapath.h"
#include "app_board.h"
#include "app_xdma_cfg.h"

#include "app_mipi.h"

#include "hx_drv_pmu.h"
#include "hx_drv_scu.h"
#include "hx_drv_scu_export.h"

#define CRC_TEST
#ifdef CRC_TEST
#include "ccitt_crc16.h"
#endif /* CRC_TEST */

/* local variables */
static volatile uint8_t g_wdma1_data[0/*WDMA1_SIZE*/] = {};
static volatile uint8_t g_wdma2_data[WDMA2_SLOT_SIZE*WDMA2_CYCLIC_BUF_CNT] = {};
static volatile uint8_t g_wdma3_data[WDMA3_SIZE] = {};
static volatile uint8_t g_jpeg_autofill_data[JPEG_AUTOFILL_SIZE] = {};

static uint8_t read_buf[12*1024] = {0};
static uint8_t write_data[6*1024] = {0};
static uint8_t tx_buf[640*480] __attribute__ ((section(".bss.tensor_arena"), aligned(16)));


#ifdef CRC_TEST
#define POLY 0x8408 /* 1021H bit reversed */
unsigned short crc16_ccitt(char *data_p, int length) 
{ 
	unsigned char i; 
	unsigned int data; 
	unsigned int crc = 0xffff; 
	if (length == 0) 
		return (unsigned short)(crc); 
	if (data_p == NULL)
		return (unsigned short)(crc);
	do { 
		for (i=0, data=(unsigned int)0xff & *data_p++; i < 8;i++, data >>= 1) 
		{ 
			if ((crc & 0x0001) ^ (data & 0x0001)) 
				crc = (crc >> 1) ^ POLY; 
			else
				crc >>= 1; 
		} 
	} while (--length); 
	// Uncomment to change from little to big Endian 
	//crc = ((crc & 0xff) << 8) | ((crc & 0xff00) >> 8); 
	return (unsigned short)(crc);
}
#endif /* CRC_TEST */

void app_init()
{
    app_dp_cfg_t app_dp_init_cfg;
    APP_SPI_CFG_T spi_cfg;
    
    app_board_pinmux_settings();

	#if defined(UART_PROTOCOL) && defined(WE2_SINGLE_CORE)
	hx_drv_scu_set_PB6_pinmux(SCU_PB6_PINMUX_UART1_RX, 1);
	hx_drv_scu_set_PB7_pinmux(SCU_PB7_PINMUX_UART1_TX, 1);
	#endif

    #ifdef SPI_MASTER_SEND /*master*/
    spi_cfg.mst_id = SPI_MST_1; /**< id*/
    spi_cfg.mst_freq = 10000000;  /**< frequency*/
    #endif
    
    #ifdef SPI_SLAVE_SEND /*slave*/
    spi_cfg.slv_handshake_pin = HX_GPIO_2;         /**< handshake gpio pin number*/
    spi_cfg.slv_handshake_actv_lvl = HX_GPIO_HIGH;     /**< handshake gpio pin active level*/
    
    dbg_printf(DBG_LESS_INFO, "HX_GPIO_2 %02x\n", HX_GPIO_2);
    dbg_printf(DBG_LESS_INFO, "HX_GPIO_HIGH %u\n", HX_GPIO_HIGH);
    
    dbg_printf(DBG_LESS_INFO, "spi_cfg.slv_handshake_pin %02x\n", spi_cfg.slv_handshake_pin);
    dbg_printf(DBG_LESS_INFO, "spi_cfg.slv_handshake_actv_lvl %u\n", spi_cfg.slv_handshake_actv_lvl);
    #endif
    
	#if defined(SPI_MASTER_SEND) || defined(SPI_SLAVE_SEND)
    app_spi_init(&spi_cfg);
    #endif

    app_dp_get_def_init_cfg(&app_dp_init_cfg);

    /* Sensor */
    app_sensor_init(&app_dp_init_cfg);

    /* Datapath. */
    app_dp_init_cfg.wdma1 = (uint32_t)g_wdma1_data;
    app_dp_init_cfg.wdma2 = (uint32_t)g_wdma2_data;
    app_dp_init_cfg.wdma3 = (uint32_t)g_wdma3_data;
    app_dp_init_cfg.jpeg_auto_fill_data = (uint32_t)g_jpeg_autofill_data;
    app_dp_init_cfg.wdma2_cyclic_buffer_cnt = (uint8_t)WDMA2_CYCLIC_BUF_CNT;
    app_dp_init(&app_dp_init_cfg);

    /* Storage */
    app_storage_init();
}

void app_main()
{
	app_dp_cap_t app_dp_cap_set;
	uint32_t wakeup_event;
	uint32_t wakeup_event1;
    uint32_t timestamp;
    uint32_t raw_img_addr = 0, img_width = 0, img_heigh = 0;
    uint32_t jpg_addr = 0, jpg_size = 0;
    int32_t i;
#ifdef CRC_TEST
    uint16_t data_crc, calc_crc;
#endif /* CRC_TEST */
    uint32_t img_cnt = 0, img_size = 640*480;
    uint32_t img_start_offset = 0;
    
	hx_drv_pmu_get_ctrl(PMU_pmu_wakeup_EVT, &wakeup_event);
	hx_drv_pmu_get_ctrl(PMU_pmu_wakeup_EVT1, &wakeup_event1);
    dbg_printf(DBG_LESS_INFO, "wakeup_event=0x%x,WakeupEvt1=0x%x\n", wakeup_event, wakeup_event1);

    app_init();

    /* Set DP settings */
    app_dp_get_def_cap_settings(&app_dp_cap_set);

#if 1   /* Read RAW Image from Flash */
    for (i = 0; i < 3; i++) {
        dbg_printf(DBG_LESS_INFO, "app_storage_read(addr=%08x, size=%d)\n", img_start_offset + i*img_size, img_size);
        app_storage_read(img_start_offset + i*img_size, tx_buf, img_size);
        dbg_printf(DBG_LESS_INFO, "app_storage_read complete.\n");
        app_spi_write(tx_buf, 640*480, DATA_TYPE_RAW_IMG);
    }
#endif

    while(1)
    {
#if 0
        //storage read test
        app_storage_read(1, read_buf, 32);
        for (i = 0; i < 32; i++) {
            dbg_printf(DBG_LESS_INFO, "buf[%d] = %02x\n", i, read_buf[i]);
        }

        //storage write test
        memset(write_data, 33, sizeof(write_data));
#ifdef CRC_TEST
        data_crc = crc16_ccitt(write_data, sizeof(write_data));
#endif /* CRC_TEST */
        app_storage_write(3*1024, write_data, sizeof(write_data));

        //read back test
        app_storage_read(3*1024, read_buf, sizeof(write_data));
#ifdef CRC_TEST
        calc_crc = crc16_ccitt(read_buf, sizeof(write_data));
        dbg_printf(DBG_LESS_INFO, "data_crc = %04x, calc_crc = %04x\n", data_crc, calc_crc);
        if (data_crc != calc_crc) {
            dbg_printf(DBG_LESS_INFO, "CRC Mis-matched!\n");
        }
#endif /* CRC_TEST */

        //dump sector 1
        app_storage_read(0, read_buf, 32);
        for (i = 0; i < 32; i++) {
            dbg_printf(DBG_LESS_INFO, "sector_1[%d] = %02x\n", i, read_buf[i]);
        }

        //dump sector 2
        app_storage_read(1*4096, read_buf, 32);
        for (i = 0; i < 32; i++) {
            dbg_printf(DBG_LESS_INFO, "sector_2[%d] = %02x\n", i, read_buf[i]);
        }

        //dump sector 3
        app_storage_read(2*4096, read_buf, 32);
        for (i = 0; i < 32; i++) {
            dbg_printf(DBG_LESS_INFO, "sector_3[%d] = %02x\n", i, read_buf[i]);
        }
#endif

		/* Capture jpeg and raw (yuv) image */
		dbg_printf(DBG_LESS_INFO, "[app_dp_capture_frame]\n");
        app_dp_capture_frame(&app_dp_cap_set);

        /* Capture sensor output to jpeg and raw */
        app_dp_get_frame(&raw_img_addr, &img_width, &img_heigh, &jpg_addr, &jpg_size);
        dbg_printf(DBG_LESS_INFO, "[app_dp_get_frame] raw_img_addr = %x img_width = %d img_width = %d, jpg_addr = %x, jpg_size = %d\n",raw_img_addr, img_width, img_heigh, jpg_addr, jpg_size);

        timestamp = app_timer_get_current_time_ms();
        dbg_printf(DBG_LESS_INFO, "timestamp = %d\n", timestamp);
        //app_delay_ms(1000);

#if 0		
		/* Send out JPG */
        //app_spi_write(jpg_addr, jpg_size, DATA_TYPE_JPG);
		/* Send out Un-compressed Image */
        app_spi_write(raw_img_addr, img_width*img_heigh, DATA_TYPE_RAW_IMG);
#endif
#if 1   /* Save RAW Image to Flash */
        dbg_printf(DBG_LESS_INFO, "app_storage_write(addr=%08x, size=%d)\n", img_cnt*img_size, img_size);
        app_storage_write(img_start_offset + img_cnt*img_size, (uint8_t*)raw_img_addr, img_size);
        img_cnt++;
        if (img_cnt >= 3) {
            break;
        }
#endif
    }

#if 0   /* Read RAW Image from Flash */
    for (i = 0; i < 3; i++) {
        dbg_printf(DBG_LESS_INFO, "app_storage_read(addr=%08x, size=%d)\n", img_start_offset + i*img_size, img_size);
        app_storage_read(img_start_offset + i*img_size, tx_buf, img_size);
        dbg_printf(DBG_LESS_INFO, "app_storage_read complete.\n");
        app_spi_write(tx_buf, img_width*img_heigh, DATA_TYPE_RAW_IMG);
    }
#endif

    app_storage_deinit();

    dbg_printf(DBG_LESS_INFO, "Please reset the board and receive the image in flash.\n");
}
