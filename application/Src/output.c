#include "output.h"
#include "app_config.h"

extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim3;

static uint32_t duty_to_ccr(uint8_t duty)
{
#if LED_ACTIVE_LOW
    duty = (uint8_t)(255u - duty);   /* 低电平点亮：占空比取反 */
#endif
    return ((uint32_t)duty * PWM_MAX) / 255u;
}

void output_init(void)
{
    HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_2);
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);
}

void output_servo(uint8_t angle)
{
    uint32_t us;

    if (angle > 180u) angle = 180u;
    us = SERVO_MIN_US +
         ((uint32_t)(SERVO_MAX_US - SERVO_MIN_US) * angle) / 180u;

    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, us);
}

void output_apply(const uint8_t duty[4], uint8_t servo_angle)
{
#if (BOARD_ROLE == 0)
    /* A 板：D1/D2 */
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, duty_to_ccr(duty[0]));
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, duty_to_ccr(duty[1]));
#else
    /* B 板：D3/D4 */
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, duty_to_ccr(duty[2]));
    __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_2, duty_to_ccr(duty[3]));
#endif

    output_servo(servo_angle);
}