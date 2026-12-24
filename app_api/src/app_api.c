#include "hx_drv_spi.h"
#include "hx_drv_timer.h"
#include "hx_drv_scu_export.h"
#include "hx_drv_pmu.h"
#include "hx_drv_hxautoi2c_mst.h"

#ifdef SPI_MASTER_SEND
#include "spi_master_protocol.h"
#endif
#ifdef SPI_SLAVE_SEND
#include "spi_slave_protocol.h"
#endif

#include "WE2_debug.h"
#include "app_api.h"

//#include "app_spi_m.h"
//#include "app_spi_s.h"
#include "app_uart.h"
#if defined(UART_PROTOCOL)
#include "app_xdma_cfg.h"
#endif

#ifdef OS_FREERTOS
#include "FreeRTOS.h"
#include "semphr.h"

#if defined(SPI_MASTER_SEND) || defined(SPI_SLAVE_SEND)
SemaphoreHandle_t mutex_spi = NULL;
#elif defined(UART_PROTOCOL)
extern SemaphoreHandle_t mutex_uart;
#endif
#endif

#ifdef EVT_CAPTURE_ENABLE
/* HSC .cm55m_sram_data: not in .bss zero table; survives sleep1 HSC retention
 * (same placement as HxHalDp). BSS is cleared every warm Reset_Handler. */
__attribute__((section(".cm55m_sram_data"), aligned(4)))
static app_pool_data_INFO poolData;
#endif
/********************** SPI *************************/
#if defined(SPI_MASTER_SEND) || defined(SPI_SLAVE_SEND)
APP_SPI_CFG_T g_spi_cfg = {
    #if defined(SPI_MASTER_SEND)
    .mst_id = SPI_MST_1,
    .mst_freq = 10000000,
    #endif
    #if defined(SPI_SLAVE_SEND)
    .slv_handshake_pin = HX_GPIO_INVAL,
    .slv_handshake_actv_lvl = HX_GPIO_HIGH,
    #endif
};

int32_t app_spi_init(APP_SPI_CFG_T *spi_cfg)
{
    int32_t ret = 0;
    
    #if defined(OS_FREERTOS) && (defined(SPI_MASTER_SEND) || defined(SPI_SLAVE_SEND))
    mutex_spi=xSemaphoreCreateMutex();
	if(mutex_spi == NULL)
	{
		dbg_printf(DBG_LESS_INFO, "mutex_spi error\n");
		return -1;
	}
    #endif

    if(spi_cfg != NULL)
    {
        #if defined(SPI_MASTER_SEND)
        g_spi_cfg.mst_id= spi_cfg->mst_id;
        g_spi_cfg.mst_freq = spi_cfg->mst_freq;
        #endif
        #if defined(SPI_SLAVE_SEND)
        g_spi_cfg.slv_handshake_pin = spi_cfg->slv_handshake_pin;
        g_spi_cfg.slv_handshake_actv_lvl = spi_cfg->slv_handshake_actv_lvl;
        #endif
    }
    
    #if defined(SPI_MASTER_SEND)
    ret = app_spi_m_open(g_spi_cfg.mst_id, g_spi_cfg.mst_freq); //10MHz
    dbg_printf(DBG_LESS_INFO, "app_spi_m_open() return %d\n", ret);
    #elif defined(SPI_SLAVE_SEND)
    ret = app_spi_s_open();
    dbg_printf(DBG_LESS_INFO, "app_spi_s_open() return %d\n", ret);
    if(g_spi_cfg.slv_handshake_pin != HX_GPIO_INVAL)
        app_spi_s_preset_write_handshake(g_spi_cfg.slv_handshake_pin, g_spi_cfg.slv_handshake_actv_lvl);

    dbg_printf(DBG_LESS_INFO, "g_spi_cfg.slv_handshake_pin %02x\n", g_spi_cfg.slv_handshake_pin);
    dbg_printf(DBG_LESS_INFO, "g_spi_cfg.slv_handshake_actv_lvl %u\n", g_spi_cfg.slv_handshake_actv_lvl);
    #endif
    
    return ret;
}

