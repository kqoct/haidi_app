#include "app_platform.h"
#include "app_security.h"
#include "hx_hal_sec.h"
#include "hx_drv_def.h"

int32_t app_sec_init()
{
    himax_sec_init();

    return 0;
}

int32_t app_sec_calc_hash_sha256(uint32_t data_addr, uint32_t data_len, uint8_t *hash_result, uint32_t result_size)
{
    HashInfo_t hashInfo = {};
    SecError_t error = CC_OK;

    //printf("sizeof(hashResult) = %d\n", sizeof(hashResult));
    if (result_size < sizeof(CCHashResult_t)) {
        //printf("hash_result buffer is too small. (need %d but only has %d)\n", sizeof(CCHashResult_t), result_size);
        return -1;
    }
    memset(hash_result, 0, sizeof(CCHashResult_t));
    hashInfo.ctx.mode = HASH_SHA256;
    hashInfo.input = (uint8_t *)data_addr;
    hashInfo.inputLen = data_len;
    hashInfo.output = hash_result;
    error = hx_drv_hash(&hashInfo, NULL);

#if 0 //dump hash result
    uint8_t *ptr = hash_result;

    for (int32_t i = 0; i < sizeof(CCHashResult_t); i++) {
        printf("%02X ", ptr[i]);
        if ((i + 1) % 16 == 0) {
            printf("\n");
        }
    }
#endif

    return error;
}

int32_t app_sec_aes256_ecb_encrypt(uint8_t *key, int32_t key_len, uint8_t *plain_text_data, uint8_t *output_data, uint32_t data_size)
{
    CryptoCtx_AES_t cryptoInfo = {};
    SecError_t rc = SEC_ERROR_OK;
    int32_t i;

    if (0 != data_size%16) { //multipler of 16
        printf("data size(%d) should be multipler of 16!\n");
        return -1;
    }

    // Encryption configs 
    cryptoInfo.ctx.dir = CRYPTO_DIRECTION_ENCRYPT;
    cryptoInfo.ctx.mode = CIPHER_ECB;
    cryptoInfo.ctx.cryptoKey = USER_KEY;
    memcpy(cryptoInfo.ctx.keyBuf, key, 32);

    cryptoInfo.keybits = 8*32;
    cryptoInfo.length = data_size;//SEC_BUF_SIZE; //multipler of 16
    cryptoInfo.input = plain_text_data; //multipler of 16
    cryptoInfo.output = output_data; //multipler of 16

    rc = hx_drv_aes(&cryptoInfo, NULL);

    return rc;
}

int32_t app_sec_aes256_ecb_decrypt(uint8_t *key, int32_t key_len, uint8_t *encrypted_data, uint8_t *output_data, uint32_t data_size)
{
    CryptoCtx_AES_t cryptoInfo = {};
    SecError_t rc = SEC_ERROR_OK;
    int32_t i;

    if (0 != data_size%16) { //multipler of 16
        printf("data size(%d) should be multipler of 16!\n");
        return -1;
    }

    // Decryption configs 
    cryptoInfo.ctx.dir = CRYPTO_DIRECTION_DECRYPT;
    cryptoInfo.ctx.mode = CIPHER_ECB;
    cryptoInfo.ctx.cryptoKey = USER_KEY;
    memcpy(cryptoInfo.ctx.keyBuf, key, 32);

    cryptoInfo.keybits = 8*32;
    cryptoInfo.length = data_size;//SEC_BUF_SIZE; //multipler of 16
    cryptoInfo.input = encrypted_data; //multipler of 16
    cryptoInfo.output = output_data; //multipler of 16

    rc = hx_drv_aes(&cryptoInfo, NULL);

    return rc;
}

