#include "protocol.h"
#include "common_protocol.h"
#include "algo_common.h"
#include "fw_version.h"
#include "dp.h"
#include "wdt.h"
#include "palm_face_debug.h"
#include "HxHalSensor.h"
#include "HxHalDp.h"
#include "sensor_dp_lib.h"

int32_t app_get_night_scene(bool *night);

#define HXPLAM_USER_ID_MAX   (4294967295)
#define ONE_SEC_FRAMES 6 //define 1 senconds about 5 to 6 frames

//#define DBG_MODE
#define POLY 0x8408 /* 1021H bit reversed */

/* Paired raw UART export, version 1. Reuse img_tmp only after blocking TX.
* NID6: <BBHHIIII> version, plane, width, height, frame, total, offset, CRC32.
* NID7: <BBIi> version, operation MID, frame, algorithm return + ALGO_RESULT. */
#define PAIR_RAW_CHUNK_BYTES 8192U
#define PAIR_RAW_HEADER_BYTES 22U
#define PAIR_RESULT_HEADER_BYTES 10U

/* Match the UART opened by app_uart_cmd_init(). */
static uint32_t uart_id = UART_2_ID;
extern uint8_t img_tmp[];

uint8_t MsgID = 0;
uint8_t timeout = 0;
uint8_t checksum = 0;
uint16_t SyncWord = 0;
uint16_t user_id = 0;
uint16_t data_size = 0;
static uint32_t debug_pair_frame_id;
aeParameters_t ae_param __attribute__((section(".cm55m_sram_data"), aligned(16)));

_Static_assert(sizeof(ALGO_RESULT) == 2048, "Paired UART metadata layout");
_Static_assert(TX_NOTE_COMMON_SIZE + PAIR_RAW_HEADER_BYTES + PAIR_RAW_CHUNK_BYTES <= 32768,
			"Raw chunk must fit img_tmp");
_Static_assert(TX_NOTE_COMMON_SIZE + PAIR_RESULT_HEADER_BYTES + sizeof(ALGO_RESULT) <= 32768,
			"Paired result must fit img_tmp");

void protocol_init_reply_packet(uint8_t *reply_packet, uint32_t reply_packet_size, uint16_t SyncWord, uint8_t MsgID)
{
	if (reply_packet == NULL)
	{
		dbg_printf(DBG_MORE_INFO, "[DBG]error initial reply packet,replay packet are null\r\n");
		return;
	}

	memset(reply_packet, 0, reply_packet_size);

	reply_packet[TX_SYNCWORD_MSB_OFFSET] = SyncWord >> 8;
	reply_packet[TX_SYNCWORD_LSB_OFFSET] = SyncWord & 0xFF;
	reply_packet[TX_MID_OFFSET] = MsgID;
}

void protocol_init_note_packet(uint8_t *reply_packet, uint32_t reply_packet_size)
{
	if (reply_packet == NULL)
	{
		dbg_printf(DBG_MORE_INFO, "[DBG]error initial reply packet,replay packet are null\r\n");
		return;
	}

	memset(reply_packet, 0, reply_packet_size);

	reply_packet[TX_SYNCWORD_MSB_OFFSET] = RX_SYNCWORD >> 8;
	reply_packet[TX_SYNCWORD_LSB_OFFSET] = RX_SYNCWORD & 0xFF;
}

int32_t protocol_generate_xorchecksum(uint8_t *aBuf, uint32_t aSize, uint8_t *checksum)
{
	unsigned char pc = 0x00;

	if (aBuf == NULL || checksum == NULL)
	{
		dbg_printf(DBG_MORE_INFO, "xorchecksum param invalid, aBuf = %08x, checksum = %08x\r\n", aBuf, checksum);
		return -1;
	}

	for (unsigned int i = 0; i < aSize; i++)
	{
		pc ^= aBuf[i];
	}

	*checksum = pc;

	return 0;
}

void protocol_printf_data(uint8_t *array, uint32_t size)
{
	if (array == NULL)
	{
		return;
	}

	dbg_printf(DBG_MORE_INFO, "MID REPLY DATA:\r\n");

	for (int cnt = 0; cnt < size; cnt++)
	{
		dbg_printf(DBG_MORE_INFO, "%02x\t", array[cnt]);
	}

	dbg_printf(DBG_MORE_INFO, "\r\n");

	return;
}

int32_t protocol_uart_tx(uint32_t addr, uint32_t size, SPI_CMD_DATA_TYPE data_type)
{
	int32_t ret = 0;

#if defined(OS_FREERTOS)
	xSemaphoreTake(mutex_uart, portMAX_DELAY);
#endif

	ret = app_uart_write(uart_id, (uint8_t *)addr, size);
	dbg_printf(DBG_MORE_INFO, "app_uart_write(payload) return %d\n", ret);

#if defined(OS_FREERTOS) && defined(UART_PROTOCOL)
	xSemaphoreGive(mutex_uart);
#endif

	return ret;
}

int16_t protocol_location_state(uint32_t img_w, uint32_t img_h, ALGO_RESULT *algo_result)
{
	uint32_t centerX = img_w / 2;
	uint32_t centerY = img_h / 2;
	uint32_t scale_width = img_w * NOTE_SCALE_AREA_RATIO;
	uint32_t scale_height = img_h * NOTE_SCALE_AREA_RATIO;
	uint32_t limit_left = centerX - scale_width / 2;
	uint32_t limit_right = centerX + scale_width / 2;
	uint32_t limit_top = centerY - scale_height / 2;
	uint32_t limit_bottom = centerY + scale_height / 2;
	uint32_t limit_far_w = AREA_MIN_X_SIZE; // Pixtalk recommand min area size are 128x128
	uint32_t limit_far_h = AREA_MIN_Y_SIZE;
	uint32_t limit_close_w = scale_width;
	uint32_t limit_close_h = scale_height;
	uint32_t cur_width = (algo_result->roi_box[2] /*MAX_X*/ - algo_result->roi_box[0] /*MIN_X*/);
	uint32_t cur_height = (algo_result->roi_box[3] /*MAX_Y*/ - algo_result->roi_box[1] /*MIN_Y*/);
	float up_down = algo_result->face_up_down;
	float left_right = algo_result->face_left_right;
	float roll = algo_result->face_roll;
	int32_t ret;

	if (algo_result->target_type == pix_detect_target_type_face)
	{

		if (up_down == 0.0f && left_right == 0.0f && roll == 0.0f)
		{
			return STATE_NO_DETECT;
		}
		else
		{
			return STATE_NORMAL;
		}
	}


	if (cur_width == 0 && cur_height == 0)
	{
		return STATE_NO_DETECT;
	}


	if (algo_result->roi_box[0] /*MIN_X*/ < limit_left)
	{
		return STATE_TOO_LEFT;
	}

	if (algo_result->roi_box[2] /*MAX_X*/ > limit_right)
	{
		return STATE_TOO_RIGHT;
	}

	if (algo_result->roi_box[1] /*MIN_Y*/ < limit_top)
	{
		return STATE_TOO_UP;
	}

	if (algo_result->roi_box[3] /*MAX_Y*/ > limit_bottom)
	{
		return STATE_TOO_DOWN;
	}

	return STATE_NORMAL;
}

void protocol_note_state(uint8_t *note_packet, uint32_t note_packet_size, uint32_t img_w, uint32_t img_h, ALGO_RESULT *algo_result)
{
	dbg_printf(DBG_MORE_INFO, "note_packet_size:%d\r\n", note_packet_size);
	MSG_NOTE note = {};
	protocol_init_note_packet(note_packet, note_packet_size);
	note_packet[TX_MSGID_OFFSET] = MID_NOTE;
	note_packet[TX_DATASIZE_MSB_OFFSET] = (TX_NID_SIZE + sizeof(MSG_NOTE)) >> 8;
	note_packet[TX_DATASIZE_LSB_OFFSET] = (TX_NID_SIZE + sizeof(MSG_NOTE)) & 0xFF;
	note_packet[TX_NOTE_NID_OFFSET] = NID_NOTE_STATE;

	note.state = protocol_location_state(img_w, img_h, algo_result); // state will need show too left right up down.... no implement
	note.target_type = (int16_t)algo_result->target_type; // 0=face, 3=hand, 100=none/undefined
	if (algo_result->target_type == pix_detect_target_type_face)
	{
		dbg_printf(DBG_MORE_INFO,"[FACE NOTE] up_down=%f left_right=%f roll=%f => state=%d\r\n",
		algo_result->face_up_down, algo_result->face_left_right, algo_result->face_roll, note.state);
	}
	note.box_x1 = (int16_t)algo_result->roi_box[0];
	note.box_y1 = (int16_t)algo_result->roi_box[2];
	note.box_x2 = (int16_t)algo_result->roi_box[1];
	note.box_y2 = (int16_t)algo_result->roi_box[3];
	memcpy(&note_packet[TX_NOTE_DATA_OFFSET], &note, sizeof(MSG_NOTE));

	protocol_generate_xorchecksum(&note_packet[TX_NOTE_MSGID_OFFSET], note_packet_size - TX_NOTE_MSGID_OFFSET, &checksum);
	note_packet[note_packet_size - 1] = checksum;
	
	protocol_uart_tx((uint32_t)note_packet, note_packet_size, (SPI_CMD_DATA_TYPE)DATA_TYPE_PALM_REPLY);

	protocol_printf_data(note_packet, note_packet_size);
}