int32_t app_spi_write(uint32_t addr, uint32_t size, SPI_CMD_DATA_TYPE data_type)
{
    int8_t ret = 0;

    //dbg_printf(DBG_LESS_INFO, "app_spi_write(addr = 0x%08x, size = %d, data_type = %d)\n", addr, size, data_type);

    #if defined(OS_FREERTOS) && (defined(SPI_MASTER_SEND) || defined(SPI_SLAVE_SEND))
    xSemaphoreTake(mutex_spi,portMAX_DELAY);
    #endif

    #if defined(SPI_MASTER_SEND)
    ret = app_spi_m_write(g_spi_cfg.mst_id, (uint8_t*)addr, size, data_type);
    //dbg_printf(DBG_LESS_INFO, "app_spi_m_write return %d\n", ret);
    #elif defined(SPI_SLAVE_SEND)
    ret = app_spi_s_write((uint8_t*)addr, size, data_type);
    //dbg_printf(DBG_LESS_INFO, "app_spi_s_write return %d\n", ret);
    #endif
    //dbg_printf(DBG_LESS_INFO, "app_spi_write(addr = 0x%08x, size = %d, data_type = %d) return %d\n", addr, size, data_type, ret);

    #if defined(OS_FREERTOS) && (defined(SPI_MASTER_SEND) || defined(SPI_SLAVE_SEND))
    xSemaphoreGive(mutex_spi);
    #endif 

    return ret;
}
#endif

/********************** UART *************************/
#if defined(UART_PROTOCOL)
static uint8_t tx_header[7];
#define BOARD_COMMAND_UART_ID UART_1_ID
int32_t app_uart_tx(uint32_t addr, uint32_t size, SPI_CMD_DATA_TYPE data_type)
{
    int32_t ret = 0;

    #if defined(OS_FREERTOS) && defined (UART_PROTOCOL)
    xSemaphoreTake(mutex_uart, portMAX_DELAY);
    #endif

    dbg_printf(DBG_LESS_INFO, "app_uart_write(size = %d, data_type = %d)\n", size, data_type);
    tx_header[0] = 0xc0;
    tx_header[1] = 0x5a;
    tx_header[2] = data_type;
    tx_header[3] = size&0xff;
	tx_header[4] = (size>>8)&0xff;
	tx_header[5] = (size>>16)&0xff;
	tx_header[6] = (size>>24)&0xff;

    ret = app_uart_write(BOARD_COMMAND_UART_ID, tx_header, sizeof(tx_header));
    dbg_printf(DBG_LESS_INFO, "app_uart_write(header) return %d\n", ret);
	hx_InvalidateDCache_by_Addr((void *)tx_header, sizeof(tx_header));
	
    ret = app_uart_write(BOARD_COMMAND_UART_ID, (uint8_t*)addr, size);
    dbg_printf(DBG_LESS_INFO, "app_uart_write(payload) return %d\n", ret);
	
	if(data_type == DATA_TYPE_JPG)
		hx_InvalidateDCache_by_Addr((void *)addr, WDMA2_SLOT_SIZE);
	else if(data_type == DATA_TYPE_RAW_IMG)
		hx_InvalidateDCache_by_Addr((void *)addr, WDMA3_SIZE);
    
    #if defined(OS_FREERTOS) && defined (UART_PROTOCOL)
    xSemaphoreGive(mutex_uart);
    #endif
    
    return ret;
}
#endif

/********************** GPIO *************************/
int8_t app_gpio_set_mode(HXGPIO gpio_num, HXGPIO_MODE mode, HXGPIO_VALUE def_val)
{    
    if(gpio_num != HX_GPIO_INVAL)
    {
        if(mode == HX_GPIO_INPUT)
            hx_drv_gpio_set_input(gpio_num);
        else if(mode == HX_GPIO_OUTPUT)
            hx_drv_gpio_set_output(gpio_num, def_val);
        
        return 0;
    }
    else
    {
        dbg_printf(DBG_LESS_INFO, "app_gpio_set_mode: invalid gpio_num(%u)\n", gpio_num);
        return -1;
    }
}

int8_t app_gpio_set_value(HXGPIO gpio_num, HXGPIO_VALUE out_value)
{
    if(gpio_num != HX_GPIO_INVAL)
    {
        hx_drv_gpio_set_out_value(gpio_num, (out_value == HX_GPIO_LOW)?GPIO_OUT_LOW:GPIO_OUT_HIGH);
        return 0;
    }
    else
    {
        dbg_printf(DBG_LESS_INFO, "app_gpio_set_value: invalid gpio_num(%u)\n", gpio_num);
        return -1;
    }
}

