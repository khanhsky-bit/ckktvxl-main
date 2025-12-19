#pragma once
#include <stdbool.h>
#include "servo_service.h"

/* init service */
void alarm_service_init(void);

/* gọi khi tới giờ */
void alarm_start_for_servo(servo_id_t servo);

/* gọi khi mở đúng ngăn */
void alarm_stop_all(void);

/* gọi khi nhấn sai ngăn */
void alarm_wrong_press(void);

/* đang nhắc không? */
bool alarm_is_active(servo_id_t *out_servo);