void protocol_note_meta(uint8_t *note_packet, uint32_t note_packet_size, ALGO_RESULT *algo_result)
{
	dbg_printf(DBG_MORE_INFO, "meta note_packet_size:%d\r\n", note_packet_size);
	MSG_NOTE note = {};
	protocol_init_note_packet(note_packet, note_packet_size);
	note_packet[TX_MSGID_OFFSET] = MID_NOTE;
	note_packet[TX_DATASIZE_MSB_OFFSET] = (sizeof(ALGO_RESULT) + TX_NID_SIZE) >> 8;
	note_packet[TX_DATASIZE_LSB_OFFSET] = (sizeof(ALGO_RESULT) + TX_NID_SIZE) & 0xFF;
	note_packet[TX_NOTE_NID_OFFSET] = NID_META;

	memcpy(&note_packet[TX_NOTE_DATA_OFFSET], algo_result, sizeof(ALGO_RESULT));

	protocol_generate_xorchecksum(&note_packet[TX_NOTE_MSGID_OFFSET], note_packet_size - TX_NOTE_MSGID_OFFSET, &checksum);
	note_packet[note_packet_size - 1] = checksum;
	
	protocol_uart_tx((uint32_t)note_packet, note_packet_size, (SPI_CMD_DATA_TYPE)DATA_TYPE_PALM_REPLY);
}

void protocol_note_jpeg(uint8_t *note_packet, uint32_t note_packet_size, uint32_t jpeg_addr, uint32_t jpeg_size)
{
	/* img_tmp is 32768 bytes in app_uart_cmd.c; never truncate a JPEG. */
	if (jpeg_size > 32768U - TX_NOTE_COMMON_SIZE) {
		return;
	}

	dbg_printf(DBG_MORE_INFO, "jpeg note_packet_size:%d\r\n", note_packet_size);

	protocol_init_note_packet(note_packet, note_packet_size);
	note_packet[TX_MSGID_OFFSET] = MID_NOTE;
	note_packet[TX_DATASIZE_MSB_OFFSET] = (jpeg_size + TX_NID_SIZE) >> 8;
	note_packet[TX_DATASIZE_LSB_OFFSET] = (jpeg_size + TX_NID_SIZE) & 0xFF;
	note_packet[TX_NOTE_NID_OFFSET] = NID_JPEG;

	memcpy(&note_packet[TX_NOTE_DATA_OFFSET], (void *)jpeg_addr, jpeg_size);

	protocol_generate_xorchecksum(&note_packet[TX_NOTE_MSGID_OFFSET], note_packet_size - TX_NOTE_MSGID_OFFSET, &checksum);
	note_packet[note_packet_size - 1] = checksum;
	
	protocol_uart_tx((uint32_t)note_packet, note_packet_size, (SPI_CMD_DATA_TYPE)DATA_TYPE_PALM_REPLY);
}

/* Original image export must finish before SDK liveness reuses the buffers.
* Keep the existing public signature; metadata is sent separately afterwards. */
void protocol_check_debug_image(uint32_t raw_img_addr, uint32_t img_w, uint32_t img_h,
								uint32_t jpg_addr, uint32_t jpg_size, ALGO_RESULT *p_algo_result)
{
	(void)p_algo_result;
	if (!hxpalm_dbg_get_upload_img_enable())
		return;
	if (hxpalm_dbg_get_upload_img_if() == SPI && raw_img_addr != 0)
		app_spi_write(raw_img_addr, img_w * img_h, DATA_TYPE_RAW_IMG);
	else if (hxpalm_dbg_get_upload_img_if() == UART && jpg_addr != 0)
		protocol_note_jpeg(img_tmp, TX_NOTE_COMMON_SIZE + jpg_size, jpg_addr, jpg_size);
}

static void protocol_check_debug_meta(ALGO_RESULT *result)
{
	if (!hxpalm_dbg_get_upload_img_enable())
		return;
	if (hxpalm_dbg_get_upload_img_if() == SPI)
		app_spi_write((uint32_t)(uintptr_t)result, sizeof(*result), DATA_TYPE_PALM_METADATA);
	else if (hxpalm_dbg_get_upload_img_if() == UART)
		protocol_note_meta(img_tmp, TX_NOTE_COMMON_SIZE + sizeof(*result), result);
}

static void protocol_pair_put_le(uint8_t *p, uint32_t value, unsigned bytes)
{
	for (unsigned i = 0; i < bytes; ++i)
		p[i] = (uint8_t)(value >> (i * 8));
}

static uint32_t protocol_pair_crc32(const uint8_t *data, uint32_t bytes)
{
	uint32_t crc = 0xffffffffU;
	for (uint32_t i = 0; i < bytes; ++i) {
		if ((i & 4095U) == 0)
			wdt_refresh();
		crc ^= data[i];
		for (unsigned bit = 0; bit < 8; ++bit)
			crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
	}
	return ~crc;
}

static uint32_t protocol_pair_note_begin(uint8_t nid, uint32_t body_size)
{
	uint32_t size = TX_NOTE_COMMON_SIZE + body_size;
	protocol_init_note_packet(img_tmp, size);
	img_tmp[TX_MSGID_OFFSET] = MID_NOTE;
	img_tmp[TX_DATASIZE_MSB_OFFSET] = (body_size + 1U) >> 8;
	img_tmp[TX_DATASIZE_LSB_OFFSET] = (body_size + 1U) & 0xffU;
	img_tmp[TX_NOTE_NID_OFFSET] = nid;
	return size;
}

static int32_t protocol_pair_note_send(uint32_t size)
{
	uint8_t parity;
	protocol_generate_xorchecksum(img_tmp + TX_MSGID_OFFSET,
								size - TX_MSGID_OFFSET - 1U, &parity);
	img_tmp[size - 1U] = parity;
	wdt_refresh();
	int32_t sent = protocol_uart_tx((uint32_t)(uintptr_t)img_tmp, size,
								DATA_TYPE_PALM_REPLY);
	wdt_refresh();
	return sent == (int32_t)size ? API_SUCC : API_ERROR;
}

static int32_t protocol_note_raw_plane(uint32_t frame, uint8_t plane,
									const uint8_t *raw, uint16_t height)
{
	uint32_t total = 640U * height;
	uint32_t crc = protocol_pair_crc32(raw, total);
	for (uint32_t offset = 0; offset < total; offset += PAIR_RAW_CHUNK_BYTES) {
		uint32_t bytes = total - offset;
		if (bytes > PAIR_RAW_CHUNK_BYTES)
			bytes = PAIR_RAW_CHUNK_BYTES;
		uint32_t size = protocol_pair_note_begin(6, PAIR_RAW_HEADER_BYTES + bytes);
		uint8_t *p = img_tmp + TX_NOTE_DATA_OFFSET;
		p[0] = 1;
		p[1] = plane;
		protocol_pair_put_le(p + 2, 640, 2);
		protocol_pair_put_le(p + 4, height, 2);
		protocol_pair_put_le(p + 6, frame, 4);
		protocol_pair_put_le(p + 10, total, 4);
		protocol_pair_put_le(p + 14, offset, 4);
		protocol_pair_put_le(p + 18, crc, 4);
		memcpy(p + PAIR_RAW_HEADER_BYTES, raw + offset, bytes);
		if (protocol_pair_note_send(size) != API_SUCC)
			return API_ERROR;
	}
	return API_SUCC;
}

static int32_t protocol_export_pair(const IMG_INFO *image, uint32_t *frame)
{
	*frame = 0;
	if (!hxpalm_dbg_get_upload_img_enable() || hxpalm_dbg_get_upload_img_if() != UART)
		return API_SUCC;
	if (!image->raw_addr1 || !image->raw_addr2 || image->img_w != 640 || image->img_h != 368)
		return API_ERROR;
	if (++debug_pair_frame_id == 0)
		++debug_pair_frame_id;
	*frame = debug_pair_frame_id;
	if (protocol_note_raw_plane(*frame, 1, (const uint8_t *)(uintptr_t)image->raw_addr1, 368) != API_SUCC)
		return API_ERROR;
	return protocol_note_raw_plane(*frame, 2, (const uint8_t *)(uintptr_t)image->raw_addr2, 480);
}

