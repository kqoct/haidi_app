#include "lock_uart.h"
#include "lock_aes.h"

#include <stdio.h>
#include <string.h>

#include "WE2_debug.h"
#include "app_api.h"
#include "app_storage.h"
#include "app_uart.h"
#include "ae.h"
#include "algo_common.h"
#include "algo_core.h"
#include "db.h"
#include "dp.h"
#include "HxHalDp.h"
#include "HxHalSensor.h"
#include "protocol.h"
#include "wdt.h"

/*
 * 命令号与 SSC372 ks_app/meglock_uart.h（r15059）一致。
 * 0x12 为人脸或掌静脉识别，超时在数据最后一字节；单人脸识别是 0xA2。
 * 0x26 按 data[size-6] 选注册类型，超时固定 10 秒。
 * 0x13/0x1D 只注册人脸，超时在最后一字节，倒数第二字节是方向
 * （中 0x01、右 0x02、左 0x04、下 0x08、上 0x10）。0x13 仅正向采图入库；
 * 右/左/下/上直接回成功，不写底库。0x13 且方向为左时，成功应答的方向
 * 字节回 0x1F。0x1D 仍按方向卡姿态后写入。0x26 仍按正脸录入。
 * 注册/解锁的采图走 protocol_capture_pair()，结果接到 algo_enroll / algo_verify。
 * 采图循环不堵在命令处理里：lock_run_bio() 只记下会话，由 lock_uart_bio_poll()
 * 每次推进一帧，以便 scenario 主循环继续处理串口、SEN_INT 和 I2C。
 */
#define LOCK_MID_REPLY              0x00
#define LOCK_MID_NOTE               0x01
#define LOCK_MID_UNLOCK             0x12
#define LOCK_MID_UNLOCK_FACE        0xA2
#define LOCK_MID_ENROLL_DUAL        0x13
#define LOCK_MID_ENROLL_ONCE        0x1D
#define LOCK_MID_DELUSER            0x20
#define LOCK_MID_DELALL             0x21
#define LOCK_MID_DELALL_PALM        0x66
#define LOCK_MID_GET_USER           0x22
#define LOCK_MID_GET_ALLUSER        0x24
#define LOCK_MID_INIT               0x25
#define LOCK_MID_ENROLL             0x26
#define LOCK_MID_GET_VERSION        0x30
#define LOCK_MID_INIT_FACE          0x50
#define LOCK_MID_ENCKEY             0x53
#define LOCK_MID_VERIFY_LEVEL       0xD4
#define LOCK_MID_TEST               0xE0
#define LOCK_MID_DEBUG              0xE1
#define LOCK_MID_POWERDOWN          0xED
#define LOCK_MID_DEMOMODE           0xFE

#define LOCK_FACEDIR_MIDDLE         0x01
#define LOCK_FACEDIR_RIGHT          0x02
#define LOCK_FACEDIR_LEFT           0x04
#define LOCK_FACEDIR_DOWN           0x08
#define LOCK_FACEDIR_UP             0x10
#define LOCK_FACEDIR_ALL            0x1F

#define LOCK_ENROLL_DUAL_FACE       0x00
#define LOCK_ENROLL_FACE_PALM       0x01
#define LOCK_ENROLL_DUAL_FACE_PALM  0x02
#define LOCK_ENROLL_ONCE_PALM       0x03
#define LOCK_ENROLL_ONCE_FACE       0x04

#define LOCK_ENC_MODE_AES           0x01
#define LOCK_SYNC0                  0xEF
#define LOCK_SYNC1                  0xAA
#define LOCK_PLAIN_HDR              5
#define LOCK_CRYPT_HDR              4
#define LOCK_MAX_BODY               512
#define LOCK_MAX_FRAME              (LOCK_PLAIN_HDR + LOCK_MAX_BODY + 1)
#define LOCK_RX_BUF                 (2 * LOCK_MAX_FRAME)
#define LOCK_DEFAULT_TIMEOUT_S      10
#define LOCK_GET_ALL_MAX            100
#define LOCK_UART_ID                UART_2_ID

#define LOCK_ENCKEY_MAGIC           0x454E434Bu
#define LOCK_ENCKEY_OFFSET          (GCM_KEY_OFFSET + GCM_KEY_SIZE)

typedef struct {
    uint32_t magic;
    uint8_t  rule[16];
} lock_enckey_rec_t;

typedef struct {
    uint8_t  msg_id;
    uint16_t body_size;
    uint8_t  body[LOCK_MAX_BODY];
} lock_frame_t;

static const uint8_t g_default_rule[16] = {
    6, 18, 7, 3, 13, 13, 23, 4, 8, 1, 0, 25, 9, 2, 2, 7
};

static uint8_t  g_enc_rule[16];
static uint8_t  g_aes_key[16];
static int      g_encrypt_on;
static uint8_t  g_demo_mode;
static uint8_t  g_lock_log_lv;
static uint8_t  g_device_id[LOCK_DEV_ID_SIZE];
static uint8_t  g_rx[LOCK_RX_BUF];
static uint32_t g_rx_len;
static uint8_t  g_tx[LOCK_MAX_FRAME];

/* 一次注册/解锁。命令处理只填这个会话，采图在 lock_uart_bio_poll() 里逐帧做。 */
typedef struct {
    uint8_t active;
    uint8_t is_unlock;
    uint8_t msg_id;
    uint8_t admin;
    uint8_t face_dir;
    uint8_t msg_dir;
    uint8_t ae_ready;
    uint8_t timeout_s;
    int32_t forced;
    uint32_t t0;
    uint8_t name[LOCK_USER_NAME_SIZE];
    MSG_ENROLL_BY_ID enroll_data;
    ALGO_RESULT algo_result;
    MSG_REPLY_COMMON_RESULT verify_reply;
} lock_bio_ctx_t;

static lock_bio_ctx_t g_bio;

