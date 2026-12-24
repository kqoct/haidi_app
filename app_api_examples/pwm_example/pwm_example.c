#include <stdbool.h>

#include "app_platform.h"
#include "app_board.h"
#include "app_pwm.h"

#include "WE2_debug.h"

//#define PWM_CONTINUOUS

static bool g_pwm0_single_shot_done = false;

void app_pwm0_cb(void *param)
{
	//dbg_printf(DBG_LESS_INFO, "%s(%x)\n", __FUNCTION__, param);
	
	g_pwm0_single_shot_done = true;
}

void app_init()
{
	APP_PWM_INIT_T init;
		
    /* PINMUX. */
    app_board_pinmux_settings();
	
	#ifdef PWM_CONTINUOUS
	init.cb = NULL;
	#else
	init.cb = app_pwm0_cb;
	#endif
	
	app_pwm_init(0, &init);
}

#ifdef PWM_CONTINUOUS /*PWM continuous mode*/
void app_main()
{
	APP_PWM_CTRL_T pwm_ctrl;
	
	int8_t duty = 1;
	int8_t step = 1;

	app_init();

	pwm_ctrl.mode=APP_PWM_MODE_CONTINUOUS; /* PWM_OUTPUT_MODE_E */  
	pwm_ctrl.pol=APP_PWM_POL_NORMAL;  /* PWM_POL_E */
	pwm_ctrl.duty=1; /* min:1 ~ max:99 */
	pwm_ctrl.freq=1000; /* 1Hz ~ (lsc_ref_clk/2) */
	pwm_ctrl.output_num=1; /* output the number of square waves: 1 ~ 1023 */
	
	app_pwm_start(0, &pwm_ctrl);
	
	while(1)
	{
		board_delay_ms(20);

		if(duty==99)
			step=-1;
		else if(duty==1)
			step=1;
		
		duty+=step;
		
		app_pwm_enable(0,APP_PWM_DISABLE);
		app_pwm_set_duty(0, (uint8_t)duty);
		app_pwm_enable(0,APP_PWM_ENABLE);
	}
	
	app_pwm_stop(0);
}
#else /*PWM single shot mode*/
void app_main()
{
	APP_PWM_CTRL_T pwm_ctrl;
	
	int8_t duty = 1;
	int8_t step = 1;
	
	app_init();

	pwm_ctrl.mode=APP_PWM_MODE_SINGLE_SHOT; /* PWM_OUTPUT_MODE_E */  
	pwm_ctrl.pol=APP_PWM_POL_NORMAL;  /* PWM_POL_E */
	pwm_ctrl.duty=1; /* min:1 ~ max:99 */
	pwm_ctrl.freq=1000; /* 1Hz ~ (lsc_ref_clk/2) */
	pwm_ctrl.output_num=20; /* output the number of square waves: 1 ~ 1023 */
	
	app_pwm_start(0, &pwm_ctrl);
	
	while(1)
	{
		if(g_pwm0_single_shot_done == true)
		{
			if(duty==99)
				step=-1;
			else if(duty==1)
				step=1;
			
			duty+=step;

			app_pwm_enable(0,APP_PWM_DISABLE);
			app_pwm_set_duty(0, (uint8_t)duty);
			app_pwm_enable(0,APP_PWM_ENABLE);

			g_pwm0_single_shot_done = false;
		}
		
		board_delay_ms(5);
	}
	
	app_pwm_stop(0);
}
#endif