static int32_t protocol_note_pair_result(uint32_t frame, uint8_t operation,
										int32_t algorithm_ret, const ALGO_RESULT *result)
{
	if (!frame)
		return API_SUCC;
	uint32_t size = protocol_pair_note_begin(7, PAIR_RESULT_HEADER_BYTES + sizeof(*result));
	uint8_t *p = img_tmp + TX_NOTE_DATA_OFFSET;
	p[0] = 1;
	p[1] = operation;
	protocol_pair_put_le(p + 2, frame, 4);
	protocol_pair_put_le(p + 6, (uint32_t)algorithm_ret, 4);
	memcpy(p + PAIR_RESULT_HEADER_BYTES, result, sizeof(*result));
	return protocol_pair_note_send(size);
}
/* End paired raw UART export. */

/* Both DMA frames must finish before any SDK call can reuse the shared arena. */
int32_t protocol_capture_pair(IMG_INFO *image, uint32_t *jpg_addr, uint32_t *jpg_size)
{
	app_dp_cfg_t cfg = {0};
	uint8_t *buffers[2] = {algo_sensor1_1092_buffer(), algo_sensor2_0360_buffer()};
	const uint32_t heights[2] = {368, 480};
	uint32_t first_jpg = 0, first_jpg_size = 0;
	int32_t ret = API_ERROR;
	bool have_cfg = false;
	unsigned stage = 0;

	memset(image, 0, sizeof(*image));
	*jpg_addr = 0;
	*jpg_size = 0;
	if (HxHalDpGetCfg(&cfg) != API_SUCC)
		goto restore;
	have_cfg = true;
	if (!buffers[0] || !buffers[1] || ((uintptr_t)buffers[0] & 31) ||
		((uintptr_t)buffers[1] & 31) || buffers[1] != buffers[0] + 640 * 368)
		goto restore;

	for (stage = 0; stage < 2; ++stage)
	{
		uint32_t raw = 0, width = 0, height = 0, jpg = 0, size = 0;
		uint32_t bytes = 640 * heights[stage];
		bool illuminate = true;
		sensordplib_stop_capture();
		/* Clean old SDK/CPU cache lines before handing this range to DMA. */
		hx_CleanDCache_by_Addr((void *)buffers[stage], bytes);
		hx_InvalidateDCache_by_Addr((void *)buffers[stage], bytes);
		if (HxHalSensorSetStrobe(false) != API_SUCC ||
			HxHalSensorActive(stage ? SENSOR_TYPE_HM0360 : SENSOR_TYPE_HM1092) != API_SUCC)
			goto restore;
		cfg.wdma3 = (uint32_t)(uintptr_t)buffers[stage];
		if (HxHalDpSetCfg(&cfg) != API_SUCC || HxHalDpActivePath() != API_SUCC ||
			HxHalDpSetPath(stage ? DP_RAW_GRAY8 : DP_JPEG_RAW) != API_SUCC)
			goto restore;
		if (stage && app_get_night_scene(&illuminate) != API_SUCC)
			goto restore;

		if (HxHalSensorSetStrobe(illuminate) != API_SUCC)
			goto restore;
		board_delay_ms(25);
		wdt_refresh();

		if (HxHalDpCaptureFrame() != API_SUCC)
			goto restore;
		/*
		 * ActivePath leaves sensor control in reset, so the stream-on above
		 * ran without MCLK. CaptureFrame releases the clock; open the stream
		 * again now, then wait for this frame.
		 */
		if (SensorMgrSetStream(false) != SENSOR_OK ||
			SensorMgrSetStream(true) != SENSOR_OK)
			goto restore;
		xprintf("[CAP] pair stage=%u %s getframe\r\n",
			stage, stage ? "HM0360" : "HM1092");
		if (HxHalDpGetFrame(&raw, &width, &height, &jpg, &size) != API_SUCC)
			goto restore;

  		app_spi_write(cfg.wdma3, width * height, DATA_TYPE_RAW_IMG);//derek

		sensordplib_stop_capture();
		if (HxHalSensorSetStrobe(false) != API_SUCC)
			goto restore;
		if (raw != cfg.wdma3 || width != 640 || height != heights[stage])
			goto restore;
		hx_InvalidateDCache_by_Addr((void *)buffers[stage], bytes);

		if(!stage) swisp_gamma_apply((uint8_t*)cfg.wdma3, width, height);

		if (stage == 0)
		{
			if (jpg != cfg.wdma2 || size == 0 || size > WDMA2_SLOT_SIZE)
				goto restore;
			first_jpg = jpg;
			first_jpg_size = size;
			hx_InvalidateDCache_by_Addr((void *)(uintptr_t)jpg, size);
		}
	}
	xprintf("capture end");
	ret = API_SUCC;

restore:
	/* Restore the IR sensor/I2C selection for AE, without arming another DMA. */
	sensordplib_stop_capture();
	if (HxHalSensorSetStrobe(false) != API_SUCC)
		ret = API_ERROR;
	if (HxHalSensorActive(SENSOR_TYPE_HM1092) != API_SUCC)
		ret = API_ERROR;
	if (HxHalSensorSetStrobe(false) != API_SUCC)
		ret = API_ERROR;
	if (have_cfg)
	{
		cfg.wdma3 = (uint32_t)(uintptr_t)buffers[1];
		if (HxHalDpSetCfg(&cfg) != API_SUCC)
			ret = API_ERROR;
	}
	if (HxHalDpActivePath() != API_SUCC || HxHalDpSelectPath(DP_JPEG_RAW) != API_SUCC)
		ret = API_ERROR;
	if (ret != API_SUCC)
	{
		dbg_printf(DBG_LESS_INFO, "[PAIR] capture/restore failed at stage %u\n", stage);
		return API_ERROR;
	}
	image->raw_addr1 = (uint32_t)(uintptr_t)buffers[0];
	image->raw_addr2 = (uint32_t)(uintptr_t)buffers[1];
	image->img_w = 640;
	image->img_h = 368;
	*jpg_addr = first_jpg;
	*jpg_size = first_jpg_size;
	return API_SUCC;
}

