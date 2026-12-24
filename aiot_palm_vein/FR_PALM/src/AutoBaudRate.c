/**
 * @file	auto_baudrate.c
 * @brief	WE2 Slave - Auto Baud Rate(abr) Detection
 * 
 * Supported baud rates :	115200(default), 921600, 1000000
 * Sync Word(4BYTE)		:	0x55, 0xAA, 0x55, 0xAA
 * Flow:
 * Power On
 *	└─ Flash status == STATUS_LOCKED(0x11)?
 *		├─ YES → use saved baud rate → Reply Module Ready
 *		└─ NO  → try 115200 → try 921600 → try 1000000 → repeat
 *
 * CMD_SetBaudRate
 *	└─ status == STATUS_VALID(0x10)?
 *		├─ YES → save to Flash → status=0x11 → Reply Success
 *		└─ NO  → Reply Error
 */

#include "AutoBaudRate.h"
#include "app_api.h"
#include "app_uart.h"
#include "app_uart_cmd.h"
#include "app_storage.h"
#include "dp.h"
#include "hx_drv_watchdog.h"
/* ─────────────────────────────────────────────
 * - Baud rate candidate list(priority order)
 * ─────────────────────────────────────────────*/
static const BAUD_ENTRY k_baud_list[] = {
   { 38400,   false },
   { 115200,  true  },
   { 921600,  true  },
   { 1000000, true  },
   { 2000000, false },  
};
#define BAUD_LIST_LEN (sizeof(k_baud_list) / sizeof(k_baud_list[0]))
/* ─────────────────────────────────────────────
 * Constants
 * ─────────────────────────────────────────────*/
#define BUFFER_SIZE				(0x400)/*UART Buffer*/
#define ABR_WDG_TIMER			(1000)
#define SYNC_RECV_TIMEOUT_MS	(100)


static UART_BAUDRATE_CONFIG config = { .baudrate = 921600 , .status = STATUS_UNINIT};
static uint8_t	s_status = STATUS_UNINIT;
static uint32_t	flash_base_addr = 0;
static uint32_t	uart_id = UART_1_ID;

/**
 * @brief	Drain the UART RX FIFO.
 *			Called after every baud-rate switch so that bytes that were
 *			mis-sampled at the previous candidate rate cannot shift / mis-align
 *			the sync-word search. This is the key fix for the "no sync word"
 *			lock-up seen after reset when moving 115200 -> 921600.
 */
static void abr_flush_rx(void) {
	uint8_t  tmp[64];
	int32_t  n, guard = 0;
	while ((n = app_uart_read_data_avail(uart_id)) > 0 && guard < 4096) {
		int32_t chunk = (n > (int32_t)sizeof(tmp)) ? (int32_t)sizeof(tmp) : n;
		app_uart_read(uart_id, tmp, chunk);
		guard += chunk;
	}
}

/**
 * @brief	Search the RX stream byte-by-byte for the 4-byte Sync Word
 *			(0x55 0xAA 0x55 0xAA), re-aligning on every received byte.
 *			A fixed 4-byte block read can never recover once the stream is
 *			shifted by a stale byte; this state-machine read can.
 * @return	true  – sync word found within timeout
 *			false – timeout
 */
static bool abr_recv_sync_aligned(uint32_t timeout_ms) {
	const uint8_t pat[SYNC_WORD_LEN] = { SYNC_BYTE_A, SYNC_BYTE_B, SYNC_BYTE_A, SYNC_BYTE_B };
	uint8_t  b;
	uint8_t  idx = 0;
	uint32_t t0  = app_timer_get_current_time_ms();
	uint32_t t1, cnt = 0;

	do {
		if (app_uart_read_data_avail(uart_id) >= 1 &&
		    app_uart_read(uart_id, &b, 1) == 1) {
			if (b == pat[idx]) {
				if (++idx == SYNC_WORD_LEN)
					return true;				/* matched 0x55 0xAA 0x55 0xAA */
			} else {
				idx = (b == SYNC_BYTE_A) ? 1 : 0;	/* re-align; keep a fresh 0x55 */
			}
		}
		t1 = app_timer_get_current_time_ms();
		if (t1 > t0) { cnt += (t1 - t0); t0 = t1; }
	} while (cnt < timeout_ms);

	return false;
}

