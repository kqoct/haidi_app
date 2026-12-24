#include "WE2_debug.h"
#include "hx_drv_swreg_aon_export.h"
#include "hx_drv_swreg_aon.h"
#include "app_xdma_cfg.h"
#include "app_uart.h"
#include "app_uart_cmd.h"
#include "evt_reboot_api.h"
#include "app_datapath.h"
#include "app_pmu.h"
#include "app_api.h"
#include "ccitt_crc16.h"
#include "bypass_sensor_reg.h"

#include "security.h"
#include "protocol.h"
#include "algo_core.h"
#include "common_protocol.h"
#include "lock_uart.h"
#ifdef AUTO_BAUD_RATE
#include "AutoBaudRate.h"
#endif

#define PV_CMD_HDR_LEN   (RX_SYNCWORD_SIZE + RX_MSGID_SIZE + RX_DATA_LEN_SIZE)
#define PV_CMD_AES_HDR_LEN   (RX_SYNCWORD_SIZE + RX_DATA_LEN_SIZE)


#define UART_OTA_HEADER_SIZE	5

/* Flag Byte */
#define UART_OTA_FLAG_OFFSET	0
#define UART_OTA_FLAG_SIZE	1	
/* Feature Byte */
#define UART_OTA_FEATURE_OFFSET	1
#define UART_OTA_FEATURE_SIZE	1
/* Command Byte */
#define UART_OTA_COMMAND_OFFSET	2
#define UART_OTA_COMMAND_SIZE	1
/* Payload Length Bytes */
#define UART_OTA_PAYLOADLEN_LSB_OFFSET	3
#define UART_OTA_PAYLOADLEN_MSB_OFFSET	4
#define UART_OTA_PAYLOADLEN_SIZE		2
	
/* Payload */
#define UART_OTA_PAYLOAD_OFFSET	5
#define DEBUG_IMG_BUF_SIZE		32768

#define SYNC_STATE_BYTE_0		0
#define SYNC_STATE_BYTE_1		1

/**
 * \enum UARTCOMM_FEATURE_E
 * \brief this enumeration use in uart communication library, define the supported feature.
 */
typedef enum
{
	UARTCOMM_FEATURE_OTA_OP		 	  	= 0x50,
	UARTCOMM_FEATURE_OTA_UPG	 	  	= 0x51,	
	UARTCOMM_FEATURE_MAX
} UARTCOMM_FEATURE_E;


/**
 * \enum UARTCOMM_OTA_CMD_E
 * \brief this enumeration use in i2c communication library, define the supported OTA command.
 */
typedef enum
{
	UARTCOMM_CMD_OTA_GET_VER			= 0x01,
	UARTCOMM_CMD_OTA_READ_CHIP_ID		= 0x02,
	UARTCOMM_CMD_OTA_READ_STATUS		= 0x03, 
	UARTCOMM_CMD_OTA_REBOOT				= 0x04,
	UARTCOMM_CMD_OTA_BUSY_PIN_SELECT	= 0x05,
	UARTCOMM_CMD_OTA_READ_BUSY_PIN		= 0x06,
	UARTCOMM_CMD_OTA_JUMP2UPG			= 0x08,
	UARTCOMM_CMD_OTA_START				= 0x09,
	UARTCOMM_CMD_OTA_DATA				= 0x0A,
	UARTCOMM_CMD_OTA_END				= 0x0B,
	UARTCOMM_CMD_OTA_MAX,
} UARTCOMM_OTA_CMD_E;

static uint8_t header_buf[RX_PROTOCOL_SIZE] = {0};
static UART_CMD_CSTM_CB cstm_feature_cb[4] = {0};
static ENCRYPT_MODE g_security_mode = MODE_PLAINTEXT;
static uint32_t uart_id = UART_2_ID;
uint32_t reply_packet_size = 0;
uint8_t img_tmp[DEBUG_IMG_BUF_SIZE] __attribute__ ((section(".cm55m_sram_data"), aligned(16)));
uint8_t reply_packet[(TX_REPLY_FORMAT_SIZE+DEBUG_IMG_BUF_SIZE+32)] __attribute__ ((section(".cm55m_sram_data"), aligned(16)));
uint8_t led_off[9] = {0x00,0x00,0X03,0X00,0x50,0xF2,0x00,0x18,0xa2};
uint8_t led_on[9] = {0x00,0x00,0X03,0X00,0x50,0xF2,0x33,0x00,0xa1};

