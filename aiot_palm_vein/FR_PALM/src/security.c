#include "WE2_debug.h"

#include "md5.h"
#include "hx_hal_sec.h"
#include "hx_drv_def.h"
#include "db.h"
#include "protocol.h"
#include "security.h"
#include "app_security.h"
#include "app_storage.h"

#define OTP_WRITE (FALSE)
#define REL_ENC_KEY_OTP_ADDR (0x53)
#define REL_ENC_KEY_OTP_SZIE (8) //4bytes/addr
static uint8_t g_init_enc_seed[4] = {0};
static uint8_t g_init_enc_seed_md5[16] = {0};
static uint8_t g_aes_ecb_key[32] = {0};

static uint8_t g_permanent_key[32]={0};
static uint8_t g_session_key[16]={0};
static uint8_t g_salt[12] = {0};
static uint8_t g_info[] = {"SessionKey"};
static uint8_t g_hmac_msg[] = {"HMX_Key_Verify"};
static uint8_t g_iv[12]={0};

void pkcs7_padding(uint8_t* plaintext,uint32_t* length)
{
    uint32_t remain = 0x10 - (*length) & 0xF; //%16

    if(remain==0)
        remain = 16; //if %16 = 0 , then sill padding 16

    for(uint32_t i = *length ; i<*length+remain; i++)
    {
        plaintext[TX_SYNCWORD_SIZE+i] = remain;
    }
    *length += remain;
}

int security_set_rel_enc_key(uint8_t* rel_enc_key, uint32_t rel_enc_len)
{
    int ret=SDK_CODE_OK;

    otp_wc_read otp_wc_data_read;
    otp_wc_write otp_wc_data_write;
    uint32_t r_otp_value[REL_ENC_KEY_OTP_SZIE] = {0};
    uint32_t w_otp_value[REL_ENC_KEY_OTP_SZIE] = {0};
    uint32_t offset;

    memcpy((void*)w_otp_value,(void*)rel_enc_key,rel_enc_len);
    
    #if OTP_WRITE
    for(int i=0;i<REL_ENC_KEY_OTP_SZIE;i++)
    {
        offset = REL_ENC_KEY_OTP_ADDR+i;
        dbg_printf(DBG_LESS_INFO,"offset = 0x%x\n", offset);

        otp_wc_data_read.offset = offset;
        otp_wc_data_read.Data_p = &r_otp_value[i];
        if(SEC_ERROR_OK!= himax_sec_otp(CMD_TYPE_OTP_WC_READ,(uint32_t)&otp_wc_data_read,NULL))
        {
            dbg_printf(DBG_LESS_INFO,"error : %s-%d \n",__FUNCTION__,__LINE__);
            ret = SDK_CODE_INVALID_ARG;
            break;
        }
        
        dbg_printf(DBG_LESS_INFO,"read otp_value=0x%08x\n", r_otp_value[i]);
        

        if(r_otp_value[i] != 0) //read first to prevent from rewrite
        {
            ret = SDK_CODE_INVALID_ARG;
            break;
        }

        otp_wc_data_write.offset = offset;
        otp_wc_data_write.otp_Write_value = w_otp_value[i];
        if(SEC_ERROR_OK!= himax_sec_otp(CMD_TYPE_OTP_WC_WRITE,(uint32_t)&otp_wc_data_write, NULL))
        {
            dbg_printf(DBG_LESS_INFO, "error : %s-%d \n",__FUNCTION__,__LINE__);
            ret = SDK_CODE_INVALID_ARG;
            break;
        }
        dbg_printf(DBG_LESS_INFO,"write otp_value=0x%08x\n", w_otp_value[i]);

        otp_wc_data_read.offset = offset;
        otp_wc_data_read.Data_p = &r_otp_value[i];
        if(SEC_ERROR_OK!= himax_sec_otp(CMD_TYPE_OTP_WC_READ,(uint32_t)&otp_wc_data_read,NULL))
        {
            dbg_printf(DBG_LESS_INFO,"error : %s-%d \n",__FUNCTION__,__LINE__);
            ret = SDK_CODE_INVALID_ARG;
            break;
        }
        
        dbg_printf(DBG_LESS_INFO,"read otp_value=0x%08x\n", r_otp_value[i]);
        
        if(0 != memcmp(&w_otp_value[i],&r_otp_value[i],sizeof(uint32_t)))
        {
            ret=SDK_CODE_MATCH_ERROR;
            break;
        }
    }
    #else
        app_storage_write(ECB_KEY_OFFSET,rel_enc_key,rel_enc_len);
    #endif

    return ret;
}

