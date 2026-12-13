#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

#define EV_SHORT            0x01
#define EV_LONG             0x02

typedef enum
{
    KEY_K1 = 0,
    KEY_K2,
    KEY_K3,
    KEY_COUNT
} KeyId;

typedef enum
{
    JOY_NONE = 0,
    JOY_X_FWD,
    JOY_X_BACK,
    JOY_Y_FWD,
    JOY_Y_BACK
} JoyDir;

void input_init(void);
void input_poll(void);
uint8_t input_take_event(KeyId key);
void input_clear(void);

JoyDir input_joy_dir(void);

#endif /* INPUT_H */