typedef void (*funcptr_void)(void);

int32_t protocol_recv(uint8_t* uart_buf,uint8_t* reply_packet,uint32_t *reply_packet_size,ENCRYPT_MODE* mode);
void	protocol_send(uint8_t* uart_buf,uint8_t* reply_packet,uint32_t *reply_packet_size,ENCRYPT_MODE* mode);
void cmd_handler(uint8_t MsgID,uint8_t* uart_buf,uint8_t* reply_packet,uint32_t *reply_packet_size,ENCRYPT_MODE* mode);
void set_security_mode(ENCRYPT_MODE* curr_mode,ENCRYPT_MODE* prev_mode);

int32_t app_uart_cmd_init(uint32_t rate)
{
	int32_t ret = UART_API_SUCC;

	if(API_SUCC != app_uart_open(uart_id, rate))
	{
		dbg_printf(DBG_MORE_INFO, "open uart: id %d, baud rate %d fail\n", uart_id, rate);
		ret = UART_API_ERROR;
	}
	dbg_printf(DBG_MORE_INFO, "open uart: id %d, baud rate %d success\n", uart_id, rate);
	lock_uart_init();

	return ret;
}

int32_t app_uart_cmd_uninit(void)
{
	int32_t ret = UART_API_SUCC;

	if(API_SUCC != app_uart_close(uart_id))
	{
		dbg_printf(DBG_MORE_INFO, "close uart: id %d fail\n", uart_id);
		ret = UART_API_ERROR;
	}

	dbg_printf(DBG_MORE_INFO, "close uart: id %d success\n", uart_id);

	return ret;
}

int32_t priv_read_rx_sync_word(uint32_t uart_id, uint8_t *buf)
{
	int32_t size;
	uint8_t sync_state = SYNC_STATE_BYTE_0;
	
	//dbg_printf(DBG_LESS_INFO, "host_uart_read_sync len %d\n", len);
	
	buf[0] = 0x00;
	buf[1] = 0x00;
	
	while(1) {
		switch (sync_state) {
			case SYNC_STATE_BYTE_0:
				size = app_uart_read(uart_id, &buf[0], 1); //read 1st sync byte
				if(size == 1)
				{
					if(buf[0] == RX_SYNCWORD0) //sync byte match
						sync_state = SYNC_STATE_BYTE_1;
				}
				else if(size <= 0)
					return 0;
				break;
				
			case SYNC_STATE_BYTE_1:
				size = app_uart_read(uart_id, &buf[1], 1); //read 2nd sync byte
				if(size == 1)
				{
					if(buf[1] == RX_SYNCWORD1) //sync byte match
						return 2;
					else if (buf[1] == RX_SYNCWORD0) //sync byte mismatch
						buf[0] = RX_SYNCWORD0;
					else //sync byte mismatch
						sync_state = SYNC_STATE_BYTE_0;
				}
				else if(size <= 0)
					return 0;
				break;
				
			default:
				return 0;
				break;
		}
	}

	return 0;
	
}

void app_uart_cmd_polling()
{
	uint8_t rx[128];
	int32_t avail;
	int32_t n;

	/* 锁板协议（德施曼 / ks_app）。原 WiseEye 主机协议不再从这条串口进入。 */
	avail = app_uart_read_data_avail(uart_id);
	if (avail <= 0) {
		return;
	}
	if (avail > (int32_t)sizeof(rx)) {
		avail = (int32_t)sizeof(rx);
	}
	n = app_uart_read(uart_id, rx, (uint32_t)avail);
	if (n > 0) {
		lock_uart_feed(rx, n);
	}
}

