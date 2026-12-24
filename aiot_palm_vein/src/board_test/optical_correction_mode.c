#include "WE2_debug.h"
#include "optical_correction_mode.h"


#define OCM_DBG_MSG

static uint32_t get_light_value(uint32_t x, uint32_t y);
static int32_t set_default_mtf_regions(OCM_METADATA *ocm_meta);

static uint32_t g_img = 0, g_width = 0, g_height = 0;
static uint32_t sample_nums = 21;//can only be odd value.

void ocm_meta_gen(uint32_t raw_img, uint32_t img_width, uint32_t img_height, OCM_METADATA *ocm_meta)
{
    uint32_t cen_x, cen_y, cen_index;
    uint32_t x_step, y_step;
    uint32_t x_point, y_point;
    int32_t i;
    uint32_t ts_begin, ts_end;

    dbg_printf(DBG_LESS_INFO, "ocm_meta_gen start.\n");

    if (!ocm_meta) {
        dbg_printf(DBG_LESS_INFO, "ocm_meta_gen: Invalid ocm_meta\n");
        return;
    }

    memset(ocm_meta, 0, sizeof(OCM_METADATA));
    ocm_meta->img_width = img_width;
    ocm_meta->img_height = img_height;
    ocm_meta->sample_nums = sample_nums;

    g_img = raw_img;
    g_width = img_width;
    g_height = img_height;

    cen_x = (g_width)/2;
    cen_y = (g_height)/2;

    dbg_printf(DBG_LESS_INFO, "ocm_meta_gen: width/height = %d/%d\n", img_width, img_height);
    cen_index = (sample_nums-1)/2;

    ts_begin = app_timer_get_current_time_ms();

#if 1 /* get H values */
    x_step = g_width/(sample_nums-1);
    //dbg_printf(DBG_LESS_INFO, "x_step = %d\n", x_step);
    y_point = cen_y;
    for (i = 0; i < sample_nums; i++) {
        if (i == 0) {
            x_point = 1;
            ocm_meta->h_val[i] = get_light_value(x_point, y_point);
            continue;
        }
        if (i == sample_nums-1) {
            x_point = g_width-1;
            ocm_meta->h_val[i] = get_light_value(x_point, y_point);
            continue;
        }
        if (i <= cen_index) {
            x_point = cen_x - x_step * (cen_index - i);
            ocm_meta->h_val[i] = get_light_value(x_point, y_point);
        }
        else if (i > cen_index) {
            x_point = cen_x + x_step * (i - cen_index);
            ocm_meta->h_val[i] = get_light_value(x_point, y_point);
        }
    }
#ifdef OCM_DBG_MSG
    for (i = 0; i < sample_nums; i++) { //dump h_val
        dbg_printf(DBG_LESS_INFO, "h_val[%d] = %d\n", i, ocm_meta->h_val[i]);
    }
#endif
#endif

#if 1 /* get V values */
    y_step = g_height/(sample_nums-1);
    //dbg_printf(DBG_LESS_INFO, "y_step = %d\n", y_step);
    x_point = cen_x;
    for (i = 0; i < sample_nums; i++) {
        if (i == 0) {
            y_point = 1;
            ocm_meta->v_val[i] = get_light_value(x_point, y_point);
            continue;
        }
        if (i == sample_nums-1) {
            y_point = g_height-1;
            ocm_meta->v_val[i] = get_light_value(x_point, y_point);
            continue;
        }
        if (i <= cen_index) {
            y_point = cen_y - y_step * (cen_index - i);
            ocm_meta->v_val[i] = get_light_value(x_point, y_point);
        }
        else if (i > cen_index) {
            y_point = cen_y + y_step * (i - cen_index);
            ocm_meta->v_val[i] = get_light_value(x_point, y_point);
        }
    }
#ifdef OCM_DBG_MSG
    for (i = 0; i < sample_nums; i++) { //dump v_val
        dbg_printf(DBG_LESS_INFO, "v_val[%d] = %d\n", i, ocm_meta->v_val[i]);
    }
#endif
#endif

#if 1 /* get ZH values */
    x_step = g_width/(sample_nums-1);
    //dbg_printf(DBG_LESS_INFO, "x_step = %d\n", x_step);
    for (i = 0; i < sample_nums; i++) {
        if (i == 0) {
            x_point = 1;
            y_point = 1;
            ocm_meta->zh_val[i] = get_light_value(x_point, y_point);
            continue;
        }
        if (i == sample_nums-1) {
            x_point = g_width-1;
            y_point = g_height-1;
            ocm_meta->zh_val[i] = get_light_value(x_point, y_point);
            continue;
        }
        if (i <= cen_index) {
            x_point = cen_x - x_step * (cen_index - i);
            y_point = cen_y - y_step * (cen_index - i);
            ocm_meta->zh_val[i] = get_light_value(x_point, y_point);
        }
        else if (i > cen_index) {
            x_point = cen_x + x_step * (i - cen_index);
            y_point = cen_y + y_step * (i - cen_index);
            ocm_meta->zh_val[i] = get_light_value(x_point, y_point);
        }
    }
#ifdef OCM_DBG_MSG
    for (i = 0; i < sample_nums; i++) { //dump zh_val
        dbg_printf(DBG_LESS_INFO, "zh_val[%d] = %d\n", i, ocm_meta->zh_val[i]);
    }
#endif
#endif

#if 1 /* get HZ values */
    x_step = g_width/(sample_nums-1);
    //dbg_printf(DBG_LESS_INFO, "x_step = %d\n", x_step);
    for (i = 0; i < sample_nums; i++) {
        if (i == 0) {
            x_point = 1;
            y_point = g_height-1;
            ocm_meta->hz_val[i] = get_light_value(x_point, y_point);
            continue;
        }
        if (i == sample_nums-1) {
            x_point = g_width-1;
            y_point = 1;
            ocm_meta->hz_val[i] = get_light_value(x_point, y_point);
            continue;
        }
        if (i <= cen_index) {
            x_point = cen_x - x_step * (cen_index - i);
            y_point = g_height - (cen_y - y_step * (cen_index - i));
            ocm_meta->hz_val[i] = get_light_value(x_point, y_point);
        }
        else if (i > cen_index) {
            x_point = cen_x + x_step * (i - cen_index);
            y_point = g_height - (cen_y + y_step * (i - cen_index));
            ocm_meta->hz_val[i] = get_light_value(x_point, y_point);
        }
    }
#ifdef OCM_DBG_MSG
    for (i = 0; i < sample_nums; i++) { //dump hz_val
        dbg_printf(DBG_LESS_INFO, "hz_val[%d] = %d\n", i, ocm_meta->hz_val[i]);
    }
#endif /* OCM_DBG_MSG */
#endif

    //hz_val[0] = get_hz_val(0);
    //hz_val[img_width - 1] = get_hz_val(img_width - 1);

    set_default_mtf_regions(ocm_meta);


    ts_end = app_timer_get_current_time_ms();

    dbg_printf(DBG_LESS_INFO, "ocm_meta_gen take %d ms.\n", ts_end - ts_begin);
}

