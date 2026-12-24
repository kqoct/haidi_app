#ifndef __LOCK_AES_H__
#define __LOCK_AES_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* seed 的 MD5 十六进制串按 rule[i]（0..31）抽取 16 个字符，作为 AES 密钥。 */
int lock_derive_aes_key(const uint8_t rule[16], const uint8_t seed[4], uint8_t key[16]);

/* AES-128-ECB，len 必须为 16 的倍数；decrypt=0 加密，非 0 解密。 */
void lock_aes128_ecb(const uint8_t key[16], uint8_t *buf, uint16_t len, int decrypt);

#ifdef __cplusplus
}
#endif

#endif /* __LOCK_AES_H__ */
