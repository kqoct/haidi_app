#include "app_cs_cateye.h"
#include "app_cs_wifi_cmd.h"
#include "app_api.h"
#include "app_i2c_cmd.h"
#include "app_pmu.h"
#include "HxHalDp.h"
#include "HxHalSensor.h"
#include "WE2_core.h"
#include "hx_drv_CIS_common.h"
#include "hx_drv_gpio.h"
#include "xprintf.h"
#include <stdbool.h>

/* app_main.c: AE-based day/night (WE1 uses night_mode_flag for md_opt). */
bool isNightScene(void);

/* SEN_FAE, motion-detect INT pin (arming deferred to vendor API) */
#define MD_WAKE_UP_PIN HX_GPIO_6
/* SEN_CSW0, radar after the mux */
#define RADAR_WAKE_UP_PIN HX_GPIO_8
/* PB11 HOST_INT, WiFi */
#define WIFI_WAKE_UP_PIN HX_GPIO_2
/* SEN_INT, lock board */
#define LOCK_WAKE_UP_PIN HX_GPIO_10
/*
 * PB6 / GPIO0 = INT_RADAR_MUX_SEL:
 *   HIGH → radar to WE2 (SEN_CSW0 + diode into PA0); needed for CS cateye
 *   LOW  → radar to WiFi (normal snapshot / WE2 shutdown)
 * Keep HIGH across sleep1 so radar can wake via PA0.
 */
#define RADAR_MUX_SEL_PIN HX_GPIO_0

#define HM0360_CIS_I2C_ID 0x25
/* Human / MD quiet window (ms); CapPic + outer loop share this. */
#define BD_DETECTED_DELAY_TIME_BD 3000
#define BD_DETECTED_MAX_TIME 300000