void protocol_reply_enroll_by_id(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	IMG_INFO img_info = {};
	bool ae_initialized = false;
	uint32_t debug_frame_id = 0;
	ALGO_RESULT algo_result = {.target_type = pix_detect_target_type_undefine};
	MSG_ENROLL_BY_ID enroll_data = {};
	uint32_t raw_img_addr = 0, img_w = 0, img_h = 0, jpg_addr = 0, jpg_size = 0;
	uint32_t cal_timeout1 = 0, end_timeout = 0;
	uint32_t note_packet_size = TX_NOTE_COMMON_SIZE + sizeof(MSG_NOTE);
	int32_t ret;
	uint16_t reply_len = TX_MID_SIZE + TX_RESULT_SIZE; 
	uint8_t note_packet[TX_NOTE_COMMON_SIZE + sizeof(MSG_NOTE)];

	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];

	/* legacy host (5B: user_id+timeout) -> type stays undefine (auto by image);
	* new host (6B: +type) -> use the supplied type. */
	uint16_t rx_payload_size = (recv_packet[RX_DATASIZE_MSB_OFFSET] << 8) | recv_packet[RX_DATASIZE_LSB_OFFSET];
	size_t enroll_copy_size = (rx_payload_size < sizeof(MSG_ENROLL_BY_ID)) ? rx_payload_size : sizeof(MSG_ENROLL_BY_ID);
	enroll_data.type = pix_detect_target_type_undefine;
	memcpy(&enroll_data,&recv_packet[RX_ENROLL_BY_ID_USER_ID_OFFSET],enroll_copy_size);
	end_timeout = enroll_data.timeout * ONE_SEC_FRAMES;

	dbg_printf(DBG_LESS_INFO, "[ENROLL] forced type(0:face 3:palm 100:auto): %d \n", enroll_data.type);

	dbg_printf(DBG_LESS_INFO, "[ENROLL] enroll_data.user_id: %d \n", enroll_data.user_id);
	dbg_printf(DBG_LESS_INFO, "[ENROLL] timeout: %d \n", enroll_data.timeout);
	dbg_printf(DBG_LESS_INFO, "[ENROLL] Reply data size : %u\r\n", reply_packet_size);

	InitAE();
	getAEParameters(&ae_param);
	ae_param.targetDN = ENROLL_AE_TARGET;
	ae_param.black_lv = 0x00;
	ae_param.converge_out_ratio = 35;
	ae_param.converge_in_ratio = 35;
	setAEParameters(&ae_param);

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	do
	{
		wdt_refresh();

		dbg_printf(DBG_LESS_INFO, "[ENROLL] START\r\n");

		cal_timeout1 = app_timer_get_current_time_ms();


		if (protocol_capture_pair(&img_info, &jpg_addr, &jpg_size) != API_SUCC)
		{
			ret = SDK_CODE_INVALID_STATUS;
			break;
		}
		raw_img_addr = img_info.raw_addr1;
		img_w = img_info.img_w;
		img_h = img_info.img_h;
		if (!ae_initialized)
		{
			dp_reset(img_info, &algo_result);
			ae_initialized = true;
		}

		memset(&algo_result, 0, sizeof(algo_result));
		algo_result.target_type = pix_detect_target_type_undefine;
		/* Original IR is exported before liveness can overwrite either image. */
		protocol_check_debug_image(raw_img_addr, img_w, img_h, jpg_addr, jpg_size, &algo_result);
		if (protocol_export_pair(&img_info, &debug_frame_id) != API_SUCC)
		{
			ret = SDK_CODE_INVALID_STATUS;
			break;
		}
		ret = algo_enroll(img_info, &algo_result, &enroll_data);
		protocol_check_debug_meta(&algo_result);
		if (protocol_note_pair_result(debug_frame_id, 0x1c, ret, &algo_result) != API_SUCC)
		{
			ret = SDK_CODE_INVALID_STATUS;
			break;
		}

		app_spi_write(jpg_addr, jpg_size, DATA_TYPE_JPG);

		protocol_note_state(note_packet, note_packet_size, img_w, img_h, &algo_result);

		if (ret == SDK_CODE_OK || ret == SDK_CODE_REPEATED_ENROLL 
			|| ret == SDK_CODE_MEMORY_NOMEMORY || ret == SDK_CODE_REPEATED_ID)
		{
			break;
		}

		end_timeout --;
		if (end_timeout == 0)
		{
			ret = SDK_CODE_TIMEOUT;
			break;
		}

		dbg_printf(DBG_LESS_INFO, "[ENROLL] END\r\n");
	} while (end_timeout != 0);

	switch (ret)
	{
		case SDK_CODE_OK:
			dbg_printf(DBG_MORE_INFO, "[ENROLL] reply enroll success\r\n");
			reply_packet[TX_RESULT_OFFSET] = MR_SUCCESS;
			break;
		case SDK_CODE_REPEATED_ENROLL:
			dbg_printf(DBG_MORE_INFO, "[ENROLL] reply enroll fail, repeated enroll\r\n");
			reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_FACEENROLLED;
			break;
		case SDK_CODE_MEMORY_NOMEMORY:
			dbg_printf(DBG_MORE_INFO, "[ENROLL] reply enroll fail, no memory\r\n");
			reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_MAXUSER;
			break;
		case SDK_CODE_TIMEOUT:
			dbg_printf(DBG_MORE_INFO, "[ENROLL] reply enroll fail, timeout\r\n");
			reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_TIMEOUT;
			break;
		case SDK_CODE_REPEATED_ID:
			dbg_printf(DBG_MORE_INFO, "[ENROLL] reply repeated id\r\n");
			reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_REPEATED_ID;
			break;
		default:
			dbg_printf(DBG_MORE_INFO, "[ENROLL] reply enroll fail, unknown reason\r\n");
			reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_UNKNOWNREASON;
			break;
	}

	reply_packet[TX_DATASIZE_MSB_OFFSET] = (reply_len >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = reply_len & 0xFF;

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE, &checksum);

	reply_packet[TX_ENROLL_PALM_CHECKSUM_OFFSET] = checksum;

	dbg_printf(DBG_MORE_INFO, "[MID ENROLL PALM]CheckSum:%02x\r\n", checksum);


	protocol_printf_data(reply_packet, reply_packet_size);
}

void protocol_reply_verify(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	IMG_INFO img_info = {};
	bool ae_initialized = false;
	uint32_t debug_frame_id = 0;
	ALGO_RESULT algo_result = {.target_type = pix_detect_target_type_undefine};
	MSG_VERIFY  verify_data = {};
	MSG_REPLY_COMMON_RESULT    reply_verify_data = {};
	uint32_t	raw_img_addr = 0, img_w = 0, img_h = 0, jpg_addr = 0, jpg_size = 0;
	uint32_t	cal_timeout1 = 0, end_timeout = 0;
	uint32_t	note_packet_size = TX_NOTE_COMMON_SIZE + sizeof(MSG_NOTE);
	int32_t		ret;
	uint16_t	reply_len = sizeof(MSG_REPLY_COMMON_RESULT) + TX_MID_SIZE + TX_RESULT_SIZE; // size of mid and result;
	uint8_t		note_packet[TX_NOTE_COMMON_SIZE + sizeof(MSG_NOTE)];

	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];

	/* legacy host (1B: timeout) -> type undefine (auto); new host (2B: +type). */
	{
		uint16_t rx_payload_size = (recv_packet[RX_DATASIZE_MSB_OFFSET] << 8) | recv_packet[RX_DATASIZE_LSB_OFFSET];
		verify_data.type    = pix_detect_target_type_undefine;
		verify_data.timeout = recv_packet[RX_VERIFY_TIMEOUT_OFFSET];
		if (rx_payload_size >= sizeof(MSG_VERIFY))
		{
			verify_data.type = recv_packet[RX_VERIFY_TIMEOUT_OFFSET + 1];
		}
	}
	end_timeout = verify_data.timeout * ONE_SEC_FRAMES; // 1 sec = 4~5 frame

	dbg_printf(DBG_LESS_INFO, "[VERIFY] timeout: %d  forced type(0:face 3:palm 100:auto): %d\n", end_timeout, verify_data.type);
	
	InitAE();
	/* Get AE parameters (optional) */
	getAEParameters(&ae_param);
	ae_param.targetDN = VERIFY_AE_TARGET;
	ae_param.black_lv = 0x00;
	ae_param.converge_out_ratio = 25;
	ae_param.converge_in_ratio = 15;
	setAEParameters(&ae_param);

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	do
	{
		wdt_refresh();

		dbg_printf(DBG_LESS_INFO, "[VERIFY] START\r\n");

		cal_timeout1 = app_timer_get_current_time_ms();

		if (protocol_capture_pair(&img_info, &jpg_addr, &jpg_size) != API_SUCC)
		{
			ret = SDK_CODE_INVALID_STATUS;
			break;
		}
		raw_img_addr = img_info.raw_addr1;
		img_w = img_info.img_w;
		img_h = img_info.img_h;
		if (!ae_initialized)
		{
			dp_reset(img_info, &algo_result);
			ae_initialized = true;
		}

		memset(&algo_result, 0, sizeof(algo_result));
		algo_result.target_type = pix_detect_target_type_undefine;
		/* Original IR is exported before liveness can overwrite either image. */
		protocol_check_debug_image(raw_img_addr, img_w, img_h, jpg_addr, jpg_size, &algo_result);
		if (protocol_export_pair(&img_info, &debug_frame_id) != API_SUCC)
		{
			ret = SDK_CODE_INVALID_STATUS;
			break;
		}

		ret = algo_verify(img_info, &algo_result, &reply_verify_data, verify_data.type);
		protocol_check_debug_meta(&algo_result);
		if (protocol_note_pair_result(debug_frame_id, 0x12, ret, &algo_result) != API_SUCC)
		{
			ret = SDK_CODE_INVALID_STATUS;
			break;
		}
		protocol_note_state(note_packet, note_packet_size, img_w, img_h, &algo_result);
		app_spi_write(jpg_addr, jpg_size, DATA_TYPE_JPG);
		if (ret == SDK_CODE_OK || ret == SDK_CODE_REPEATED_ENROLL || ret == SDK_CODE_MEMORY_NOMEMORY)
		{
			break;
		}


		end_timeout --;
		if (end_timeout == 0)
		{
			ret = SDK_CODE_TIMEOUT;
		}

		dbg_printf(DBG_LESS_INFO, "[VERIFY] END\r\n");
	} while (end_timeout != 0);

	switch (ret)
	{
		case SDK_CODE_OK:
			dbg_printf(DBG_MORE_INFO, "[VERIFY] reply verify success \r\n");
			reply_packet[TX_RESULT_OFFSET] = MR_SUCCESS;
			break;
		case SDK_CODE_TIMEOUT:
			dbg_printf(DBG_MORE_INFO, "[VERIFY] reply verify fail,due to timeout \r\n");
			reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_TIMEOUT;
			break;
		case SDK_CODE_MATCH_ERROR:
			dbg_printf(DBG_MORE_INFO, "[VERIFY] reply verify fail,due to unknow user \r\n");
			reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_UNKNOWNUSER;
			break;
		default:
			dbg_printf(DBG_MORE_INFO, "[VERIFY] reply verify fail,due to unknow reason \r\n");
			reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_UNKNOWNREASON;
			break;
	}
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (reply_len >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = reply_len & 0xFF;

	memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], &reply_verify_data, sizeof(reply_verify_data));

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + sizeof(reply_verify_data), &checksum);

	dbg_printf(DBG_MORE_INFO, "[MID VERIFY]CheckSum:%02x\r\n", checksum);

	reply_packet[TX_VERIFY_PALM_CHECKSUM_OFFSET] = checksum;


	protocol_printf_data(reply_packet, reply_packet_size);
}