#if 0
void app_uart_cmd_polling()
{
	static ENCRYPT_MODE l_security_mode = MODE_PLAINTEXT;
	int32_t data_avail;
	int32_t read_len;
	int ret = 0;
	int32_t timeout_cnt;
	
	memset(header_buf, 0, RX_PROTOCOL_SIZE);

	data_avail = app_uart_read_data_avail(uart_id); //check data available
	if(data_avail < PV_CMD_HDR_LEN) {
		return;
	}
	
	read_len = priv_read_rx_sync_word(uart_id, header_buf); //read sync word
	if(read_len != RX_SYNCWORD_SIZE) {
		return;
	}

	data_avail = 0;
	timeout_cnt = 0;
	uint32_t data_avail_length;
	
	data_avail_length = RX_MSGID_SIZE + RX_DATA_LEN_SIZE;

	while(data_avail <  data_avail_length) //wait msg id and data len available
	{
		data_avail = app_uart_read_data_avail(uart_id); //check data available

		app_delay_ms(1);
		timeout_cnt++;
		if (timeout_cnt > 100) {
			dbg_printf(DBG_LESS_INFO, "read data timeout!\n");
			//TODO: replay error message
			return;
		}
	}

	//read msg id and data len
	uint32_t uart_read_len;
	uart_read_len = RX_MSGID_SIZE + RX_DATA_LEN_SIZE;
	read_len = app_uart_read(uart_id, &header_buf[RX_MSGID_OFFSET], uart_read_len);
	if(read_len < uart_read_len) {
		return;
	}

	uint16_t SyncWord = 0;
	uint8_t MsgID = 0;
	uint16_t Size = 0;
	
	uint8_t ParityCheck = 0;
	uint8_t CheckSum = 0;
	
	SyncWord = (header_buf[RX_SYNCWORD_MSB_OFFSET] << 8) | header_buf[RX_SYNCWORD_LSB_OFFSET];
	
	if(SyncWord == RX_SYNCWORD)
	{
		timeout_cnt = 0;

		Size = (header_buf[RX_DATASIZE_MSB_OFFSET]<<8) | header_buf[RX_DATASIZE_LSB_OFFSET];
		dbg_printf(DBG_LESS_INFO, "[MSG] SyncWord: 0x%04x \n", SyncWord);
		dbg_printf(DBG_LESS_INFO, "[MSG] Size: 0x%04x \n", Size);

		int rx_cnt;
		int  data_len;

		rx_cnt = PV_CMD_HDR_LEN; 
		data_len = PV_CMD_HDR_LEN + Size + 1;

		while(rx_cnt < data_len)
		{
			int32_t read_len;
			
			read_len = app_uart_read(uart_id, (uint8_t*)&header_buf[rx_cnt], data_len-rx_cnt);
			if(read_len < 0)
			{
				dbg_printf(DBG_LESS_INFO, "app_uart_read() error\n");
				break;
			}
			rx_cnt += read_len;

			dbg_printf(DBG_LESS_INFO, "read_len = %u\n", read_len);

			if(read_len==0) {
				app_delay_ms(1);
				timeout_cnt++;
				if (timeout_cnt > 100) {
					dbg_printf(DBG_LESS_INFO, "read data timeout!\n");
					//TODO: replay error message
					return;
				}
			}
			else //read_len > 0
			{
				timeout_cnt = 0;
			}
		}
		ParityCheck = header_buf[RX_DATASIZE_DATA_OFFSET+Size];
		dbg_printf(DBG_LESS_INFO, "[MSG] ParityCheck: 0x%02x \n", ParityCheck);

		ret = protocol_generate_xorchecksum(&header_buf[RX_MSGID_OFFSET], RX_MSGID_SIZE+RX_DATA_LEN_SIZE+Size,&CheckSum);
		dbg_printf(DBG_LESS_INFO, "[MSG] CheckSum: 0x%02x \n", CheckSum);
		
		if(ret!=0 || ParityCheck!=CheckSum)
		{
			dbg_printf(DBG_LESS_INFO, "[MSG] CheckSum Error / Gen CheckSum Error \n");
			uint32_t reply_checksum_error_packet_size = TX_REPLY_FORMAT_SIZE;
			uint8_t reply_checksum_error_packet[TX_REPLY_FORMAT_SIZE];
				
			/* reply checksum error */
			//protocol_reply_checksum_error(header_buf,RX_PROTOCOL_SIZE,reply_checksum_error_packet,reply_checksum_error_packet_size);

			app_uart_cmd_tx(reply_checksum_error_packet,reply_checksum_error_packet_size, DATA_TYPE_PALM_REPLY);

			return;
		}

		protocol_recv(header_buf,reply_packet,&reply_packet_size,&g_security_mode);
		MsgID = header_buf[RX_MSGID_OFFSET];
		cmd_handler(MsgID,header_buf,reply_packet,&reply_packet_size,&l_security_mode);
		protocol_send(header_buf,reply_packet,&reply_packet_size,&g_security_mode);
		set_security_mode(&l_security_mode,&g_security_mode);
	}
}
#endif