int32_t app_sec_aes256_cbc_encrypt(uint8_t *iv, int32_t iv_len, uint8_t *key, int32_t key_len, uint8_t *plain_text_data, uint8_t *output_data, uint32_t data_size)
{
    CryptoCtx_AES_t cryptoInfo = {};
    SecError_t rc = SEC_ERROR_OK;
    int32_t i;

    if (0 != data_size%16) { //multipler of 16
        printf("data size(%d) should be multipler of 16!\n");
        return -1;
    }

    if (16 != iv_len) { //multipler of 16
        printf("initial vector size(%d) must be 16!\n");
        return -2;
    }

    // Encryption configs 
    cryptoInfo.ctx.dir = CRYPTO_DIRECTION_ENCRYPT;
    cryptoInfo.ctx.mode = CIPHER_CBC;
    cryptoInfo.ctx.cryptoKey = USER_KEY;
    memcpy(cryptoInfo.ctx.ivBuf, iv, 16);
    memcpy(cryptoInfo.ctx.keyBuf, key, 32);

    cryptoInfo.keybits = 8*32;
    cryptoInfo.length = data_size;//SEC_BUF_SIZE; //multipler of 16
    cryptoInfo.input = plain_text_data; //multipler of 16
    cryptoInfo.output = output_data; //multipler of 16

    rc = himax_sec_crypto(CMD_TYPE_CRYPTO, (uint32_t)&cryptoInfo, NULL);

    return rc;
}

int32_t app_sec_aes256_cbc_decrypt(uint8_t *iv, int32_t iv_len, uint8_t *key, int32_t key_len, uint8_t *encrypted_data, uint8_t *output_data, uint32_t data_size)
{
    CryptoCtx_AES_t cryptoInfo = {};
    SecError_t rc = SEC_ERROR_OK;
    int32_t i;

    if (0 != data_size%16) { //multipler of 16
        printf("data size(%d) should be multipler of 16!\n");
        return -1;
    }

    if (16 != iv_len) { //multipler of 16
        printf("initial vector size(%d) must be 16!\n");
        return -2;
    }

    // Decryption configs 
    cryptoInfo.ctx.dir = CRYPTO_DIRECTION_DECRYPT;
    cryptoInfo.ctx.mode = CIPHER_CBC;
    cryptoInfo.ctx.cryptoKey = USER_KEY;
    memcpy(cryptoInfo.ctx.ivBuf, iv, 16);
    memcpy(cryptoInfo.ctx.keyBuf, key, 32);

    cryptoInfo.keybits = 8*32;
    cryptoInfo.length = data_size;//SEC_BUF_SIZE; //multipler of 16
    cryptoInfo.input = encrypted_data; //multipler of 16
    cryptoInfo.output = output_data; //multipler of 16

    rc = himax_sec_crypto(CMD_TYPE_CRYPTO, (uint32_t)&cryptoInfo, NULL);

    return rc;
}

int32_t app_sec_hmac_sha256_encrypt(uint8_t *key, uint32_t key_len, uint8_t *input_data,uint32_t input_data_len, uint8_t *output_data)
{
    MACDataInfo_t macDataInfoHMAC = {};
    SecError_t rc = SEC_ERROR_OK;

    macDataInfoHMAC.macType = MAC_HMAC;
    macDataInfoHMAC.mdType = MBEDTLS_MD_SHA256;
    macDataInfoHMAC.key = key;
    macDataInfoHMAC.keylen = key_len;
    macDataInfoHMAC.input = input_data;
    macDataInfoHMAC.ilen = input_data_len;
    macDataInfoHMAC.output = output_data;
    
    rc = himax_sec_mac(CMD_TYPE_MAC_GENERATE, (uint32_t)&macDataInfoHMAC, NULL);
    if (0 != rc){
        return -1;
    }
    
    return rc;
}


