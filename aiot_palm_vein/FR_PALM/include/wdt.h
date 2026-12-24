#ifndef __WDT__
#define __WDT__

#include "hx_drv_watchdog.h"

/**
 * @brief		start watch dog 
 */
void wdt_start();

/**
 * @brief		start watch dog 
 */
void wdt_stop();

/**
 * @brief		refresh watch dog time
 */
void wdt_refresh();
#endif