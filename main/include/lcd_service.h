// #pragma once
// #include "servo_service.h"

// /* init LCD + task */
// void lcd_service_init(void);

// /* cập nhật trạng thái hiển thị */
// void lcd_show_idle(void);
// void lcd_show_alarm(servo_id_t servo);
// void lcd_show_wrong(servo_id_t servo);
// void lcd_show_opened(servo_id_t servo);
#pragma once
#include <time.h>

void lcd_service_init(void);
void lcd_service_update(const struct tm *now);

