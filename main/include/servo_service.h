#pragma once
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SERVO_A = 0,
    SERVO_B = 1,
    SERVO_C = 2,
} servo_id_t;

void servo_service_init(void);
void servo_rotate_open(servo_id_t servo);
void servo_rotate_close(servo_id_t servo);

#ifdef __cplusplus
}
#endif
