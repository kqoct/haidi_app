#include "wdt.h"

static WATCHDOG_CFG_T wdg_cfg;
static uint32_t watting_ms = 5000;

void wdt_reset_isr_cb(uint32_t event){
	xprintf("[wdt] reset isr cb event=%d\n", event);
}

void wdt_start(){
	wdg_cfg.period = watting_ms;
    wdg_cfg.ctrl =  WATCHDOG_CTRL_CPU;
    wdg_cfg.state = WATCHDOG_STATE_DC;
    wdg_cfg.type = WATCHDOG_RESET;
    hx_drv_watchdog_cm55m_start(&wdg_cfg,wdt_reset_isr_cb);
}

void wdt_stop(){
	hx_drv_watchdog_cm55m_stop();
}

void wdt_refresh(){
	hx_drv_watchdog_cm55m_update(watting_ms);
}