int8_t app_gpio_get_value(HXGPIO gpio_num, uint8_t *in_value)
{
    if(gpio_num != HX_GPIO_INVAL)
    {
        hx_drv_gpio_get_in_value(gpio_num, in_value);
        return 0;
    }
    else
    {
        dbg_printf(DBG_LESS_INFO, "app_gpio_get_value: invalid gpio_num(%u)\n", gpio_num);
        return -1;
    }
}

static void priv_gpio_cb(uint8_t group, uint8_t idx) /*for interrupt unregister use*/
{
}

void app_gpio_intr_register(HXGPIO gpio_num, HXGPIO_CB_T cb, HXGPIO_IRQ_TRIG_TYPE type)
{
    GPIO_INDEX_E index = (GPIO_INDEX_E)gpio_num;
    gpio_cb_t cb_fun = (gpio_cb_t)cb;
    GPIO_IRQ_TRIG_TYPE_E trig_type = (GPIO_IRQ_TRIG_TYPE_E)type;
    
    hx_drv_gpio_set_int_enable(index, 0);
    hx_drv_gpio_set_int_type(index, trig_type);
#if 0 //test trunk, temporary removed.
	hx_drv_gpio_set_irq_handle(index, GPIO_IRQ_HANDLE_CLR_INT/*GPIO_IRQ_HANDLE_NONE*/);
#endif
    hx_drv_gpio_cb_register(index, cb_fun);
    hx_drv_gpio_set_input(index);
    hx_drv_gpio_set_int_enable(index, 1);
}

void app_gpio_intr_unregister(HXGPIO gpio_num)
{
    GPIO_INDEX_E index = (GPIO_INDEX_E)gpio_num;
    
    hx_drv_gpio_set_int_enable(index, 0);
    hx_drv_gpio_cb_register(index, priv_gpio_cb);
}

/********************** LED *************************/
void app_led_init()
{
    hx_drv_gpio_set_output(HX_GPIO_0, GPIO_OUT_LOW);
    hx_drv_gpio_set_output(HX_GPIO_1, GPIO_OUT_LOW);
}

void app_led_green(uint8_t on)
{
    if(on == 0)
        hx_drv_gpio_set_out_value(HX_GPIO_0, GPIO_OUT_LOW);
    else
        hx_drv_gpio_set_out_value(HX_GPIO_0, GPIO_OUT_HIGH);
}

void app_led_blue(uint8_t on)
{
    if(on == 0)
        hx_drv_gpio_set_out_value(HX_GPIO_1, GPIO_OUT_LOW);
    else
        hx_drv_gpio_set_out_value(HX_GPIO_1, GPIO_OUT_HIGH);

}

/********************** Timer *************************/
uint32_t app_timer_get_current_time_ms()
{
#ifndef OS_FREERTOS
#define CPU_CLK					(0x10000) //0x1000000 >> 8
#define BOARD_SYS_TIMER_MS_HZ	(1000)

	uint32_t total_ms;
	uint32_t systick;
	uint32_t loop_cnt;
	uint32_t tick;

	SystemGetTick(&systick, &loop_cnt);
	systick >>= 8;
	loop_cnt &= 0xFFFF;
	tick = (CPU_CLK - systick) + (loop_cnt * CPU_CLK);
	total_ms = (uint32_t)((float)tick*((float)BOARD_SYS_TIMER_MS_HZ/(float)(SystemCoreClock>>8))); // /400
	
    return total_ms;
#else
    return xTaskGetTickCount();
#endif
}

int8_t app_delay_ms(uint32_t delay_ms)
{
    board_delay_ms(delay_ms);
    return 0;
}

/********************** NPU *************************/
void app_npu_hw_init()
{
	hx_drv_scu_set_U55_PORPL(SCU_U55_PORPL_PRIVILEGED);
	hx_drv_scu_set_u55_state(SCU_U55_STATE_RESET);
	hx_drv_scu_set_u55_state(SCU_U55_STATE_NORMAL);
}