static uint8_t lock_xor(const uint8_t *data, uint32_t len)
{
    uint8_t v = 0;
    uint32_t i;
    for (i = 0; i < len; i++) {
        v ^= data[i];
    }
    return v;
}

static uint16_t lock_pad16(uint16_t n)
{
    return (uint16_t)((n + 15u) & ~15u);
}

static void lock_dump(const char *tag, const uint8_t *data, uint32_t len)
{
    uint32_t i;
    uint32_t n = len;

    if (n > 80u) {
        n = 80u;
    }
    xprintf("[LOCK] %s %u:", tag, len);
    for (i = 0; i < n; i++) {
        xprintf(" %02X", data[i]);
    }
    if (len > n) {
        xprintf(" ...");
    }
    xprintf("\n");
}

static void lock_send(uint8_t msgid, uint16_t bodysize, const uint8_t *body, int force_plain)
{
    int use_crypt;
    uint32_t len;

    if (bodysize > LOCK_MAX_BODY) {
        dbg_printf(DBG_LESS_INFO, "[LOCK] tx body too large %u\n", bodysize);
        return;
    }

    use_crypt = (!force_plain && g_encrypt_on);
    g_tx[0] = LOCK_SYNC0;
    g_tx[1] = LOCK_SYNC1;

    if (use_crypt) {
        uint16_t plain_len = (uint16_t)(1u + 2u + bodysize);
        uint16_t body_len = lock_pad16(plain_len);
        uint8_t *cipher = g_tx + LOCK_CRYPT_HDR;

        if (body_len > LOCK_MAX_BODY) {
            return;
        }
        memset(cipher, 0, body_len);
        cipher[0] = msgid;
        cipher[1] = (uint8_t)(bodysize >> 8);
        cipher[2] = (uint8_t)(bodysize & 0xFF);
        if (bodysize && body) {
            memcpy(cipher + 3, body, bodysize);
        }
        lock_aes128_ecb(g_aes_key, cipher, body_len, 0);
        g_tx[2] = (uint8_t)(body_len >> 8);
        g_tx[3] = (uint8_t)(body_len & 0xFF);
        len = (uint32_t)LOCK_CRYPT_HDR + body_len + 1u;
        g_tx[len - 1] = lock_xor(cipher, body_len);
    } else {
        g_tx[2] = msgid;
        g_tx[3] = (uint8_t)(bodysize >> 8);
        g_tx[4] = (uint8_t)(bodysize & 0xFF);
        if (bodysize && body) {
            memcpy(g_tx + LOCK_PLAIN_HDR, body, bodysize);
        }
        len = (uint32_t)LOCK_PLAIN_HDR + bodysize + 1u;
        g_tx[len - 1] = lock_xor(g_tx + 2, 3u + bodysize);
    }

    app_uart_write(LOCK_UART_ID, g_tx, len);
    lock_dump(use_crypt ? "tx crypt" : "tx plain", g_tx, len);
}

static void lock_reply(uint8_t req_mid, uint8_t result, const uint8_t *extra, uint16_t extra_len, int force_plain)
{
    uint8_t data[LOCK_MAX_BODY];

    if ((uint32_t)extra_len + 2u > LOCK_MAX_BODY) {
        return;
    }
    data[0] = req_mid;
    data[1] = result;
    if (extra_len && extra) {
        memcpy(data + 2, extra, extra_len);
    }
    lock_send(LOCK_MID_REPLY, (uint16_t)(2u + extra_len), data, force_plain);
}

void lock_uart_notify_ready(void)
{
    uint8_t note = 0;
    lock_send(LOCK_MID_NOTE, 1, &note, 1);
}

static uint32_t lock_palm_id_base(void)
{
    return db_get_max_user(pix_detect_target_type_face);
}

int lock_assign_user_id(int32_t target_type, uint32_t *id)
{
    uint32_t max;
    uint32_t base;
    uint32_t i;

    if (!id) {
        return -1;
    }
    max = db_get_max_user(target_type);
    if (max == 0) {
        return -1;
    }
    base = (target_type == pix_detect_target_type_hand) ? lock_palm_id_base() : 0;
    for (i = 0; i < max; i++) {
        uint32_t cand = base + 1u + i;
        if (db_get_info_idx(target_type, cand) < 0) {
            *id = cand;
            return 0;
        }
    }
    return -1;
}

static int lock_id_to_type(uint32_t id, int32_t *type)
{
    uint32_t face_max = db_get_max_user(pix_detect_target_type_face);
    uint32_t palm_max = db_get_max_user(pix_detect_target_type_hand);

    if (face_max && id >= 1u && id <= face_max) {
        *type = pix_detect_target_type_face;
        return 0;
    }
    if (palm_max && id > face_max && id <= face_max + palm_max) {
        *type = pix_detect_target_type_hand;
        return 0;
    }
    return -1;
}

static int32_t lock_user_info_offset(int32_t type, int32_t idx)
{
    if (type == pix_detect_target_type_face) {
        return (int32_t)(USER_FACE_INFO_OFFSET + (uint32_t)idx * sizeof(USER_INFO));
    }
    if (type == pix_detect_target_type_hand) {
        return (int32_t)(USER_PALM_INFO_OFFSET + (uint32_t)idx * sizeof(USER_INFO));
    }
    return -1;
}

static int lock_face_dir_known(uint8_t msg_dir)
{
    return msg_dir == LOCK_FACEDIR_MIDDLE || msg_dir == LOCK_FACEDIR_RIGHT ||
           msg_dir == LOCK_FACEDIR_LEFT || msg_dir == LOCK_FACEDIR_DOWN ||
           msg_dir == LOCK_FACEDIR_UP;
}