static uint32_t get_light_value(uint32_t x, uint32_t y)
{
    uint8_t *line_ptr = NULL;
    uint32_t val = 0;

#ifdef OCM_DBG_MSG
    dbg_printf(DBG_LESS_INFO, "get_light_value: (x, y) = (%d, %d)\n", x, y);
#endif

    if (y >= 0) {
        line_ptr = (uint8_t *)(g_img + y*g_width);
        hx_InvalidateDCache_by_Addr((volatile void *)&line_ptr[x], sizeof(uint8_t));
        val = line_ptr[x];
#ifdef OCM_DBG_MSG
        dbg_printf(DBG_LESS_INFO, "get_light_value(%d, %d) = %d\n", x, y, val);
#endif
    }

    return val;
}

static void draw_box(int32_t x, int32_t y, int32_t w, int32_t h)
{
    uint8_t *line_ptr = NULL;
    int32_t i, j;

    for (j = 0; j < h; j++) {
        line_ptr = (uint8_t *)(g_img + (y + j)*g_width);
        for (i = 0; i < w; i++) {
            hx_InvalidateDCache_by_Addr((volatile void *)&line_ptr[x + i], sizeof(uint8_t));
            line_ptr[x + i] = 0;
            hx_InvalidateDCache_by_Addr((volatile void *)&line_ptr[x + i], sizeof(uint8_t));
        }
    }
}

