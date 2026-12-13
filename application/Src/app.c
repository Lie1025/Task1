#include "app.h"
#include "app_config.h"
#include "input.h"
#include "output.h"
#include "OLED.h"

#include <stdio.h>
#include <string.h>

static AppState st;
static uint8_t comm_ok = 0;

/* 呼吸灯引擎状态（A 板使用；B 板直接使用 A 发来的 duty） */
static uint32_t br_elapsed = 0;
static uint8_t br_slot = 0;
static uint8_t br_started = 0;
#if (BOARD_ROLE == 0)
static uint8_t br_last_dir = 0;
static uint8_t br_last_level = 0;
#endif

/* 舵机状态 */
static int8_t servo_step_dir = 1;
static uint8_t scan_active = 0;
static uint8_t scan_forward = 1;
#if (BOARD_ROLE == 0)
static uint32_t scan_t0 = 0;
#endif

static void breath_reset(void)
{
    br_started = 0;
    br_elapsed = 0;
    br_slot = 0;
    st.count = 0;          /* 切换状态后循环计数清 0，下次呼吸重新计数 */
}

#if (BOARD_ROLE == 0)

/* ---------------- 呼吸灯 / 闪烁 ---------------- */
static void breath_update(uint16_t dt)
{
    uint8_t i;

    if (st.mode == MODE_BREATHE && st.level >= 1 && st.level <= 3)
    {
        uint32_t period = 500u << (st.level - 1);   /* 1档0.5s 2档1s 3档2s */

        if (!br_started || br_last_dir != st.dir || br_last_level != st.level)
        {
            br_started = 1;
            br_elapsed = 0;
            br_slot = 0;
            br_last_dir = st.dir;
            br_last_level = st.level;
        }

        br_elapsed += dt;
        while (br_elapsed >= period)
        {
            br_elapsed -= period;
            br_slot++;
            if (br_slot >= 4)                 /* 4 只灯各呼吸一次 = 1 个循环 */
            {
                br_slot = 0;
                if (st.dir == 0)
                    st.count = (uint8_t)((st.count + 1u) % 10u);
                else
                    st.count = (uint8_t)((st.count + 9u) % 10u);
            }
        }

        for (i = 0; i < 4; i++) st.duty[i] = 0;
        {
            uint8_t g = (st.dir == 0) ? br_slot : (uint8_t)(3u - br_slot);
            uint32_t half = period / 2u;
            uint32_t d = (br_elapsed < half)
                       ? (br_elapsed * 255u / half)
                       : ((period - br_elapsed) * 255u / half);
            if (d > 255u) d = 255u;
            st.duty[g] = (uint8_t)d;
        }
    }
    else if (st.mode == MODE_FLASH_D1D2)
    {
        uint8_t on = ((HAL_GetTick() % 1000u) < 500u) ? 1u : 0u;
        st.duty[0] = on ? 255u : 0u;
        st.duty[1] = on ? 255u : 0u;
        st.duty[2] = 0;
        st.duty[3] = 0;
        br_started = 0;
    }
    else if (st.mode == MODE_FLASH_D3D4)
    {
        uint8_t on = ((HAL_GetTick() % 1000u) < 500u) ? 1u : 0u;
        st.duty[0] = 0;
        st.duty[1] = 0;
        st.duty[2] = on ? 255u : 0u;
        st.duty[3] = on ? 255u : 0u;
        br_started = 0;
    }
    else
    {
        for (i = 0; i < 4; i++) st.duty[i] = 0;
        br_started = 0;
    }
}

/* ---------------- 舵机 ---------------- */
static void servo_step(void)
{
    int a;

    if (st.servo >= 180) servo_step_dir = -1;
    else if (st.servo <= 0) servo_step_dir = 1;

    a = (int)st.servo + (int)servo_step_dir * 10;
    if (a > 180) a = 180;
    if (a < 0) a = 0;
    st.servo = (uint8_t)a;

    if (st.servo >= 180) servo_step_dir = -1;
    else if (st.servo <= 0) servo_step_dir = 1;
}