void protocol_reply_delete_all_user(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	int ret;

	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];
	uint16_t reply_len = TX_MID_SIZE + TX_RESULT_SIZE; // size of mid and result;

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	ret = (algo_unregister_all_info() == SDK_CODE_OK) ? (MR_SUCCESS) : (MR_FAILED4_UNKNOWNREASON);

	reply_packet[TX_DATASIZE_MSB_OFFSET] = (reply_len >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = reply_len & 0xFF;

	reply_packet[TX_RESULT_OFFSET] = ret;
	
	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE, &checksum);

	dbg_printf(DBG_MORE_INFO, "[MID DELETE ALL USER]CheckSum:%02x\r\n", checksum);

	reply_packet[TX_DELETE_ALL_USER_CHECKSUM_OFFSET] = checksum;
	
	protocol_printf_data(reply_packet, reply_packet_size);

}

void protocol_reply_firmware_version(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	MSG_REPLY_VERSION_DATA module_fw_version = {};

	uint8_t fw_version[VERSION_INFO_BUFFER_SIZE] = FIRMWARE_VER; // SDK_Version

	memcpy(module_fw_version.version_info, fw_version, VERSION_INFO_BUFFER_SIZE);

	uint16_t reply_len = sizeof(module_fw_version) + TX_MID_SIZE + TX_RESULT_SIZE;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (reply_len >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = reply_len & 0xFF;

	reply_packet[TX_RESULT_OFFSET] = REPLY_SUCCESS;

	memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], &module_fw_version, sizeof(module_fw_version));

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + sizeof(module_fw_version), &checksum);

	reply_packet[TX_VERSION_OFFSET] = checksum;

	dbg_printf(DBG_MORE_INFO, "[MID GET VERSION] CheckSum:%x\r\n", checksum);

#ifdef DBG_MODE
	protocol_printf_data(reply_packet, reply_packet_size);
#endif
}

//TODO protocol_reply_lib_version
void protocol_reply_lib_version(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);
	MSG_REPLY_VERSION_DATA module_lib_version = {};
	
	algo_common_get_lib((char *)module_lib_version.version_info,VERSION_INFO_BUFFER_SIZE);

	uint16_t reply_len = sizeof(module_lib_version) + TX_MID_SIZE + TX_RESULT_SIZE;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (reply_len >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = reply_len & 0xFF;

	reply_packet[TX_RESULT_OFFSET] = REPLY_SUCCESS;

	memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], &module_lib_version, sizeof(module_lib_version));

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + sizeof(module_lib_version), &checksum);

	reply_packet[TX_VERSION_OFFSET] = checksum;

	dbg_printf(DBG_MORE_INFO, "[MID GET LIB VERSION] CheckSum:%x\r\n", checksum);

#ifdef DBG_MODE
	protocol_printf_data(reply_packet, reply_packet_size);
#endif

}

void protocol_reply_debug_menu_item(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	int ret;
	uint16_t data_size;

	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];
	MSG_DEBUG_MENU_ITEM item;

	memcpy(&item, &recv_packet[RX_DATASIZE_DATA_OFFSET], sizeof(MSG_DEBUG_MENU_ITEM));
	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);
	dbg_printf(DBG_MORE_INFO, "enter debug item: %d\r\n", item.p0);
	ret = hxpalm_debug_menu_item(&item);
	
	data_size = TX_MID_SIZE + TX_RESULT_SIZE;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;
	reply_packet[TX_RESULT_OFFSET] = ret;

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE, &checksum);
	reply_packet[TX_THRESHOLD_LEVEL_CHECKSUM_OFFSET] = checksum;

}

uint16_t protocol_reply_upload_a_fea_file(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_bufsize)
{
	int ret;
	uint16_t fea_size = 0;
	uint16_t payload_size = 0;
	uint16_t checksum_offset = 0;
	MSG_COMMAON_HEADER upload_fea_data = {};
	MSG_REPLY_UPLOAD_FEA reply_upload_fea_data;
	memset(&reply_upload_fea_data, 0x00, sizeof(reply_upload_fea_data));
	memcpy(&upload_fea_data,&recv_packet[RX_COMMON_TYPE_OFFSET],sizeof(MSG_COMMAON_HEADER));
	wdt_refresh();

	// Parse incoming packet
	SyncWord = (recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8) | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];

	// Init reply packet
	protocol_init_reply_packet(reply_packet, reply_packet_bufsize, SyncWord, MsgID);

	ret = algo_upload_palm_fea_file(&upload_fea_data, &reply_upload_fea_data);
	switch (upload_fea_data.type)
	{
		case pix_detect_target_type_hand:
			fea_size = UPLOAD_PALM_FEA_SIZE;
			break;
		case pix_detect_target_type_face:
			fea_size = UPLOAD_FACE_FEA_SIZE;
			break;
		default:
			fea_size = 0;
			break;
	}
	// payload = fea only (no type)
	payload_size = fea_size;
	data_size = payload_size + TX_MID_SIZE + TX_RESULT_SIZE;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = (data_size & 0xFF);

	switch (ret)
	{
		case SDK_CODE_OK:
			reply_packet[TX_RESULT_OFFSET] = MR_SUCCESS;
			break;
		case SDK_CODE_MATCH_ERROR:
			reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_UNKNOWNUSER;
			break;
		default:
			reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_UNKNOWNREASON;
			break;
	}

	if (ret == SDK_CODE_OK && fea_size > 0)
	{
		memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], reply_upload_fea_data.buf, fea_size);
	}

	// checksum
	checksum_offset = TX_REPLY_DATA_OFFSET + payload_size;
	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + payload_size, &checksum);
	reply_packet[checksum_offset] = checksum;

#ifdef DBG_MODE
	protocol_printf_data(reply_packet, checksum_offset + TX_CHECKSUM_SIZE);
#endif
	return checksum_offset + TX_CHECKSUM_SIZE;
}

void protocol_reply_start_ota(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	int ret;

	wdt_stop();

	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	protocol_printf_data(reply_packet, reply_packet_size);

	ret = REPLY_SUCCESS;

	data_size = TX_MID_SIZE + TX_RESULT_SIZE; // size of mid and result;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;

	reply_packet[TX_RESULT_OFFSET] = ret;

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE, &checksum);

	dbg_printf(DBG_MORE_INFO, "[MID START OTA]CheckSum:%02x\r\n", checksum);

	reply_packet[TX_DELETE_ALL_USER_CHECKSUM_OFFSET] = checksum;

#ifdef DBG_MODE
	protocol_printf_data(reply_packet, reply_packet_size);
#endif
}

