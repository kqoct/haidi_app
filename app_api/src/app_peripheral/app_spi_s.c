#include <string.h>

#include "hx_drv_spi.h"
#include "hx_drv_timer.h"
#include "hx_drv_scu_export.h"

#include "WE2_core.h"
#include "WE2_debug.h"

#include "app_api.h"
#include "app_spi_s.h"

typedef struct {
    uint8_t pin_num;
    HXGPIO_VALUE pin_actv_lvl;
}spi_s_handshake;

static bool app_spi_s_rx_busy_status = false;
static bool app_spi_s_tx_busy_status = false;
static spi_s_handshake app_tx_handshake = {HX_GPIO_INVAL, HX_GPIO_LOW};
/* Same role as we1 cus_spis_ptl_hdr_buf: DMA reads this, not a stack slot. */
static uint8_t app_spi_ptl_hdr[32] __attribute__((aligned(32)));

/*
 * WE1: HANDSHAKE_PIN_TX == HX_PGPIO_3 (HOST_INT). Preset skips claiming that
 * pin as OUTPUT; check_img releases it to INPUT before SPI. Do the same for
 * WE2 HX_GPIO_2 so SPI layer never fights WiFi on HOST_INT.
 */
static int app_spi_s_hs_is_host_int(uint8_t pin)
{
	return (pin == HX_GPIO_2);
}

static void app_spi_s_hs_assert(void)
{
	if (app_tx_handshake.pin_num == HX_GPIO_INVAL ||
	    app_spi_s_hs_is_host_int(app_tx_handshake.pin_num))
		return;
	hx_drv_gpio_set_out_value((GPIO_INDEX_E)app_tx_handshake.pin_num,
		(app_tx_handshake.pin_actv_lvl == HX_GPIO_LOW) ? GPIO_OUT_LOW : GPIO_OUT_HIGH);
}

static void app_spi_s_hs_deassert(void)
{
	if (app_tx_handshake.pin_num == HX_GPIO_INVAL ||
	    app_spi_s_hs_is_host_int(app_tx_handshake.pin_num))
		return;
	hx_drv_gpio_set_out_value((GPIO_INDEX_E)app_tx_handshake.pin_num,
		(app_tx_handshake.pin_actv_lvl == HX_GPIO_LOW) ? GPIO_OUT_HIGH : GPIO_OUT_LOW);
}

/*
 * Keep SPI ISR/DMA callbacks silent.
 * UART re-enter from ISR can hard-lock after picture transfer.
 */
static void app_spi_s_callback_fun_rx(void *status)
{
    (void)status;
    app_spi_s_rx_busy_status = false;
}

static void app_spi_s_callback_fun_tx(void *status)
{
    (void)status;
    app_spi_s_hs_deassert();
    app_spi_s_tx_busy_status = false;
}

static void app_spi_s_callback_fun_err(void *status)
{
    (void)status;
}

static void app_spi_s_callback_fun_xfer(void *status)
{
    (void)status;
}

static void app_spi_s_cb_fun_tx(void)
{
    app_spi_s_hs_deassert();
    app_spi_s_tx_busy_status = false;
}

static void app_spi_s_cb_fun_rx(void)
{
    app_spi_s_rx_busy_status = false;
}