int32_t app_sec_hkdf_encrypt(uint8_t *salt,uint32_t salt_len,uint8_t *key, uint32_t key_len, uint8_t *info_data,uint32_t info_data_len, uint8_t *output_data,uint32_t output_data_len)
{
    SecError_t rc = SEC_ERROR_OK;
    KDFInfo_t kdfInfo = {};
    HKDFDataInfo_t hkdfDataInfo = {};

    /* config HMAC-KDF */
    kdfInfo.kdf_type = EXTRACT_EXPAND;
    kdfInfo.pKDF = &hkdfDataInfo;
    
    hkdfDataInfo.md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    hkdfDataInfo.salt = salt;
    hkdfDataInfo.salt_len = salt_len;
    hkdfDataInfo.ikm = key;
    hkdfDataInfo.ikm_len = key_len;
    hkdfDataInfo.info = info_data;
    hkdfDataInfo.info_len = info_data_len;
    hkdfDataInfo.okm = output_data;
    hkdfDataInfo.okm_len = output_data_len;
    
    rc = himax_sec_key_derived(CMD_TYPE_KEY_DERIVE, (uint32_t)&kdfInfo, NULL);
    if (0 != rc){
        return rc;
    }
    
    return rc;
}

int32_t app_sec_aes128_gcm_encrypt(uint8_t *iv, int32_t iv_len, uint8_t *key, int32_t key_len, uint8_t *input_data,uint32_t input_data_len
    , uint8_t *output_data, uint8_t *additional,uint32_t additional_len, uint8_t *tag,uint32_t tag_len)
{
    SecError_t rc = SEC_ERROR_OK;
    CryptoInfo_AES_AE_t cryptoInfoAesAE = {};
    CryptoCtx_AES_GCM_t cryptoCtxAesGCM = {};

    cryptoInfoAesAE.cryptoCtx = &cryptoCtxAesGCM;
    cryptoInfoAesAE.crypto_type = CRYPTO_AES_GCM;
    
    cryptoCtxAesGCM.ctx.dir = CRYPTO_DIRECTION_ENCRYPT;
    memcpy(cryptoCtxAesGCM.ctx.keyBuf,key,key_len);
    cryptoCtxAesGCM.keybits = key_len*8;
    cryptoCtxAesGCM.input = input_data;
    cryptoCtxAesGCM.ctx.dataSize = input_data_len;
    cryptoCtxAesGCM.output = output_data;
    cryptoCtxAesGCM.ivBuf = iv;
	cryptoCtxAesGCM.ctx.ivSize = iv_len;
    cryptoCtxAesGCM.addBuf = additional;
	cryptoCtxAesGCM.ctx.aadSize = additional_len;
    cryptoCtxAesGCM.tagBuf = tag;
	cryptoCtxAesGCM.ctx.tagSize = tag_len;
    
    rc = hx_drv_aes_ae(&cryptoInfoAesAE, NULL);

    return rc;
}

int32_t app_sec_aes128_gcm_decrypt(uint8_t *iv, int32_t iv_len, uint8_t *key, int32_t key_len, uint8_t *input_data,uint32_t input_data_len
    , uint8_t *output_data, uint8_t *additional,uint32_t additional_len, uint8_t *tag,uint32_t tag_len)
{
    SecError_t rc = SEC_ERROR_OK;
    CryptoInfo_AES_AE_t cryptoInfoAesAE = {};
    CryptoCtx_AES_GCM_t cryptoCtxAesGCM = {};

    cryptoInfoAesAE.cryptoCtx = &cryptoCtxAesGCM;
    cryptoInfoAesAE.crypto_type = CRYPTO_AES_GCM;

    cryptoCtxAesGCM.ctx.dir = CRYPTO_DIRECTION_DECRYPT;
    memcpy(cryptoCtxAesGCM.ctx.keyBuf,key,key_len);
    cryptoCtxAesGCM.keybits = key_len*8;
    cryptoCtxAesGCM.input = input_data;
    cryptoCtxAesGCM.ctx.dataSize = input_data_len;
    cryptoCtxAesGCM.output = output_data;
    cryptoCtxAesGCM.ivBuf = iv;
	cryptoCtxAesGCM.ctx.ivSize = iv_len;
    cryptoCtxAesGCM.addBuf = additional;
	cryptoCtxAesGCM.ctx.aadSize = additional_len;
    cryptoCtxAesGCM.tagBuf = tag;
	cryptoCtxAesGCM.ctx.tagSize = tag_len;
    
    rc = hx_drv_aes_ae(&cryptoInfoAesAE, NULL);
    if (0 != rc){
        return rc;
    } 

    return rc;
}