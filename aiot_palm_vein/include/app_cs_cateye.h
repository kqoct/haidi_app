#ifndef __APP_CS_CATEYE_H__
#define __APP_CS_CATEYE_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern int wakeup_condition_flag;

/* Wake sources may be simultaneous; WiFi pin is latched only at classify. */
#define APP_CS_WAKE_LOCK   (1u << 0)
#define APP_CS_WAKE_MD     (1u << 1)
#define APP_CS_WAKE_RADAR  (1u << 2)
#define APP_CS_WAKE_WIFI   (1u << 3)

typedef struct {
	uint8_t bits;   /* OR of APP_CS_WAKE_* */
	uint8_t lock;
	uint8_t md_pin; /* GPIO6 only meaningful at wake */
	uint8_t radar;
	uint8_t wifi;   /* HOST_INT sample at wake only */
	uint8_t pa0;
} app_cs_wake_src_t;

/* HM0360 day/night AWB JPEG (app_main.c); cateye store path must use this. */
void getAWBJpegFrame(uint32_t *raw, uint32_t *imgW, uint32_t *imgH,
		     uint32_t *jpg, uint32_t *jpgSize);

void wakeup_condition(void);
void scenarioWifiSnapshot(void);
void app_enter_shutdown(void);
void human_presence_detect(void);
/* WE1 hm0360_md_opt: stream-mode MD enable (0x2080/354b/35a5 bit0). */
void hm0360_md_opt(unsigned char state);
/* Always write 0x2065=0x08; return 1 if 0x2064 bit3 was set. */
uint8_t hm0360_md_int_clear(void);
#ifdef EVT_CAPTURE_ENABLE
#include "app_pmu.h"

/* 1 after a non-shutdown WiFi I2C (version or 0xA0). Retained across sleep1. */
extern uint8_t wifi_cfg_seen;

/* 0=normal end, 1=lock (SEN_INT) preempted mid-session */
int HX6537_ContinueCapPic(void);
/* Cold boot / pool only — does not run CapPic or WiFi static. */
void app_cs_session_prepare(uint32_t wakeup_event);
/* Sample all wake IOs once; ambiguous PA0 → MD. WiFi bit only from this call. */
app_cs_wake_src_t app_cs_wake_classify(uint32_t wakeup_event);
/* Legacy wrapper: prepare + classify + dispatch (kept for demos). */
void app_cs_on_wakeup(uint32_t wakeup_event);
/*
 * Awake: MD=0x2064, radar=GPIO8 level, lock=GPIO10 level; no PA0 IRQ.
 * Sleep: disable CPU IRQ on PA0, wait PA0 low, arm PMU PA0 wake.
 */
void app_cs_pa0_wake_irq_disable(void);
void app_cs_pa0_wake_arm_for_sleep(AppCfgCustGpio_t *gpio_cfg);
/* SEN_INT (GPIO10) level: CapPic aborts for face priority. */
uint8_t app_cs_lock_active(void);
/* Frozen 3s BD remain across lock/face; 0 => do not resume CapPic. */
uint32_t app_cs_bd_remain_get(void);
void app_cs_bd_remain_clear(void);
/* Radar IO or MD latch (clears if set) or live 3s BD window. */
uint8_t app_cs_md_radar_busy(void);
/* Store one JPEG: is_static=1 WiFi timer OSD, 0=MD/dynamic. */
void app_cs_capture_one(uint8_t is_static);
/* Notify WiFi and SPI-send at most one frame; 1 if attempted. */
uint8_t app_cs_send_one(void);
/* Over threshold / full / mid-SPI / CONTINUE — keep sending until clear. */
uint8_t app_cs_need_send(void);
/* Legacy helpers (demo / old path). */
void app_cs_wifi_wake(void);
uint8_t app_cs_need_drain(void);
void app_cs_drain_pool(void);
#endif

#ifdef __cplusplus
}
#endif

#endif /*__APP_CS_CATEYE_H__*/