/********************** yuv422 packed to planar transform*************************/
void app_yuv422packed2planar(uint8_t *yuv_packed, app_yuv_planar_t *yuv_planar, uint32_t yuv_img_sz)
{
    //dbg_printf(DBG_LESS_INFO, "hm0435_cis_yuv422_packed2planar, yuv_img_sz= %d, yuv_packed= 0x%x, yuv_planar= 0x%x\n", yuv_img_sz, yuv_packed, yuv_planar);
    int idx = 0;
    uint32_t y_img_size = yuv_img_sz >> 1;
    uint32_t uv_img_size = yuv_img_sz >> 2;
    
    for(idx = 0; idx < y_img_size; idx++)
    {
        yuv_planar->pY[idx] = yuv_packed[idx*2];
        if(idx < uv_img_size) //both U, V are half of image size
        {
            yuv_planar->pU[idx] = yuv_packed[1+idx*4];
            yuv_planar->pV[idx] = yuv_packed[3+idx*4];
        }
    }
}

void app_yuv422packed2planar2(uint8_t *yuv_packed, app_yuv_planar_t *yuv_planar, uint32_t yuv_img_sz)
{
    //dbg_printf(DBG_LESS_INFO, "hm0435_cis_yuv422_packed2planar, yuv_img_sz= %d, yuv_packed= 0x%x, yuv_planar= 0x%x\n", yuv_img_sz, yuv_packed, yuv_planar);
    int idx = 0;
    uint32_t y_img_size = yuv_img_sz >> 1;
    uint32_t u_img_size = yuv_img_sz >> 2;
    uint32_t v_img_size = yuv_img_sz >> 2;
    uint32_t y_planar_idx = y_img_size-1;
    uint32_t u_planar_idx = u_img_size-1;
    uint32_t v_planar_idx = v_img_size-1;
    
    for(idx = yuv_img_sz-1; (idx >= 0) && (v_planar_idx >= 0); idx-=4)/*V*/
    {
        yuv_planar->pV[v_planar_idx--] = yuv_packed[idx];
    }

    for(idx = yuv_img_sz-3; (idx >= 0) && (u_planar_idx >= 0); idx-=4)/*U*/
    {
        yuv_planar->pU[u_planar_idx--] = yuv_packed[idx];
    }
    
    for(idx = yuv_img_sz-2; (idx >= 0) && (y_planar_idx >= 0); idx-=2)/*Y*/
    {
        yuv_planar->pY[y_planar_idx--] = yuv_packed[idx];
    }
}

void get_wakeup_evt()
{
	uint32_t wakeup_event, wakeup_event1;

	hx_drv_pmu_get_ctrl(PMU_pmu_wakeup_EVT, &wakeup_event);
    dbg_printf(DBG_LESS_INFO, "WakeupEvt=0x%x\n", wakeup_event);
	hx_drv_pmu_get_ctrl(PMU_pmu_wakeup_EVT1, &wakeup_event1);
    dbg_printf(DBG_LESS_INFO, "WakeupEvt1=0x%x\n", wakeup_event1);
}

void clear_wakeup_evt()
{
	uint32_t wakeup_event, wakeup_event1;
	
	hx_lib_pm_clear_event();
	
	hx_drv_pmu_get_ctrl(PMU_pmu_wakeup_EVT, &wakeup_event);
    dbg_printf(DBG_LESS_INFO, "after clear WakeupEvt=0x%x\n", wakeup_event);
	hx_drv_pmu_get_ctrl(PMU_pmu_wakeup_EVT1, &wakeup_event1);
    dbg_printf(DBG_LESS_INFO, "after clear WakeupEvt1=0x%x\n", wakeup_event1);
}