int security_get_rel_enc_key(uint8_t* rel_enc_key, uint32_t rel_enc_len)
{
    int ret=SDK_CODE_OK;

    otp_wc_read otp_wc_data_read;
    uint32_t r_otp_value[REL_ENC_KEY_OTP_SZIE] = {0};
    uint32_t offset;
    
    #if OTP_WRITE
    for(int i=0;i<REL_ENC_KEY_OTP_SZIE;i++)
    {
        offset = REL_ENC_KEY_OTP_ADDR+i;
        dbg_printf(DBG_LESS_INFO,"offset = 0x%x\n", offset);

        otp_wc_data_read.offset = offset;
        otp_wc_data_read.Data_p = &r_otp_value[i];
        if(SEC_ERROR_OK!= himax_sec_otp(CMD_TYPE_OTP_WC_READ,(uint32_t)&otp_wc_data_read,NULL))
        {
            dbg_printf(DBG_LESS_INFO,"error : %s-%d \n",__FUNCTION__,__LINE__);
            ret = SDK_CODE_INVALID_ARG;
            break;
        }
        
        dbg_printf(DBG_LESS_INFO,"read otp_value=0x%08x\n", r_otp_value[i]);

        rel_enc_key[4*i]=r_otp_value[i]&0xff;
        rel_enc_key[4*i+1]=(r_otp_value[i] >> 8) & 0xff;
        rel_enc_key[4*i+2]=(r_otp_value[i] >> 16) & 0xff;
        rel_enc_key[4*i+3]=(r_otp_value[i] >> 24) & 0xff;
    }
    #else
        app_storage_read(ECB_KEY_OFFSET,rel_enc_key,rel_enc_len);
    #endif
    return ret;
}

int security_set_init_enc_seed(uint8_t* seed)
{
    int ret = SDK_CODE_OK;

    memcpy(g_init_enc_seed,seed,sizeof(g_init_enc_seed));
    md5Hex(seed,4,g_init_enc_seed_md5);

    uint8_t rel_enc_key[32] = {0};
    if(SDK_CODE_OK == security_get_rel_enc_key(rel_enc_key, sizeof(rel_enc_key)))
    {
        dbg_printf(DBG_LESS_INFO,"\n");
        for(uint32_t i=0;i<32;i++) /*derive aes key*/
        {
            g_aes_ecb_key[i] = rel_enc_key[i] ^ g_init_enc_seed_md5[i%16];
            dbg_printf(DBG_LESS_INFO,"%02x",g_aes_ecb_key[i]);
        }
        dbg_printf(DBG_LESS_INFO,"\n");
    }
    else
    {
        dbg_printf(DBG_LESS_INFO,"set aes_ecb_key fail\n");
        ret = SDK_CODE_INVALID_ARG;
    }
    
    return ret;
}

int security_get_init_enc_seed_md5(uint8_t* seed_md5)
{
    memcpy(seed_md5,g_init_enc_seed_md5,sizeof(g_init_enc_seed_md5));

    return SDK_CODE_OK;
}

int security_get_aes_ecb_key(uint8_t* aes_ecb_key)
{
    memcpy(aes_ecb_key,g_aes_ecb_key,sizeof(g_aes_ecb_key));
    return SDK_CODE_OK;
}

int security_ecb_decrypt(uint8_t* decrypt_buffer)
{
    uint32_t decrypt_length = (decrypt_buffer[RX_DATASIZE_MSB_OFFSET] << 8) | (decrypt_buffer[RX_DATASIZE_LSB_OFFSET]);
    int ret = app_sec_aes256_ecb_decrypt(g_aes_ecb_key, sizeof(g_aes_ecb_key),&decrypt_buffer[RX_DATASIZE_DATA_OFFSET], decrypt_buffer, decrypt_length);
    if(ret!=SDK_CODE_OK)
    {
        dbg_printf(DBG_LESS_INFO,"decrypt fail\n");
        return ret;
    }

    return SDK_CODE_OK;
}

