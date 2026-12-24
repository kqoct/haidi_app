#ifndef __LOCK_UART_H__
#define __LOCK_UART_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * 德施曼锁板串口协议，帧格式与 ks_app/meglock_uart 一致。
 * 明文: EF AA | MsgID | Size(2 BE) | Data | xor(MsgID+Size+Data)
 * 密文: EF AA | BodyLen(2 BE, 16对齐) | AES-ECB(MsgID|Size|Data|pad0) | xor(body)
 * MID_INIT / MID_INIT_FACE 的 mode==1 进入密文；MID_ENCKEY 只在明文下发抽取规则。
 * 命令号与 SSC372 meglock_uart.h 一致：识别阈值 0xD4，单人脸识别 0xA2，
 * 删除全部掌静脉 0x66，体验模式 0xFE，测试 0xE0，日志等级 0xE1。
 *
 * enroll_data->user_id 填 LOCK_ID_AUTO 时，由 lock_assign_user_id() 按识别到的
 * 人脸/掌静脉分配锁板用户号（人脸 1..N，掌静脉 N+1 起）。
 */
#define LOCK_ID_AUTO            (0xFFFFFFFEu)
#define LOCK_DEV_ID_SIZE        (20)
#define LOCK_VERSION_SIZE       (32)
#define LOCK_USER_NAME_SIZE     (32)

void lock_uart_init(void);
void lock_uart_feed(const uint8_t *data, int len);
void lock_uart_notify_ready(void);

/* 注册/解锁收到命令后只建会话。主循环每次调用跑一帧。 */
void lock_uart_bio_poll(void);
/* 有未结束的注册/解锁时返回 1。 */
int lock_uart_bio_active(void);
/* 主动结束当前注册/解锁，并按超时应答。锁线电平变化不调用它。 */
void lock_uart_bio_abort(void);

/* 返回 0 表示已分配；目标类型库满返回 -1 */
int lock_assign_user_id(int32_t target_type, uint32_t *id);

#ifdef __cplusplus
}
#endif

#endif /* __LOCK_UART_H__ */