void protocol_reply_key_exchange_request(uint8_t *header_buf, uint32_t header_buf_size, uint8_t *reply_packet, uint32_t* reply_packet_size,ENCRYPT_MODE* security_mode)
{
	uint16_t data_size;
	int ret = SDK_CODE_OK;
	int key_type = header_buf[RX_KEY_TYPE_OFFSET];
	MSG_ENC_PERMANENT_KEY rx_permanent_key={0};
	MSG_ENC_SESSION_KEY rx_session_key={0};

	SyncWord = header_buf[RX_SYNCWORD_MSB_OFFSET] << 8 | header_buf[RX_SYNCWORD_LSB_OFFSET];
	MsgID = header_buf[RX_MSGID_OFFSET];
	
	switch (key_type)
	{
		case PERMANENT_KEY:
		{
			*reply_packet_size += sizeof(MSG_ENC_PERMANENT_KEY);
			protocol_init_reply_packet(reply_packet, *reply_packet_size, SyncWord, MsgID);
			
			data_size = TX_MID_SIZE + TX_RESULT_SIZE + sizeof(MSG_ENC_PERMANENT_KEY);
			reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
			reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;

			memcpy(&rx_permanent_key,&header_buf[RX_KEY_TYPE_OFFSET],sizeof(MSG_ENC_PERMANENT_KEY));
			
			if(rx_permanent_key.key_len!=PERMANENT_KEY_SIZE)
			{
				reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_INVALIDPARAM;
			}
			else
			{
				security_permanent_key_exchange(rx_permanent_key.permanent_key);
				reply_packet[TX_RESULT_OFFSET] = REPLY_SUCCESS;
			}
			
			memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], &rx_permanent_key, sizeof(MSG_ENC_PERMANENT_KEY));
			protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + sizeof(MSG_ENC_PERMANENT_KEY), &checksum);
			break;
		}
		case SESSION_KEY:
		{   
			MSG_ENC_SESSION_KEY tx_session_key={};
			*security_mode = MODE_GCM_ENCRYPTED;
			*reply_packet_size += sizeof(MSG_ENC_SESSION_KEY);
			protocol_init_reply_packet(reply_packet, *reply_packet_size, SyncWord, MsgID);

			data_size = TX_MID_SIZE + TX_RESULT_SIZE + sizeof(MSG_ENC_SESSION_KEY);
			reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
			reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;
			
			memcpy(&rx_session_key,&header_buf[RX_KEY_TYPE_OFFSET],sizeof(MSG_ENC_SESSION_KEY));
			tx_session_key = rx_session_key;
			memset(tx_session_key.salt,0x00,SALT_SIZE);

			if (rx_session_key.key_len!=SALT_SIZE)
			{
				reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_INVALIDPARAM;
			}
			else
			{
				reply_packet[TX_RESULT_OFFSET] = REPLY_SUCCESS;
				security_rnd_number_exchange(rx_session_key.salt,tx_session_key.salt);
			}

			memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], &tx_session_key, sizeof(MSG_ENC_SESSION_KEY));
			protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + sizeof(MSG_ENC_SESSION_KEY), &checksum);
			security_generate_session_key();
			break;
		} 
	}

	reply_packet[*reply_packet_size - 1] = checksum;
}

void protocol_reply_enc_key_verification(uint8_t *header_buf, uint32_t header_buf_size, uint8_t *reply_packet, uint32_t* reply_packet_size)
{
	uint16_t data_size;
	MSG_ENC_KEY_VERIFICATION enc_key={};
	int ret = SDK_CODE_OK;
	int key_type = header_buf[RX_KEY_TYPE_OFFSET];
	int verify_type = header_buf[RX_KEY_VERIFY_TYPE_OFFSET]; 

	SyncWord = header_buf[RX_SYNCWORD_MSB_OFFSET] << 8 | header_buf[RX_SYNCWORD_LSB_OFFSET];
	MsgID = header_buf[RX_MSGID_OFFSET];
	
	switch (key_type)
	{
		case PERMANENT_KEY:
		{
			*reply_packet_size += sizeof(MSG_ENC_KEY_VERIFICATION);
			protocol_init_reply_packet(reply_packet, *reply_packet_size, SyncWord, MsgID);
			
			enc_key.key_type = PERMANENT_KEY;
			enc_key.verify_type = 0;
			data_size = TX_MID_SIZE + TX_RESULT_SIZE + sizeof(MSG_ENC_KEY_VERIFICATION);
			reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
			reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;

			int ret = security_key_verification(PERMANENT_KEY,enc_key.verify_data);
			reply_packet[TX_RESULT_OFFSET] = ret;
			memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], &enc_key, sizeof(MSG_ENC_KEY_VERIFICATION));
			protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + sizeof(MSG_ENC_KEY_VERIFICATION), &checksum);
			break;
		}
		case SESSION_KEY:
		{
			*reply_packet_size += sizeof(MSG_ENC_KEY_VERIFICATION);
			protocol_init_reply_packet(reply_packet, *reply_packet_size, SyncWord, MsgID);

			enc_key.key_type = SESSION_KEY;
			enc_key.verify_type = 0;
			data_size = TX_MID_SIZE + TX_RESULT_SIZE + sizeof(MSG_ENC_KEY_VERIFICATION);
			reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
			reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;
			
			int ret = security_key_verification(SESSION_KEY,enc_key.verify_data);
			reply_packet[TX_RESULT_OFFSET] = ret;
			memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], &enc_key, sizeof(MSG_ENC_KEY_VERIFICATION));
			protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + sizeof(MSG_ENC_KEY_VERIFICATION), &checksum);
			break;
		}

	};

	reply_packet[*reply_packet_size - 1] = checksum;

#ifdef DBG_MODE
	protocol_printf_data(reply_packet, *reply_packet_size);
#endif
}

void protocol_reply_init_encryption(uint8_t *header_buf, uint32_t header_buf_size, uint8_t *reply_packet, uint32_t reply_packet_size,ENCRYPT_MODE* security_mode)
{
	MSG_INIT_ENCRYPTION_DATA init_encrypt = {};
	int ret;

	SyncWord = header_buf[RX_SYNCWORD_MSB_OFFSET] << 8 | header_buf[RX_SYNCWORD_LSB_OFFSET];
	MsgID = header_buf[RX_MSGID_OFFSET];

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	memcpy(&init_encrypt, &header_buf[RX_DATASIZE_DATA_OFFSET], sizeof(MSG_INIT_ENCRYPTION_DATA));

	if (init_encrypt.mode == MODE_ECB_ENCRYPTED)
	{
		*security_mode = MODE_ECB_ENCRYPTED;
		security_set_init_enc_seed(init_encrypt.seed);
	}

	uint16_t data_size = TX_MID_SIZE + TX_RESULT_SIZE + sizeof(MSG_INIT_ENCRYPTION_DATA); /*TODO: +encrypt SN NUMBER*/
	
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;
	reply_packet[TX_RESULT_OFFSET] = REPLY_SUCCESS;
	memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], &init_encrypt, sizeof(MSG_INIT_ENCRYPTION_DATA));
	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + sizeof(MSG_INIT_ENCRYPTION_DATA), &checksum);
	reply_packet[reply_packet_size - 1] = checksum;
#ifdef DBG_MODE
	protocol_printf_data(reply_packet,reply_packet_size);
#endif
}

void protocol_reply_set_release_enc_key(uint8_t *header_buf, uint32_t header_buf_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	int ret = SDK_CODE_OK;
	MSG_ENC_KEY_NUMBER_DATA enc_key = {};
	SyncWord = header_buf[RX_SYNCWORD_MSB_OFFSET] << 8 | header_buf[RX_SYNCWORD_LSB_OFFSET];
	MsgID = header_buf[RX_MSGID_OFFSET];
	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	memcpy(&enc_key.enc_key_number, &header_buf[RX_DATASIZE_DATA_OFFSET], sizeof(enc_key.enc_key_number));

	//ret = hxpalm_storage_enc_key(&enc_key);

	ret = security_set_rel_enc_key(enc_key.enc_key_number, sizeof(enc_key.enc_key_number));

	if (ret == SDK_CODE_OK)
	{
		reply_packet[TX_RESULT_OFFSET] = MR_SUCCESS;
	}
	else
	{
		reply_packet[TX_RESULT_OFFSET] = MR_REJECTED;
	}

	uint16_t data_size = TX_MID_SIZE + TX_RESULT_SIZE; // size of mid and result;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;
	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE, &checksum);
	reply_packet[reply_packet_size - 1] = checksum;
#ifdef DBG_MODE
	protocol_printf_data(reply_packet,reply_packet_size);
#endif
}

void protocol_send_decrypt_fail(uint8_t *reply_packet, uint32_t *reply_packet_size)
{
	uint16_t data_size = ERR_STATUS_SIZE;
	reply_packet[TX_SYNCWORD_MSB_OFFSET] = RX_SYNCWORD0;
	reply_packet[TX_SYNCWORD_LSB_OFFSET] = RX_SYNCWORD1;
	reply_packet[TX_MSGID_OFFSET] = MID_ENC_PACKET;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;
	reply_packet[TX_SEC_ERR_STATUS] = DECRYPTION_FAIL;

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_DATA_LEN_SIZE+TX_MSGID_SIZE+data_size, &checksum);
	data_size += RX_HEADER_SIZE+RX_CHECKSUM_SIZE;
	reply_packet[data_size-1] = checksum;
	*reply_packet_size = data_size;

#ifdef DBG_MODE
	protocol_printf_data(reply_packet,*reply_packet_size);
#endif
}