int security_ecb_encrypt(uint8_t* encrypt_buffer,uint8_t* encrypt_size,uint8_t* tmp_buffer)
{
    int         ret;
    uint8_t     checksum;
    uint32_t    new_packet_size = *encrypt_size;

    pkcs7_padding(encrypt_buffer,&new_packet_size);
    ret = app_sec_aes256_ecb_encrypt(g_aes_ecb_key, sizeof(g_aes_ecb_key), encrypt_buffer,tmp_buffer, new_packet_size);
    if(ret==-1){
        dbg_printf(DBG_LESS_INFO,"ENCRYPT ECB FAIL\n");
        return ret;
    }

    new_packet_size +=ERR_STATUS_SIZE;

    memcpy(&encrypt_buffer[TX_SEC_DATA_OFFSET],tmp_buffer,new_packet_size);
    encrypt_buffer[TX_MSGID_OFFSET] = MID_ENC_PACKET;
    encrypt_buffer[TX_DATASIZE_MSB_OFFSET] = new_packet_size >> 8;
    encrypt_buffer[TX_DATASIZE_LSB_OFFSET] = new_packet_size & 0xFF; 
    encrypt_buffer[TX_SEC_ERR_STATUS]   = NO_ERROR;
    protocol_generate_xorchecksum(&encrypt_buffer[TX_SEC_MID_OFFSET],TX_MSGID_SIZE+TX_DATA_LEN_SIZE+new_packet_size,&checksum);
    *encrypt_size = TX_SYNCWORD_SIZE+TX_MSGID_SIZE+TX_DATA_LEN_SIZE+new_packet_size+TX_CHECKSUM_SIZE;
    encrypt_buffer[*encrypt_size-1] = checksum;
    return SDK_CODE_OK;
}

int security_permanent_key_init()
{
    int ret=SDK_CODE_OK;

    #if OTP_WRITE
    otp_wc_read otp_wc_data_read;
    uint32_t r_otp_value[REL_ENC_KEY_OTP_SZIE] = {0};
    uint32_t offset;
    
    for(int i=0;i<REL_ENC_KEY_OTP_SZIE;i++)
    {
        offset = REL_ENC_KEY_OTP_ADDR+i;

        otp_wc_data_read.offset = offset;
        otp_wc_data_read.Data_p = &r_otp_value[i];
        if(SEC_ERROR_OK!= himax_sec_otp(CMD_TYPE_OTP_WC_READ,(uint32_t)&otp_wc_data_read,NULL))
        {
            dbg_printf(DBG_LESS_INFO,"error : %s-%d \n",__FUNCTION__,__LINE__);
            ret = SDK_CODE_INVALID_ARG;
            break;
        }

        g_permanent_key[4*i]=r_otp_value[i]&0xff;
        g_permanent_key[4*i+1]=(r_otp_value[i] >> 8) & 0xff;
        g_permanent_key[4*i+2]=(r_otp_value[i] >> 16) & 0xff;
        g_permanent_key[4*i+3]=(r_otp_value[i] >> 24) & 0xff;
    }
    #else
        app_storage_read(GCM_KEY_OFFSET,g_permanent_key,sizeof(g_permanent_key));
    #endif
    return SDK_CODE_OK;
}

