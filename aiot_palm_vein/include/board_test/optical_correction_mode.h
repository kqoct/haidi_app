#ifndef __OPTICAL_CORRECTION_MODE_H__
#define __OPTICAL_CORRECTION_MODE_H__

#ifdef __cplusplus
extern "C" {
#endif

#define INT_SAMPLE_MAX  (128)
#define MTF_REGION_MAX  (13)

typedef struct _BBOX
{
	uint16_t x;
	uint16_t y;
	uint16_t width;
	uint16_t height;
} BBOX;//8

typedef struct _MTF_INFO
{
    BBOX roi;
    uint8_t m_val;
    uint8_t h_val;
    uint8_t l_val;
    uint8_t pad;
    float mtf_score;
    uint8_t reserved[16];
} MTF_INFO;

typedef struct _OCM_METADATA
{
    uint32_t img_width;
    uint32_t img_height;
    uint32_t sample_nums;
    uint8_t h_val[INT_SAMPLE_MAX];
    uint8_t v_val[INT_SAMPLE_MAX];
    uint8_t zh_val[INT_SAMPLE_MAX];
    uint8_t hz_val[INT_SAMPLE_MAX];
    uint32_t mtf_region_nums;
    MTF_INFO mtf_results[MTF_REGION_MAX];
    uint8_t reserved[80];
} OCM_METADATA; // Total shoule equal to 1024 Bytes

/***************************************************
 * Function Proto Types
 **************************************************/
void ocm_meta_gen(uint32_t raw_img, uint32_t img_width, uint32_t img_height, OCM_METADATA *ocm_meta);


#ifdef __cplusplus
}
#endif

#endif /*__OPTICAL_CORRECTION_MODE_H__*/