/* 同一 32 字节用户名视为同一人。方向位在 reserved[32]，各特征槽保持一致。 */
static int lock_face_find_name(const uint8_t name[LOCK_USER_NAME_SIZE], uint32_t *id, uint8_t *mask)
{
    uint32_t max = db_get_max_user(pix_detect_target_type_face);
    uint32_t i;

    for (i = 0; i < max; i++) {
        uint32_t uid = 0;
        void *fea = NULL;
        USER_INFO info;
        int32_t off;

        if (db_read_data(pix_detect_target_type_face, i, &uid, &fea) != SDK_CODE_OK) {
            continue;
        }
        off = lock_user_info_offset(pix_detect_target_type_face, (int32_t)i);
        if (off < 0) {
            continue;
        }
        app_storage_read((uint32_t)off, (uint8_t *)&info, sizeof(info));
        if (memcmp(info.reserved, name, LOCK_USER_NAME_SIZE) != 0) {
            continue;
        }
        if (id) {
            *id = uid;
        }
        if (mask) {
            *mask = info.reserved[LOCK_USER_NAME_SIZE];
        }
        return 0;
    }
    return -1;
}

static void lock_save_user_meta(int32_t type, uint32_t id, uint8_t admin, const uint8_t name[LOCK_USER_NAME_SIZE], uint8_t dir_bit)
{
    uint32_t max = db_get_max_user(type);
    uint32_t i;
    uint8_t mask = 0;

    for (i = 0; i < max; i++) {
        uint32_t uid = 0;
        void *fea = NULL;
        USER_INFO cur;
        int32_t off;

        if (db_read_data(type, i, &uid, &fea) != SDK_CODE_OK || uid != id) {
            continue;
        }
        off = lock_user_info_offset(type, (int32_t)i);
        if (off < 0) {
            continue;
        }
        app_storage_read((uint32_t)off, (uint8_t *)&cur, sizeof(cur));
        mask |= cur.reserved[LOCK_USER_NAME_SIZE];
    }
    if (dir_bit) {
        mask |= dir_bit;
    }
    for (i = 0; i < max; i++) {
        USER_INFO info;
        uint32_t uid = 0;
        void *fea = NULL;
        int32_t off;

        if (db_read_data(type, i, &uid, &fea) != SDK_CODE_OK || uid != id) {
            continue;
        }
        off = lock_user_info_offset(type, (int32_t)i);
        if (off < 0) {
            continue;
        }
        memset(&info, 0, sizeof(info));
        info.user_id = id;
        info.admin = admin;
        info.bit_map = USE;
        if (name) {
            memcpy(info.reserved, name, LOCK_USER_NAME_SIZE);
        }
        info.reserved[LOCK_USER_NAME_SIZE] = mask;
        app_storage_write_only((uint32_t)off, (uint8_t *)&info, sizeof(info));
    }
}

static void lock_bind_face_dir(void)
{
    int reuse = 0;
    int taken = 0;

    if (lock_face_dir_known(g_bio.msg_dir) &&
        g_bio.forced == pix_detect_target_type_face) {
        uint32_t exist = 0;
        uint8_t mask = 0;

        if (lock_face_find_name(g_bio.name, &exist, &mask) == 0) {
            g_bio.enroll_data.user_id = exist;
            if (mask & g_bio.msg_dir) {
                taken = 1;
            } else {
                reuse = 1;
            }
        } else {
            g_bio.enroll_data.user_id = LOCK_ID_AUTO;
        }
        algo_face_set_enroll_dir(g_bio.msg_dir, reuse, taken);
    } else {
        algo_face_set_enroll_dir(0, 0, 0);
    }
}

static int lock_load_user_meta(int32_t type, uint32_t id, uint8_t *admin, uint8_t name[LOCK_USER_NAME_SIZE])
{
    USER_INFO info;
    int32_t idx = db_get_info_idx(type, id);
    int32_t off;

    if (idx < 0) {
        return -1;
    }
    off = lock_user_info_offset(type, idx);
    if (off < 0) {
        return -1;
    }
    app_storage_read((uint32_t)off, (uint8_t *)&info, sizeof(info));
    if (admin) {
        *admin = (uint8_t)info.admin;
    }
    if (name) {
        memcpy(name, info.reserved, LOCK_USER_NAME_SIZE);
    }
    return 0;
}

static int lock_enckey_save(const uint8_t rule[16])
{
    lock_enckey_rec_t rec;

    rec.magic = LOCK_ENCKEY_MAGIC;
    memcpy(rec.rule, rule, sizeof(rec.rule));
    if (app_storage_write_only(LOCK_ENCKEY_OFFSET, (uint8_t *)&rec, sizeof(rec)) != 0) {
        return -1;
    }
    return 0;
}

static void lock_enckey_load(void)
{
    lock_enckey_rec_t rec;

    memset(&rec, 0, sizeof(rec));
    app_storage_read(LOCK_ENCKEY_OFFSET, (uint8_t *)&rec, sizeof(rec));
    if (rec.magic == LOCK_ENCKEY_MAGIC) {
        memcpy(g_enc_rule, rec.rule, sizeof(g_enc_rule));
        dbg_printf(DBG_LESS_INFO, "[LOCK] enckey loaded\n");
    }
}

static void lock_handle_enckey(const lock_frame_t *frame)
{
    uint8_t result = MR_FAILED4_INVALIDPARAM;

    if (frame->body_size >= 16) {
        memcpy(g_enc_rule, frame->body, 16);
        result = (lock_enckey_save(g_enc_rule) == 0) ? MR_SUCCESS : MR_FAILED4_WRITE_FILE;
    }
    lock_reply(LOCK_MID_ENCKEY, result, NULL, 0, 1);
}