void set_security_mode(ENCRYPT_MODE* curr_mode,ENCRYPT_MODE* next_mode){
	//delay to next time use security protocol
	*next_mode = *curr_mode;
}

int32_t protocol_recv(uint8_t* uart_buf,uint8_t* reply_packet,uint32_t *reply_packet_size,ENCRYPT_MODE* mode){
	int ret = SDK_CODE_INVALID_STATUS;
	switch(*mode){
		case MODE_GCM_ENCRYPTED:
			ret = security_gcm_decrypt(uart_buf,reply_packet);
			if(ret!=SDK_CODE_OK){
				goto EXIT;
			}
			return SDK_CODE_OK;
		case MODE_ECB_ENCRYPTED:
			ret = security_ecb_decrypt(uart_buf);
			if(ret!=SDK_CODE_OK){
				goto EXIT;
			}
			return SDK_CODE_OK;
		case MODE_PLAINTEXT:
		default:
			return;
	}

EXIT:
	*mode = MODE_PLAINTEXT;
	*reply_packet_size = TX_REPLY_FORMAT_SIZE + sizeof(MSG_UPDATE_REQUEST);
	protocol_send_decrypt_fail(reply_packet,reply_packet_size);
	protocol_send(uart_buf,reply_packet,reply_packet_size,mode);
	app_delay_ms(50);
	protocol_send_update_request(reply_packet,reply_packet_size); 
	return ret;			   
}

void protocol_send(uint8_t* uart_buf,uint8_t* reply_packet,uint32_t *reply_packet_size,ENCRYPT_MODE* mode){
	switch(*mode){
		case MODE_GCM_ENCRYPTED:
			security_gcm_encrypt(reply_packet,reply_packet_size,uart_buf);
			break;
		case MODE_ECB_ENCRYPTED:
			security_ecb_encrypt(reply_packet,reply_packet_size,img_tmp);
			break;
		case MODE_PLAINTEXT:
			dbg_printf(DBG_MORE_INFO,"plaintext reply packet uart send\n");
			break;
		default:
			dbg_printf(DBG_LESS_INFO, "unknow type,pls select correct send mode\n");
			break;
	}

	app_uart_cmd_tx(reply_packet,*reply_packet_size, DATA_TYPE_PALM_REPLY);
}

