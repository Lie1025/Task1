#ifndef APP_H
#define APP_H

#include <stdint.h>

/* 控制器 */
#define CTRL_K1             0
#define CTRL_JOY            1

/* 执行器 */
#define ACT_LED             0
#define ACT_SERVO           1

/* 呼吸灯工作模式 */
#define MODE_IDLE           0   /* 全灭 */
#define MODE_BREATHE        1   /* 4 灯按顺序轮流呼吸 */
#define MODE_FLASH_D1D2     2   /* D1/D2 1s 周期闪烁 */
#define MODE_FLASH_D3D4     3   /* D3/D4 1s 周期闪烁 */
#define MODE_SERVO_SCAN     4   /* 舵机连续扫描 */

typedef struct
{
    uint8_t level;          /* 呼吸灯挡位 0..3 */
    uint8_t dir;            /* 0: D1->D4 且计数+ ; 1: D4->D1 且计数- */
    uint8_t count;          /* 呼吸循环次数 0..9 */
    uint8_t controller;     /* CTRL_K1 / CTRL_JOY */
    uint8_t actuator;       /* ACT_LED / ACT_SERVO */
    uint8_t servo;          /* 舵机角度 0..180 */
    uint8_t mode;           /* MODE_xxx */
    uint8_t duty[4];        /* D1..D4 亮度 0..255，由 A 板统一计算 */
} AppState;

void app_init(void);
void app_tick(uint16_t dt_ms);
void app_display(void);

void app_set_comm_ok(uint8_t ok);
uint8_t app_comm_ok(void);
void app_reset(void);
const AppState *app_state(void);

/* B 板收到 A 板的 11 字节状态负载后调用 */
void app_remote_frame(const uint8_t *payload);

#endif /* APP_H */