static void lock_handle_init(const lock_frame_t *frame)
{
    uint8_t result = MR_FAILED4_INVALIDPARAM;
    uint8_t mode = LOCK_ENC_MODE_AES;
    int use_aes = 0;

    if (frame->body_size >= 4) {
        uint8_t seed[4];
        memcpy(seed, frame->body, 4);
        if (frame->body_size >= 5) {
            mode = frame->body[4];
        }
        use_aes = (mode == LOCK_ENC_MODE_AES);
        if (use_aes) {
            if (lock_derive_aes_key(g_enc_rule, seed, g_aes_key) != 0) {
                result = MR_FAILED4_INVALIDPARAM;
                use_aes = 0;
            } else {
                result = MR_SUCCESS;
            }
        } else {
            result = MR_SUCCESS;
        }
        dbg_printf(DBG_LESS_INFO, "[LOCK] init size=%u mode=%u aes=%d\n",
                   frame->body_size, mode, use_aes);
    }

    if (use_aes && result == MR_SUCCESS) {
        g_encrypt_on = 1;
        lock_reply(frame->msg_id, result, g_device_id, LOCK_DEV_ID_SIZE, 0);
    } else {
        g_encrypt_on = 0;
        lock_reply(frame->msg_id, result, g_device_id, LOCK_DEV_ID_SIZE, 1);
    }
}

static void lock_handle_version(void)
{
    uint8_t version[LOCK_VERSION_SIZE];

    memset(version, 0, sizeof(version));
    snprintf((char *)version, sizeof(version), "%s", "DS_EF_V0.7.0");
    lock_reply(LOCK_MID_GET_VERSION, MR_SUCCESS, version, LOCK_VERSION_SIZE, 0);
}

/* 与 SSC372 flk_handle_powerdown 相同：只应答并清会话密钥。电由锁板在应答后断开。 */
static void lock_handle_powerdown(void)
{
    lock_reply(LOCK_MID_POWERDOWN, MR_SUCCESS, NULL, 0, 0);
    g_encrypt_on = 0;
}

/* 0xD4: 人脸等级、活体等级，第 3 字节可选，是掌静脉等级。任一越界则整包拒绝。 */
static void lock_handle_verify_level(const lock_frame_t *frame)
{
    uint8_t face_lv;
    uint8_t live_lv;
    uint8_t palm_lv = HIGHEST;

    if (frame->body_size < 2) {
        lock_reply(LOCK_MID_VERIFY_LEVEL, MR_FAILED4_INVALIDPARAM, NULL, 0, 0);
        return;
    }
    face_lv = frame->body[0];
    live_lv = frame->body[1];
    if (face_lv > HIGHEST || live_lv > HIGHEST) {
        lock_reply(LOCK_MID_VERIFY_LEVEL, MR_FAILED4_INVALIDPARAM, NULL, 0, 0);
        return;
    }
    if (frame->body_size > 2) {
        palm_lv = frame->body[2];
        if (palm_lv > HIGHEST) {
            lock_reply(LOCK_MID_VERIFY_LEVEL, MR_FAILED4_INVALIDPARAM, NULL, 0, 0);
            return;
        }
    }
    if (db_get_max_user(pix_detect_target_type_face)) {
        algo_common_set_threshold_level(pix_detect_target_type_face, face_lv, live_lv);
    }
    if (frame->body_size > 2 && db_get_max_user(pix_detect_target_type_hand)) {
        algo_common_set_threshold_level(pix_detect_target_type_hand, palm_lv, palm_lv);
    }
    lock_reply(LOCK_MID_VERIFY_LEVEL, MR_SUCCESS, NULL, 0, 0);
}

static void lock_handle_delall_palm(void)
{
    uint8_t body[2];

    body[0] = LOCK_MID_DELALL_PALM;
    body[1] = (db_erase_data(ALL_PALM_DATA, 0) == SDK_CODE_OK) ? MR_SUCCESS : MR_FAILED4_UNKNOWNUSER;
    lock_send(LOCK_MID_REPLY, 2, body, 0);
}

static void lock_handle_demomode(const lock_frame_t *frame)
{
    uint8_t body[2];

    body[0] = LOCK_MID_DEMOMODE;
    if (frame->body_size >= 1 && (frame->body[0] == 0 || frame->body[0] == 1)) {
        g_demo_mode = frame->body[0];
        body[1] = MR_SUCCESS;
        dbg_printf(DBG_LESS_INFO, "[LOCK] demo mode=%u\n", g_demo_mode);
    } else {
        body[1] = MR_FAILED4_INVALIDPARAM;
    }
    lock_send(LOCK_MID_REPLY, 2, body, 0);
}

/* 0xE0: 通道 0/1，超时 1..600 秒。采图跑满超时后再应答。 */
static void lock_handle_test(const lock_frame_t *frame)
{
    uint8_t body[2];
    uint8_t chn;
    uint8_t timeout_s;
    uint32_t t0;

    body[0] = LOCK_MID_TEST;
    body[1] = MR_REJECTED;
    if (frame->body_size >= 2) {
        chn = frame->body[0];
        timeout_s = frame->body[1];
        if ((chn == 0 || chn == 1) && timeout_s > 0 && timeout_s <= 600) {
            t0 = app_timer_get_current_time_ms();
            while ((uint32_t)(app_timer_get_current_time_ms() - t0) < (uint32_t)timeout_s * 1000u) {
                uint32_t raw_img_addr = 0, img_w = 0, img_h = 0, jpg_addr = 0, jpg_size = 0;

                wdt_refresh();
                HxHalSensorSetStrobe(true);
                HxHalDpCaptureFrame();
                HxHalDpGetFrame(&raw_img_addr, &img_w, &img_h, &jpg_addr, &jpg_size);
                HxHalSensorSetStrobe(false);
            }
            body[1] = MR_SUCCESS;
            dbg_printf(DBG_LESS_INFO, "[LOCK] test ch=%u timeout=%u\n", chn, timeout_s);
        }
    }
    lock_send(LOCK_MID_REPLY, 2, body, 0);
}

/* 0xE1: 日志等级 0..4。 */
static void lock_handle_debug(const lock_frame_t *frame)
{
    uint8_t body[2];

    body[0] = LOCK_MID_DEBUG;
    if (frame->body_size >= 1 && frame->body[0] <= 4) {
        g_lock_log_lv = frame->body[0];
        body[1] = MR_SUCCESS;
        dbg_printf(DBG_LESS_INFO, "[LOCK] log level=%u\n", g_lock_log_lv);
    } else {
        body[1] = MR_REJECTED;
    }
    lock_send(LOCK_MID_REPLY, 2, body, 0);
}

