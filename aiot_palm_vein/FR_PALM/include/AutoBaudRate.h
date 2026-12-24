#ifndef _AUTO_BAUD_RATE_
#define _AUTO_BAUD_RATE_

#include "stdint.h"
#include "stdbool.h"
/* ─────────────────────────────────────────────
 * Constants
 * ─────────────────────────────────────────────*/
#define SYNC_WORD_LEN			(4)/* 0x55 0xAA 0x55 0xAA*/
#define SYNC_BYTE_A				(0x55)
#define SYNC_BYTE_B				(0xAA)
#define AUTO_BAUD_RETRY_COUNT	(3)

/* ─────────────────────────────────────────────
 * - Module state
 * ─────────────────────────────────────────────*/
#define STATUS_UNINIT			(0x00)
#define STATUS_VALID			(0x10)/* sync OK*/
#define STATUS_LOCKED			(0x11)/* baud rate confirmed + saved  */

typedef struct{
	uint32_t baudrate;
	uint32_t status;
}UART_BAUDRATE_CONFIG;

typedef struct {
   uint32_t rate;
   bool     enabled;
} BAUD_ENTRY;
#ifdef AUTO_BAUD_RATE
/**
 * @brief  Call this once at power-on / reset.
 */
void AutoBaud_PowerOn (void);

/**
 * @brief	Called when Master sends the “Reset Auto Baud Rate”” command
 */
void AutoBaud_Reset (void);

/**
 * @brief	Called when Master sends the “Set Baud Rate” command
 * @param[in]   reply_packet the respone auto baud rate setting result
 */
void AutoBaud_SetBaudRate (uint8_t* reply_packet);
#endif

#endif