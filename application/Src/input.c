#include "input.h"
#include "app_config.h"

#include <string.h>

extern ADC_HandleTypeDef hadc1;

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t pin;
    uint8_t stable;         /* 去抖后的电平：1 松开，0 按下 */
    uint8_t last_raw;
    uint8_t cnt;
    uint8_t long_enable;    /* 是否检测长按 */
    uint8_t long_fired;
    uint32_t press_ms;
    uint8_t event;          /* EV_SHORT / EV_LONG */
} Key;

static Key keys[KEY_COUNT];
static uint16_t joy_x = JOY_ADC_CENTER;
static uint16_t joy_y = JOY_ADC_CENTER;
static uint16_t joy_cx = JOY_ADC_CENTER;   /* 上电自动校准的中位 */
static uint16_t joy_cy = JOY_ADC_CENTER;

static uint16_t adc_read(uint32_t channel)
{
    ADC_ChannelConfTypeDef cfg = {0};
    uint16_t value = 0;

    cfg.Channel = channel;
    cfg.Rank = ADC_REGULAR_RANK_1;
    cfg.SamplingTime = ADC_SAMPLETIME_55CYCLES_5;

    HAL_ADC_ConfigChannel(&hadc1, &cfg);
    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 2) == HAL_OK)
    {
        value = (uint16_t)HAL_ADC_GetValue(&hadc1);
    }
    HAL_ADC_Stop(&hadc1);

    return value;
}

static void key_init(Key *k, GPIO_TypeDef *port, uint16_t pin, uint8_t long_enable)
{
    k->port = port;
    k->pin = pin;
    k->stable = 1;
    k->last_raw = 1;
    k->cnt = 0;
    k->long_enable = long_enable;
    k->long_fired = 0;
    k->press_ms = 0;
    k->event = 0;
}

void input_init(void)
{
    uint32_t sum_x = 0;
    uint32_t sum_y = 0;
    uint8_t i;

    key_init(&keys[KEY_K1], KEY1_PORT, KEY1_PIN, 1);
    key_init(&keys[KEY_K2], KEY2_PORT, KEY2_PIN, 0);
    key_init(&keys[KEY_K3], KEY3_PORT, KEY3_PIN, 0);

    /* 上电时摇杆应处于中位，采样 16 次求平均作为中位 */
    for (i = 0; i < 16u; i++)
    {
        sum_x += adc_read(JOY_X_CHANNEL);
        sum_y += adc_read(JOY_Y_CHANNEL);
    }
    joy_cx = (uint16_t)(sum_x / 16u);
    joy_cy = (uint16_t)(sum_y / 16u);
    joy_x = joy_cx;
    joy_y = joy_cy;
}

void input_poll(void)
{
    uint32_t now = HAL_GetTick();
    uint8_t i;

    for (i = 0; i < KEY_COUNT; i++)
    {
        Key *k = &keys[i];
        uint8_t raw = (HAL_GPIO_ReadPin(k->port, k->pin) == GPIO_PIN_SET) ? 1u : 0u;

        if (raw != k->last_raw)
        {
            k->last_raw = raw;
            k->cnt = 0;
        }
        else if (k->cnt < KEY_DEBOUNCE_TICKS)
        {
            k->cnt++;
        }

        if (k->cnt >= KEY_DEBOUNCE_TICKS && k->stable != raw)
        {
            uint8_t prev = k->stable;
            k->stable = raw;

            if (prev == 1u && raw == 0u)                 /* 按下 */
            {
                k->press_ms = now;
                k->long_fired = 0;
            }
            else if (prev == 0u && raw == 1u)            /* 松开 */
            {
                if (!(k->long_enable && k->long_fired))
                {
                    k->event |= EV_SHORT;
                }
            }
        }

        if (k->long_enable && k->stable == 0u && !k->long_fired &&
            (now - k->press_ms) >= KEY_LONG_MS)
        {
            k->long_fired = 1;
            k->event |= EV_LONG;
        }
    }

    /* 摇杆 ADC：一阶低通，抑制抖动 */
    joy_x = (uint16_t)(((uint32_t)joy_x * 3u + adc_read(JOY_X_CHANNEL)) / 4u);
    joy_y = (uint16_t)(((uint32_t)joy_y * 3u + adc_read(JOY_Y_CHANNEL)) / 4u);
}

uint8_t input_take_event(KeyId key)
{
    uint8_t e = keys[key].event;
    keys[key].event = 0;
    return e;
}

void input_clear(void)
{
    uint8_t i;
    uint32_t now = HAL_GetTick();

    for (i = 0; i < KEY_COUNT; i++)
    {
        keys[i].event = 0;
        keys[i].long_fired = 0;
        keys[i].press_ms = now;
    }
}

JoyDir input_joy_dir(void)
{
    int32_t dx = (int32_t)joy_x - (int32_t)joy_cx;
    int32_t dy = (int32_t)joy_y - (int32_t)joy_cy;
    uint8_t x_fwd, x_back, y_fwd, y_back;

#if JOY_X_INVERT
    x_fwd  = (dx >  JOY_ADC_DEADZONE) ? 1u : 0u;
    x_back = (dx < -JOY_ADC_DEADZONE) ? 1u : 0u;
#else
    x_fwd  = (dx < -JOY_ADC_DEADZONE) ? 1u : 0u;
    x_back = (dx >  JOY_ADC_DEADZONE) ? 1u : 0u;
#endif

#if JOY_Y_INVERT
    y_fwd  = (dy >  JOY_ADC_DEADZONE) ? 1u : 0u;
    y_back = (dy < -JOY_ADC_DEADZONE) ? 1u : 0u;
#else
    y_fwd  = (dy < -JOY_ADC_DEADZONE) ? 1u : 0u;
    y_back = (dy >  JOY_ADC_DEADZONE) ? 1u : 0u;
#endif

    if (x_fwd)  return JOY_X_FWD;      /* X 轴优先 */
    if (x_back) return JOY_X_BACK;
    if (y_fwd)  return JOY_Y_FWD;
    if (y_back) return JOY_Y_BACK;

    return JOY_NONE;
}