static void lock_handle_deluser(const lock_frame_t *frame)
{
    uint8_t body[2];
    uint32_t id;
    int32_t type;
    int32_t ret;

    body[0] = LOCK_MID_DELUSER;
    body[1] = MR_FAILED4_INVALIDPARAM;
    if (frame->body_size < 2) {
        lock_send(LOCK_MID_REPLY, 2, body, 0);
        return;
    }
    id = ((uint32_t)frame->body[0] << 8) | frame->body[1];
    if (lock_id_to_type(id, &type) != 0) {
        body[1] = MR_FAILED4_UNKNOWNUSER;
        lock_send(LOCK_MID_REPLY, 2, body, 0);
        return;
    }
    ret = db_erase_data((type == pix_detect_target_type_face) ? ONE_FACE_DATA : ONE_PALM_DATA, id);
    body[1] = (ret == SDK_CODE_OK) ? MR_SUCCESS : MR_FAILED4_UNKNOWNUSER;
    lock_send(LOCK_MID_REPLY, 2, body, 0);
}

static void lock_handle_delall(void)
{
    uint8_t body[2];

    body[0] = LOCK_MID_DELALL;
    body[1] = (algo_unregister_all_info() == SDK_CODE_OK) ? MR_SUCCESS : MR_FAILED4_UNKNOWNREASON;
    lock_send(LOCK_MID_REPLY, 2, body, 0);
}

static void lock_handle_get_user(const lock_frame_t *frame)
{
    uint8_t body[38];
    uint32_t id = 0;
    int32_t type;
    uint8_t admin = 0;

    memset(body, 0, sizeof(body));
    body[0] = LOCK_MID_GET_USER;
    if (frame->body_size >= 2) {
        id = ((uint32_t)frame->body[0] << 8) | frame->body[1];
    }
    body[2] = (uint8_t)(id >> 8);
    body[3] = (uint8_t)(id & 0xFF);
    if (lock_id_to_type(id, &type) == 0 &&
        lock_load_user_meta(type, id, &admin, &body[4]) == 0) {
        body[1] = MR_SUCCESS;
        body[36] = admin;
    } else {
        body[1] = MR_FAILED4_UNKNOWNUSER;
    }
    lock_send(LOCK_MID_REPLY, sizeof(body), body, 0);
}

static void lock_handle_get_all(const lock_frame_t *frame)
{
    uint8_t body[3 + LOCK_GET_ALL_MAX * 2];
    uint8_t user_type;
    int32_t type;
    uint32_t max;
    uint32_t idx;
    uint8_t count = 0;

    memset(body, 0, sizeof(body));
    body[0] = LOCK_MID_GET_ALLUSER;
    if (frame->body_size < 1) {
        body[1] = MR_FAILED4_INVALIDPARAM;
        lock_send(LOCK_MID_REPLY, 3, body, 0);
        return;
    }
    user_type = frame->body[0];
    if (user_type == 1) {
        type = pix_detect_target_type_face;
    } else if (user_type == 2) {
        type = pix_detect_target_type_hand;
    } else {
        body[1] = MR_FAILED4_INVALIDPARAM;
        lock_send(LOCK_MID_REPLY, 3, body, 0);
        return;
    }

    max = db_get_max_user(type);
    for (idx = 0; idx < max && count < LOCK_GET_ALL_MAX; idx++) {
        uint32_t id = 0;
        void *fea = NULL;
        if (db_read_data(type, idx, &id, &fea) != SDK_CODE_OK) {
            continue;
        }
        body[3 + count * 2] = (uint8_t)(id >> 8);
        body[4 + count * 2] = (uint8_t)(id & 0xFF);
        count++;
    }
    body[1] = MR_SUCCESS;
    body[2] = count;
    lock_send(LOCK_MID_REPLY, (uint16_t)(3u + count * 2u), body, 0);
}

static int32_t lock_enroll_forced_type(uint8_t enroll_type)
{
    switch (enroll_type) {
    case LOCK_ENROLL_DUAL_FACE:
    case LOCK_ENROLL_ONCE_FACE:
        return pix_detect_target_type_face;
    case LOCK_ENROLL_ONCE_PALM:
        return pix_detect_target_type_hand;
    case LOCK_ENROLL_FACE_PALM:
    case LOCK_ENROLL_DUAL_FACE_PALM:
    default:
        return pix_detect_target_type_undefine;
    }
}

static uint8_t lock_result_from_sdk(int32_t ret)
{
    switch (ret) {
    case SDK_CODE_OK:
        return MR_SUCCESS;
    case SDK_CODE_REPEATED_ENROLL:
    case SDK_CODE_REPEATED_ID:
        return MR_FAILED4_FACEENROLLED;
    case SDK_CODE_MEMORY_NOMEMORY:
        return MR_FAILED4_MAXUSER;
    case SDK_CODE_TIMEOUT:
        return MR_FAILED4_TIMEOUT;
    case SDK_CODE_MATCH_ERROR:
    case SDK_CODE_UNKNOWNUSER:
        return MR_FAILED4_UNKNOWNUSER;
    default:
        return MR_FAILED4_UNKNOWNREASON;
    }
}

static void lock_reply_enroll(uint8_t mid, uint8_t result, uint32_t id, uint8_t face_dir)
{
    uint8_t body[5];

    body[0] = mid;
    body[1] = result;
    body[2] = (uint8_t)((id >> 8) & 0xFF);
    body[3] = (uint8_t)(id & 0xFF);
    body[4] = (result == MR_SUCCESS) ? face_dir : 0;
    lock_send(LOCK_MID_REPLY, sizeof(body), body, 0);
}