void get_wakeup_ip_int()
{
	uint32_t status;

#ifdef IP_rtc
#if defined(IP_INST_RTC0) || defined(IP_INST_NS_RTC0)
	hx_drv_rtc_get_alarm_rawint_status(RTC_ID_0, &status);
	dbg_printf(DBG_LESS_INFO, "RTC0 raw status=%d\n", status);
	hx_drv_rtc_get_alarm_maskint_status(RTC_ID_0, &status);
	dbg_printf(DBG_LESS_INFO, "RTC0 mask status=%d\n", status);
#endif
#if defined(IP_INST_RTC1) || defined(IP_INST_NS_RTC1)
	hx_drv_rtc_get_alarm_rawint_status(RTC_ID_1, &status);
	dbg_printf(DBG_LESS_INFO, "RTC1 raw status=%d\n", status);
	hx_drv_rtc_get_alarm_maskint_status(RTC_ID_1, &status);
	dbg_printf(DBG_LESS_INFO, "RTC1 mask status=%d\n", status);
#endif
#if defined(IP_INST_RTC2) || defined(IP_INST_NS_RTC2)
	hx_drv_rtc_get_alarm_rawint_status(RTC_ID_2, &status);
	dbg_printf(DBG_LESS_INFO, "RTC2 raw status=%d\n", status);
	hx_drv_rtc_get_alarm_maskint_status(RTC_ID_2, &status);
	dbg_printf(DBG_LESS_INFO, "RTC2 mask status=%d\n", status);
#endif
#endif
#ifdef IP_timer
#if defined(IP_INST_TIMER0) || defined(IP_INST_NS_TIMER0)
	status = hx_drv_timer_StatusIRQ(TIMER_ID_0);
	dbg_printf(DBG_LESS_INFO, "Timer0 raw status=%d\n",  status);
#endif
#if defined(IP_INST_TIMER1) || defined(IP_INST_NS_TIMER1)
	status = hx_drv_timer_StatusIRQ(TIMER_ID_1);
	dbg_printf(DBG_LESS_INFO, "Timer1 raw status=%d\n",  status);
#endif
#if defined(IP_INST_TIMER2) || defined(IP_INST_NS_TIMER2)
	status = hx_drv_timer_StatusIRQ(TIMER_ID_2);
	dbg_printf(DBG_LESS_INFO, "Timer2 raw status=%d\n",  status);
#endif
#if defined(IP_INST_TIMER3) || defined(IP_INST_NS_TIMER3)
	status = hx_drv_timer_StatusIRQ(TIMER_ID_3);
	dbg_printf(DBG_LESS_INFO, "Timer3 raw status=%d\n",  status);
#endif
#ifdef WE2_SINGLE_CORE
#if defined(IP_INST_TIMER4) || defined(IP_INST_NS_TIMER4)
	status = hx_drv_timer_StatusIRQ(TIMER_ID_4);
	dbg_printf(DBG_LESS_INFO, "Timer4 raw status=%d\n",  status);
#endif
#if defined(IP_INST_TIMER5) || defined(IP_INST_NS_TIMER5)
	status = hx_drv_timer_StatusIRQ(TIMER_ID_5);
	dbg_printf(DBG_LESS_INFO, "Timer5 raw status=%d\n",  status);
#endif
#if defined(IP_INST_TIMER6) || defined(IP_INST_NS_TIMER6)
	status = hx_drv_timer_StatusIRQ(TIMER_ID_6);
	dbg_printf(DBG_LESS_INFO, "Timer6 raw status=%d\n",  status);
#endif
#if defined(IP_INST_TIMER7) || defined(IP_INST_NS_TIMER7)
	status = hx_drv_timer_StatusIRQ(TIMER_ID_7);
	dbg_printf(DBG_LESS_INFO, "Timer7 raw status=%d\n",  status);
#endif
#if defined(IP_INST_TIMER8) || defined(IP_INST_NS_TIMER8)
	status = hx_drv_timer_StatusIRQ(TIMER_ID_8);
	dbg_printf(DBG_LESS_INFO, "Timer8 raw status=%d\n",  status);
#endif
#endif
#endif
#ifdef IP_gpio
#if defined(IP_INST_AON_GPIO) || defined(IP_INST_NS_AON_GPIO)
    status = hx_drv_gpio_get_int_status(AON_GPIO0);
    dbg_printf(DBG_LESS_INFO, "AON GPIO_0, int_status:%d \n", status);
    status = hx_drv_gpio_get_int_status(AON_GPIO1);
    dbg_printf(DBG_LESS_INFO, "AON GPIO_1, int_status:%d \n", status);
#endif
#if defined(IP_INST_SB_GPIO) || defined(IP_INST_NS_SB_GPIO)
    status = hx_drv_gpio_get_int_status(SB_GPIO0);
    dbg_printf(DBG_LESS_INFO, "SB GPIO_0, int_status:%d \n", status);
	status = hx_drv_gpio_get_int_status(SB_GPIO1);
    dbg_printf(DBG_LESS_INFO, "SB GPIO_1, int_status:%d \n", status);
#endif
#endif

#ifdef IP_hxautoi2c_mst
	uint32_t autoi2c_rawstatus = 0;
	autoi2c_rawstatus = hx_drv_hxautoi2c_get_rawstatus();
    dbg_printf(DBG_LESS_INFO, "autoi2c_rawstatus:0x%x \n", autoi2c_rawstatus);
#endif
}

