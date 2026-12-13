#include "link.h"
#include "app_config.h"
#include "app.h"

extern UART_HandleTypeDef huart1;

#define FRAME_STATE         0x01u
#define FRAME_ACK           0x02u
#define FRAME_BOOT          0x03u   /* B 板上电后主动通知 A：一起回初始态 */
#define FRAME_STATE_LEN     15u     /* AA 55 type + 11 payload + XOR */
#define FRAME_ACK_LEN       4u      /* AA 55 type + XOR */

static uint8_t rx_byte;
static uint8_t rx_buf[16];
static uint8_t rx_len = 0;
static uint32_t last_tx = 0;
static uint32_t last_rx = 0;
static uint32_t boot_until = 0;
static uint32_t last_boot = 0;

static uint8_t xor_range(const uint8_t *buf, uint8_t from, uint8_t to)
{
    uint8_t x = 0;
    uint8_t i;

    for (i = from; i <= to; i++) x ^= buf[i];
    return x;
}

#if (BOARD_ROLE == 0)
static void send_state_frame(void)
{
    const AppState *s = app_state();
    uint8_t f[FRAME_STATE_LEN];

    f[0] = 0xAA;
    f[1] = 0x55;
    f[2] = FRAME_STATE;
    f[3] = s->level;
    f[4] = s->dir;
    f[5] = s->count;
    f[6] = s->controller;
    f[7] = s->actuator;
    f[8] = s->servo;
    f[9] = s->mode;
    f[10] = s->duty[0];
    f[11] = s->duty[1];
    f[12] = s->duty[2];
    f[13] = s->duty[3];
    f[14] = xor_range(f, 2, 13);

    HAL_UART_Transmit(&huart1, f, FRAME_STATE_LEN, 20);
}
#endif /* BOARD_ROLE == 0 */

#if (BOARD_ROLE != 0)
static void send_ack_frame(void)
{
    uint8_t f[FRAME_ACK_LEN];

    f[0] = 0xAA;
    f[1] = 0x55;
    f[2] = FRAME_ACK;
    f[3] = xor_range(f, 2, 2);

    HAL_UART_Transmit(&huart1, f, FRAME_ACK_LEN, 20);
}

static void send_boot_frame(void)
{
    uint8_t f[FRAME_ACK_LEN];

    f[0] = 0xAA;
    f[1] = 0x55;
    f[2] = FRAME_BOOT;
    f[3] = xor_range(f, 2, 2);

    HAL_UART_Transmit(&huart1, f, FRAME_ACK_LEN, 20);
}
#endif /* BOARD_ROLE != 0 */

static void link_handle_frame(uint8_t type, const uint8_t *payload)
{
    last_rx = HAL_GetTick();

#if (BOARD_ROLE == 0)
    if (type == FRAME_ACK)
    {
        app_set_comm_ok(1);
    }
    else if (type == FRAME_BOOT)
    {
        app_reset();            /* B 板刚上电：两板都回初始态 */
        app_set_comm_ok(1);
    }
    (void)payload;
#else
    if (type == FRAME_STATE)
    {
        if (!app_comm_ok()) app_set_comm_ok(1);   /* 恢复通信先回初始态 */
        app_remote_frame(payload);
    }
#endif
}

static void link_rx_byte(uint8_t b)
{
    uint8_t type, need, x, i;

    if (rx_len == 0)
    {
        if (b == 0xAA) rx_buf[rx_len++] = b;
        return;
    }

    if (rx_len == 1)
    {
        if (b == 0x55) rx_buf[rx_len++] = b;
        else if (b != 0xAA) rx_len = 0;
        return;
    }

    rx_buf[rx_len++] = b;
    if (rx_len < 3) return;

    type = rx_buf[2];
    if (type == FRAME_STATE)      need = FRAME_STATE_LEN;
    else if (type == FRAME_ACK)   need = FRAME_ACK_LEN;
    else if (type == FRAME_BOOT)  need = FRAME_ACK_LEN;
    else                          need = 0;

    if (need == 0)
    {
        rx_len = 0;
        return;
    }

    if (rx_len < need) return;

    x = 0;
    for (i = 2; i < (uint8_t)(need - 1u); i++) x ^= rx_buf[i];

    if (x == rx_buf[need - 1u])
    {
        link_handle_frame(type, &rx_buf[3]);
    }
    rx_len = 0;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        link_rx_byte(rx_byte);
        HAL_UART_Receive_IT(&huart1, &rx_byte, 1);
    }
}

void link_init(void)
{
    uint32_t now = HAL_GetTick();

    rx_len = 0;
    last_tx = now;
    last_rx = now;
    boot_until = 0;
    last_boot = 0;

#if (BOARD_ROLE != 0)
    boot_until = now + 600u;        /* 上电后 600ms 内重复发送 BOOT */
    last_boot = now - 1000u;
#endif

    HAL_UART_Receive_IT(&huart1, &rx_byte, 1);
}

void link_tick(void)
{
    uint32_t now = HAL_GetTick();

    if ((uint32_t)(now - last_tx) >= LINK_TX_PERIOD_MS)
    {
        last_tx = now;
#if (BOARD_ROLE == 0)
        send_state_frame();
#else
        send_ack_frame();
#endif
    }

#if (BOARD_ROLE != 0)
    if ((int32_t)(now - boot_until) < 0 &&
        (uint32_t)(now - last_boot) >= 100u)
    {
        last_boot = now;
        send_boot_frame();
    }
#endif

    if ((uint32_t)(now - last_rx) > LINK_TIMEOUT_MS)
    {
        if (app_comm_ok()) app_set_comm_ok(0);
    }
}