static uint8_t calc_box_mean(int32_t x, int32_t y, int32_t w, int32_t h)
{
    uint8_t *line_ptr = NULL;
    int32_t i, j;
    uint32_t mean = 0;

    for (j = 0; j < h; j++) {
        line_ptr = (uint8_t *)(g_img + (y + j)*g_width);
        for (i = 0; i < w; i++) {
            hx_InvalidateDCache_by_Addr((volatile void *)&line_ptr[x + i], sizeof(uint8_t));
            mean += line_ptr[x + i];
        }
    }

    mean /= (w*h);

    return (uint8_t)mean;
}

static int32_t calc_box_h_l(int32_t x, int32_t y, int32_t w, int32_t h, int8_t mean_val, int8_t *p_high_val, int8_t *p_low_val)
{
    uint8_t *line_ptr = NULL;
    int32_t i, j;
    uint32_t h_sum = 0, h_cnt = 0, l_sum = 0, l_cnt = 0;

    for (j = 0; j < h; j++) {
        line_ptr = (uint8_t *)(g_img + (y + j)*g_width);
        for (i = 0; i < w; i++) {
            hx_InvalidateDCache_by_Addr((volatile void *)&line_ptr[x + i], sizeof(uint8_t));
            if (line_ptr[x + i] < mean_val) {
                l_sum += line_ptr[x + i];
                l_cnt++;
            } else {
                h_sum += line_ptr[x + i];
                h_cnt++;
            }
        }
    }

    //dbg_printf(DBG_LESS_INFO, "mean_val = %d. l_sum/l_cnt = %d/%d, h_sum/h_cnt = %d/%d\n", mean_val, l_sum, l_cnt, h_sum, h_cnt);

    if (0 == l_cnt) {
        /* special case: no low light pixel, all the pixels are high light. the MTF will be 0. */
        l_sum = h_sum;
        l_cnt = h_cnt;
    }

    /* normal case. */
    *p_low_val = l_sum/l_cnt;
    *p_high_val = h_sum/h_cnt;

    //dbg_printf(DBG_LESS_INFO, "mean_val = %d. l_sum/l_cnt(%d/%d) = %d, h_sum/h_cnt(%d/%d) = %d\n", mean_val, l_sum, l_cnt, *p_low_val, h_sum, h_cnt, *p_high_val);

    return 0;
}