void protocol_send_update_request(uint8_t *reply_packet, uint32_t *reply_packet_size)
{
	int ret;
	MSG_UPDATE_REQUEST update_request = {.key_type = SESSION_KEY};
	uint16_t data_size = sizeof(MSG_UPDATE_REQUEST); // size of mid and result;
	
	security_init_session_key();

	reply_packet[RX_SYNCWORD_MSB_OFFSET] = RX_SYNCWORD0;
	reply_packet[RX_SYNCWORD_LSB_OFFSET] = RX_SYNCWORD1;
	reply_packet[RX_MSGID_OFFSET] = MID_KEY_UPDATE_REQUEST;
	reply_packet[RX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[RX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;
	reply_packet[RX_DATASIZE_DATA_OFFSET] = update_request.key_type;

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_DATA_LEN_SIZE+TX_MSGID_SIZE+data_size, &checksum);
	data_size += RX_HEADER_SIZE+RX_CHECKSUM_SIZE;
	reply_packet[data_size-1] = checksum;
	*reply_packet_size = data_size;

#ifdef DBG_MODE
	protocol_printf_data(reply_packet,*reply_packet_size);
#endif
}

void protocol_reply_checksum_error(uint8_t *header_buf, uint32_t header_buf_size, uint8_t *reply_checksum_error_packet, uint32_t reply_checksum_error_packet_size)
{
	SyncWord = header_buf[RX_SYNCWORD_MSB_OFFSET] << 8 | header_buf[RX_SYNCWORD_LSB_OFFSET];
	MsgID = header_buf[RX_MSGID_OFFSET];

	protocol_init_reply_packet(reply_checksum_error_packet, reply_checksum_error_packet_size, SyncWord, MsgID);

	uint16_t data_size = TX_MID_SIZE + TX_RESULT_SIZE; // size of mid and result;
	reply_checksum_error_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_checksum_error_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;

	reply_checksum_error_packet[TX_RESULT_OFFSET] = MR_FAILED4_UNKNOWNREASON;

	protocol_generate_xorchecksum(&reply_checksum_error_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE, &checksum);

	reply_checksum_error_packet[TX_DELETE_ALL_USER_CHECKSUM_OFFSET] = checksum;

#ifdef DBG_MODE
	protocol_printf_data(reply_checksum_error_packet, reply_checksum_error_packet_size);
#endif
}

void protocol_reply_get_max_users(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	int ret;
	uint16_t data_size = TX_MID_SIZE + TX_RESULT_SIZE + sizeof(MSG_REPLY_GET_MAX_USER_NUM); 
	MSG_REPLY_GET_MAX_USER_NUM number_users = {0};
	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];
	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);
	
	number_users.max_palm_user_num = MAX_PALM_USER_NUM;
	number_users.max_face_user_num = MAX_FACE_USER_NUM;

	memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], &number_users, sizeof(MSG_REPLY_GET_MAX_USER_NUM));

	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;
	
	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + sizeof(MSG_REPLY_GET_MAX_USER_NUM), &checksum);

	dbg_printf(DBG_MORE_INFO, "[MID GET USER INFO]CheckSum:%02x\r\n", checksum);

	/* checksum sits right after the data; compute from struct size so it
	* scales when MSG_REPLY_GET_MAX_USER_NUM changes (was hardcoded offset 9). */
	reply_packet[TX_REPLY_DATA_OFFSET + sizeof(MSG_REPLY_GET_MAX_USER_NUM)] = checksum;
#ifdef DBG_MODE
	protocol_printf_data(reply_packet, reply_packet_size);
#endif
}

void protocol_reply_get_all_user_id(uint8_t *recv_packet, uint32_t recv_packet_size,uint8_t *reply_packet, uint32_t *reply_packet_size)
{
	int ret;
	MSG_TYPE_HEADER user_type = {};
	/* placed in CM55M_S_SRAM (2MB region) via .cm55m_sram_data, NOT the small
	* 256KB CM55M_S_APP_DATA region, so it never pressures the heap/stack.
	* Sized to MAX_USER_NUM; algo_get_all_user_id memset()s it before filling. */
	static MSG_REPLY_ALL_USER_ID full_userid __attribute__ ((section(".cm55m_sram_data"), aligned(4)));
	SyncWord = (recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8) | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID    = recv_packet[RX_MSGID_OFFSET];
	user_type.type = recv_packet[RX_COMMON_TYPE_OFFSET];

	protocol_init_reply_packet(reply_packet, *reply_packet_size, SyncWord, MsgID);

	ret = algo_get_all_user_id(&user_type, &full_userid);

	/* variable length: only send cnt(4) + cnt*4 bytes, not the whole capacity */
	uint16_t payload_bytes = sizeof(full_userid.cnt) + full_userid.cnt * sizeof(uint32_t);
	uint16_t data_size = TX_MID_SIZE + TX_RESULT_SIZE + payload_bytes;

	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] =  data_size & 0xFF;
	reply_packet[TX_RESULT_OFFSET]       =  ret;

	memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], &full_userid, payload_bytes);

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET],TX_CHECKSUM_FORMAT_SIZE + payload_bytes,&checksum);

	*reply_packet_size = TX_REPLY_FORMAT_SIZE + payload_bytes;
	reply_packet[*reply_packet_size - 1] = checksum;
#ifdef DBG_MODE
	protocol_printf_data(reply_packet, *reply_packet_size);
#endif
}

void protocol_reply_set_threshold_level(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	int ret;
	MSG_TYPE_HEADER set_type ={};
	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];
	set_type.type = recv_packet[RX_SET_THRESHOLD_TYPE];
	uint8_t verify_threshold_level = recv_packet[RX_VERIFY_THRESHOLD_LEVEL_OFFSET];
	uint8_t liveness_threshold_level = recv_packet[RX_LIVENESS_THRESHOLD_LEVEL_OFFSET];

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	ret = algo_common_set_threshold_level(set_type.type, verify_threshold_level, liveness_threshold_level);

	uint16_t data_size = TX_MID_SIZE + TX_RESULT_SIZE; // size of mid and result;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;

	if (ret == SDK_CODE_OK)
	{
		reply_packet[TX_RESULT_OFFSET] = MR_SUCCESS;
	}
	else
	{
		reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_INVALIDPARAM;
	}

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE, &checksum);

	dbg_printf(DBG_MORE_INFO, "[MID SET THRESHOLD LEVEL]CheckSum:%02x\r\n", checksum);

	reply_packet[TX_THRESHOLD_LEVEL_CHECKSUM_OFFSET] = checksum;
#ifdef DBG_MODE
	protocol_printf_data(reply_packet, reply_packet_size);
#endif
}

void protocol_reply_set_algo_mode(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	int ret;
	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID    = recv_packet[RX_MSGID_OFFSET];
	uint8_t type = recv_packet[RX_SET_ALGO_MODE_TYPE_OFFSET];

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	ret = algo_common_set_active_modality(type);

	uint16_t data_size = TX_MID_SIZE + TX_RESULT_SIZE; // size of mid and result;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;

	if (ret == SDK_CODE_OK)
	{
		reply_packet[TX_RESULT_OFFSET] = MR_SUCCESS;
	}
	else
	{
		reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_INVALIDPARAM;
	}

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE, &checksum);

	dbg_printf(DBG_MORE_INFO, "[MID SET ALGO MODE]CheckSum:%02x\r\n", checksum);

	reply_packet[TX_SET_ALGO_MODE_CHECKSUM_OFFSET] = checksum;
#ifdef DBG_MODE
	protocol_printf_data(reply_packet, reply_packet_size);
#endif
}

void protocol_reply_delete_user(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	uint16_t DataLen;
	MSG_COMMAON_HEADER del_user_data = {};
	int ret;
	uint32_t del_user_id;
	uint16_t del_type;

	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];
	DataLen = recv_packet[RX_DATASIZE_MSB_OFFSET] << 8 | recv_packet[RX_DATASIZE_LSB_OFFSET];
	
	memcpy(&del_user_data,&recv_packet[RX_COMMON_TYPE_OFFSET],sizeof(MSG_COMMAON_HEADER));

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	if (DataLen != sizeof(MSG_COMMAON_HEADER))
	{
		dbg_printf(DBG_MORE_INFO, "[MID DELETE USER] rx data lenth mis-match! (should be 2 but got %d)\n", DataLen);
		ret = MR_FAILED4_UNKNOWNREASON;
	}
	else
	{
		del_user_id = del_user_data.user_id;
		dbg_printf(DBG_MORE_INFO, "[MID DELETE USER] user_id = %d\n", del_user_id);


		if (del_user_id > HXPLAM_USER_ID_MAX)
		{
			dbg_printf(DBG_MORE_INFO, "[MID DELETE USER] invalid user_id = %d\n", del_user_id);
			ret = MR_FAILED4_UNKNOWNREASON;
		}
		
		ret = algo_unregister_user_palm_info(&del_user_data);
		if (ret == SDK_CODE_UNKNOWNUSER)
		{
			dbg_printf(DBG_MORE_INFO, "[MID DELETE USER] user_id = %d\n", del_user_id);
			ret = MR_FAILED4_UNKNOWNUSER;
		}
		else
		{
			dbg_printf(DBG_MORE_INFO, "[MID DELETE USER] delete user_id = %d success.\n", del_user_id);
			ret = MR_SUCCESS;
		}
	}

	uint16_t data_size = TX_MID_SIZE + TX_RESULT_SIZE; // size of mid and result;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;

	reply_packet[TX_RESULT_OFFSET] = ret;

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE, &checksum);

	dbg_printf(DBG_MORE_INFO, "[MID DELETE USER]CheckSum:%02x\r\n", checksum);

	reply_packet[TX_DELETE_ALL_USER_CHECKSUM_OFFSET] = checksum;