static void lock_reply_unlock(uint8_t mid, uint8_t result, uint32_t id, const uint8_t *name, uint8_t admin, int timeout_only)
{
    uint8_t body[38];

    if (timeout_only) {
        body[0] = mid;
        body[1] = result;
        lock_send(LOCK_MID_REPLY, 2, body, 0);
        return;
    }
    memset(body, 0, sizeof(body));
    body[0] = mid;
    body[1] = result;
    body[2] = (uint8_t)((id >> 8) & 0xFF);
    body[3] = (uint8_t)(id & 0xFF);
    if (name) {
        memcpy(&body[4], name, LOCK_USER_NAME_SIZE);
    }
    body[36] = admin;
    body[37] = 0;
    lock_send(LOCK_MID_REPLY, sizeof(body), body, 0);
}

static void lock_prepare_ae(int is_unlock)
{
    aeParameters_t ae_param;

    InitAE();
    getAEParameters(&ae_param);
    ae_param.targetDN = is_unlock ? VERIFY_AE_TARGET : ENROLL_AE_TARGET;
    ae_param.black_lv = 0x00;
    ae_param.converge_out_ratio = is_unlock ? 25 : 35;
    ae_param.converge_in_ratio = is_unlock ? 15 : 35;
    setAEParameters(&ae_param);
}

static void lock_bio_finish(int32_t ret)
{
    uint8_t is_unlock = g_bio.is_unlock;
    uint8_t msg_id = g_bio.msg_id;
    uint8_t admin = g_bio.admin;
    uint8_t face_dir = g_bio.face_dir;
    uint8_t msg_dir = g_bio.msg_dir;
    uint32_t enroll_id = g_bio.enroll_data.user_id;
    uint32_t verify_id = g_bio.verify_reply.user_id;
    uint8_t verify_type = g_bio.verify_reply.type;
    int32_t target_type = g_bio.algo_result.target_type;
    uint8_t name[LOCK_USER_NAME_SIZE];

    memcpy(name, g_bio.name, sizeof(name));
    memset(&g_bio, 0, sizeof(g_bio));
    algo_face_set_enroll_dir(0, 0, 0);

    if (is_unlock) {
        if (ret == SDK_CODE_TIMEOUT) {
            lock_reply_unlock(msg_id, MR_FAILED4_TIMEOUT, 0, NULL, 0, 1);
        } else if (g_demo_mode &&
                   target_type == pix_detect_target_type_face &&
                   (ret == SDK_CODE_OK || ret == SDK_CODE_MATCH_ERROR)) {
            /* 体验模式人脸直接放行，用户号回 0。 */
            lock_reply_unlock(msg_id, MR_SUCCESS, 0, NULL, 0, 0);
        } else if (ret == SDK_CODE_OK) {
            uint8_t stored_admin = 0;
            uint8_t stored_name[LOCK_USER_NAME_SIZE];
            memset(stored_name, 0, sizeof(stored_name));
            lock_load_user_meta(verify_type, verify_id, &stored_admin, stored_name);
            lock_reply_unlock(msg_id, MR_SUCCESS, verify_id, stored_name, stored_admin, 0);
        } else {
            lock_reply_unlock(msg_id, lock_result_from_sdk(ret), 0, NULL, 0, 0);
        }
    } else if (ret == SDK_CODE_OK) {
        lock_save_user_meta(target_type, enroll_id, admin, name,
                            (target_type == pix_detect_target_type_face) ? msg_dir : 0);
        lock_reply_enroll(msg_id, MR_SUCCESS, enroll_id, face_dir);
    } else {
        lock_reply_enroll(msg_id, lock_result_from_sdk(ret), 0, 0);
    }
}

static void lock_run_bio(const lock_frame_t *frame, int is_unlock)
{
    MSG_ENROLL_BY_ID enroll_data;
    uint8_t name[LOCK_USER_NAME_SIZE];
    uint8_t admin = 0;
    uint8_t enroll_type = LOCK_ENROLL_ONCE_PALM;
    uint8_t face_dir = 0;
    uint8_t msg_dir = 0;
    uint8_t timeout_s = LOCK_DEFAULT_TIMEOUT_S;
    int32_t forced;

    /* 上一轮还没应答时不再开第二轮，避免两帧采图叠在一起。 */
    if (g_bio.active) {
        lock_reply(frame->msg_id, MR_REJECTED, NULL, 0, 0);
        return;
    }

    memset(name, 0, sizeof(name));
    memset(&enroll_data, 0, sizeof(enroll_data));

    if (is_unlock) {
        /* 超时在最后一字节。0x12 人脸或掌静脉，0xA2 只认人脸。 */
        if (frame->body_size >= 1 && frame->body[frame->body_size - 1] != 0) {
            timeout_s = frame->body[frame->body_size - 1];
        }
        forced = (frame->msg_id == LOCK_MID_UNLOCK_FACE)
            ? pix_detect_target_type_face
            : pix_detect_target_type_undefine;
    } else {
        if (frame->body_size >= 1) {
            admin = frame->body[0];
        }
        if (frame->body_size > 1) {
            uint16_t n = (uint16_t)(frame->body_size - 1u);
            if (n > LOCK_USER_NAME_SIZE) {
                n = LOCK_USER_NAME_SIZE;
            }
            memcpy(name, frame->body + 1, n);
        }
        if (frame->msg_id == LOCK_MID_ENROLL) {
            if (frame->body_size < 6) {
                lock_reply_enroll(frame->msg_id, MR_FAILED4_INVALIDPARAM, 0, 0);
                return;
            }
            enroll_type = frame->body[frame->body_size - 6];
            if (enroll_type > LOCK_ENROLL_ONCE_FACE) {
                lock_reply_enroll(frame->msg_id, MR_FAILED4_INVALIDPARAM, 0, 0);
                return;
            }
            forced = lock_enroll_forced_type(enroll_type);
        } else {
            forced = pix_detect_target_type_face;
            if (frame->body_size >= 1 && frame->body[frame->body_size - 1] != 0) {
                timeout_s = frame->body[frame->body_size - 1];
            }
            if (frame->body_size >= 2) {
                msg_dir = frame->body[frame->body_size - 2];
            }
            if (frame->msg_id == LOCK_MID_ENROLL_DUAL && msg_dir == LOCK_FACEDIR_LEFT) {
                face_dir = LOCK_FACEDIR_ALL;
            }
            /* 多角度只落实正向；其余方向直接成功，不采图、不写底库。 */
            if (frame->msg_id == LOCK_MID_ENROLL_DUAL &&
                lock_face_dir_known(msg_dir) &&
                msg_dir != LOCK_FACEDIR_MIDDLE) {
                uint32_t exist = 0;

                if (lock_face_find_name(name, &exist, NULL) != 0) {
                    exist = 0;
                }
                lock_reply_enroll(frame->msg_id, MR_SUCCESS, exist, face_dir);
                return;
            }
        }
        enroll_data.user_id = LOCK_ID_AUTO;
        enroll_data.timeout = timeout_s;
        enroll_data.type = (uint8_t)forced;
    }

    dbg_printf(DBG_LESS_INFO, "[LOCK] %s mid=0x%02X timeout=%u type=%d\n",
               is_unlock ? "unlock" : "enroll", frame->msg_id, timeout_s, forced);

    memset(&g_bio, 0, sizeof(g_bio));
    g_bio.is_unlock = (uint8_t)(is_unlock ? 1 : 0);
    g_bio.msg_id = frame->msg_id;
    g_bio.admin = admin;
    g_bio.face_dir = face_dir;
    g_bio.msg_dir = msg_dir;
    g_bio.timeout_s = timeout_s;
    g_bio.forced = forced;
    memcpy(g_bio.name, name, sizeof(g_bio.name));
    g_bio.enroll_data = enroll_data;
    lock_prepare_ae(is_unlock);
    g_bio.t0 = app_timer_get_current_time_ms();
    g_bio.active = 1;
}