static int32_t set_default_mtf_regions(OCM_METADATA *ocm_meta)
{
    uint8_t jump_points = 3;
    uint32_t roi_cen_x, roi_cen_y;
    uint32_t edge_size = 40;

    ocm_meta->mtf_region_nums = 2*(jump_points - 1) + 1;
    /* center region */
    roi_cen_x = (g_width-1)/2;
    roi_cen_y = (g_height-1)/2;
    ocm_meta->mtf_results[0].roi.x = roi_cen_x - edge_size/2;
    ocm_meta->mtf_results[0].roi.y = roi_cen_y - edge_size/2;
    ocm_meta->mtf_results[0].roi.width = edge_size;
    ocm_meta->mtf_results[0].roi.height = edge_size;

    /* UL regions */
    roi_cen_x = 0.15*(g_width-1);
    roi_cen_y = 0.15*(g_height-1);
    ocm_meta->mtf_results[1].roi.x = roi_cen_x - edge_size/2;
    ocm_meta->mtf_results[1].roi.y = roi_cen_y - edge_size/2;
    ocm_meta->mtf_results[1].roi.width = edge_size;
    ocm_meta->mtf_results[1].roi.height = edge_size;

    /* UR regions */
    roi_cen_x = 0.15*(g_width-1);
    roi_cen_y = 0.85*(g_height-1);
    ocm_meta->mtf_results[2].roi.x = roi_cen_x - edge_size/2;
    ocm_meta->mtf_results[2].roi.y = roi_cen_y - edge_size/2;
    ocm_meta->mtf_results[2].roi.width = edge_size;
    ocm_meta->mtf_results[2].roi.height = edge_size;

    /* DL regions */
    roi_cen_x = 0.85*(g_width-1);
    roi_cen_y = 0.15*(g_height-1);
    ocm_meta->mtf_results[3].roi.x = roi_cen_x - edge_size/2;
    ocm_meta->mtf_results[3].roi.y = roi_cen_y - edge_size/2;
    ocm_meta->mtf_results[3].roi.width = edge_size;
    ocm_meta->mtf_results[3].roi.height = edge_size;

    /* DR regions */
    roi_cen_x = 0.85*(g_width-1);
    roi_cen_y = 0.85*(g_height-1);
    ocm_meta->mtf_results[4].roi.x = roi_cen_x - edge_size/2;
    ocm_meta->mtf_results[4].roi.y = roi_cen_y - edge_size/2;
    ocm_meta->mtf_results[4].roi.width = edge_size;
    ocm_meta->mtf_results[4].roi.height = edge_size;

    //test
    draw_box(ocm_meta->mtf_results[0].roi.x, ocm_meta->mtf_results[0].roi.y, ocm_meta->mtf_results[0].roi.width, ocm_meta->mtf_results[0].roi.height);
    draw_box(ocm_meta->mtf_results[1].roi.x, ocm_meta->mtf_results[1].roi.y, ocm_meta->mtf_results[1].roi.width, ocm_meta->mtf_results[1].roi.height);
    draw_box(ocm_meta->mtf_results[2].roi.x, ocm_meta->mtf_results[2].roi.y, ocm_meta->mtf_results[2].roi.width, ocm_meta->mtf_results[2].roi.height);
    draw_box(ocm_meta->mtf_results[3].roi.x, ocm_meta->mtf_results[3].roi.y, ocm_meta->mtf_results[3].roi.width, ocm_meta->mtf_results[3].roi.height);
    draw_box(ocm_meta->mtf_results[4].roi.x, ocm_meta->mtf_results[4].roi.y, ocm_meta->mtf_results[4].roi.width, ocm_meta->mtf_results[4].roi.height);

#if 1 //def OCM_DBG_MSG
    int32_t i;

    for (i = 0; i < ocm_meta->mtf_region_nums; i++) {
        ocm_meta->mtf_results[i].m_val = calc_box_mean(ocm_meta->mtf_results[i].roi.x, ocm_meta->mtf_results[i].roi.y, ocm_meta->mtf_results[i].roi.width, ocm_meta->mtf_results[i].roi.height);
        calc_box_h_l(ocm_meta->mtf_results[i].roi.x, ocm_meta->mtf_results[i].roi.y, ocm_meta->mtf_results[i].roi.width, ocm_meta->mtf_results[i].roi.height, ocm_meta->mtf_results[i].m_val, &ocm_meta->mtf_results[i].h_val, &ocm_meta->mtf_results[i].l_val);
        ocm_meta->mtf_results[i].mtf_score = (float)((float)ocm_meta->mtf_results[i].h_val - ocm_meta->mtf_results[i].l_val)/((float)ocm_meta->mtf_results[i].h_val + ocm_meta->mtf_results[i].l_val);
        printf("region[%d] mtf_score = %f\n", i, ocm_meta->mtf_results[i].mtf_score);
    }
#endif
    return 0;
}