static void servo_toward(uint8_t target, uint16_t dt, uint16_t deg_per_s)
{
    uint32_t step = (uint32_t)deg_per_s * dt / 1000u;
    if (step < 1u) step = 1u;

    if (st.servo < target)
    {
        uint32_t a = (uint32_t)st.servo + step;
        st.servo = (a > target) ? target : (uint8_t)a;
    }
    else if (st.servo > target)
    {
        int32_t a = (int32_t)st.servo - (int32_t)step;
        st.servo = (a < target) ? target : (uint8_t)a;
    }
}

static void servo_scan_start(uint8_t fwd)
{
    scan_active = 1;
    scan_forward = fwd;
    scan_t0 = HAL_GetTick();
}

static void servo_scan_stop(void)
{
    scan_active = 0;
}

static void servo_scan_update(void)
{
    uint32_t t, ph, tri;

    if (!scan_active) return;

    /* 三角波，周期 2s：0->180->0 */
    t = (HAL_GetTick() - scan_t0) % 2000u;
    ph = (t + 500u) % 2000u;                 /* 从 90 度开始 */
    tri = (ph < 1000u) ? (ph * 180u / 1000u)
                       : ((2000u - ph) * 180u / 1000u);

    st.servo = scan_forward ? (uint8_t)tri : (uint8_t)(180u - tri);
}

/* ---------------- A 板输入处理 ---------------- */
static void a_control_tick(uint16_t dt)
{
    uint8_t e;

    input_poll();

    /* K2：切换控制器 */
    if (input_take_event(KEY_K2) & EV_SHORT)
    {
        st.controller ^= 1u;
        servo_scan_stop();
        breath_reset();
    }

    /* K3：切换执行器 */
    if (input_take_event(KEY_K3) & EV_SHORT)
    {
        st.actuator ^= 1u;
        servo_scan_stop();
        breath_reset();
    }

    /* K1：短按/长按，仅在控制器为 K1 时有效 */
    e = input_take_event(KEY_K1);
    if (e != 0u && st.controller == CTRL_K1)
    {
        if (st.actuator == ACT_LED)
        {
            if (e & EV_SHORT)
            {
                st.level = (uint8_t)((st.level + 1u) & 3u);
                breath_reset();
            }
            if (e & EV_LONG)
            {
                st.dir ^= 1u;
                breath_reset();
            }
        }
        else
        {
            if (e & EV_SHORT)
            {
                servo_scan_stop();
                servo_step();
            }
            if (e & EV_LONG)
            {
                if (scan_active) servo_scan_stop();
                else servo_scan_start(1);
            }
        }
    }

    /* 根据当前控制器/执行器决定工作模式 */
    if (st.controller == CTRL_K1 && st.actuator == ACT_LED)
    {
        st.mode = st.level ? MODE_BREATHE : MODE_IDLE;
    }
    else if (st.controller == CTRL_K1 && st.actuator == ACT_SERVO)
    {
        st.level = 0;
        if (scan_active)
        {
            servo_scan_update();
            st.mode = MODE_SERVO_SCAN;
        }
        else
        {
            st.mode = MODE_IDLE;
        }
    }
    else if (st.actuator == ACT_LED)             /* 摇杆 + LED */
    {
        JoyDir d = input_joy_dir();

        st.level = 2;                            /* 摇杆呼吸固定 2 档 */
        if (d == JOY_X_FWD)
        {
            st.dir = 0;
            st.mode = MODE_BREATHE;
        }
        else if (d == JOY_X_BACK)
        {
            st.dir = 1;
            st.mode = MODE_BREATHE;
        }
        else if (d == JOY_Y_FWD)
        {
            st.mode = MODE_FLASH_D1D2;
        }
        else if (d == JOY_Y_BACK)
        {
            st.mode = MODE_FLASH_D3D4;
        }
        else
        {
            st.mode = MODE_IDLE;
        }
    }
    else                                        /* 摇杆 + 舵机 */
    {
        JoyDir d = input_joy_dir();

        st.level = 0;
        if (d == JOY_X_FWD)
        {
            servo_scan_stop();
            servo_toward(180, dt, 60);
            st.mode = MODE_IDLE;
        }
        else if (d == JOY_X_BACK)
        {
            servo_scan_stop();
            servo_toward(0, dt, 60);
            st.mode = MODE_IDLE;
        }
        else if (d == JOY_Y_FWD)
        {
            if (!scan_active || scan_forward != 1u) servo_scan_start(1);
            servo_scan_update();
            st.mode = MODE_SERVO_SCAN;
        }
        else if (d == JOY_Y_BACK)
        {
            if (!scan_active || scan_forward != 0u) servo_scan_start(0);
            servo_scan_update();
            st.mode = MODE_SERVO_SCAN;
        }
        else
        {
            servo_scan_stop();
            servo_toward(90, dt, 120);
            st.mode = MODE_IDLE;
        }
    }
}