int8_t app_spi_s_open()
{
    DEV_SPI_INFO_PTR info; 
    DEV_SPI_PTR dev_spi_s;
	uint32_t freq;
	uint32_t pll_freq;

	hx_drv_scu_get_freq(SCU_CLK_FREQ_TYPE_PLL, &pll_freq);
	dbg_printf(DBG_LESS_INFO, "SCU_CLK_FREQ_TYPE_PLL freq=%u\n", pll_freq);
	
    if(pll_freq)
		hx_drv_scu_set_pdlsc_sspisclk_cfg(SCU_LSCSSPISSRC_PLL, SCU_LSCCLKDIV_1);

	if(0 == drv_interface_get_freq(SCU_CLK_FREQ_TYPE_LSC_SSPIS, &freq))
		dbg_printf(DBG_LESS_INFO, "SCU_CLK_FREQ_TYPE_LSC_SSPIS freq=%u\n", freq);
    
	hx_drv_spi_slv_init(USE_DW_SPI_SLV_0, DW_SSPI_S_RELBASE);
    dev_spi_s = hx_drv_spi_slv_get_dev(USE_DW_SPI_SLV_0);
    
    info = &(dev_spi_s->spi_info);

    info->spi_cbs.tx_cb = app_spi_s_callback_fun_tx;
    info->spi_cbs.rx_cb = app_spi_s_callback_fun_rx;
    info->spi_cbs.err_cb = app_spi_s_callback_fun_err;
	info->spi_cbs.xfer_cb = app_spi_s_callback_fun_xfer;
    
    dev_spi_s->spi_open(DEV_SLAVE_MODE, SPI_CPOL_0_CPHA_0);
    
    dev_spi_s->spi_control(SPI_CMD_SET_DMA_TXCB, (void *)app_spi_s_callback_fun_tx);
    dev_spi_s->spi_control(SPI_CMD_SET_DMA_RXCB, (void *)app_spi_s_callback_fun_rx);

    app_spi_s_rx_busy_status = false;
    app_spi_s_tx_busy_status = false;

    return API_SUCC;
}

int8_t app_spi_s_close()
{
    hx_drv_spi_slv_deinit(USE_DW_SPI_SLV_0);
    return API_SUCC;
}

/*
 * TX complete path: SDK217081 style (wait tx_cb / 3s halt).
 * Board keep: static ptl hdr + CleanDCache; HOST_INT(GPIO2) not driven here.
 */
int8_t app_spi_s_write(uint8_t *tx_data, uint32_t tx_len, SPI_CMD_DATA_TYPE data_type)
{
    DEV_SPI_PTR dev_spi_s;
    uint32_t wait_count;
    int32_t ret;
    
    if(tx_data == NULL)
		return API_INVALID_DATA;
    
	if(tx_len == 0)
		return API_INVALID_SIZE;
    
    if(app_spi_s_tx_busy_status == true)
        return API_ERROR;
    
    app_spi_s_tx_busy_status = true;
    
    dev_spi_s = hx_drv_spi_slv_get_dev(USE_DW_SPI_SLV_0);

    dev_spi_s->spi_control(SPI_CMD_SET_DMA_TXCB, (void *)app_spi_s_cb_fun_tx);
    hx_spi_slv_comm_register_tx_cb((spimcomm_cb_t)app_spi_s_cb_fun_tx);

    app_spi_s_hs_assert();
    
    if(data_type == 0x00)
    {
        ret = dev_spi_s->spi_write_dma(tx_data, tx_len, (void *)app_spi_s_cb_fun_tx);
    }
    else
    {
        memset(app_spi_ptl_hdr, 0, sizeof(app_spi_ptl_hdr));
        app_spi_ptl_hdr[0] = 0xC0;                    // sync
        app_spi_ptl_hdr[1] = 0x5A;                    // sync
        app_spi_ptl_hdr[2] = (data_type) & 0xff;    // data_type
        app_spi_ptl_hdr[3] = tx_len & 0xff;         // data size
        app_spi_ptl_hdr[4] = (tx_len >> 8) & 0xff;  // data size
        app_spi_ptl_hdr[5] = (tx_len >> 16) & 0xff; // data size
        app_spi_ptl_hdr[6] = (tx_len >> 24) & 0xff; // data size
        hx_CleanDCache_by_Addr((volatile void *)app_spi_ptl_hdr, sizeof(app_spi_ptl_hdr));

        ret = dev_spi_s->spi_write_ptl(app_spi_ptl_hdr, 7, tx_data, tx_len, (void *)app_spi_s_cb_fun_tx);
    }
    
    if(ret < 0)
    {
        app_spi_s_hs_deassert();
        app_spi_s_tx_busy_status = false;
        dbg_printf(DBG_LESS_INFO, "spi_write_ptl FAILED.\n");
        return API_ERROR;
    }

    wait_count = 0;
    while(app_spi_s_tx_busy_status == true)
    {
    	hx_drv_timer_cm55x_delay_ms(10, TIMER_STATE_DC);
        
        if(wait_count++ > 300)
        {
            dev_spi_s->spi_write_ptl_halt();
            app_spi_s_hs_deassert();
            app_spi_s_tx_busy_status = false;
            dbg_printf(DBG_LESS_INFO, "SPI WRITE TIMEOUT(3000).\n");
            return API_ERROR;
        }
    }

    return API_SUCC;
}