/**
 * @brief  Send “Set Baud Rate Success” reply.
 */
static void abr_set_baud_success(uint8_t* reply_packet) {
  uint8_t pkt[] = { 0xEF, 0xAA, 0x00, 0x00, 0x02, 0x42, 0x00, 0x40};
  memcpy(reply_packet,pkt,sizeof(pkt));
}

/**
 * @brief  Send “Set Baud Rate Error” reply.
 */
static void abr_set_baud_error(uint8_t* reply_packet) {
  uint8_t pkt[] = { 0xEF, 0xAA, 0x00, 0x00, 0x02, 0x42, 0x01, 0x41};
  memcpy(reply_packet,pkt,sizeof(pkt));
}

/**
 * @brief	Try one baud rate candidate.
 *			Flush stale RX bytes first, then look for the sync word.
 * @return	true if Sync Word matched.
 */
static bool abr_try_baudrate(uint32_t baud) {
	app_uart_set_baud_rate(uart_id, baud);
	abr_flush_rx();			/* clear bytes mis-sampled at the previous baud */
	return abr_recv_sync_aligned(SYNC_RECV_TIMEOUT_MS);
}

/**
 * @brief  Auto baud rate detection with retry.
 *
 *         For each baud rate candidate, retry up to AUTO_BAUD_RETRY_COUNT
 *         times before moving to the next candidate.
 *         If all candidates and retries are exhausted, start again until hit baudrate.
 */
void AutoBaud_Detect(void) {
    config.status = STATUS_UNINIT;
	while(1){
		for (uint8_t i = 0; i < BAUD_LIST_LEN ; i++) {
			uint32_t baud = k_baud_list[i].rate;

			hx_drv_watchdog_cm55m_update(ABR_WDG_TIMER);

			if (!k_baud_list[i].enabled) continue;
			
			if (!abr_try_baudrate(baud)) {
				continue;   /* timeout or wrong data → retry */
			}
			/* ── Sync Word matched ── */
			config.baudrate = baud;
			config.status   = STATUS_VALID;  /* 0x10 */
			app_storage_write(AUTO_BUARD_RATE_OFFSET, (uint8_t*)&config, sizeof(config));
			app_uart_note_module_ready_cmd();
			return;
			/* All retries for this baud rate exhausted → try next candidate */
		}
		/* ── All candidates failed ── */
		s_status = STATUS_UNINIT;
	}

}

void AutoBaud_Reset (void) {
	config.status = STATUS_UNINIT;
	app_storage_write(AUTO_BUARD_RATE_OFFSET, (uint8_t*)&config, sizeof(config));
	AutoBaud_Detect();
}

void AutoBaud_SetBaudRate (uint8_t* reply_packet) {
	/* must be 0x10 */
	if (config.status != STATUS_VALID) {
		abr_set_baud_error(reply_packet);
		return;
	}
	/* Save confirmed baud rate to Flash */
	config.status = STATUS_LOCKED;/* 0x11 */
	app_storage_write(AUTO_BUARD_RATE_OFFSET, (uint8_t*)&config, sizeof(config));
	abr_set_baud_success(reply_packet);
}

/* ─────────────────────────────────────────────
 * Power On Entry Point
 * ───────────────────────────────────────────── */
void AutoBaud_PowerOn (void) {
    app_get_storage_addr(&flash_base_addr);
	UART_BAUDRATE_CONFIG *flash_config = (UART_BAUDRATE_CONFIG*)(flash_base_addr+AUTO_BUARD_RATE_OFFSET);
	if (flash_config->status != STATUS_LOCKED) {
		/* First time or Flash cleared → start detection */
		AutoBaud_Detect();
	} else {
		/* Previously confirmed baud rate → use it directly */
		config.baudrate = flash_config->baudrate;
		config.status   = flash_config->status;
		app_uart_set_baud_rate(uart_id,config.baudrate);
		app_uart_note_module_ready_cmd();
	}
	hx_drv_watchdog_cm55m_update(ABR_WDG_TIMER);
}
 