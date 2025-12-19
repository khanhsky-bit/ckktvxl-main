#pragma once

#include <time.h>
#include <stdbool.h>
#include "servo_service.h"

/* thời gian cho phép bấm sau khi tới giờ (3 phút) */
#define TIME_WINDOW_SEC (3 * 60)

/* ===== struct cho web / API ===== */
typedef struct {
    int hour;
    int minute;
} schedule_time_t;

/* ===== API CORE ===== */

/* khởi tạo lịch mặc định */
void schedule_init(void);

/* cập nhật trạng thái theo thời gian hiện tại (gọi mỗi giây) */
void schedule_update_time(const struct tm *now);

/* kiểm tra còn trong khung giờ cho phép bấm hay không */
bool schedule_can_press(servo_id_t servo);

/*
 * Thử toggle servo theo luật schedule.
 * - return true nếu được phép toggle
 * - out_is_open: trạng thái sau toggle (true=open, false=close)
 */
bool schedule_try_toggle(servo_id_t servo, bool *out_is_open);

/* ===== API WEB ===== */

/* set giờ cho từng servo (từ web) */
void schedule_set_time(servo_id_t servo, int hour, int minute);

/* lấy toàn bộ giờ hiện tại (cho web GET) */
void schedule_get_all(schedule_time_t *a,
                      schedule_time_t *b,
                      schedule_time_t *c);