void lock_uart_bio_poll(void)
{
    IMG_INFO img_info;
    uint32_t jpg_addr = 0, jpg_size = 0;
    int32_t ret;

    if (!g_bio.active) {
        return;
    }

    wdt_refresh();
    if ((uint32_t)(app_timer_get_current_time_ms() - g_bio.t0) >= (uint32_t)g_bio.timeout_s * 1000u) {
        lock_bio_finish(SDK_CODE_TIMEOUT);
        return;
    }

    /* Same pair as the SDK enroll/verify path: IR 640x368 plus HM0360. */
    memset(&img_info, 0, sizeof(img_info));
    if (protocol_capture_pair(&img_info, &jpg_addr, &jpg_size) != API_SUCC) {
        return;
    }
    if (!g_bio.ae_ready) {
        dp_reset(img_info, &g_bio.algo_result);
        g_bio.ae_ready = 1;
    }
    memset(&g_bio.algo_result, 0, sizeof(g_bio.algo_result));

    if (g_bio.is_unlock) {
        memset(&g_bio.verify_reply, 0, sizeof(g_bio.verify_reply));
        ret = algo_verify(img_info, &g_bio.algo_result, &g_bio.verify_reply, g_bio.forced);
        if (ret == SDK_CODE_OK || ret == SDK_CODE_MATCH_ERROR) {
            lock_bio_finish(ret);
        }
    } else {
        lock_bind_face_dir();
        ret = algo_enroll(img_info, &g_bio.algo_result, &g_bio.enroll_data);
        algo_face_set_enroll_dir(0, 0, 0);
        if (ret == SDK_CODE_OK || ret == SDK_CODE_REPEATED_ENROLL ||
            ret == SDK_CODE_MEMORY_NOMEMORY || ret == SDK_CODE_REPEATED_ID) {
            lock_bio_finish(ret);
        }
    }
}

int lock_uart_bio_active(void)
{
    return g_bio.active ? 1 : 0;
}

void lock_uart_bio_abort(void)
{
    if (!g_bio.active) {
        return;
    }
    lock_bio_finish(SDK_CODE_TIMEOUT);
}

static void lock_frame_handler(const lock_frame_t *frame)
{
    xprintf("[LOCK] rx mid=0x%02X size=%u\n", frame->msg_id, frame->body_size);
    switch (frame->msg_id) {
    case LOCK_MID_ENCKEY:
        lock_handle_enckey(frame);
        break;
    case LOCK_MID_INIT:
    case LOCK_MID_INIT_FACE:
        lock_handle_init(frame);
        break;
    case LOCK_MID_GET_VERSION:
        lock_handle_version();
        break;
    case LOCK_MID_POWERDOWN:
        lock_handle_powerdown();
        break;
    case LOCK_MID_VERIFY_LEVEL:
        lock_handle_verify_level(frame);
        break;
    case LOCK_MID_DELUSER:
        lock_handle_deluser(frame);
        break;
    case LOCK_MID_DELALL:
        lock_handle_delall();
        break;
    case LOCK_MID_DELALL_PALM:
        lock_handle_delall_palm();
        break;
    case LOCK_MID_GET_USER:
        lock_handle_get_user(frame);
        break;
    case LOCK_MID_GET_ALLUSER:
        lock_handle_get_all(frame);
        break;
    case LOCK_MID_ENROLL:
    case LOCK_MID_ENROLL_DUAL:
    case LOCK_MID_ENROLL_ONCE:
        lock_run_bio(frame, 0);
        break;
    case LOCK_MID_UNLOCK:
    case LOCK_MID_UNLOCK_FACE:
        /* 体验模式不采图，用户号回 0。 */
        if (g_demo_mode) {
            lock_reply_unlock(frame->msg_id, MR_SUCCESS, 0, NULL, 0, 0);
            break;
        }
        lock_run_bio(frame, 1);
        break;
    case LOCK_MID_DEMOMODE:
        lock_handle_demomode(frame);
        break;
    case LOCK_MID_TEST:
        lock_handle_test(frame);
        break;
    case LOCK_MID_DEBUG:
        lock_handle_debug(frame);
        break;
    default:
        dbg_printf(DBG_LESS_INFO, "[LOCK] unhandled mid=0x%02X\n", frame->msg_id);
        lock_reply(frame->msg_id, MR_REJECTED, NULL, 0, 0);
        break;
    }
}

