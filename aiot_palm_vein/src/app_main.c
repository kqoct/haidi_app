#include "app_platform.h"
#include "app_api.h"
#include "app_sys_info_cmd.h"
#include "app_datapath.h"
#include "app_board.h"
#include "app_xdma_cfg.h"
#include "app_i2c_m.h"
#if defined(WE2_SINGLE_CORE)
#include "app_i2c_cmd.h"
#endif
#if defined(UART_PROTOCOL) && defined(WE2_SINGLE_CORE)
#include "app_uart_cmd.h"
#endif
#include "app_pmu.h"
#ifdef FLASH_AS_SRAM
#include "app_storage.h"
#include "spi_eeprom_comm.h"
#endif
#include "fw_version.h"
#include "app_security.h"
#include "hx_drv_pmu.h"
#include "hx_drv_scu.h"
#include "hx_drv_scu_export.h"
#include "hx_drv_watchdog.h"
#include "hx_drv_gpio.h"
#include "WE2_core.h"
#include "protocol.h"
#include "lock_uart.h"
#include "algo_common.h"
#include "wdt.h"
#include "HxHalDp.h"
#include "HxHalSensor.h"
/* Header constants have external linkage and collide with BAYER_SWISP.o. */
void ApplySWISP_Bayer_helium(uint8_t *rawBuffer, uint16_t imgWidth, uint16_t imgHeight);
#include "app_cs_cateye.h"
#if defined(SPI_SLAVE_SEND)
#include "app_spi_s.h"
#endif
#include "xprintf.h"
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#ifdef FATFS_ENABLE
#include "HxHalFs.h"
#endif
#ifdef PSRAM_ENABLE
#include "HxHalPsram.h"
#endif

/* -DEVT_MAIN selects this build. Drop the macro so the scenario enum can use the same name. */
#if defined(EVT_MAIN)
#undef EVT_MAIN
#define EVT_MAIN_ENABLE
#endif

typedef enum
{
	DUAL_SENSOR = 0,
	PALM_FACE,
	SD_CARD_TEST,
	PSRAM_TEST,
	EVT_CAPTURE,
	EVT_MAIN
}SCENARIO_CASE_e;

/* local variables */
static APP_STO_INFO sto_info;
static uint16_t data_types = TX_DATA_RAW | TX_DATA_META;
static volatile uint8_t g_wdma1_data[0/*WDMA1_SIZE*/] __attribute__((aligned(32))) = {};
static volatile uint8_t g_wdma2_data[WDMA2_SLOT_SIZE*WDMA2_CYCLIC_BUF_CNT] __attribute__((aligned(32))) = {};
/* Shared with algo arena tail (20261211 SDK); AWB keeps 0360 YUV420 capacity. */
static uint8_t *g_wdma3_data __attribute__((aligned(32)));
static volatile uint8_t g_jpeg_autofill_data[JPEG_AUTOFILL_SIZE] __attribute__((aligned(32))) = {};
static char lib_version[32] ={0};
#if defined(FATFS_ENABLE)
static volatile SCENARIO_CASE_e useCase = SD_CARD_TEST;
#elif defined(PSRAM_ENABLE)
static volatile SCENARIO_CASE_e useCase = PSRAM_TEST;
#elif defined(EVT_MAIN_ENABLE)
static volatile SCENARIO_CASE_e useCase = EVT_MAIN;
#elif defined(EVT_CAPTURE_ENABLE)
static volatile SCENARIO_CASE_e useCase = EVT_CAPTURE;
#elif defined(PALM_FACE_ENABLE)
static volatile SCENARIO_CASE_e useCase = PALM_FACE;
#else
static volatile SCENARIO_CASE_e useCase = DUAL_SENSOR;
#endif

#ifdef PSRAM_ENABLE
#define HX_HAL_PSRAM_QUARD_WRITE(addr, src, size) \
	do 	{											\
		HxHalPsramQuadWrite((addr), (src), (size));\
		board_delay_ms(5);							\
	} while(0)

#define HX_HAL_PSRAM_QUARD_READ(addr, src, size) \
	do 	{											\
		HxHalPsramQuadRead((addr), (src), (size));\
		board_delay_ms(5);							\
	} while(0)

