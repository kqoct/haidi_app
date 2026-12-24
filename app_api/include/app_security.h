#ifndef APP_SECURITY_H_
#define APP_SECURITY_H_

#ifdef __cplusplus
extern "C" {
#endif

int32_t app_sec_init();
int32_t app_sec_calc_hash_sha256(uint32_t data_addr, uint32_t data_len, uint8_t *hash_result, uint32_t result_size);
int32_t app_sec_aes256_ecb_encrypt(uint8_t *key, int32_t key_len, uint8_t *plain_text_data, uint8_t *output_data, uint32_t data_size);
int32_t app_sec_aes256_ecb_decrypt(uint8_t *key, int32_t key_len, uint8_t *encrypted_data, uint8_t *output_data, uint32_t data_size);
int32_t app_sec_aes256_cbc_encrypt(uint8_t *iv, int32_t iv_len, uint8_t *key, int32_t key_len, uint8_t *plain_text_data, uint8_t *output_data, uint32_t data_size);
int32_t app_sec_aes256_cbc_decrypt(uint8_t *iv, int32_t iv_len, uint8_t *key, int32_t key_len, uint8_t *encrypted_data, uint8_t *output_data, uint32_t data_size);
int32_t app_sec_aes128_gcm_encrypt(uint8_t *iv, int32_t iv_len, uint8_t *key, int32_t key_len, uint8_t *input_data,uint32_t input_data_len, uint8_t *output_data, uint8_t *additional,uint32_t additional_len, uint8_t *tag,uint32_t tag_len);
int32_t app_sec_aes128_gcm_decrypt(uint8_t *iv, int32_t iv_len, uint8_t *key, int32_t key_len, uint8_t *input_data,uint32_t input_data_len, uint8_t *output_data, uint8_t *additional,uint32_t additional_len, uint8_t *tag,uint32_t tag_len);
int32_t app_sec_hmac_sha256_encrypt(uint8_t *key, uint32_t key_len, uint8_t *input_data,uint32_t input_data_len, uint8_t *output_data);
int32_t app_sec_hkdf_encrypt(uint8_t *salt,uint32_t salt_len,uint8_t *key, uint32_t key_len, uint8_t *info_data,uint32_t info_data_len, uint8_t *output_data,uint32_t output_data_len);
#ifdef __cplusplus
}
#endif

#endif /* APP_SECURITY_H_ */

