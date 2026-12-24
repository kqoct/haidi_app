#ifndef __SECURITY__
#define __SECURITY__
#define PADDING_BUFFER (16)
#ifdef __cplusplus
extern "C"
{
#endif

typedef enum
{
    PERMANENT_KEY,
    SESSION_KEY,
} SECURITY_KEY_TYPE;

void pkcs7_padding(uint8_t* plaintext,uint32_t* length);

/**
 * @brief   reinit session key
 * @details when session key / iv fail need to reinit security communication
 */
void security_init_session_key();

/**
 * @brief   exchange permanent key
 * @param[in]   rx_permanent_key    recv permanent key
 * @details recv permanent key and store to flash/otp
 */
int security_permanent_key_exchange(uint8_t* rx_permanent_key);

/**
 * @brief   exchange rnd number,and combine them togther
 * @param[in]   rx_rnd_number   recv 6 byte rnd number  
 * @param[out]  tx_rnd_number   send 6 byte rnd number
 * @details recv 6 byte rnd number and gen another 6 byte rnd bumber,combin together to 12 byte
 */
int security_rnd_number_exchange(uint8_t* rx_rnd_number,uint8_t* tx_rnd_number);

/**
 * @brief   generate session key
 * @details use hkdf to generate session key
 */
int security_generate_session_key();

/**
 * @brief   generate permanent/session key hash value 
 * @param[in]   key_type        select key type will send
 * @param[in]   encrypt_buffer  the key hash value
 * @details generate key hash value for verify that key are same/not same 
 */
int security_key_verification(SECURITY_KEY_TYPE key_type,uint8_t* encrypt_buffer);

/**
 * @brief   aes gcm encrypt
 * @param[in,out]   encrypt_buffer  input plaintext , will encrypt by gcm 
 * @param[in,out]   encrypt_size    encrypt data size
 * @param[in]       tmp_buffer      for store encrypt data
 * @details will encrypt plaintext by gcm
 */
int security_gcm_encrypt(uint8_t* encrypt_buffer,uint16_t* encrypt_size,uint8_t* tmp_buffer);

/**
 * @brief   aes gcm decrypt
 * @param[in,out]   decrypt_buffer  input ciphertext , will decrypt by gcm 
 * @param[in]       tmp_buffer      for store decrypt data
 * @details will decrypt ciphertext by gcm
 */
int security_gcm_decrypt(uint8_t* decrypt_buffer,uint8_t* tmp_buffer);

#ifdef __cplusplus
}
#endif

#endif  //__SECURITY__