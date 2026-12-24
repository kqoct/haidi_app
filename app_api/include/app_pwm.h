/**
 * @file app_pwm.h
 * @brief 
 * @version V1.0.0
 * @date 2024-03-11
 * 
 * @copyright (C) COPYRIGHT, Himax, Inc. ALL RIGHTS RESERVED
 * 
 */
 
#ifndef __APP_PWM_H__
#define __APP_PWM_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "hx_drv_pwm.h"

typedef void (*APP_PWM_CB)(void *param);

/** @brief	This enum defines the PWM enable/disable */
typedef enum {
    APP_PWM_DISABLE       = 0,         /**< Disable PWM. */
    APP_PWM_ENABLE        = 1,         /**< Enable PWM. */
} APP_PWM_EN_E;

/** @brief	This enum defines the PWM signal polarity. */
typedef enum {
    APP_PWM_POL_NORMAL        = 0,         /**< PWM outputs square waves in normal polarity. */
    APP_PWM_POL_INVERSE       = 1,         /**< PWM outputs square waves in inverse polarity . */
} APP_PWM_POL_E;

/** @brief	This enum defines the PWM mode.  */
typedef enum {
    APP_PWM_MODE_SINGLE_SHOT  = 0,         /**< The specified number of square wave outputs only occurs once. */
    APP_PWM_MODE_CONTINUOUS   = 1,         /**< PWM always outputs square waves. */
} APP_PWM_OUTPUT_MODE_E;

typedef struct PWM_INIT_S{
    APP_PWM_CB cb;  /**< callback function. only for single shot mode*/                
}APP_PWM_INIT_T;

typedef struct PWM_CTRL_S{
	APP_PWM_OUTPUT_MODE_E  mode;        /**< PWM_OUTPUT_MODE_E */    
    APP_PWM_POL_E  pol;                 /**< PWM_POL_E */
    uint32_t  duty;                  /**< min:1 ~ max:99 */
    uint32_t freq;                  /**< 1Hz ~ (lsc_ref_clk/2) */
    uint32_t output_num;            /**< output the uumber of square waves: 1 ~ 1023 */
}APP_PWM_CTRL_T;

int8_t app_pwm_init(uint8_t index, APP_PWM_INIT_T *init);
int8_t app_pwm_deinit(uint8_t index);
int8_t app_pwm_start(uint8_t index, APP_PWM_CTRL_T *pwm_ctrl);
int8_t app_pwm_stop(uint8_t index);
int8_t app_pwm_enable(uint8_t index, APP_PWM_EN_E enable);
int8_t app_pwm_set_duty(uint8_t index, uint8_t duty);

#ifdef __cplusplus
}
#endif

#endif /*__APP_PWM_H__*/