#define HX_HAL_PSRAM_DUMP_EXT(addr, buff, compare_buff, len, mode) \
	do {														   \
		xprintf("[" #addr "]:0x%x,0x%x\n", (buff)[0], (buff)[1]); \
		for (int i = 0; i < (len); i++) {						   \
			((mode) == 0 || (buff)[i] != (compare_buff)[i]) ?	   \
				xprintf("[%d]:W:0x%x, R:0x%x\t", i, (buff)[i], (compare_buff)[i]) : 0;	 \
		}														   \
	} while(0)
#endif

	/* WE1 hm0360 CSD: strobe_limit*strobe_ratio = 74496*0.208. */
int32_t app_get_night_scene(bool *night)
{
	float dg;
	uint16_t intg;
	uint8_t ag;

	if (night == NULL || HxHalSensorGetAEParam(&ag, &dg, &intg) != API_SUCC)
		return API_ERROR;
	*night = (((float)(1U << ag) * dg * intg) >= (74496.0f * 0.208f));
	return API_SUCC;
}

bool isNightScene(void)
{
	bool night;

	while (app_get_night_scene(&night) != API_SUCC)
		;
	return night;
}

void getAWBJpegFrame(uint32_t *raw, uint32_t *imgW, uint32_t *imgH, uint32_t *jpg, uint32_t *jpgSize)
{
	app_dp_jpg_enc_t dpJpgEncCfg;
	app_dp_cap_t dpCapCfg;

	HxHalDpGetCaptureCfg(&dpCapCfg);

	dpCapCfg.hw55_path = HW5x5_PATH_BYPASS_5X5;

	HxHalDpSetCaptureCfg(&dpCapCfg);

	HxHalDpSetPath(DP_JPEG_RAW);

	HxHalDpCaptureFrame();

	HxHalDpGetFrame(raw, imgW, imgH, jpg, jpgSize);

	HxHalDpGetEncJpgCfg(&dpJpgEncCfg);

	if (isNightScene())
	{
		/* IR strobe only when lock board is powered (SEN_INT high). */
		if (app_cs_lock_active())
		{
			HxHalSensorSetStrobe(true);
			xprintf("[HM0360] Night mode\r\n");
		}
		else
		{
			HxHalSensorSetStrobe(false);
			xprintf("[HM0360] Night mode (no lock, strobe off)\r\n");
		}
		dpJpgEncCfg.jpeg_enctype = JPEG_ENC_TYPE_YUV400;
	}
	else
	{
		HxHalSensorSetStrobe(false);
		dpJpgEncCfg.jpeg_enctype = JPEG_ENC_TYPE_YUV420;
		xprintf("[HM0360] Day mode\r\n");
		hx_InvalidateDCache_by_Addr((volatile void *)(uintptr_t)(*raw), (*imgW) * (*imgH));
		ApplySWISP_Bayer_helium((uint8_t*)*raw, *imgW, *imgH);
		hx_CleanDCache_by_Addr((volatile void *)(uintptr_t)(*raw), (*imgW) * (*imgH));
	}

	dpJpgEncCfg.jpeg_encqtable = JPEG_ENC_QTABLE_4X;
	dpJpgEncCfg.enc_width = *imgW;
	dpJpgEncCfg.enc_height = *imgH;

	/* Encode the AWB RAW to jpeg image. */
	HxHalDpSetEncJpgCfg(&dpJpgEncCfg);

	dpCapCfg.hw55_path = HW5x5_PATH_THROUGH_DEMOSAIC;
	HxHalDpSetCaptureCfg(&dpCapCfg);

	HxHalDpSetPath(DP_BAYER_ENC_JPEG);

	HxHalDpGetFrame(raw, imgW, imgH, jpg, jpgSize);
}

void app_init()
{
	app_dp_cfg_t app_dp_cfg;
	APP_SPI_CFG_T spi_cfg;

	/*
	 * 20261211 SDK: WDMA3 reuses algo arena sensor tails (valid before
	 * model init). EVT/cateye AWB needs 0360 YUV420 capacity.
	 */
	if (useCase == PALM_FACE || useCase == EVT_MAIN || useCase == EVT_CAPTURE)
		g_wdma3_data = algo_sensor2_0360_buffer();
	else
		g_wdma3_data = algo_sensor1_1092_buffer();

#ifdef FLASH_AS_SRAM
	#ifndef PSRAM_ENABLE
	app_storage_init(&sto_info);
	#endif
#endif

	app_sec_init();
	/* PINMUX. */
	app_board_pinmux_settings();

#ifndef FATFS_ENABLE || PSRAM_ENABLE
	/* SPI. */
#ifdef SPI_MASTER_SEND/*master*/
	spi_cfg.mst_id = SPI_MST_1;/**< id*/
	spi_cfg.mst_freq = 25000000;/**< frequency*/
#endif //End of SPI_MASTER_SEND

#ifdef SPI_SLAVE_SEND
	spi_cfg.slv_handshake_pin = HX_GPIO_INVAL;
	spi_cfg.slv_handshake_actv_lvl = HX_GPIO_HIGH;
#endif

#if defined(SPI_MASTER_SEND) || defined(SPI_SLAVE_SEND)
	app_spi_init(&spi_cfg);
#endif //End of SPI_MASTER_SEND or SPI_SLAVE_SEND
#endif //End of FATFS_ENABLE

#if defined(WE2_SINGLE_CORE)
	app_i2c_cmd_init(USE_DW_IIC_SLV_0);
#endif

#if defined(UART_PROTOCOL)
	/* Lock UART baud matches ks_app. */
	app_uart_cmd_init(BAUD_115200);
#endif //End of UART_PROTOCOL

	/* Sensor CIS I2C (needed for AE / context A-B). Keep bypass section across sleep. */
	app_i2c_mst_init(I2C_1_ID, DW_IIC_SPEED_STANDARD);

	/* Sensor */
	HxHalSensorInit();

	/* Datapath. */
	app_dp_cfg.wdma1 = (uint32_t)g_wdma1_data;
	app_dp_cfg.wdma2 = (uint32_t)g_wdma2_data;
	app_dp_cfg.wdma3 = (uint32_t)g_wdma3_data;
	app_dp_cfg.jpeg_auto_fill_data = (uint32_t)g_jpeg_autofill_data;
	app_dp_cfg.wdma2_cyclic_buffer_cnt = (uint8_t)WDMA2_CYCLIC_BUF_CNT;
	HxHalDpInit(&app_dp_cfg);
}

#if 0 /* EVT_MAIN/EVT_CAPTURE unused demos �? keep for SDK parity */
#if defined(FATFS_ENABLE) || defined(EVT_CAPTURE_ENABLE)
void scenarioDualSensor(void)
{
	xprintf("Disable %s when enable TF module (code size !!)\n", __func__);
}
#else
void scenarioDualSensor(void)
{
	uint32_t raw_img_addr = 0, img_w = 0, img_h = 0, jpg_addr = 0, jpg_size = 0;
	uint32_t cycle_times = 10; /* Sensor take 100 times img and switch another sensor */
	uint32_t start_time = 0, end_time_diff = 0;

	while(1)
	{
		HxHalSensorActive(SENSOR_TYPE_HM0360);
		HxHalDpActivePath();
		for( int i = cycle_times ; i > 0 ; i--)
		{
			HxHalSensorSetStrobe(true);
			HxHalDpCaptureFrame();
			HxHalDpGetFrame(&raw_img_addr, &img_w, &img_h, &jpg_addr, &jpg_size);
			HxHalSensorSetStrobe(false);
			xprintf("HM0360 Capture\tW:%d\tH:%d\t JPG ADDR::0x%x\tJPG SIZE :%d \r\n", img_w, img_h, jpg_addr, jpg_size);
			if (jpg_addr > 0 && jpg_size > 0)
				app_spi_write(jpg_addr, jpg_size, DATA_TYPE_JPG);
		}
		HxHalSensorActive(SENSOR_TYPE_HM1092);
		HxHalDpActivePath();
		for( int i = cycle_times ; i > 0 ; i--)
		{
			HxHalSensorSetStrobe(true);
			HxHalDpCaptureFrame();
			HxHalDpGetFrame(&raw_img_addr, &img_w, &img_h, &jpg_addr, &jpg_size);
			HxHalSensorSetStrobe(false);
			xprintf("HM1092 Capture\tW:%d\tH:%d\t JPG ADDR::0x%x\tJPG SIZE :%d \r\n", img_w, img_h, jpg_addr, jpg_size);
			if (jpg_addr > 0 && jpg_size > 0)
				app_spi_write(jpg_addr, jpg_size, DATA_TYPE_JPG);
		}
		HxHalSensorDeInit();
	}
}
#endif
#endif /* scenarioDualSensor */

static void scenarioPalmFaceSetup(void)
{
	app_dp_cfg_t app_dp_cfg;
	IMG_INFO img_info;

	HxHalSensorActive(SENSOR_TYPE_HM1092);
	HxHalDpActivePath();

	HxHalDpGetCfg(&app_dp_cfg);

	img_info.img_w = app_dp_cfg.inp_out_width;
	img_info.img_h = app_dp_cfg.inp_out_height;

	algo_common_init(img_info);
	algo_common_get_lib(lib_version, sizeof(lib_version));
}

#if 0 /* EVT_MAIN uses scenarioEvtCapturePalmFace; keep setup above */
void scenarioPalmFace(void)
{
	scenarioPalmFaceSetup();

	wdt_start();

	xprintf("app_uart_cmd_polling======== \n");
	lock_uart_notify_ready();
	while (1)
	{
		wdt_refresh();
		app_uart_cmd_polling();
	}

}
#endif

#if 0 /* unused demos */
#ifndef FATFS_ENABLE
void SD_CARD_DEMO(void)
{
	xprintf("Please Enable TF module \n");
}
#else
void SD_CARD_DEMO(void)
{
	
	uint32_t raw_img_addr = 0, img_w = 0, img_h = 0, jpg_addr = 0, jpg_size = 0;
	uint32_t rfileSz = 0;
	uint32_t FileSequenceNum = 0;
	char filename[20];
	FileFormat_t fExtType = FLE_FORMAT_JPG;
	FS_MB_t CapSt;
	uint32_t testCount = 5;

	CapSt = (FS_MB_t)
	{
		.total_MB = 0,
		.free_MB = 0,
		.used_MB = 0,
		.usage_pct = 0
	};
	
	xprintf("[SD Card pin mux]\n");
	SD_pinmux();
	xprintf("[SD Card mount]\n");
	HxHalFsMount(true);

	HxHalSensorActive(SENSOR_TYPE_HM1092);
	HxHalDpActivePath();

	while(testCount)
	{
		FileSequenceNum++;
		xsprintf(filename, "%s%04d%s", "pic", FileSequenceNum, ".jpg");
		

		HxHalSensorSetStrobe(true);

		HxHalDpCaptureFrame();

		HxHalDpGetFrame(&raw_img_addr, &img_w, &img_h, &jpg_addr, &jpg_size);

		HxHalSensorSetStrobe(false);

		xprintf(" Capture\tW:%d\tH:%d\t JPG ADDR::0x%x\tJPG SIZE :%d \r\n", img_w, img_h, jpg_addr, jpg_size);

		if(fExtType == FLE_FORMAT_JPG)
		{
			HxHalFsWrite(filename, (void *)(jpg_addr), jpg_size);
			board_delay_ms(10);
			rfileSz = HxHalFsRead(filename, g_wdma3_data);
			xprintf("[%s], wfileSz:%d, rfileSz:%d\n", filename, jpg_size, rfileSz);
		}
		else if(fExtType == FLE_FORMAT_RAW)
		{
			HxHalFsWrite(filename, (void *)(raw_img_addr), img_w * img_h);
			board_delay_ms(10);
			rfileSz = HxHalFsRead(filename, g_wdma2_data);
			xprintf("wfileSz:%d, rfileSz:%d\n", img_w * img_h, rfileSz);
		}
		
		board_delay_ms(10);
		if (FileSequenceNum >= 5 && !(FileSequenceNum % 5))
		{
			xprintf("delet file idx %d\n", FileSequenceNum);
			HxHalFsDelete(filename);
		}
		HxHalFsCap(&CapSt);
		xprintf("SD Card: Total : %u MB, Free : %u MB, Used : %u MB, Usage : %u%%\n",\
		CapSt.total_MB, CapSt.free_MB, CapSt.used_MB, CapSt.usage_pct);
		
		HxHalFsMount(false);
		board_delay_ms(10);
		HxHalFsMount(true);
		testCount--;
	}
}
#endif //End of FATFS_ENABLE

#ifndef PSRAM_ENABLE
void PSRAM_DEMO(void)
{
	xprintf("Please Enable PSRAM \n");
}
#else
void PSRAM_DEMO(void)
{
	uint8_t rbuff1[16] = {0x00};
	uint8_t src1[16] = {0xAA, 0xAA, 0xAA, 0xAA, 0xAA,\
						0x11, 0x11, 0xAA, 0xAA, 0xAA,\
						0x22, 0x22, 0xAA, 0xAA, 0xAA, 0xCC
	};
	
	for(int i=0;i<5952; i++)
	{
		g_wdma3_data[i] = i & 0xFF;
	}
	
	if (HxHalPsramOpen() != PSRAM_OK)
	{
		xprintf("PSRAM init failed\n");
		return;
	}

	HX_HAL_PSRAM_QUARD_WRITE(0x000000, src1, (sizeof(uint8_t) * 16));
	HX_HAL_PSRAM_QUARD_WRITE(0x421000, g_wdma3_data, (sizeof(uint8_t) * 5952));

	HX_HAL_PSRAM_QUARD_READ(0x000000, rbuff1, (sizeof(uint8_t) * 16));
	HX_HAL_PSRAM_DUMP_EXT(0x000000, src1, rbuff1, 16, 1);
	memset(rbuff1, 0x00, (sizeof(uint8_t) * 16));

	HX_HAL_PSRAM_QUARD_READ(0x421000, g_wdma2_data, (sizeof(uint8_t) * 5952));
	HX_HAL_PSRAM_DUMP_EXT(0x421000, g_wdma3_data, g_wdma2_data, 5952 , 1);
	memset(rbuff1, 0x00, (sizeof(uint8_t) * 16));

	if (HxHalPsramXipSet(true) != PSRAM_OK)
	{
		xprintf("PSRAM Xip On failed\n");
		return;
	}

	HX_HAL_PSRAM_QUARD_READ(0x000000, rbuff1, (sizeof(uint8_t) * 16));
	HX_HAL_PSRAM_DUMP_EXT(0x000000, src1, rbuff1, 16, 1);
	memset(rbuff1, 0x00, (sizeof(uint8_t) * 16));

	HX_HAL_PSRAM_QUARD_READ(0x421000, rbuff1, (sizeof(uint8_t) * 16));
	HX_HAL_PSRAM_DUMP_EXT(0x421000, g_wdma3_data, rbuff1, 16, 1);
	memset(rbuff1, 0x00, (sizeof(uint8_t) * 16));

	if (HxHalPsramXipSet(false) != PSRAM_OK)
	{
		xprintf("PSRAM Xip Off failed\n");
		return;
	}

	if (HxHalPsramClose() != PSRAM_OK)
	{
		xprintf("PSRAM Deinit failed\n");
		return;
	}
}
#endif // End of PSRAM_ENABLE
#endif /* SD_CARD_DEMO / PSRAM_DEMO */

#if 0 /* unused: this image always runs EVT_MAIN, not the EVT_CAPTURE demo */
#ifndef EVT_CAPTURE_ENABLE
void senarioEvtCapture(void)
{
	xprintf("Please Enable EVT Capture \n");
}
#else
/*
 * è�ۿս� MD ������ڣ������?���� pool+SPI�����������ƾ�������
 * ץ���� app_cs_on_wakeup����˯��HM0360 + context B + PA0������֤�� MD����
 */
void senarioEvtCapture(void)
{
	uint32_t wakeup_event;
	uint32_t wakeup_event1;
	AppCfgCustGpio_t gpio_cfg = {0};
	uint8_t pa0 = 0;
	int i;

	hx_drv_pmu_get_ctrl(PMU_pmu_wakeup_EVT, &wakeup_event);
	hx_drv_pmu_get_ctrl(PMU_pmu_wakeup_EVT1, &wakeup_event1);
	xprintf("wakeup_event=0x%x, wakeup_event1=0x%x\n", wakeup_event, wakeup_event1);
	xprintf("[HAIDAI] cateye MD test (NO_WIFI)\n");

	HxHalSensorActive(SENSOR_TYPE_HM0360);
	HxHalDpActivePath();
	HxHalSensorSetContext(0);
	if (HxHalSensorGetContext() != 0)
		xprintf("[SNAP] Set Context A failed\r\n");

	app_cs_on_wakeup(wakeup_event);

	/* MD recipe: stay HM0360, context B, no StreamOff */
	HxHalSensorActive(SENSOR_TYPE_HM0360);
	HxHalDpActivePath();
	HxHalSensorSetStrobe(false);
	HxHalSensorSetContext(1);
	if (HxHalSensorGetContext() != 1)
		xprintf("[SNAP] Set Context B failed\r\n");

	clear_wakeup_evt();
#if defined(SPI_SLAVE_SEND)
	app_spi_s_close();
#endif

	app_cs_pa0_wake_arm_for_sleep(&gpio_cfg);
	for (i = 0; i < 40; i++) {
		app_gpio_get_value(HX_AON_GPIO_0, &pa0);
		if (!pa0)
			break;
		board_delay_ms(10);
	}
	xprintf("[HAIDAI] Go to PD mode (PA0 wake + timer)\n");
	app_pmu_enter_sleep1(gpio_cfg, 130000, 1);
	xprintf("[HAIDAI] sleep1 returned (unexpected)\n");
}
#endif
#endif

#ifdef EVT_MAIN_ENABLE
extern uint8_t first_boot;

static void scenarioEnsureHm0360Capture(void)
{
	HxHalSensorActive(SENSOR_TYPE_HM0360);
	HxHalDpActivePath();
	HxHalSensorSetContext(0);

	if (HxHalSensorGetContext() != 0)
	{
		xprintf("Set Context A failed\n");
	}



	/* Palm/lock path switches to HM1092. Stream MD must be restored here:
	 * capture_one is the only other awake caller of md_opt, and it stops
	 * once the 3s window expires, so MD would stay off until sleep. */
	if (isNightScene())
		hm0360_md_opt(0);
	else
		hm0360_md_opt(1);
}

static void scenarioEnterSleep1ForPa0Wake(void)
{
	AppCfgCustGpio_t gpio_cfg = {0};
	uint8_t pa0 = 0, gpio2 = 0;
	uint32_t t_ms;
	int i;

	/*
	 * Sleep recipe:
	 *   strobe off → stream off → delay 5ms → Context B →
	 *   md_opt(1) → clear INT → 0x0100=0x02 (AOS MD) →
	 *   wait PA0 ~400ms (still high: enter PD anyway).
	 */
	HxHalSensorActive(SENSOR_TYPE_HM0360);
	HxHalSensorSetStrobe(false);
	if (SensorMgrSetStream(false) != SENSOR_OK)
		xprintf("[SNAP] StreamOff failed\r\n");
	board_delay_ms(5);
	HxHalSensorSetContext(1);
	if (HxHalSensorGetContext() != 1)
		xprintf("[SNAP] Set Context B failed\r\n");
	hm0360_md_opt(1);
	(void)hm0360_md_int_clear();
	/* Context B table ends at 0x01; force AOS MD stream like WE1. */
	if (SensorMgrSetReg(0x0100, 0x02) != SENSOR_OK)
		xprintf("[SNAP] set 0x0100=0x02 failed\r\n");
	xprintf("[SNAP] pre-sleep ctxB md_opt(1) AOS 0x02\r\n");

	clear_wakeup_evt();
#if defined(SPI_SLAVE_SEND)
	app_spi_s_close();
#endif

	app_cs_pa0_wake_arm_for_sleep(&gpio_cfg);
	for (i = 0; i < 40; i++) {
		app_gpio_get_value(HX_AON_GPIO_0, &pa0);
		if (!pa0)
			break;
		board_delay_ms(10);
	}
	t_ms = app_timer_get_current_time_ms();
	app_gpio_get_value(HX_AON_GPIO_0, &pa0);
	app_gpio_get_value(HX_GPIO_2, &gpio2);
	xprintf("[HAIDAI] Go to PD mode (PA0 wake + timer)\n");
	xprintf("[WAKE_TS] enter_sleep1 t=%u pa0=%u gpio2=%u\r\n", t_ms, pa0, gpio2);
	if (pa0)
		xprintf("[SNAP] WARN enter_sleep1 with PA0 still high\r\n");
	app_pmu_enter_sleep1(gpio_cfg, 130000, 1);
	xprintf("[WAKE_TS] sleep1_returned t=%u (unexpected)\r\n",
		app_timer_get_current_time_ms());
}

/*
 * Capture only after a non-shutdown WiFi I2C. GPIO2 alone is not WiFi.
 * Cold boot never takes the static frame (WE1 first boot also skips it).
 * Loop (each step falls through):
 *   I2C → lock ready on rising edge → at most one bio frame →
 *   after WiFi I2C: static once on WiFi wake, MD/radar one frame, send one.
 * A bio frame does not skip the steps after it.
 */
void scenarioEvtCapturePalmFace(void)
{
	uint32_t wakeup_event;
	uint32_t wakeup_event1;
	app_cs_wake_src_t wake;
	uint8_t palm_ready = 0;
	uint8_t lock_prev = 0;
	uint8_t lock_now;
	uint8_t lock_seen = 0;
	uint8_t static_done = 0;
	uint8_t cold_boot;
	uint32_t awake_start_ms;

	hx_drv_pmu_get_ctrl(PMU_pmu_wakeup_EVT, &wakeup_event);
	hx_drv_pmu_get_ctrl(PMU_pmu_wakeup_EVT1, &wakeup_event1);
	xprintf("wakeup_event=0x%x, wakeup_event1=0x%x\n", wakeup_event, wakeup_event1);
	xprintf("[HAIDAI] awake step: WiFi I2C? lock? MD? send? sleep\n");

	cold_boot = ((wakeup_event == PMU_WAKEUP_NONE) &&
		     (wakeup_event1 == PMU_WAKEUPEVENT1_NONE)) ? 1u : 0u;
	/* Retention RAM is undefined on cold boot. Warm boot keeps the flag. */
	if (cold_boot)
		wifi_cfg_seen = 0;

	wdt_stop();
	scenarioEnsureHm0360Capture();
	app_cs_session_prepare(wakeup_event);
	if (first_boot)
		app_cs_session_prepare(wakeup_event);

	wake = app_cs_wake_classify(wakeup_event);
	if (wake.lock)
		lock_seen = 1;

	/* GPIO2 may float high. Do not static-capture at classify time. */
	if (!(wake.bits & (APP_CS_WAKE_WIFI | APP_CS_WAKE_LOCK |
			   APP_CS_WAKE_MD | APP_CS_WAKE_RADAR)))
		(void)hm0360_md_int_clear();

	awake_start_ms = app_timer_get_current_time_ms();
	wdt_start();

	while (1)
	{
		wdt_refresh();

		/* I2C：收 WiFi CONTINUE / 版本读取等。 */
#if defined(WE2_SINGLE_CORE)
		app_i2c_cmd_polling(USE_DW_IIC_SLV_0);
#endif

		lock_now = app_cs_lock_active();
		if (lock_now)
			lock_seen = 1;
		/* 锁线每次从低到高都发就绪。算法初始化只做一次。 */
		if (lock_now && !lock_prev)
		{
			if (!palm_ready)
			{
				scenarioPalmFaceSetup();
				xprintf("app_uart_cmd_polling======== \n");
				palm_ready = 1;
			}
			lock_uart_notify_ready();
			/* 算法初始化会停在 HM1092，MD 抓拍要 HM0360。 */
			scenarioEnsureHm0360Capture();
		}
		lock_prev = lock_now;

		if (lock_now || lock_uart_bio_active())
			app_uart_cmd_polling();
		/* 有注册/开锁时只跑一帧，然后继续下面的抓拍和发送。 */
		
		if (lock_uart_bio_active())
		{
			xprintf("lock_uart_bio_active =========\n");
			lock_uart_bio_poll();
		//	scenarioEnsureHm0360Capture();
		}
		wifi_cfg_seen=0; //derek
		if (wifi_cfg_seen)
		{
			/* 非冷启动的 WiFi 唤醒：等到 I2C 后再静态抓一张。 */
			if (!cold_boot && !static_done &&
			    (wake.bits & APP_CS_WAKE_WIFI))
			{
				xprintf("[HAIDAI] WiFi seen -> static one\r\n");
				wdt_stop();
				scenarioEnsureHm0360Capture();
				app_cs_capture_one(1);
				static_done = 1;
				wdt_start();
			}

			/* 雷达/MD 在触发：动态抓一张，往下走 */
			if (app_cs_md_radar_busy() || app_cs_bd_remain_get() > 0)
			{
				wdt_stop();
				scenarioEnsureHm0360Capture();
				app_cs_capture_one(0);
				wdt_start();
			}

			/* 超阈值 / CONTINUE / 传一半：通知 WiFi 发一张 */
			if (app_cs_need_send())
			{
				wdt_stop();
				scenarioEnsureHm0360Capture();
				(void)app_cs_send_one();
				wdt_start();
			}

			/* 锁低、识别已结束、MD/雷达不忙、不用再发 → 休眠 */
			if (!lock_now &&
			    !lock_uart_bio_active() &&
			    !app_cs_md_radar_busy() &&
			    app_cs_bd_remain_get() == 0 &&
			    !app_cs_need_send())
			{
				xprintf("[HAIDAI] all quiet -> sleep\r\n");
				break;
			}
		}
		else if (!lock_now && !lock_uart_bio_active())
		{
			/*
			 * 还没收到非 shutdown 的 WiFi I2C：不跑 MD/雷达/发图。
			 * 锁板曾经为高：锁低且识别结束就可以睡。
			 * 冷启动且锁从未拉高：留一段时间等 WiFi 读版本。
			 */
			if (lock_seen || !cold_boot ||
			    ((app_timer_get_current_time_ms() - awake_start_ms) >= 8000u))
			{
				xprintf("[HAIDAI] no WiFi I2C, lock low -> sleep\r\n");
				break;
			}
		}
	}

	scenarioEnterSleep1ForPa0Wake();
}
#endif

/* WiFi LPC_VersionGet checks customer_name == "HIMX". */
int8_t app_sys_info_get_formal_version(INFO_FORMAL_VERSION *formal_version)
{
	if (formal_version == NULL)
		return -1;
	formal_version->svn_version = (uint32_t)atoi(SVN_VER);
	strncpy((char *)formal_version->customer_name, "HIMX", 5);
	formal_version->customer_version = 1;
	return 0;
}

int8_t app_sys_info_get_tx_protocol(INFO_TX_PROTOCOL *tx_protocol)
{
	if (tx_protocol == NULL)
		return -1;
	tx_protocol->intf_type = TX_IF_SPI_S;
	tx_protocol->speed = 10000000;
	tx_protocol->data_types = data_types;
	return 0;
}

int8_t app_sys_info_get_raw_setting(INFO_RAW_SETTING *raw_setting)
{
	if (raw_setting == NULL)
		return -1;
	raw_setting->format = RAW_YUV400;
	raw_setting->width = 640;
	raw_setting->height = 480;
	return 0;
}

void app_main()
{
	app_init();

	switch (useCase)
	{
#ifdef EVT_MAIN_ENABLE
		case EVT_MAIN:
			scenarioEvtCapturePalmFace();
			break;
#endif
#if 0 /* EVT_CAPTURE demo compiled out; useCase is EVT_MAIN */
		case EVT_CAPTURE:
			senarioEvtCapture();
			break;
#endif
		default:
			xprintf("Not support scenario useCase=%d\r\n", (int)useCase);
	}

}