/* 从 g_rx 里按同步字切帧。半包留下次再切，坏帧只跳过 EF AA 继续找。 */
static void lock_parse(void)
{
    uint32_t pos = 0;

    /* 至少要有密文头 4 字节才能判断是不是一帧的开头 */
    while (pos + LOCK_CRYPT_HDR <= g_rx_len) {
        lock_frame_t frame;
        /* 没对上 EF AA：滑 1 字节再找 */
        if (g_rx[pos] != LOCK_SYNC0 || g_rx[pos + 1] != LOCK_SYNC1) {
            pos++;
            continue;
        }

        if (g_encrypt_on) {
            /* 密文: EF AA | BodyLen(2) | AES块 | xor。BodyLen 必须 16 对齐 */
            uint16_t body_len = (uint16_t)((g_rx[pos + 2] << 8) | g_rx[pos + 3]);
            uint32_t frame_total;
            uint8_t calc, recv;
            uint8_t body[LOCK_MAX_BODY];
            uint16_t data_size;

            if (body_len < 16u || body_len > LOCK_MAX_BODY || (body_len % 16u) != 0u) {
                pos += 2; /* 长度不像密文体，丢掉这组同步字 */
                continue;
            }
            frame_total = (uint32_t)LOCK_CRYPT_HDR + body_len + 1u;
            if (pos + frame_total > g_rx_len) {
                break; /* 密文体还没收齐 */
            }
            calc = lock_xor(&g_rx[pos + LOCK_CRYPT_HDR], body_len);
            recv = g_rx[pos + LOCK_CRYPT_HDR + body_len];
            if (calc != recv) {
                pos += 2;
                continue;
            }
            memcpy(body, &g_rx[pos + LOCK_CRYPT_HDR], body_len);
            lock_aes128_ecb(g_aes_key, body, body_len, 1);
            /* 解密后: MsgID | Size(2) | Data | 补0。Size 是 Data 长度 */
            data_size = (uint16_t)((body[1] << 8) | body[2]);
            if ((uint32_t)data_size + 3u > body_len || data_size > LOCK_MAX_BODY) {
                pos += 2;
                continue;
            }
            memset(&frame, 0, sizeof(frame));
            frame.msg_id = body[0];
            frame.body_size = data_size;
            if (data_size) {
                memcpy(frame.body, body + 3, data_size);
            }
            lock_frame_handler(&frame);
            pos += frame_total;
        } else {
            /* 明文: EF AA | MsgID | Size(2) | Data | xor。头比密文多 1 字节 */
            uint16_t body_size;
            uint32_t frame_total;
            uint8_t calc, recv;

            if (pos + LOCK_PLAIN_HDR > g_rx_len) {
                break; /* 明文头还没收齐 */
            }
            body_size = (uint16_t)((g_rx[pos + 3] << 8) | g_rx[pos + 4]);
            if (body_size > LOCK_MAX_BODY) {
                pos += 2;
                continue;
            }
            frame_total = (uint32_t)LOCK_PLAIN_HDR + body_size + 1u;
            if (pos + frame_total > g_rx_len) {
                break; /* Data 或校验字还没收齐 */
            }
            /* xor 从 MsgID 起，盖住 MsgID + Size + Data */
            calc = lock_xor(&g_rx[pos + 2], 3u + body_size);
            recv = g_rx[pos + LOCK_PLAIN_HDR + body_size];
            if (calc != recv) {
                dbg_printf(DBG_LESS_INFO, "[LOCK] checksum mismatch calc=0x%02X recv=0x%02X\n", calc, recv);
                pos += 2;
                continue;
            }
            memset(&frame, 0, sizeof(frame));
            frame.msg_id = g_rx[pos + 2];
            frame.body_size = body_size;
            if (body_size) {
                memcpy(frame.body, &g_rx[pos + LOCK_PLAIN_HDR], body_size);
            }
            lock_frame_handler(&frame);
            pos += frame_total;
        }
    }

    /* 已切走的前缀丢掉，半包留在 g_rx 开头 */
    if (pos > 0) {
        if (pos < g_rx_len) {
            memmove(g_rx, g_rx + pos, g_rx_len - pos);
        }
        g_rx_len -= pos;
    }
    /* 剩下一截比最大帧还长，说明一直对不上，整段丢弃 */
    if (g_rx_len > LOCK_MAX_FRAME) {
        g_rx_len = 0;
    }
}

void lock_uart_init(void)
{
    memcpy(g_enc_rule, g_default_rule, sizeof(g_enc_rule));
    memset(g_aes_key, 0, sizeof(g_aes_key));
    g_encrypt_on = 0;
    g_demo_mode = 0;
    g_lock_log_lv = 1;
    g_rx_len = 0;
    memset(&g_bio, 0, sizeof(g_bio));
    algo_face_set_enroll_dir(0, 0, 0);
    memset(g_device_id, 0, sizeof(g_device_id));
    memcpy(g_device_id, "WE2-PALMVEIN-DSM001", 19);
    lock_enckey_load();
}

/* 串口读到的字节先追加，再交给 lock_parse() 按帧切开 */
void lock_uart_feed(const uint8_t *data, int len)
{
    if (!data || len <= 0) {
        return;
    }
    if (g_rx_len + (uint32_t)len > LOCK_RX_BUF) {
        dbg_printf(DBG_LESS_INFO, "[LOCK] rx overflow, drop\n");
        g_rx_len = 0;
    }
    if (g_rx_len + (uint32_t)len > LOCK_RX_BUF) {
        return;
    }
    memcpy(g_rx + g_rx_len, data, (uint32_t)len);
    g_rx_len += (uint32_t)len;
    lock_dump("rx", data, (uint32_t)len);
    lock_parse();
}