void clear_all_wakeupip_int()
{
#ifdef IP_rtc
#if defined(IP_INST_RTC0) || defined(IP_INST_NS_RTC0)
	hx_drv_rtc_clear_alarm_int_status(RTC_ID_0);
#endif
#if defined(IP_INST_RTC1) || defined(IP_INST_NS_RTC1)
	hx_drv_rtc_clear_alarm_int_status(RTC_ID_1);
#endif
#if defined(IP_INST_RTC2) || defined(IP_INST_NS_RTC2)
	hx_drv_rtc_clear_alarm_int_status(RTC_ID_2);
#endif
#endif
#ifdef IP_timer
#if defined(IP_INST_TIMER0) || defined(IP_INST_NS_TIMER0)
	hx_drv_timer_ClearIRQ(TIMER_ID_0);
#endif
#if defined(IP_INST_TIMER1) || defined(IP_INST_NS_TIMER1)
	hx_drv_timer_ClearIRQ(TIMER_ID_1);
#endif
#if defined(IP_INST_TIMER2) || defined(IP_INST_NS_TIMER2)
	hx_drv_timer_ClearIRQ(TIMER_ID_2);
#endif
#if defined(IP_INST_TIMER3) || defined(IP_INST_NS_TIMER3)
	hx_drv_timer_ClearIRQ(TIMER_ID_3);
#endif
#if defined(IP_INST_TIMER4) || defined(IP_INST_NS_TIMER4)
	hx_drv_timer_ClearIRQ(TIMER_ID_4);
#endif
#if defined(IP_INST_TIMER5) || defined(IP_INST_NS_TIMER5)
	hx_drv_timer_ClearIRQ(TIMER_ID_5);
#endif
#if defined(IP_INST_TIMER6) || defined(IP_INST_NS_TIMER6)
	hx_drv_timer_ClearIRQ(TIMER_ID_6);
#endif
#if defined(IP_INST_TIMER7) || defined(IP_INST_NS_TIMER7)
	hx_drv_timer_ClearIRQ(TIMER_ID_7);
#endif
#if defined(IP_INST_TIMER8) || defined(IP_INST_NS_TIMER8)
	hx_drv_timer_ClearIRQ(TIMER_ID_8);
#endif
#endif
#ifdef IP_watchdog
	hx_drv_watchdog_irq_clear(WATCHDOG_ID_0);
	hx_drv_watchdog_irq_clear(WATCHDOG_ID_1);
#endif
#ifdef IP_gpio
#if defined(IP_INST_AON_GPIO) || defined(IP_INST_NS_AON_GPIO)
	hx_drv_gpio_clr_int_status(AON_GPIO0);
	hx_drv_gpio_clr_int_status(AON_GPIO1);
#endif
#if defined(IP_INST_SB_GPIO) || defined(IP_INST_NS_SB_GPIO)
	hx_drv_gpio_clr_int_status(SB_GPIO0);
	hx_drv_gpio_clr_int_status(SB_GPIO1);
#endif
#endif
#ifdef IP_hxautoi2c_mst
	hx_drv_hxautoi2c_clr_noack_int(HXAUTOI2CHC_INTSTATUS_DATA_NO_ACK);
	hx_drv_hxautoi2c_clr_noack_int(HXAUTOI2CHC_INTSTATUS_ADDR_NO_ACK);
#endif
}

/********************** SRAM Pool *************************/
#ifdef EVT_CAPTURE_ENABLE
uint32_t app_sram_get_usable_size(void)
{
	return poolData.canUsedSize;
}

