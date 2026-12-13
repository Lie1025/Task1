#ifndef OUTPUT_H
#define OUTPUT_H

#include <stdint.h>

void output_init(void);

/* duty[0..3] 对应 D1..D4 的亮度 0..255；本板只输出自己那两只灯 */
void output_apply(const uint8_t duty[4], uint8_t servo_angle);
void output_servo(uint8_t angle);

#endif /* OUTPUT_H */