int security_permanent_key_write()
{
    int ret=SDK_CODE_OK;

    #if OTP_WRITE
    otp_wc_read otp_wc_data_read;
    otp_wc_write otp_wc_data_write;
    uint32_t r_otp_value[REL_ENC_KEY_OTP_SZIE] = {0};
    uint32_t w_otp_value[REL_ENC_KEY_OTP_SZIE] = {0};
    uint32_t offset;

    memcpy((void*)w_otp_value,(void*)g_permanent_key,sizeof(g_permanent_key));
    
    for(int i=0;i<REL_ENC_KEY_OTP_SZIE;i++)
    {
        offset = REL_ENC_KEY_OTP_ADDR+i;

        otp_wc_data_read.offset = offset;
        otp_wc_data_read.Data_p = &r_otp_value[i];
        if(SEC_ERROR_OK!= himax_sec_otp(CMD_TYPE_OTP_WC_READ,(uint32_t)&otp_wc_data_read,NULL))
        {
            dbg_printf(DBG_LESS_INFO,"error : %s-%d \n",__FUNCTION__,__LINE__);
            ret = SDK_CODE_INVALID_ARG;
            break;
        }
        
        if(r_otp_value[i] != 0) //read first to prevent from rewrite
        {
            ret = SDK_CODE_INVALID_ARG;
            break;
        }

        otp_wc_data_write.offset = offset;
        otp_wc_data_write.otp_Write_value = w_otp_value[i];
        if(SEC_ERROR_OK!= himax_sec_otp(CMD_TYPE_OTP_WC_WRITE,(uint32_t)&otp_wc_data_write, NULL))
        {
            dbg_printf(DBG_LESS_INFO, "error : %s-%d \n",__FUNCTION__,__LINE__);
            ret = SDK_CODE_INVALID_ARG;
            break;
        }
        dbg_printf(DBG_LESS_INFO,"write otp_value=0x%08x\n", w_otp_value[i]);

        otp_wc_data_read.offset = offset;
        otp_wc_data_read.Data_p = &r_otp_value[i];
        if(SEC_ERROR_OK!= himax_sec_otp(CMD_TYPE_OTP_WC_READ,(uint32_t)&otp_wc_data_read,NULL))
        {
            dbg_printf(DBG_LESS_INFO,"error : %s-%d \n",__FUNCTION__,__LINE__);
            ret = SDK_CODE_INVALID_ARG;
            break;
        }
        
        dbg_printf(DBG_LESS_INFO,"read otp_value=0x%08x\n", r_otp_value[i]);
        
        if(0 != memcmp(&w_otp_value[i],&r_otp_value[i],sizeof(uint32_t)))
        {
            ret=SDK_CODE_MATCH_ERROR;
            break;
        }
    
    }
    #else
        app_storage_write(GCM_KEY_OFFSET,g_permanent_key,sizeof(g_permanent_key));
    #endif
    return SDK_CODE_OK;
}

int security_permanent_key_exchange(uint8_t* rx_permanent_key)
{
    memcpy(g_permanent_key,rx_permanent_key,sizeof(g_permanent_key));
    security_permanent_key_write();

    return SDK_CODE_OK;
}

uint8_t get_jitter_bit() 
{
    uint32_t t1 = rand()+app_timer_get_current_time_ms();
    uint32_t t2 = rand();
    return (t1 ^ t2) & 1;  // XOR 後取最低 bit
}

uint8_t get_random_byte() 
{
    uint8_t b = 0;
    for (int i = 0; i < 8; ++i) {
        b = (b << 1) | get_jitter_bit();
    }
    return b;
}

int security_generate_rnd_number(uint8_t* tx_rnd_number)
{

    for(int i = 0 ; i < RND_NUMBER_SIZE ; i++){
        tx_rnd_number[i] = get_random_byte();
    }

    return SDK_CODE_OK;
}

int security_rnd_number_exchange(uint8_t* rx_rnd_number,uint8_t* tx_rnd_number)
{
    int ret;
    if(rx_rnd_number==NULL){
        dbg_printf(DBG_LESS_INFO,"rx rnd number null\n");
        return -1;
    }
    memcpy(g_salt,rx_rnd_number,RND_NUMBER_SIZE); //(RND_ASSA(0-6Byte) | RND_HMX(7-12Byte))
    ret = security_generate_rnd_number(tx_rnd_number);
    memcpy(&g_salt[RND_NUMBER_SIZE],tx_rnd_number,RND_NUMBER_SIZE);

    return ret;
}

int security_generate_session_key()
{
    security_permanent_key_init();
    app_sec_hkdf_encrypt(g_salt,sizeof(g_salt),g_permanent_key,sizeof(g_permanent_key),g_info,strlen((char*)g_info),g_session_key,sizeof(g_session_key));
    memset(g_iv,0x00,sizeof(g_iv));
    memcpy(g_iv,&g_session_key[12],sizeof(uint8_t)*4);

    return SDK_CODE_OK;
}

void security_packet_counter_plus()
{
    for(int i = sizeof(g_iv)-1 ; i >= 4 ; i--){
        if(++g_iv[i]!=0) break;
    }
}

void security_init_session_key()
{
    memset(g_iv,0x00,sizeof(g_iv));
    memset(g_salt,0x00,sizeof(g_salt));
    memset(g_session_key,0x00,sizeof(g_session_key));
}

