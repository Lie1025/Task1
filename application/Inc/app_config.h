#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include "stm32f1xx_hal.h"

/* =====================================================================
 * 板角色选择
 *   0 = A 板：D1/D2 + K1~K3 + 双轴摇杆 + OLED（主控板，负责全部决策）
 *   1 = B 板：D3/D4 + 180 度舵机 + OLED（执行板，只执行 A 发来的状态）
 *
 * 编译方式（二选一，不要两块板烧同一套固件）：
 *   1) 直接改下面这一行：A 板填 0，B 板填 1，重新编译；
 *   2) 或在 Makefile 里用命令行覆盖：
 *        make clean && make            -> 默认编 A 板固件 (BOARD_ROLE=0)
 *        make clean && make BOARD=1    -> 编 B 板固件 (BOARD_ROLE=1)
 * 注意：A 板必须烧 A 板固件，否则摇杆/按键代码不会编译，D1/D2 也不亮。
 * ===================================================================== */
#ifndef BOARD_ROLE
#define BOARD_ROLE          0
#endif

/* ---------------- 引脚定义（A/B 两板公共部分完全一致） ---------------- */
/* D1/D3 -> PA0 (TIM2_CH1), D2/D4 -> PA1 (TIM2_CH2) */
#define LED1_PORT           GPIOA
#define LED1_PIN            GPIO_PIN_0
#define LED2_PORT           GPIOA
#define LED2_PIN            GPIO_PIN_1

/* 180 度舵机信号 -> PA6 (TIM3_CH1)，仅 B 板使用 */
#define SERVO_PORT          GPIOA
#define SERVO_PIN           GPIO_PIN_6

/* OLED I2C1: SCL=PB6, SDA=PB7 */
#define OLED_SCL_PORT       GPIOB
#define OLED_SCL_PIN        GPIO_PIN_6
#define OLED_SDA_PORT       GPIOB
#define OLED_SDA_PIN        GPIO_PIN_7

/* 按键 K1/K2/K3 -> PB12/PB13/PB14，内部上拉，按下为低电平 */
#define KEY1_PORT           GPIOB
#define KEY1_PIN            GPIO_PIN_12
#define KEY2_PORT           GPIOB
#define KEY2_PIN            GPIO_PIN_13
#define KEY3_PORT           GPIOB
#define KEY3_PIN            GPIO_PIN_14

/* PS2 双轴摇杆：VRx -> PA4 (ADC1_IN4), VRy -> PA5 (ADC1_IN5) */
#define JOY_X_CHANNEL       ADC_CHANNEL_4
#define JOY_Y_CHANNEL       ADC_CHANNEL_5

/* 摇杆方向反了就把对应项改成 1（只影响软件判断方向） */
#define JOY_X_INVERT        0
#define JOY_Y_INVERT        0

/* ---------------- 时间/阈值参数 ---------------- */
#define KEY_DEBOUNCE_TICKS  2       /* 每 10ms 采样一次，2 次 = 20ms 去抖 */
#define KEY_LONG_MS         1000    /* 长按阈值 1s */

#define JOY_ADC_CENTER      2048
#define JOY_ADC_DEADZONE    500     /* 中位死区，约 ±12% */

/* ---------------- PWM / 舵机参数 ---------------- */
#define PWM_MAX             1000    /* TIM2 ARR=999, 占空比 0..1000 */

/* LED 点亮电平开关：
 *   0 = 高电平点亮（外接 LED 模块常见）
 *   1 = 低电平点亮（板载 PC13 那种常见）
 * 若现场灯的明暗方向反了（上电就常亮、或越亮越暗），只改这一个值即可。 */
#define LED_ACTIVE_LOW       0

#define SERVO_MIN_US        500     /* 0 度 */
#define SERVO_MAX_US        2500    /* 180 度，常见舵机 0.5ms~2.5ms */
#define SERVO_PERIOD_US     20000   /* 50Hz */

/* ---------------- 串口通信参数 ---------------- */
#define LINK_BAUD           115200
#define LINK_TX_PERIOD_MS   50      /* A 每 50ms 发一帧，B 每 50ms 回 ACK */
#define LINK_TIMEOUT_MS     800     /* 超过 800ms 收不到帧判为通信失效 */

#endif /* APP_CONFIG_H */