bool app_cap_pool_init(uint32_t threshold)
{
	poolData.start    = (((uint32_t)&__sram_remain_space_start + 31U) & ~31U);
	poolData.end      = ((uint32_t)&__sram_remain_space_end - RESERVED_SIZE);
	poolData.currReadPtr = poolData.currWritePtr = 0;
	poolData.threshold = threshold;

	if(poolData.end <= poolData.start)
	{
		xprintf("Start Addr is over End Addr, (S:0x%08X, E:0x%08X)\r\n", poolData.start, poolData.end);
		return false;
	}
	poolData.currReadPtr = poolData.currWritePtr = poolData.start;
	poolData.canUsedSize = (uint32_t)(poolData.end - poolData.start);

	xprintf("[HAIDAI]Pool_Info:(0x%08X, 0x%08X), usable_space: ( %u B)\n", poolData.start, poolData.end, poolData.canUsedSize);

	return true;
}

bool app_sram_pool_full(void)
{
	return ((poolData.currWritePtr - poolData.start) <= (poolData.canUsedSize * poolData.threshold / 100U)) ? false : true;
}

void app_sram_pool_write_data(uint32_t srcAddr, uint32_t srcSize)
{
	if(poolData.currWritePtr + GET_NEXT_FRAME(srcSize) >= poolData.end)
	{
		xprintf("WritePtr is over EndPtr (W:0x%x, E:0x%x)\n", poolData.currReadPtr, poolData.end);
		return;
	}

	*(uint32_t *)poolData.currWritePtr = srcSize;
	SCB_InvalidateDCache_by_Addr((uint8_t *)srcAddr, srcSize);
	memcpy((uint8_t *)(poolData.currWritePtr + IMG_HEADER), (uint8_t*)srcAddr, srcSize);
	poolData.currWritePtr += GET_NEXT_FRAME(srcSize);
}

void app_sram_pool_read_data(uint32_t *pImgDataAddr, uint32_t *pImgSizeOut)
{
	if (poolData.currReadPtr >= poolData.currWritePtr)
	{
		xprintf("ReadPtr is over WritePtr(R:0x%x, W:0x%x)\n", poolData.currReadPtr, poolData.currWritePtr);
		return;
	}

	*pImgSizeOut = *(uint32_t *)poolData.currReadPtr;
	*pImgDataAddr = (poolData.currReadPtr + IMG_HEADER);
	SCB_CleanDCache_by_Addr((uint8_t *)(poolData.currReadPtr + IMG_HEADER), *pImgSizeOut);
	poolData.currReadPtr += IMG_HEADER + *pImgSizeOut;
}

/*
 * Drain advances read to write but leaves both near the high-water mark.
 * Next capture then fails can_write (store full num=0) until we rewind.
 */
void app_sram_pool_rewind_if_empty(void)
{
	if (poolData.start == 0 || poolData.end <= poolData.start)
		return;
	if (poolData.currReadPtr >= poolData.currWritePtr)
	{
		poolData.currReadPtr = poolData.start;
		poolData.currWritePtr = poolData.start;
	}
}

bool app_sram_pool_is_ready(void)
{
	return (poolData.start != 0) && (poolData.end > poolData.start);
}

bool app_sram_pool_can_write(uint32_t srcSize)
{
	app_sram_pool_rewind_if_empty();
	return (poolData.currWritePtr + GET_NEXT_FRAME(srcSize) < poolData.end);
}

bool app_sram_pool_peek_data(uint32_t *pImgDataAddr, uint32_t *pImgSizeOut)
{
	uint32_t imgSize;

	if (pImgDataAddr == NULL || pImgSizeOut == NULL)
		return false;
	if (poolData.currReadPtr >= poolData.currWritePtr)
		return false;

	imgSize = *(uint32_t *)poolData.currReadPtr;
	if (imgSize == 0)
		return false;

	*pImgSizeOut = imgSize;
	*pImgDataAddr = poolData.currReadPtr + IMG_HEADER;
	return true;
}

void app_sram_pool_drop_data(void)
{
	uint32_t imgSize;

	if (poolData.currReadPtr >= poolData.currWritePtr)
		return;

	imgSize = *(uint32_t *)poolData.currReadPtr;
	poolData.currReadPtr += IMG_HEADER + imgSize;
	app_sram_pool_rewind_if_empty();
}

uint32_t app_sram_pool_can_used_size(void)
{
	return poolData.canUsedSize;
}
#endif //End of EVT_CAPTURE_ENABLE