void cmd_handler(uint8_t MsgID,uint8_t* uart_buf,uint8_t* reply_packet,uint32_t *reply_packet_size,ENCRYPT_MODE* mode){
	int ret = SDK_CODE_INVALID_STATUS;
	uint32_t upload_debug_image_size;
	MSG_UPLOAD_DBG_IMG dbg_img = {};

	switch (MsgID)
	{
		case MID_ENROLL_SINGLE_BY_ID:
		{
			*reply_packet_size =  TX_REPLY_FORMAT_SIZE;

			/* reply MID_ENROLL_SINGLE */
			protocol_reply_enroll_by_id(uart_buf, RX_PROTOCOL_SIZE, reply_packet,*reply_packet_size);

			break;
		}
		case MID_VERIFY:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE+sizeof(MSG_REPLY_COMMON_RESULT);
			
			/* reply MID_VERIFY */
			protocol_reply_verify(uart_buf,RX_PROTOCOL_SIZE,reply_packet,*reply_packet_size);
		
			break;
		}
		case MID_DELETE_ALL_USERS:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE;
			
			/* reply MID_DELETE_ALL_USERS */
			protocol_reply_delete_all_user(uart_buf, RX_PROTOCOL_SIZE, reply_packet,*reply_packet_size);

			break;
		}
		case MID_DELUSER:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE;
			/* reply MID_DELETE_USER */
			protocol_reply_delete_user(header_buf, RX_PROTOCOL_SIZE, reply_packet, *reply_packet_size);
			break;
		}
		case MID_GET_VERSION:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE+sizeof(MSG_REPLY_VERSION_DATA);
			
			protocol_reply_firmware_version(uart_buf,RX_PROTOCOL_SIZE,reply_packet,*reply_packet_size);
			break;
		}
		case MID_GETLIBRARY_VERSION:
		{
			*reply_packet_size =TX_REPLY_FORMAT_SIZE+sizeof(MSG_REPLY_VERSION_DATA);
			protocol_reply_lib_version(uart_buf,RX_PROTOCOL_SIZE,reply_packet,*reply_packet_size);
			break;
		}
		case MID_GET_MAX_USERS:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE + sizeof(MSG_REPLY_GET_MAX_USER_NUM);
			protocol_reply_get_max_users(header_buf, RX_PROTOCOL_SIZE, reply_packet, *reply_packet_size);
			break;
		}
		case MID_GET_ALL_USERID:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE+sizeof(MSG_REPLY_ALL_USER_ID);
			protocol_reply_get_all_user_id(header_buf, RX_PROTOCOL_SIZE, reply_packet, reply_packet_size);
			break;
		}

		case MID_SET_THRESHOLD_LEVEL:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE;
			protocol_reply_set_threshold_level(header_buf, RX_PROTOCOL_SIZE, reply_packet, *reply_packet_size);
			break;
		}
		case MID_SET_ALGO_MODE:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE;
			protocol_reply_set_algo_mode(header_buf, RX_PROTOCOL_SIZE, reply_packet, *reply_packet_size);
			break;
		}

		case MID_UPLOAD_A_FEA_FILE:
		{
			*reply_packet_size = protocol_reply_upload_a_fea_file(uart_buf, RX_PROTOCOL_SIZE, reply_packet, sizeof(reply_packet));
			break;
		}
		case MID_ENROLL_A_FEA_FILE:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE;
			protocol_reply_enroll_a_fea_file(header_buf, RX_PROTOCOL_SIZE, reply_packet, *reply_packet_size);
			break;
		}
		case MID_START_OTA:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE;

			/* reply MR_SUCCESS for MID_START_OTA */
			protocol_reply_start_ota(uart_buf,RX_PROTOCOL_SIZE,reply_packet,*reply_packet_size);

			protocol_send(uart_buf,reply_packet,reply_packet_size,mode);

			/* Reboot to 2nd bootloader */
			funcptr_void ResetHandler;
			dbg_printf(DBG_MORE_INFO, "===UARTCOMM_CMD_OTA_JUMP2UPG===\n");
			hx_drv_swreg_aon_set_ota_flag(SWREG_AON_OTA_YES_FLAG);
			setPS_PDNoVid();
			break;
		}
		case MID_SHOW_DEBUG_MENU_ITEM :
        {
			*reply_packet_size = TX_REPLY_FORMAT_SIZE;
			protocol_reply_debug_menu_item(header_buf, RX_PROTOCOL_SIZE, reply_packet, *reply_packet_size);
			break;
        }
		case MID_KEY_EXCHANGE_REQUEST:
		{
			SECURITY_KEY_TYPE key_type = uart_buf[RX_KEY_TYPE_OFFSET];

			*reply_packet_size = TX_REPLY_FORMAT_SIZE;
			
			protocol_reply_key_exchange_request(uart_buf,RX_PROTOCOL_SIZE,reply_packet,reply_packet_size,mode);

			break;
		}
		case MID_ENC_KEY_VERIFICATION:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE;

			protocol_reply_enc_key_verification(uart_buf,RX_PROTOCOL_SIZE,reply_packet,reply_packet_size);
			
			break;
		}
		case MID_SET_RELEASE_ENC_KEY:
		{
			*reply_packet_size =  TX_REPLY_FORMAT_SIZE;
			
			protocol_reply_set_release_enc_key(header_buf, RX_PROTOCOL_SIZE,reply_packet,*reply_packet_size);

			break;  
		}
		case MID_INIT_ENCRYPTION:
		{
			*reply_packet_size =  TX_REPLY_FORMAT_SIZE+sizeof(MSG_INIT_ENCRYPTION_DATA);/*TODO : Need add encrypt SN number*/
			
			protocol_reply_init_encryption(header_buf, RX_PROTOCOL_SIZE, reply_packet, *reply_packet_size, mode);

			break;
		}
		case MID_DEBUG_IMG_FILE_MODE:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE;

			protocol_reply_debug_img_mode(uart_buf, RX_PROTOCOL_SIZE, reply_packet, *reply_packet_size);
			
			break;
		}
		case MID_UPLOAD_DEBUG_IMG_RAW_FILE:
		{
			memcpy(&dbg_img, &header_buf[RX_DATASIZE_DATA_OFFSET], sizeof(dbg_img));
			
			upload_debug_image_size = dbg_img.upload_image_size[0] << 24 | dbg_img.upload_image_size[1] << 16 | dbg_img.upload_image_size[2] << 8 | dbg_img.upload_image_size[3];
			
			*reply_packet_size = TX_REPLY_FORMAT_SIZE + upload_debug_image_size;
			
			protocol_reply_upload_img_file(uart_buf, RX_PROTOCOL_SIZE, reply_packet, *reply_packet_size);
			
			hx_drv_watchdog_cm55m_update(5000);
			
			break;
		}	
		case MID_UPLOAD_DEBUG_IMG_META_FILE:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE + sizeof(ALGO_RESULT);
			
			protocol_reply_upload_meta_file(uart_buf, RX_PROTOCOL_SIZE, reply_packet, *reply_packet_size);
			
			break;
		}