int8_t app_spi_s_preset_write_handshake(uint8_t gpio_num, uint8_t gpio_actv_lvl)
{
    app_tx_handshake.pin_num = gpio_num;
    app_tx_handshake.pin_actv_lvl = (gpio_actv_lvl==0)?HX_GPIO_LOW:HX_GPIO_HIGH;
    
    dbg_printf(DBG_LESS_INFO, "app_tx_handshake.pin_num %02x\n", app_tx_handshake.pin_num);
    dbg_printf(DBG_LESS_INFO, "app_tx_handshake.pin_actv_lvl %u\n", app_tx_handshake.pin_actv_lvl);

    /* WE1 skips OUTPUT preset when handshake pin is HOST_INT (PGPIO_3). */
    if (app_tx_handshake.pin_num != HX_GPIO_INVAL &&
        !app_spi_s_hs_is_host_int(app_tx_handshake.pin_num))
    {
        hx_drv_gpio_set_output((GPIO_INDEX_E)app_tx_handshake.pin_num, (app_tx_handshake.pin_actv_lvl == HX_GPIO_LOW)?GPIO_OUT_HIGH:GPIO_OUT_LOW); /*active level is contrary to preset default level*/
    }
    
    return API_SUCC;
}

int8_t app_spi_s_read(uint8_t *rx_data, uint32_t rx_len)
{
    DEV_SPI_PTR dev_spi_s;
    uint32_t wait_count = 0;
    int32_t ret;
    
    if(rx_data == NULL)
		return API_INVALID_DATA;

    if(rx_len == 0)
		return API_INVALID_SIZE;

    if(app_spi_s_rx_busy_status == true)
    {
    	dbg_printf(DBG_LESS_INFO, "%s %u\n", __FUNCTION__, __LINE__);
        return API_ERROR;
    }
    app_spi_s_rx_busy_status = true;
    
    dev_spi_s = hx_drv_spi_slv_get_dev(USE_DW_SPI_SLV_0);
	
    ret = dev_spi_s->spi_read_dma(rx_data, rx_len, app_spi_s_cb_fun_rx);
	hx_InvalidateDCache_by_Addr((volatile void *)rx_data, sizeof(uint8_t) * rx_len);
	
    if(ret < 0)
    {
        app_spi_s_rx_busy_status = false;
		dbg_printf(DBG_LESS_INFO, "%s %u\n", __FUNCTION__, __LINE__);
        return API_ERROR;
    }

    wait_count = 0;
    while(app_spi_s_rx_busy_status == true)
    {
    	hx_drv_timer_cm55x_delay_ms(10, TIMER_STATE_DC);

        if(wait_count++ > 100)
        {
            app_spi_s_rx_busy_status = false;
			dbg_printf(DBG_LESS_INFO, "%s %u\n", __FUNCTION__, __LINE__);
            return API_ERROR;
        }
    }
    
    /*
	for(uint32_t i = 0; i < rx_len; i++)
	{
		dbg_printf(DBG_LESS_INFO, "%02x ", rx_data[i]);
        if((i%16)==15)
            dbg_printf(DBG_LESS_INFO, "\n");
	}
	dbg_printf(DBG_LESS_INFO, "\n");
	*/

    return API_SUCC;
}