int security_gcm_encrypt(uint8_t* encrypt_buffer,uint16_t* encrypt_size,uint8_t* tmp_buffer)
{
    int         ret;
    uint8_t     tag[8];
    uint8_t     tag_size = sizeof(tag);
    uint8_t     checksum;

    ret = app_sec_aes128_gcm_encrypt(g_iv,sizeof(g_iv),g_session_key,sizeof(g_session_key),encrypt_buffer,*encrypt_size,tmp_buffer,NULL,NULL,tag,tag_size);
    if(ret==-1){
        dbg_printf(DBG_LESS_INFO,"Encrypt Fail\n");
        return ret;
    }
    memcpy(&tmp_buffer[*encrypt_size],tag,tag_size);
    (*encrypt_size)+=tag_size+ERR_STATUS_SIZE;
    
    encrypt_buffer[TX_SEC_MID_OFFSET] = MID_ENC_PACKET;
    encrypt_buffer[TX_SEC_DATASIZE_MSB_OFFSET] = *encrypt_size>>8;
    encrypt_buffer[TX_SEC_DATASIZE_LSB_OFFSET] = *encrypt_size&0xFF;
    encrypt_buffer[TX_SEC_ERR_STATUS]   = NO_ERROR;
    memcpy(&encrypt_buffer[TX_SEC_DATA_OFFSET],tmp_buffer,*encrypt_size);
    protocol_generate_xorchecksum(&encrypt_buffer[TX_SEC_MID_OFFSET],(TX_MSGID_SIZE+TX_DATA_LEN_SIZE+*encrypt_size),&checksum);
    *encrypt_size = TX_SYNCWORD_SIZE+TX_MSGID_SIZE+TX_DATA_LEN_SIZE+*encrypt_size+TX_CHECKSUM_SIZE;
    encrypt_buffer[*encrypt_size-1] = checksum;
    return ret;
}

int security_gcm_decrypt(uint8_t* decrypt_buffer,uint8_t* tmp_buffer)
{
    int         ret;
    uint8_t     tag[8];
    uint8_t     tag_size = sizeof(tag);
    uint8_t     checksum;
    uint8_t     valid_decrypt[RX_HEADER_SIZE];
    uint16_t    decrypt_size;
    decrypt_size = (decrypt_buffer[RX_DATASIZE_MSB_OFFSET]<<8 | decrypt_buffer[RX_DATASIZE_LSB_OFFSET])-tag_size;
    memcpy(tag,&decrypt_buffer[decrypt_size+RX_DATASIZE_DATA_OFFSET],tag_size);
    
    ret = app_sec_aes128_gcm_decrypt(g_iv,sizeof(g_iv),g_session_key,sizeof(g_session_key),&decrypt_buffer[RX_DATASIZE_DATA_OFFSET],decrypt_size,tmp_buffer,NULL,NULL, tag,tag_size);
    // ToDo: can't enter error handling even if driver decrypt fail
    if(ret==-1){
        dbg_printf(DBG_LESS_INFO,"decrypt fail\n");
        return ret;
    }

    security_packet_counter_plus();
    memcpy(decrypt_buffer,tmp_buffer,decrypt_size);

    //workaround to check data vaild
    memset(valid_decrypt,0x00,RX_HEADER_SIZE);
    if(memcmp(decrypt_buffer,valid_decrypt,RX_HEADER_SIZE)==0){
        dbg_printf(DBG_LESS_INFO,"Decrypt verify fail\n");
        return -1;
    }

    return SDK_CODE_OK;
}

int security_key_verification(SECURITY_KEY_TYPE key_type,uint8_t* encrypt_buffer)
{   
    int ret;

    switch(key_type){
        case PERMANENT_KEY:
        {
            ret = app_sec_hmac_sha256_encrypt(g_permanent_key,sizeof(g_permanent_key),g_hmac_msg,strlen((char*)g_hmac_msg),encrypt_buffer);
            break;
        }
        case SESSION_KEY:
        {
            ret = app_sec_hmac_sha256_encrypt(g_session_key,sizeof(g_session_key),g_hmac_msg,strlen((char*)g_hmac_msg),encrypt_buffer);
            break;
        }
        default:
        {
            dbg_printf(DBG_LESS_INFO,"key type no exist\n");
            return -1;
            break;
        }
    };

    return 0;
}
