#include "WE2_debug.h"

#include "app_api.h"
#include "app_pwm.h"

#define PMW0_ENABLE /*PB0 PB3 PB6 PB11*/
//#define PMW1_ENABLE /*PB1 PB4 PB7 PB9*/
//#define PMW2_ENABLE /*PB2 PB5 PB8 PB10*/

/***********************************************
 * GLOBAL/EXTERN VARIABLE DECLARATION
 **********************************************/


/***************************************************
 * Static Function Declaration
 **************************************************/
#if defined(PMW0_ENABLE)
APP_PWM_CB pfunc_pwm_0_cb = NULL;
static void priv_pwm_0_cb(void *param)
{
    //dbg_printf(DBG_LESS_INFO, "priv_pwm_0_cb\n");
	if(pfunc_pwm_0_cb){pfunc_pwm_0_cb(param);}
}
#endif

#if defined(PMW1_ENABLE)
APP_PWM_CB pfunc_pwm_1_cb = NULL;
static void priv_pwm_1_cb(void *param)
{
    //dbg_printf(DBG_LESS_INFO, "priv_pwm_1_cb\n");
	if(pfunc_pwm_1_cb){pfunc_pwm_1_cb(param);}
}
#endif

#if defined(PMW2_ENABLE)
APP_PWM_CB pfunc_pwm_2_cb = NULL;
static void priv_pwm_2_cb(void *param)
{
    //dbg_printf(DBG_LESS_INFO, "priv_pwm_2_cb\n");
	if(pfunc_pwm_2_cb){pfunc_pwm_2_cb(param);}
}
#endif

int8_t app_pwm_init(uint8_t index, APP_PWM_INIT_T *init)
{
    PWM_ERROR_E ret = PWM_NO_ERROR;
    PWM_INDEX_E pwm_index = (PWM_INDEX_E)index;
	APP_PWM_CB cb = NULL;
	uint32_t base_addr = 0;

	#if defined(PMW0_ENABLE)
	if(pwm_index == PWM0)
	{
		pfunc_pwm_0_cb = init->cb;
		cb = priv_pwm_0_cb;
		base_addr = HW_PWM0_BASEADDR;
	}
	#endif

	#if defined(PMW1_ENABLE)
	if(pwm_index == PWM1)
	{
		pfunc_pwm_1_cb = init->cb;
		cb = priv_pwm_1_cb;
		base_addr = HW_PWM1_BASEADDR;
	}
	#endif

	#if defined(PMW2_ENABLE)
	if(pwm_index == PWM2)
	{
		pfunc_pwm_2_cb = init->cb;
		cb = priv_pwm_2_cb;
		base_addr = HW_PWM2_BASEADDR;
	}
	#endif

	#if defined(PMW0_ENABLE) || defined(PMW1_ENABLE) || defined(PMW2_ENABLE)
	if(pwm_index >= PWM0 && pwm_index <= PWM2)
    {
		ret = hx_drv_pwm_register_cb(pwm_index, cb);
		//dbg_printf(DBG_LESS_INFO, "ret = %d\n", ret);
		if(ret != PWM_NO_ERROR)
			return API_ERROR;
		
		ret = hx_drv_pwm_init(pwm_index, base_addr);
		//dbg_printf(DBG_LESS_INFO, "res = %d\n", res);
		if(ret != PWM_NO_ERROR)
			return API_ERROR;
	}
	else
		return API_INVALID_ID;
	#endif
	
    return API_SUCC;
}