#ifdef AUTO_BAUD_RATE
		case MID_RESET_AUTOBAUD:
		{
			AutoBaud_Reset();
			break;
		}
		case MID_SET_CURRENT_AUTOBAUD:
		{
			*reply_packet_size = TX_REPLY_FORMAT_SIZE;
			AutoBaud_SetBaudRate(reply_packet);
			break;
		}
#endif
		default:
		{
			dbg_printf(DBG_LESS_INFO, "uart_cmd: feature id 0x%02x is not registered!\n");
			break;
		} 
	}
}

static uint8_t tx_header[7];
int32_t app_uart_cmd_tx(uint32_t addr, uint32_t size, SPI_CMD_DATA_TYPE data_type)
{
	int32_t ret = 0;

	#if defined(OS_FREERTOS)
	xSemaphoreTake(mutex_uart, portMAX_DELAY);
	#endif

	ret = app_uart_write(uart_id, (uint8_t*)addr, size);
	dbg_printf(DBG_LESS_INFO, "app_uart_write(payload) return %d\n", ret);
	
	if(data_type == DATA_TYPE_JPG)
		hx_InvalidateDCache_by_Addr((void *)addr, WDMA2_SLOT_SIZE);
	else if(data_type == DATA_TYPE_RAW_IMG)
		hx_InvalidateDCache_by_Addr((void *)addr, WDMA3_SIZE);
	
	#if defined(OS_FREERTOS) && defined (UART_PROTOCOL)
	xSemaphoreGive(mutex_uart);
	#endif
	
	return ret;
}

void app_uart_cmd_reg_cstm_feature(UART_CMD_CSTM_FEATURE feature_id, UART_CMD_CSTM_CB feature_callback)
{
	switch (feature_id)
	{
		case UART_CMD_CSTM_FEATURE_0:
			cstm_feature_cb[0] = feature_callback;
			break;
		case UART_CMD_CSTM_FEATURE_1:
			cstm_feature_cb[1] = feature_callback;
			break;
		case UART_CMD_CSTM_FEATURE_2:
			cstm_feature_cb[2] = feature_callback;
			break;
		case UART_CMD_CSTM_FEATURE_3:
			cstm_feature_cb[3] = feature_callback;
			break;
		default:
			dbg_printf(DBG_LESS_INFO, "app_uart_cmd_reg_cstm_feature: feature_id 0x%02x out of range!\n", feature_id);
			break;
	}
}

void app_uart_note_module_ready_cmd()
{
	lock_uart_notify_ready();
}