#ifdef DBG_MODE
	protocol_printf_data(reply_packet, reply_packet_size);
#endif
}

void protocol_reply_enroll_a_fea_file(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	int ret;
	MSG_ENROLL_BY_FEA enroll_fea_file_data;

	wdt_refresh();

	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];

	memcpy(&enroll_fea_file_data,&recv_packet[RX_ENROLL_PALM_FEA_FILE_TYPE_OFFSET],sizeof(MSG_ENROLL_BY_FEA));

	uint32_t fea_offset = 0;
	uint32_t fea_size = 0;

	if (enroll_fea_file_data.info.type == pix_detect_target_type_hand)
	{
		fea_offset = RX_ENROLL_PALM_FEA_FILE_DATA_OFFSET; 
		fea_size = UPLOAD_PALM_FEA_SIZE;
	}
	else if (enroll_fea_file_data.info.type == pix_detect_target_type_face)
	{
		fea_offset = RX_ENROLL_PALM_FEA_FILE_DATA_OFFSET;
		fea_size = UPLOAD_FACE_FEA_SIZE;
	}
	else
	{
		dbg_printf(DBG_LESS_INFO, "[MID ENROLL FEA] Unknown type=%d\r\n", enroll_fea_file_data.info.type);
		return;
	}

	memcpy(enroll_fea_file_data.buf, &recv_packet[fea_offset], fea_size);

	dbg_printf(DBG_MORE_INFO, "[MID ENROLL FEA] type=%d, user_id=%d, fea_size=%d\r\n",enroll_fea_file_data.info.type, enroll_fea_file_data.info.user_id, fea_size);

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	ret = algo_enroll_feature(&enroll_fea_file_data);

	data_size = TX_MID_SIZE + TX_RESULT_SIZE;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;

	switch (ret)
	{
	case SDK_CODE_OK:
		reply_packet[TX_RESULT_OFFSET] = MR_SUCCESS;
		break;
	case SDK_CODE_MEMORY_NOMEMORY:
		reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_MAXUSER;
		break;
	case SDK_CODE_REPEATED_ID:
		reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_REPEATED_ID;
		break;
	case SDK_CODE_REPEATED_ENROLL:
		reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_FACEENROLLED;
		break;
	default:
		reply_packet[TX_RESULT_OFFSET] = MR_FAILED4_UNKNOWNREASON;
		break;
	}

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE , &checksum);
	reply_packet[TX_ENROLL_PALM_CHECKSUM_OFFSET] = checksum;

	dbg_printf(DBG_MORE_INFO, "[MID ENROLL PALM]CheckSum:%02x\r\n", checksum);

#ifdef DBG_MODE
	protocol_printf_data(reply_packet, reply_packet_size);
#endif
}

void protocol_note_module_ready(uint8_t *reply_packet, uint32_t reply_packet_size)
{
	SyncWord = 0xEFAA;
	protocol_init_reply_packet(reply_packet, reply_packet_size,SyncWord,MID_NOTE);
	reply_packet[TX_MSGID_OFFSET] = MID_NOTE;
	reply_packet[TX_DATASIZE_MSB_OFFSET] = TX_NOTE_READY_DATA_SIZE >> 8;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = TX_NOTE_READY_DATA_SIZE & 0xFF;
	reply_packet[TX_NOTE_NID_OFFSET] = NID_READY;
	protocol_generate_xorchecksum(&reply_packet[TX_NOTE_MSGID_OFFSET], reply_packet_size - TX_NOTE_MSGID_OFFSET, &checksum);
	reply_packet[TX_NOTE_READY_CHECKSUM_OFFSET] = checksum;
#ifdef DBG_MODE
	protocol_printf_data(reply_packet, reply_packet_size);
#endif
}


void protocol_reply_debug_img_mode(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	int ret;
	uint16_t data_size = TX_MID_SIZE + TX_RESULT_SIZE; // size of mid and result;
	uint8_t img_mode = recv_packet[RX_DATASIZE_DATA_OFFSET];
	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	dbg_printf(DBG_MORE_INFO, "img_mode:%d\r\n", img_mode);

	if ((img_mode == ENABLE_DEBUG_MODE) || (img_mode == DISABLE_DEBUG_MODE))
	{
		ret = algo_dbg_img_mode(img_mode);
	}
	else
	{
		ret = MR_FAILED4_INVALIDPARAM;
	}

	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;
	reply_packet[TX_RESULT_OFFSET] = ret;

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE, &checksum);

	printf("[MID DEBUG MODE]CheckSum:%02x\r\n", checksum);

	reply_packet[TX_THRESHOLD_LEVEL_CHECKSUM_OFFSET] = checksum;

#ifdef DBG_LESS
	protocol_printf_data(reply_packet, reply_packet_size);
#endif
}

void protocol_reply_upload_img_file(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	uint32_t img_idx, img_num, img_offset, img_size;
	uint16_t data_size;
	MSG_UPLOAD_DBG_IMG img_data = {};

	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];

	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	memcpy(&img_data, &recv_packet[RX_DATASIZE_DATA_OFFSET], sizeof(img_data));
	memset(img_tmp, 0x00, SENSOR_IMG_SIZE);
	
	img_idx = img_data.upload_image_idx[0] << 24 | img_data.upload_image_idx[1] << 16 | img_data.upload_image_idx[2] << 8 | img_data.upload_image_idx[3];
	img_offset = img_data.upload_image_offset[0] << 24 | img_data.upload_image_offset[1] << 16 | img_data.upload_image_offset[2] << 8 | img_data.upload_image_offset[3];
	img_size = img_data.upload_image_size[0] << 24 | img_data.upload_image_size[1] << 16 | img_data.upload_image_size[2] << 8 | img_data.upload_image_size[3];

	data_size = TX_MID_SIZE + TX_RESULT_SIZE + img_size;

	app_storage_img_read_raw(img_idx, img_offset, img_tmp, img_size);

	memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], img_tmp, img_size);

	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;
	reply_packet[TX_MSGID_OFFSET] = MID_IMAGE;
	
	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + img_size, &checksum);
	reply_packet[reply_packet_size - 1] = checksum;

#ifdef DBG_LESS
	protocol_printf_data(reply_packet, reply_packet_size);
#endif
}

void protocol_reply_upload_meta_file(uint8_t *recv_packet, uint32_t recv_packet_size, uint8_t *reply_packet, uint32_t reply_packet_size)
{
	uint32_t img_idx;
	uint16_t data_size = TX_MID_SIZE + TX_RESULT_SIZE + sizeof(ALGO_RESULT);
	MSG_UPLOAD_DBG_META img_data = {};
	ALGO_RESULT algo_result = {};

	SyncWord = recv_packet[RX_SYNCWORD_MSB_OFFSET] << 8 | recv_packet[RX_SYNCWORD_LSB_OFFSET];
	MsgID = recv_packet[RX_MSGID_OFFSET];
	
	protocol_init_reply_packet(reply_packet, reply_packet_size, SyncWord, MsgID);

	memcpy(&img_data, &recv_packet[RX_DATASIZE_DATA_OFFSET], sizeof(MSG_UPLOAD_DBG_META));

	img_idx = img_data.upload_meta_idx[0] << 24 | img_data.upload_meta_idx[1] << 16 | img_data.upload_meta_idx[2] << 8 | img_data.upload_meta_idx[3];
	app_storage_img_read_meta(img_idx, &algo_result);

	memcpy(&reply_packet[TX_REPLY_DATA_OFFSET], &algo_result, sizeof(algo_result));
	
	reply_packet[TX_DATASIZE_MSB_OFFSET] = (data_size >> 8) & 0xFF;
	reply_packet[TX_DATASIZE_LSB_OFFSET] = data_size & 0xFF;
	reply_packet[TX_MSGID_OFFSET] = MID_IMAGE;

	protocol_generate_xorchecksum(&reply_packet[TX_MSGID_OFFSET], TX_CHECKSUM_FORMAT_SIZE + sizeof(algo_result), &checksum);
	
	reply_packet[reply_packet_size - 1] = checksum;

#ifdef DBG_LESS
	protocol_printf_data(reply_packet, reply_packet_size);
#endif
}