int8_t app_pwm_deinit(uint8_t index)
{
    PWM_ERROR_E ret = PWM_NO_ERROR;
	PWM_INDEX_E pwm_index = (PWM_INDEX_E)index;

	#if defined(PMW0_ENABLE)
	if(pwm_index == PWM0)
	{
		pfunc_pwm_0_cb = NULL;  
	}
	#endif

	#if defined(PMW1_ENABLE)
	if(pwm_index == PWM1)
	{
		pfunc_pwm_1_cb = NULL;  
	}
	#endif

	#if defined(PMW2_ENABLE)
	if(pwm_index == PWM2)
	{
		pfunc_pwm_2_cb = NULL;  
	}
	#endif

	#if defined(PMW0_ENABLE) || defined(PMW1_ENABLE) || defined(PMW2_ENABLE)
	if(pwm_index >= PWM0 && pwm_index <= PWM2)
    {
		ret = hx_drv_pwm_deinit(pwm_index);
	    //dbg_printf(DBG_LESS_INFO, "pwm%d deinited, ret = %d\n", pwm_index, ret);
	    if(ret != PWM_NO_ERROR)
	    	return API_ERROR;
	}
	else
		return API_INVALID_ID;
	#endif
    
    return API_SUCC;
}

int8_t app_pwm_start(uint8_t index, APP_PWM_CTRL_T *ppwm_ctrl)
{
    PWM_ERROR_E ret = PWM_NO_ERROR;
	PWM_INDEX_E pwm_index = (PWM_INDEX_E)index;
    pwm_ctrl ctrl;
		
	#if defined(PMW0_ENABLE) || defined(PMW1_ENABLE) || defined(PMW2_ENABLE)
    ctrl.mode = (PWM_OUTPUT_MODE_E)ppwm_ctrl->mode; /**< PWM_OUTPUT_MODE_E */    
    ctrl.pol = (APP_PWM_POL_E)ppwm_ctrl->pol; /**< PWM_POL_E */
    ctrl.duty = ppwm_ctrl->duty; /**< min:1 ~ max:99 */
    ctrl.freq = ppwm_ctrl->freq; /**< 1Hz ~ (lsc_ref_clk/2) */
    ctrl.output_num = ppwm_ctrl->output_num; /**< output the uumber of square waves: 1 ~ 1023 */
	
    if(pwm_index >= PWM0 && pwm_index <= PWM2)
    {
    	ret = hx_drv_pwm_start(pwm_index, &ctrl);
		if(ret != PWM_NO_ERROR)
        	return API_ERROR;
    }
	else
		return API_INVALID_ID;
    #endif
	
    return API_SUCC;
}

int8_t app_pwm_stop(uint8_t index)
{
    PWM_ERROR_E ret = PWM_NO_ERROR;
	PWM_INDEX_E pwm_index = (PWM_INDEX_E)index;
	
    #if defined(PMW0_ENABLE) || defined(PMW1_ENABLE) || defined(PMW2_ENABLE)
	if(pwm_index >= PWM0 && pwm_index <= PWM2)
	{
		ret = hx_drv_pwm_stop(pwm_index);
	    if(ret != PWM_NO_ERROR)
	        return API_ERROR;
	}
	else
		return API_INVALID_ID;
    #endif
	
    return API_SUCC;
}

int8_t app_pwm_enable(uint8_t index, APP_PWM_EN_E enable)
{
    PWM_ERROR_E ret = PWM_NO_ERROR;
	PWM_INDEX_E pwm_index = (PWM_INDEX_E)index;
	
    #if defined(PMW0_ENABLE) || defined(PMW1_ENABLE) || defined(PMW2_ENABLE)
	if(pwm_index >= PWM0 && pwm_index <= PWM2)
	{
		ret = hx_drv_pwm_set_en(pwm_index, enable);
	    if(ret != PWM_NO_ERROR)
	        return API_ERROR;
	}
	else
		return API_INVALID_ID;
    #endif
	
    return API_SUCC;
}

int8_t app_pwm_set_duty(uint8_t index, uint8_t duty)
{
    PWM_ERROR_E ret = PWM_NO_ERROR;
	PWM_INDEX_E pwm_index = (PWM_INDEX_E)index;
	
    #if defined(PMW0_ENABLE) || defined(PMW1_ENABLE) || defined(PMW2_ENABLE)
	if(pwm_index >= PWM0 && pwm_index <= PWM2)
	{
		ret = hx_drv_pwm_set_duty(pwm_index, duty);
	    if(ret != PWM_NO_ERROR)
	        return API_ERROR;
	}
	else
		return API_INVALID_ID;
    #endif
	
    return API_SUCC;
}