static void wifi_wake_pin_release(void)
{
	app_gpio_set_value(WIFI_WAKE_UP_PIN, HX_GPIO_LOW);
	app_gpio_set_mode(WIFI_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
}

static void app_cs_radar_mux_to_we2(void)
{
	app_gpio_set_mode(RADAR_MUX_SEL_PIN, HX_GPIO_OUTPUT, HX_GPIO_HIGH);
	app_gpio_set_value(RADAR_MUX_SEL_PIN, HX_GPIO_HIGH);
}

/*
 * Awake (WE1-aligned): no PA0 IRQ.
 *   MD    -> 0x2064 bit3 (+ clear 0x2065=0x08 if set)
 *   radar -> GPIO8 level
 *   lock  -> GPIO10 level
 *   WiFi  -> wake classify only; later HOST_INT is WE2-driven SPI notify
 * Sleep: PA0 still PMU wake (OR of MD|radar|HOST_INT).
 */
static uint32_t g_bd_remain_ms;
static uint32_t g_bd_deadline_ms;
static uint8_t g_cap_lock_preempt;

static void bd_refresh_3s(void)
{
	g_bd_deadline_ms = app_timer_get_current_time_ms() + BD_DETECTED_DELAY_TIME_BD;
}

static uint8_t bd_window_live(void)
{
	if (g_bd_deadline_ms == 0)
		return 0;
	if (app_timer_get_current_time_ms() < g_bd_deadline_ms)
		return 1;
	g_bd_deadline_ms = 0;
	return 0;
}

static uint8_t radar_pin_active(void)
{
	uint8_t radar = 0;

	app_gpio_get_value(RADAR_WAKE_UP_PIN, &radar);
	return radar ? 1u : 0u;
}

/* WE1 CapPic / ContinueTransPic: 0x2064 (clears if set) OR radar level. */
static uint8_t md_or_radar_activity(void)
{
	if (hm0360_md_int_clear())
		return 1;
	return radar_pin_active();
}

/*
 * WE1 hm0360_md_opt: enable/disable MD engine bit0 on ROI regs so 0x2064
 * can latch during STREAM (context A). Without this, CapPic never refreshes
 * 3s → false leave → drain → sleep → PA0 wake loop while person still moves.
 */
void hm0360_md_opt(unsigned char state)
{
	uint8_t value_2080 = 0;
	uint8_t value_354b = 0;
	uint8_t value_35a5 = 0;

	if ((sensor_md_enable == 0) && (state != 0))
		return;

	hx_drv_cis_set_slaveID(HM0360_CIS_I2C_ID);
	(void)hx_drv_cis_get_reg(0x2080, &value_2080);
	(void)hx_drv_cis_get_reg(0x354b, &value_354b);
	(void)hx_drv_cis_get_reg(0x35a5, &value_35a5);

	if (state)
	{
		value_2080 |= (1u << 0);
		value_354b |= (1u << 0);
		value_35a5 |= (1u << 0);
	}
	else
	{
		value_2080 &= (uint8_t)~(1u << 0);
		value_354b &= (uint8_t)~(1u << 0);
		value_35a5 &= (uint8_t)~(1u << 0);
	}

	(void)hx_drv_cis_set_reg(0x2080, value_2080, 1);
	(void)hx_drv_cis_set_reg(0x354b, value_354b, 1);
	(void)hx_drv_cis_set_reg(0x35a5, value_35a5, 1);
	xprintf("[SNAP] md_opt=%u 2080=0x%02x 354b=0x%02x 35a5=0x%02x\r\n",
		state, value_2080, value_354b, value_35a5);
}

/*
 * WE1 style: always write 0x2065=0x08 (level INT stays until clear).
 * Return 1 if 0x2064 bit3 was set before clear.
 */
uint8_t hm0360_md_int_clear(void)
{
	uint8_t sensor_get = 0;
	uint8_t st_after = 0;
	uint8_t md_pin = 0;
	uint8_t was = 0;

	hx_drv_cis_set_slaveID(HM0360_CIS_I2C_ID);
	if (hx_drv_cis_get_reg(0x2064, &sensor_get) == 0)
		was = (uint8_t)((sensor_get >> 3) & 1);

	(void)hx_drv_cis_set_reg(0x2065, 0x08, 1);
	(void)hx_drv_cis_get_reg(0x2064, &st_after);
	app_gpio_set_mode(MD_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_get_value(MD_WAKE_UP_PIN, &md_pin);
//	xprintf("[SNAP] md_clr 2064:0x%02x->0x%02x pin=%u was=%u\r\n",
//		sensor_get, st_after, md_pin, was);
	return was;
}

int wakeup_condition_flag;

static uint8_t first_human_presence_flag;
static uint32_t human_presence_start;

void human_presence_detect(void)
{
	uint32_t human_presence_diff;

	if (first_human_presence_flag == false)
	{
		human_presence_start = app_timer_get_current_time_ms();
		first_human_presence_flag = true;
	}
	else
	{
		human_presence_diff = app_timer_get_current_time_ms();
		if (human_presence_diff - human_presence_start > (human_stay_time * 1000))
		{
			first_human_presence_flag = false;
			wake_up_wifi_event |= WAKE_UP_WIFI_EVENT_TYPE_HUMAN;
			xprintf("[SNAP] human stay %u s\r\n", human_stay_time);
		}
	}
}

void app_enter_shutdown(void)
{
	AppCfgCustGpio_t gpio_cfg;

#ifdef EVT_CAPTURE_ENABLE
	/* Next power-on must wait for WiFi I2C again. */
	wifi_cfg_seen = 0;
#endif

	app_gpio_set_mode(WIFI_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	/* WE2 off: give radar back to WiFi (WE1 PGPIO8=0). */
	app_gpio_set_mode(RADAR_MUX_SEL_PIN, HX_GPIO_OUTPUT, HX_GPIO_LOW);
	app_gpio_set_value(RADAR_MUX_SEL_PIN, HX_GPIO_LOW);

	gpio_cfg.act_wakeupCPU_pin_cnt = 1;
	gpio_cfg.wakeupCPU_int_pin[0] = HX_AON_GPIO_0;
	app_pmu_enter_shutdown(gpio_cfg);
}

void wakeup_condition(void)
{
	uint8_t md = 0;
	uint8_t radar = 0;
	uint8_t wifi = 0;
	uint8_t lock = 0;
	uint8_t pa0 = 0;

	app_cs_radar_mux_to_we2();
	app_gpio_set_mode(MD_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(RADAR_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(WIFI_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(LOCK_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(HX_AON_GPIO_0, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_get_value(MD_WAKE_UP_PIN, &md);
	app_gpio_get_value(RADAR_WAKE_UP_PIN, &radar);
	app_gpio_get_value(WIFI_WAKE_UP_PIN, &wifi);
	app_gpio_get_value(LOCK_WAKE_UP_PIN, &lock);
	app_gpio_get_value(HX_AON_GPIO_0, &pa0);

	if (md && wifi && radar)
		wakeup_condition_flag = -1;
	else if (md)
		wakeup_condition_flag = 1;
	else if (radar)
		wakeup_condition_flag = 3;
	else if (wifi)
		wakeup_condition_flag = 2;
	else
		wakeup_condition_flag = 0;

	xprintf("[SNAP] wake md=%u radar=%u wifi=%u lock=%u pa0=%u flag=%d\r\n",
		md, radar, wifi, lock, pa0, wakeup_condition_flag);
}

#if 0 /* reference snapshot loop, not used by the product path */
void scenarioWifiSnapshot(void)
{
	uint32_t raw_img_addr = 0, img_w = 0, img_h = 0, jpg_addr = 0, jpg_size = 0;
	uint32_t wait_count;

	xprintf("[SNAP] enter\r\n");
	wakeup_condition();
	app_gpio_set_mode(HX_GPIO_2, HX_GPIO_OUTPUT, HX_GPIO_LOW);

	if (HxHalSensorActive(SENSOR_TYPE_HM0360) != API_SUCC)
		xprintf("[SNAP] sensor active fail\r\n");
	if (HxHalDpActivePath() != API_SUCC)
		xprintf("[SNAP] dp active fail\r\n");
	else
		xprintf("[SNAP] hm0360 ready\r\n");

	while (1)
	{
		uint8_t md = 0;

		app_i2c_cmd_polling(USE_DW_IIC_SLV_0);
		app_gpio_get_value(MD_WAKE_UP_PIN, &md);
		if (md)
			human_presence_detect();
		if (!capture_flag)
			continue;

		capture_flag = 0;
		xprintf("[SNAP] capture\r\n");

		/* IR only with lock board powered (SEN_INT). */
		HxHalSensorSetStrobe(app_cs_lock_active() ? true : false);
		HxHalDpCaptureFrame();
		HxHalDpGetFrame(&raw_img_addr, &img_w, &img_h, &jpg_addr, &jpg_size);
		HxHalSensorSetStrobe(false);

		if (jpg_addr == 0 || jpg_size == 0)
		{
			xprintf("[SNAP] jpg empty\r\n");
			continue;
		}

		xprintf("[SNAP] jpg addr=0x%x size=%u\r\n", jpg_addr, jpg_size);
		app_wifi_cap_set_picture(1, (int32_t)jpg_size);
		app_gpio_set_mode(HX_GPIO_2, HX_GPIO_OUTPUT, HX_GPIO_HIGH);
		xprintf("[SNAP] gpio2 high\r\n");

		wait_count = 0;
		while (wifi_spi_state != WIFI_SPI_STATE_READY &&
		       wifi_spi_state != WIFI_SPI_NO_MEMORY)
		{
			app_i2c_cmd_polling(USE_DW_IIC_SLV_0);
			if (wait_count++ >= 3000)
				break;
			board_delay_ms(1);
		}

		xprintf("[SNAP] spi state=0x%02x wait=%u\r\n", wifi_spi_state, wait_count);
		wifi_wake_pin_release();

		if (wifi_spi_state == WIFI_SPI_STATE_READY)
		{
			xprintf("[SNAP] spi write\r\n");
			app_spi_write(jpg_addr, jpg_size, DATA_TYPE_JPG);
		}
		else
		{
			xprintf("[SNAP] spi skip\r\n");
		}

		app_wifi_spi_state_clear();
	}
}
#endif

#ifdef EVT_CAPTURE_ENABLE
#define WIFI_SPI_SEND_IMG_PERCENT 70
#define WIFI_SPI_STATE_WAIT_MS 1000	/* WE1-style: hold HOST_INT high until READY/timeout */
#define WIFI_SPI_RETRY_COOLDOWN_MS 100
#define WIFI_CONTINUE_WAIT_MS 200
#define WIFI_SPI_NO_MEMORY_RETRY 100

uint8_t first_boot = 0;

uint8_t app_cs_lock_active(void)
{
	uint8_t lock = 0;

	app_gpio_set_mode(LOCK_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_get_value(LOCK_WAKE_UP_PIN, &lock);
	//return lock ? 1 : 0;
	return 1;
}

uint32_t app_cs_bd_remain_get(void)
{
	return g_bd_remain_ms;
}

void app_cs_bd_remain_clear(void)
{
	g_bd_remain_ms = 0;
	g_bd_deadline_ms = 0;
}

static void cap_freeze_bd_remain(uint32_t start_bd_ms, uint32_t bd_delay_ms)
{
	uint32_t now = app_timer_get_current_time_ms();
	uint32_t end = start_bd_ms + bd_delay_ms;

	if (end > now)
	{
		g_bd_remain_ms = end - now;
		g_bd_deadline_ms = end;
	}
	else
	{
		g_bd_remain_ms = 0;
		g_bd_deadline_ms = 0;
	}
	xprintf("[SNAP] lock preempt freeze bd_remain=%u\r\n", g_bd_remain_ms);
}

uint8_t app_cs_md_radar_busy(void)
{
	app_gpio_set_mode(RADAR_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	if (md_or_radar_activity())
	{
		bd_refresh_3s();
		return 1;
	}
	if (g_bd_remain_ms > 0)
		return 1;
	return bd_window_live();
}

app_cs_wake_src_t app_cs_wake_classify(uint32_t wakeup_event)
{
	app_cs_wake_src_t w = {0};

	app_cs_radar_mux_to_we2();
	app_gpio_set_mode(MD_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(RADAR_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(WIFI_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(LOCK_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(HX_AON_GPIO_0, HX_GPIO_INPUT, HX_GPIO_LOW);

	app_gpio_get_value(MD_WAKE_UP_PIN, &w.md_pin);
	app_gpio_get_value(RADAR_WAKE_UP_PIN, &w.radar);
	app_gpio_get_value(WIFI_WAKE_UP_PIN, &w.wifi);
	app_gpio_get_value(LOCK_WAKE_UP_PIN, &w.lock);
	app_gpio_get_value(HX_AON_GPIO_0, &w.pa0);

	if (w.lock)
		w.bits |= APP_CS_WAKE_LOCK;
	if (w.md_pin)
		w.bits |= APP_CS_WAKE_MD;
	if (w.radar)
		w.bits |= APP_CS_WAKE_RADAR;
	if (w.wifi)
		w.bits |= APP_CS_WAKE_WIFI;

	/*
	 * Sense pins already low but PA0 woke us: short poll for lingering
	 * HOST_INT / I2C; else treat as MD (cannot distinguish radar/MD by IO).
	 */
	if (w.bits == 0 && (wakeup_event & 0x10))
	{
		uint32_t poll = 0;
		uint8_t wifi_pin = 0;

		wifi_wake_up_event = 0;
		while (poll++ < 50)
		{
			app_i2c_cmd_polling(USE_DW_IIC_SLV_0);
			app_gpio_get_value(WIFI_WAKE_UP_PIN, &wifi_pin);
			if (wifi_pin || wifi_wake_up_event)
				break;
			board_delay_ms(1);
		}
		if (wifi_pin || wifi_wake_up_event)
		{
			w.wifi = 1;
			w.bits |= APP_CS_WAKE_WIFI;
			xprintf("[SNAP] PA0 ambiguous -> WIFI pin=%u ev=0x%02x\r\n",
				wifi_pin, wifi_wake_up_event);
		}
		else
		{
			w.bits |= APP_CS_WAKE_MD;
			xprintf("[SNAP] PA0 ambiguous -> MD\r\n");
		}
	}
	else if (w.bits == 0)
	{
		/* No IO explanation — default MD so CapPic can clear latch. */
		w.bits |= APP_CS_WAKE_MD;
		xprintf("[SNAP] no sense-pin -> MD default\r\n");
	}

	/* Keep legacy single flag for old logs / demos. */
	if ((w.bits & APP_CS_WAKE_MD) && (w.bits & APP_CS_WAKE_WIFI) &&
	    (w.bits & APP_CS_WAKE_RADAR))
		wakeup_condition_flag = -1;
	else if (w.bits & APP_CS_WAKE_MD)
		wakeup_condition_flag = 1;
	else if (w.bits & APP_CS_WAKE_RADAR)
		wakeup_condition_flag = 3;
	else if (w.bits & APP_CS_WAKE_WIFI)
		wakeup_condition_flag = 2;
	else if (w.bits & APP_CS_WAKE_LOCK)
		wakeup_condition_flag = 0;
	else
		wakeup_condition_flag = 1;

	xprintf("[SNAP] wake bits=0x%02x md=%u radar=%u wifi=%u lock=%u pa0=%u flag=%d\r\n",
		w.bits, w.md_pin, w.radar, w.wifi, w.lock, w.pa0,
		wakeup_condition_flag);
	return w;
}

void app_cs_pa0_wake_irq_disable(void)
{
	app_gpio_set_mode(HX_AON_GPIO_0, HX_GPIO_INPUT, HX_GPIO_LOW);
	hx_drv_gpio_set_int_enable(AON_GPIO0, 0);
	hx_drv_gpio_clr_int_status(AON_GPIO0);
	xprintf("[SNAP] PA0 CPU IRQ off\r\n");
}

void app_cs_pa0_wake_arm_for_sleep(AppCfgCustGpio_t *gpio_cfg)
{
	uint8_t pa0 = 1;
	uint8_t gpio2 = 1;
	uint8_t md = 1;
	int i;

	if (gpio_cfg == NULL)
		return;

	/* Board OR: clear MD latch then wait PA0/MD low (do not PD while high). */
	app_cs_radar_mux_to_we2();
	(void)hm0360_md_int_clear();

	/* GPIO2=HOST_INT must be input before PD; else fights WiFi pulse / PA0 OR */
	app_gpio_set_mode(WIFI_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(HX_AON_GPIO_0, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(MD_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	for (i = 0; i < 50; i++)
	{
		app_gpio_get_value(HX_AON_GPIO_0, &pa0);
		app_gpio_get_value(WIFI_WAKE_UP_PIN, &gpio2);
		app_gpio_get_value(MD_WAKE_UP_PIN, &md);
		if (!pa0 && !md)
			break;
		if (md || (pa0 && !gpio2))
			(void)hm0360_md_int_clear();
		if ((i % 10) == 0)
			xprintf("[SNAP] wait PA0 low i=%d pa0=%u gpio2=%u md=%u\r\n",
				i, pa0, gpio2, md);
		board_delay_ms(10);
	}
	app_gpio_get_value(HX_AON_GPIO_0, &pa0);
	app_gpio_get_value(WIFI_WAKE_UP_PIN, &gpio2);
	app_gpio_get_value(MD_WAKE_UP_PIN, &md);
	if (pa0)
		xprintf("[SNAP] PA0 still high before sleep arm\r\n");

	hx_drv_gpio_clr_int_status(AON_GPIO0);
	/* PD wake uses PMU pad unmask via gpio_cfg, not CPU GPIO IRQ */
	hx_drv_gpio_set_int_enable(AON_GPIO0, 0);

	gpio_cfg->act_wakeupCPU_pin_cnt = 0;
	gpio_cfg->wakeupCPU_int_pin[gpio_cfg->act_wakeupCPU_pin_cnt] = HX_AON_GPIO_0;
	gpio_cfg->act_wakeupCPU_pin_cnt += 1;
	xprintf("[SNAP] PA0 wake armed for sleep pa0=%u gpio2=%u md=%u (0=low)\r\n",
		pa0, gpio2, md);
}

/* WE2: BSS cleared each warm boot; keep pool stats in HSC like HxHalDp. */
#define SNAP_SRAM_DATA __attribute__((section(".cm55m_sram_data"), aligned(4)))

/* Survives sleep1. Cold boot must clear: retention RAM is undefined. */
SNAP_SRAM_DATA uint8_t wifi_cfg_seen;
SNAP_SRAM_DATA uint8_t img_count;
SNAP_SRAM_DATA uint32_t available_mem;
SNAP_SRAM_DATA uint32_t usage_mem;
SNAP_SRAM_DATA bool jpg_store_limit_flag;
SNAP_SRAM_DATA uint8_t wifi_spi_trans_flag;
SNAP_SRAM_DATA uint8_t pool_ready;
/* Parallel to pool frames: 1=static(120s timer), 0=MD/dynamic — drives WiFi OSD. */
#define JPG_TYPE_FIFO_MAX 32
SNAP_SRAM_DATA uint8_t jpg_type_fifo[JPG_TYPE_FIFO_MAX];
SNAP_SRAM_DATA uint8_t jpg_type_wr;
SNAP_SRAM_DATA uint8_t jpg_type_rd;
SNAP_SRAM_DATA uint8_t jpg_type_cnt;
int usage_percentage;

static void jpg_type_reset(void)
{
	jpg_type_wr = 0;
	jpg_type_rd = 0;
	jpg_type_cnt = 0;
}

static void jpg_type_push(uint8_t is_static)
{
	if (jpg_type_cnt >= JPG_TYPE_FIFO_MAX)
		return;
	jpg_type_fifo[jpg_type_wr] = is_static ? 1 : 0;
	jpg_type_wr = (uint8_t)((jpg_type_wr + 1) % JPG_TYPE_FIFO_MAX);
	jpg_type_cnt++;
}

static uint8_t jpg_type_peek(void)
{
	if (jpg_type_cnt == 0)
		return 0; /* default dynamic if desynced */
	return jpg_type_fifo[jpg_type_rd];
}

static void jpg_type_pop(void)
{
	if (jpg_type_cnt == 0)
		return;
	jpg_type_rd = (uint8_t)((jpg_type_rd + 1) % JPG_TYPE_FIFO_MAX);
	jpg_type_cnt--;
}

void print_percentage(void)
{
	if (available_mem == 0)
		usage_percentage = 0;
	else
		usage_percentage = (int)((usage_mem * 100U) / available_mem);

	/*
	 * Do not use usage_percentage==0 to end SPI drain: one leftover JPG is
	 * often <1% of the pool and truncates to 0, stranding left=1.
	 * Clear flag only when the pool is truly empty.
	 */
	if ((0 == img_count) && (0 == usage_mem) && (1 == wifi_spi_trans_flag))
		wifi_spi_trans_flag = 0;
	if ((0 == img_count) && (0 == usage_mem))
		jpg_type_reset();
}

/*
 * WE1 check_img_full(continue_flag, iTransCapTogther):
 * - iTransCapTogther==0: set TRANS_CAP_TOG so WiFi, after cloud frees the
 *   single SPI buffer, pulses HOST_INT + CONTINUE for the next frame.
 * - ContinueTransPic uses iTransCapTogther==1 (no TOG bit).
 */
static int check_img_full(unsigned char continue_flag, int iTransCapTogther)
{
	uint32_t jpg_addr_store = 0;
	uint32_t jpg_size_store = 0;
	uint32_t wait_count;
	int32_t ret;
	uint8_t sent = 0;

	wake_up_wifi_event &= ~WAKE_UP_WIFI_TRANS_CAP_TOG_FLAG;
	print_percentage();

	if (img_count &&
	    (jpg_store_limit_flag || continue_flag ||
	     usage_percentage >= WIFI_SPI_SEND_IMG_PERCENT))
	{
		wake_up_wifi_event |= WAKE_UP_WIFI_EVENT_TYPE_CONTINUE;
		/* WE1: FLAG only if head frame is static (jpg_type_flag). */
		if (jpg_type_peek())
			wake_up_wifi_event |= WAKE_UP_WIFI_EVENT_TYPE_FLAG;
		else
			wake_up_wifi_event &= ~WAKE_UP_WIFI_EVENT_TYPE_FLAG;
	}
	else
	{
		wake_up_wifi_event &= ~WAKE_UP_WIFI_EVENT_TYPE_CONTINUE;
		wake_up_wifi_event &= ~WAKE_UP_WIFI_EVENT_TYPE_FLAG;
	}

	if (!(wake_up_wifi_event &
	      (WAKE_UP_WIFI_EVENT_TYPE_HUMAN | WAKE_UP_WIFI_EVENT_TYPE_CONTINUE)))
		return 0;
	if (!app_sram_pool_peek_data(&jpg_addr_store, &jpg_size_store))
		return 0;

	wifi_spi_state = 0;
	wifi_wake_up_event = 0;
	/* 边传：告诉 WiFi 传完一张后 HOST_INT 再拉醒续传 */
	if (iTransCapTogther == 0)
		wake_up_wifi_event |= WAKE_UP_WIFI_TRANS_CAP_TOG_FLAG;

	app_wifi_cap_set_picture((int32_t)img_count, (int32_t)usage_mem);
	/* Keep FLAG from head-frame type only (do not force static). */
	if (jpg_type_peek())
		wake_up_wifi_event |= WAKE_UP_WIFI_EVENT_TYPE_FLAG;
	else
		wake_up_wifi_event &= ~WAKE_UP_WIFI_EVENT_TYPE_FLAG;
	if (iTransCapTogther == 0)
		wake_up_wifi_event |= WAKE_UP_WIFI_TRANS_CAP_TOG_FLAG;

	/* Let I2C slave settle before HOST_INT edge */
	for (wait_count = 0; wait_count < 5; wait_count++)
	{
		app_i2c_cmd_polling(USE_DW_IIC_SLV_0);
		board_delay_ms(1);
	}
	xprintf("[SNAP] pre-gpio2 wake=0x%02x num=%u len=%u pct=%d tog=%u\r\n",
		wake_up_wifi_event, img_count, usage_mem, usage_percentage,
		(wake_up_wifi_event & WAKE_UP_WIFI_TRANS_CAP_TOG_FLAG) ? 1 : 0);

	/* WE1: hold OUTPUT high while waiting READY (same pin as SPI handshake). */
	app_gpio_set_mode(WIFI_WAKE_UP_PIN, HX_GPIO_OUTPUT, HX_GPIO_HIGH);
	xprintf("[SNAP] gpio2 high\r\n");

	/* WE1: break when WiFi cleared event, or CONTINUE+spi_state, or NO_MEMORY */
	wait_count = 0;
	while (1)
	{
		app_i2c_cmd_polling(USE_DW_IIC_SLV_0);
		if ((wake_up_wifi_event == 0) ||
		    ((wake_up_wifi_event & WAKE_UP_WIFI_EVENT_TYPE_CONTINUE) &&
		     wifi_spi_state) ||
		    (wifi_spi_state == WIFI_SPI_NO_MEMORY))
			break;
		if (wait_count++ >= WIFI_SPI_STATE_WAIT_MS)
		{
			xprintf("[SNAP] wait spi state timeout\r\n");
			break;
		}
		board_delay_ms(1);
	}

	xprintf("[SNAP] spi state=0x%02x wake_ev=0x%02x wait=%u\r\n",
		wifi_spi_state, wake_up_wifi_event, wait_count);

	/* WE1: drop then INPUT before app_spi_write; write path skips HOST_INT. */
	app_gpio_set_value(WIFI_WAKE_UP_PIN, HX_GPIO_LOW);
	app_gpio_set_mode(WIFI_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);

	if (wifi_spi_state == WIFI_SPI_STATE_READY)
	{
		ret = app_spi_write(jpg_addr_store, jpg_size_store, DATA_TYPE_JPG);
		if (ret == 0)
		{
			/* Idle: INPUT so WiFi can pulse HOST_INT (TOG) */
			wifi_wake_pin_release();

			app_sram_pool_drop_data();
			jpg_type_pop();
			if (usage_mem >= jpg_size_store)
				usage_mem -= jpg_size_store;
			else
				usage_mem = 0;
			if (img_count > 0)
				img_count--;
			/* WE1: free space after send so CapPic can store again */
			jpg_store_limit_flag = false;
			wifi_spi_trans_flag = 1;
			sent = 1;
			xprintf("[SNAP] spi write size=%u left=%u\r\n", jpg_size_store, img_count);

			wait_count = 0;
			while (wifi_wake_up_event != WIFI_WAKE_UP_EVENT_CONTINUE_UPLOAD)
			{
				app_i2c_cmd_polling(USE_DW_IIC_SLV_0);
				if (wait_count++ >= WIFI_CONTINUE_WAIT_MS)
				{
					xprintf("[SNAP] wait continue timeout\r\n");
					break;
				}
				board_delay_ms(1);
			}
			if (wifi_wake_up_event == WIFI_WAKE_UP_EVENT_CONTINUE_UPLOAD)
			{
				xprintf("[SNAP] got CONTINUE after spi wait=%u\r\n", wait_count);
				wifi_wake_up_event = 0;
			}
			else
			{
				xprintf("[SNAP] no CONTINUE after spi wait=%u\r\n", wait_count);
			}
		}
		else
		{
			xprintf("[SNAP] spi write fail %d\r\n", (int)ret);
		}
	}
	else if (wifi_spi_state == WIFI_SPI_NO_MEMORY)
	{
		xprintf("[SNAP] spi no memory\r\n");
		board_delay_ms(50);
		return WIFI_SPI_NO_MEMORY;
	}
	else
	{
		xprintf("[SNAP] spi skip, cooldown %dms\r\n",
			WIFI_SPI_RETRY_COOLDOWN_MS);
		board_delay_ms(WIFI_SPI_RETRY_COOLDOWN_MS);
	}

	if (img_count == 0)
	{
		usage_mem = 0;
		jpg_store_limit_flag = false;
		wifi_spi_trans_flag = 0;
		jpg_type_reset();
		app_sram_pool_rewind_if_empty();
	}
	print_percentage();
	xprintf("[SNAP] after img_count=%u\r\n", img_count);

	if (sent)
		return WIFI_SPI_STATE_READY;
	if (wifi_spi_state == WIFI_SPI_STATE_READY)
		return -1;
	return (int)wifi_spi_state;
}

/* is_static: 1 = WiFi 120s timer frame (OSD +1s); 0 = MD/dynamic (OSD ~8fps). */
static void store_one_jpg(uint8_t is_static)
{
	uint32_t raw_img_addr;
	uint32_t img_width;
	uint32_t img_height;
	uint32_t jpg_addr;
	uint32_t jpg_size;

	if (jpg_store_limit_flag)
		return;

	/* Day: SWISP AWB + YUV420; night: strobe + YUV400 (same as 1209 EVT). */
	getAWBJpegFrame(&raw_img_addr, &img_width, &img_height, &jpg_addr, &jpg_size);

	if (jpg_addr == 0 || jpg_size == 0)
		return;

	hx_InvalidateDCache_by_Addr((void *)jpg_addr, (int32_t)jpg_size);
	if (!app_sram_pool_can_write(jpg_size))
	{
		jpg_store_limit_flag = true;
		xprintf("[SNAP] store full num=%u\r\n", img_count);
		return;
	}

	app_sram_pool_write_data(jpg_addr, jpg_size);
	jpg_type_push(is_static);
	img_count++;
	usage_mem += jpg_size;
	print_percentage();
	xprintf("[SNAP] store num=%u size=%u usage=%u pct=%d sta=%u\r\n",
		img_count, jpg_size, usage_mem, usage_percentage, is_static ? 1 : 0);
}

/* WE1 HX6537_ContinueTransPic: send 1 -> wait -> MD latch; MD aborts drain */
static void continue_trans_pic(uint8_t *md_detected)
{
	int iCount = 0;
	int ret;

	xprintf("[SNAP] continue_trans enter tf=%u pct=%d left=%u\r\n",
		wifi_spi_trans_flag, usage_percentage, img_count);

	/* Drain by frame count, not percentage (pct can be 0 with left>=1). */
	while ((1 == wifi_spi_trans_flag) && (0 != img_count))
	{
		if (app_cs_lock_active() || g_cap_lock_preempt)
		{
			xprintf("[SNAP] trans lock -> preempt\r\n");
			g_cap_lock_preempt = 1;
			*md_detected = 0;
			return;
		}
		ret = check_img_full(1, 1);
		/* WE1: ~100ms after send before reading 0x2064 / radar */
		board_delay_ms(100);
		if (g_cap_lock_preempt)
		{
			*md_detected = 0;
			return;
		}
		if (md_or_radar_activity())
		{
			xprintf("[SNAP] trans 2064/radar -> recap\r\n");
			*md_detected = 1;
			return;
		}
		if (ret == WIFI_SPI_NO_MEMORY)
		{
			iCount++;
			if (iCount > WIFI_SPI_NO_MEMORY_RETRY)
				break;
		}
		else if (ret == WIFI_SPI_STATE_READY)
		{
			iCount = 0;
		}
	}
}

/*
 * WE1 MD path:
 *   while (md) {
 *     CapPic: store1 -> MD latch refresh 3s -> maybe send1 (>=70%) -> ...
 *             until 3s quiet or 5min
 *     ContinueTransPic: send1 -> MD latch; MD -> outer restart CapPic
 *   }
 * WiFi single-buffer: stay awake, check_img_full(...,1) no TOG mid-drain.
 */
int HX6537_ContinueCapPic(void)
{
	uint8_t md_detected = 1;
	uint32_t seed_bd = g_bd_remain_ms;

	g_bd_remain_ms = 0;
	g_cap_lock_preempt = 0;

	/*
	 * Sense pins as INPUT for level poll (WE1 style). No PA0/lock CPU IRQ.
	 * MD=0x2064, radar=GPIO8, lock=GPIO10; WiFi GPIO2 ignored for activity.
	 */
	app_gpio_set_mode(WIFI_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(RADAR_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(LOCK_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_gpio_set_mode(MD_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	/* Awake: no PA0 CPU IRQ (sleep still arms PA0 via PMU). */
	app_cs_pa0_wake_irq_disable();
	hx_drv_gpio_set_int_enable(GPIO10, 0);
	hx_drv_gpio_clr_int_status(GPIO10);
	xprintf("[SNAP] continue cap start left=%u seed_bd=%u\r\n",
		img_count, seed_bd);

	while (md_detected)
	{
		uint32_t wake_up_time = app_timer_get_current_time_ms();
		uint32_t start_bd_detected_time = wake_up_time;
		uint32_t bd_detected_time_dalay =
			seed_bd ? seed_bd : BD_DETECTED_DELAY_TIME_BD;

		seed_bd = 0; /* only first session uses frozen remain */

		/* WE1: night md_opt(0), day md_opt(1). */
		if (isNightScene())
			hm0360_md_opt(0);
		else
			hm0360_md_opt(1);
		/* Drop wake-time level latch so CapPic 3s can see quiet again. */
		(void)hm0360_md_int_clear();

		xprintf("[SNAP] cap session start bd=%u\r\n", bd_detected_time_dalay);

		while (1)
		{
			uint8_t bd = 0;
			uint8_t continue_flag = 0;
			uint32_t now;

			/* Lock board: yield CapPic so outer loop runs face first. */
			if (app_cs_lock_active())
			{
				cap_freeze_bd_remain(start_bd_detected_time,
						     bd_detected_time_dalay);
				g_cap_lock_preempt = 1;
				md_detected = 0;
				break;
			}

			wake_up_wifi_event &= ~WAKE_UP_WIFI_EVENT_TYPE_CONTINUE;
			app_i2c_cmd_polling(USE_DW_IIC_SLV_0);

			/*
			 * WE1 ContinueCapPic: each loop still captures unless pool full
			 * (jpg_store_limit). Capture time (~frame) is part of the pace;
			 * do not skip store just because SPI drain started.
			 */
			print_percentage();
			if (!jpg_store_limit_flag)
				store_one_jpg(0); /* MD/dynamic */

			if (g_cap_lock_preempt || app_cs_lock_active())
			{
				cap_freeze_bd_remain(start_bd_detected_time,
						     bd_detected_time_dalay);
				g_cap_lock_preempt = 1;
				md_detected = 0;
				break;
			}

			/*
			 * WE1: after frame, read 0x2064 bit3 (clear if set) or radar.
			 * That is the only CapPic write of 0x2065=0x08 for activity.
			 */
			bd = md_or_radar_activity();
			if (bd)
			{
				start_bd_detected_time = app_timer_get_current_time_ms();
				bd_detected_time_dalay = BD_DETECTED_DELAY_TIME_BD;
				bd_refresh_3s();
				xprintf("[SNAP] md refresh 3s (2064/radar)\r\n");
			}
			else if (start_bd_detected_time + bd_detected_time_dalay <=
				 app_timer_get_current_time_ms())
			{
				first_human_presence_flag = false;
				wake_up_wifi_event &= ~WAKE_UP_WIFI_EVENT_TYPE_HUMAN;
			}

			wake_up_wifi_event &= ~WAKE_UP_WIFI_EVENT_TYPE_CONTINUE;
			app_i2c_cmd_polling(USE_DW_IIC_SLV_0);

			/* WE1: CONTINUE_UPLOAD || >=70%; also keep send if already draining */
			continue_flag = 0;
			print_percentage();
			if (wifi_wake_up_event == WIFI_WAKE_UP_EVENT_CONTINUE_UPLOAD ||
			    usage_percentage >= WIFI_SPI_SEND_IMG_PERCENT ||
			    wifi_spi_trans_flag || jpg_store_limit_flag)
				continue_flag = 1;

			(void)check_img_full(continue_flag, 1);

			if (g_cap_lock_preempt)
			{
				cap_freeze_bd_remain(start_bd_detected_time,
						     bd_detected_time_dalay);
				md_detected = 0;
				break;
			}

			/*
			 * Pace SPI like WE1 ContinueTransPic floor so single-buffer
			 * WiFi is not hammered with back-to-back READY.
			 */
			if (continue_flag || wifi_spi_trans_flag)
				board_delay_ms(100);

			now = app_timer_get_current_time_ms();
			if (start_bd_detected_time + bd_detected_time_dalay > now)
			{
				if (wake_up_time + BD_DETECTED_MAX_TIME > now)
					continue;
				xprintf("[SNAP] human 5 min, force leave\r\n");
				break;
			}

			xprintf("[SNAP] human leave(3s) img=%u\r\n", img_count);
			break;
		}

		if (g_cap_lock_preempt)
			break;

		md_detected = 0;
		/* Keep MD engine on during drain so motion can abort → recap */
		continue_trans_pic(&md_detected);
		if (g_cap_lock_preempt)
			break;
	}

	/*
	 * Do NOT md_opt(0) here: kills PA0 MD wake into ctxB sleep.
	 * One clear on CapPic exit (WE2 level + OR gate); WE1 clears mainly on detect.
	 */
	(void)hm0360_md_int_clear();
	xprintf("[SNAP] continue cap end left=%u preempt=%u remain=%u\r\n",
		img_count, g_cap_lock_preempt, g_bd_remain_ms);
	return g_cap_lock_preempt ? 1 : 0;
}

void app_cs_capture_one(uint8_t is_static)
{
	app_gpio_set_mode(RADAR_WAKE_UP_PIN, HX_GPIO_INPUT, HX_GPIO_LOW);
	app_cs_pa0_wake_irq_disable();
	if (isNightScene())
		hm0360_md_opt(0);
	else
		hm0360_md_opt(1);

	print_percentage();
	if (!jpg_store_limit_flag)
		store_one_jpg(is_static ? 1u : 0u);

	if (!is_static)
	{
		if (md_or_radar_activity())
			bd_refresh_3s();
	}
	else
		(void)hm0360_md_int_clear();

	xprintf("[SNAP] capture_one static=%u left=%u pct=%d\r\n",
		is_static ? 1 : 0, img_count, usage_percentage);
}

uint8_t app_cs_send_one(void)
{
	int ret;

	print_percentage();
	if (img_count == 0 && !wifi_spi_trans_flag)
		return 0;

	xprintf("[SNAP] send_one left=%u pct=%d cont=%u\r\n",
		img_count, usage_percentage, wifi_wake_up_event);
	/* Awake loop: one SPI frame, no TRANS_CAP_TOG (WiFi CONTINUE drives next). */
	ret = check_img_full(1, 1);
	if (wifi_wake_up_event == WIFI_WAKE_UP_EVENT_CONTINUE_UPLOAD)
		wifi_wake_up_event = 0;
	return (ret != 0) ? 1u : 0u;
}

uint8_t app_cs_need_send(void)
{
	print_percentage();
	if (wifi_wake_up_event == WIFI_WAKE_UP_EVENT_CONTINUE_UPLOAD &&
	    img_count > 0)
		return 1;
	if (wifi_spi_trans_flag && img_count)
		return 1;
	if (img_count &&
	    (jpg_store_limit_flag ||
	     usage_percentage >= WIFI_SPI_SEND_IMG_PERCENT))
		return 1;
	return 0;
}

uint8_t app_cs_need_drain(void)
{
	return app_cs_need_send();
}

void app_cs_drain_pool(void)
{
	while (app_cs_need_send())
	{
		if (!app_cs_send_one())
			break;
		if (md_or_radar_activity())
			bd_refresh_3s();
	}
}

void app_cs_wifi_wake(void)
{
	uint32_t wait_count = 0;
	uint8_t pa0 = 0, gpio2 = 0;

	app_gpio_get_value(HX_AON_GPIO_0, &pa0);
	app_gpio_get_value(WIFI_WAKE_UP_PIN, &gpio2);
	xprintf("[SNAP] wifi wake enter pa0=%u gpio2=%u ev=0x%02x left=%u\r\n",
		pa0, gpio2, wifi_wake_up_event, img_count);

	while (1)
	{
		board_delay_ms(1);
		app_i2c_cmd_polling(USE_DW_IIC_SLV_0);
		if (wifi_wake_up_event)
			break;
		if (wait_count++ > 50)
			break;
	}

	xprintf("[SNAP] wifi wake after poll ev=0x%02x wait=%u\r\n",
		wifi_wake_up_event, wait_count);

	/*
	 * WE1 static path (wifi wake):
	 * - CONTINUE_UPLOAD -> switch_enter_sleep(1) -> check_img_full(1, 0)
	 * - default -> capture_one_jpg(0) -> check_img_full(0, 0)
	 * TRANS_CAP_TOG lets WiFi, after cloud frees the 1 SPI buffer, pulse
	 * HOST_INT again for the next frame. Do NOT tight-loop continue_trans
	 * here (that fights single-buffer + OSS and caused spi no memory).
	 */
	if (wifi_wake_up_event == WIFI_WAKE_UP_EVENT_CONTINUE_UPLOAD)
	{
		xprintf("[SNAP] wifi wake CONTINUE -> check_img_full(1,0)\r\n");
		check_img_full(1, 0);
	}
	else
	{
		if (!wifi_wake_up_event)
			xprintf("[SNAP] wifi wake no I2C (HOST_INT timer) -> store one\r\n");
		else
			xprintf("[SNAP] wifi wake other ev=0x%02x -> store one\r\n",
				wifi_wake_up_event);
		store_one_jpg(1); /* WiFi HOST_INT timer = static */
		check_img_full(0, 0);
	}

	/*
	 * Static TOG path: WiFi may pulse CONTINUE right after RX. Drain a few
	 * while awake so the pulse is not lost before returning to palm loop.
	 */
	{
		uint32_t drain_wait;

		while (img_count > 0)
		{
			drain_wait = 0;
			wifi_wake_up_event = 0;
			while (drain_wait++ < 800)
			{
				app_i2c_cmd_polling(USE_DW_IIC_SLV_0);
				if (wifi_wake_up_event == WIFI_WAKE_UP_EVENT_CONTINUE_UPLOAD)
					break;
				board_delay_ms(1);
			}
			if (wifi_wake_up_event != WIFI_WAKE_UP_EVENT_CONTINUE_UPLOAD)
			{
				xprintf("[SNAP] no next CONTINUE in 800ms left=%u -> done\r\n",
					img_count);
				break;
			}
			xprintf("[SNAP] drain CONTINUE -> check_img_full(1,0) left=%u\r\n",
				img_count);
			check_img_full(1, 0);
			/* WE1 ContinueTransPic floor between frames */
			board_delay_ms(100);
		}
	}

	wifi_wake_up_event = 0;
	/* WiFi path never CapPic-cleared; drop level latch before sleep arm. */
	hm0360_md_int_clear();
	xprintf("[SNAP] wifi wake done left=%u pct=%d\r\n",
		img_count, usage_percentage);
}

void app_cs_session_prepare(uint32_t wakeup_event)
{
	uint32_t wait_count;
	uint8_t pa0 = 0, gpio2 = 0;

	app_cs_radar_mux_to_we2();
	app_gpio_get_value(HX_AON_GPIO_0, &pa0);
	app_gpio_get_value(WIFI_WAKE_UP_PIN, &gpio2);
	xprintf("[SNAP] session_prepare pa0=%u gpio2=%u first=%u pool=%u wifi_i2c=%u\r\n",
		pa0, gpio2, first_boot, pool_ready, wifi_cfg_seen);

	if (first_boot)
	{
		xprintf("[SNAP] first boot wait version\r\n");
		while (first_boot && !wifi_cfg_seen)
		{
			board_delay_ms(1);
			app_i2c_cmd_polling(USE_DW_IIC_SLV_0);
		}
		wait_count = 0;
		while (wait_count++ < 500)
		{
			board_delay_ms(1);
			app_i2c_cmd_polling(USE_DW_IIC_SLV_0);
		}
		pool_ready = 0;
		img_count = 0;
		usage_mem = 0;
		jpg_store_limit_flag = false;
		wifi_spi_trans_flag = 0;
		jpg_type_reset();
		first_boot = 0;
		xprintf("[SNAP] first boot done\r\n");
		return;
	}

	if (!pool_ready || !app_sram_pool_is_ready())
	{
		if (!app_cap_pool_init(70))
		{
			xprintf("SRAM pool init failed\n");
			return;
		}
		available_mem = app_sram_pool_can_used_size();
		img_count = 0;
		usage_mem = 0;
		jpg_store_limit_flag = false;
		jpg_type_reset();
		print_percentage();
		pool_ready = 1;
	}
	else
	{
		if (img_count == 0)
		{
			usage_mem = 0;
			jpg_store_limit_flag = false;
			jpg_type_reset();
			app_sram_pool_rewind_if_empty();
		}
		print_percentage();
		xprintf("[SNAP] pool keep num=%u usage=%u pct=%d\r\n",
			img_count, usage_mem, usage_percentage);
	}
}

/* Demo/legacy: prepare + classify + dispatch CapPic/WiFi. */
void app_cs_on_wakeup(uint32_t wakeup_event)
{
	app_cs_wake_src_t wake;
	uint8_t cold = first_boot;

	app_cs_session_prepare(wakeup_event);
	if (cold)
		return;

	wake = app_cs_wake_classify(wakeup_event);
	if (wake.bits & (APP_CS_WAKE_MD | APP_CS_WAKE_RADAR))
		HX6537_ContinueCapPic();
	else if (wake.bits & APP_CS_WAKE_WIFI)
		app_cs_wifi_wake();
}
#endif