#endif /* BOARD_ROLE == 0 */

/* ---------------- 公共接口 ---------------- */
static void app_reset_initial(void)
{
    st.level = 0;
    st.dir = 0;
    st.count = 0;
    st.controller = CTRL_K1;
    st.actuator = ACT_LED;
    st.servo = 90;
    st.mode = MODE_IDLE;
    st.duty[0] = 0;
    st.duty[1] = 0;
    st.duty[2] = 0;
    st.duty[3] = 0;

    breath_reset();
    servo_step_dir = 1;
    scan_active = 0;
    scan_forward = 1;

#if (BOARD_ROLE == 0)
    input_clear();
#endif

    output_apply(st.duty, st.servo);
}

void app_init(void)
{
    memset(&st, 0, sizeof(st));
    comm_ok = 0;

#if (BOARD_ROLE == 0)
    input_init();
#endif
    output_init();
    app_reset_initial();
}

void app_set_comm_ok(uint8_t ok)
{
    ok = ok ? 1u : 0u;
    if (ok == comm_ok) return;

    /* 通信通/断只用于 OLED 的 LINK 显示，不再把本地档位、呼吸计数清掉；
     * 之前这里每遇一次通/断边沿就 app_reset_initial()，串口偶发漏帧被判断
     * 再恢复时，呼吸灯就被打回初始态。 */
    comm_ok = ok;
}

uint8_t app_comm_ok(void)
{
    return comm_ok;
}

void app_reset(void)
{
    app_reset_initial();
}

const AppState *app_state(void)
{
    return &st;
}

void app_remote_frame(const uint8_t *payload)
{
    st.level      = payload[0];
    st.dir        = payload[1];
    st.count      = (payload[2] <= 9u) ? payload[2] : 0u;
    st.controller = payload[3] ? CTRL_JOY : CTRL_K1;
    st.actuator   = payload[4] ? ACT_SERVO : ACT_LED;
    st.servo      = (payload[5] <= 180u) ? payload[5] : 90u;
    st.mode       = payload[6];
    st.duty[0]    = payload[7];
    st.duty[1]    = payload[8];
    st.duty[2]    = payload[9];
    st.duty[3]    = payload[10];
}

void app_tick(uint16_t dt_ms)
{
#if (BOARD_ROLE == 0)
    /* 本地按键/摇杆始终采集并决策，不再被通信状态卡住：
     * 之前这里写成 if (comm_ok) a_control_tick(...)，B 板没回帧时
     * A 板按键、摇杆全部不响应，灯一直停在 0 档熄灭。 */
    a_control_tick(dt_ms);
    breath_update(dt_ms);
#else
    (void)dt_ms;
#endif
    output_apply(st.duty, st.servo);
}

void app_display(void)
{
    OLED_operate_gram(PEN_CLEAR);

    OLED_printf(0, 0, "TASK1  %c", (BOARD_ROLE == 0) ? 'A' : 'B');
    OLED_printf(1, 0, "LVL:%u SRV:%u", (unsigned)st.level, (unsigned)st.servo);
    OLED_printf(2, 0, "CTRL:%s ACT:%s",
                st.controller ? "JOY" : "K1",
                st.actuator ? "SERVO" : "LED");
    OLED_printf(3, 0, "CYCLE:%02u", (unsigned)st.count);
    OLED_printf(4, 0, "LINK:%c", comm_ok ? 'Y' : 'N');

    /* GRAM 重写后，由主循环里的 OLED_refresh_step() 分片推送到屏幕。 */
}