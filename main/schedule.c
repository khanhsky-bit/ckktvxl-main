#include "schedule.h"

#include <string.h>
#include <sys/time.h>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "servo_service.h"

// NEW: schedule gọi thẳng alarm (để khỏi phải sửa schedule.h)
#include "alarm_service.h"

/* ===== cấu trúc nội bộ ===== */
typedef struct {
    int hour;
    int minute;

    time_t active_until;     // 0 = chưa active
    bool   is_open;          // trạng thái hiện tại (mở / đóng)

    int    fired_yday;       // ngày đã kích hoạt (tm_yday). -1 = chưa
} schedule_item_t;

/* ===== lịch cho 3 servo ===== */
static schedule_item_t schedules[SERVO_C + 1];

/* mutex chống race condition */
static SemaphoreHandle_t schedule_mtx;

/* timestamp hiện tại (update mỗi giây từ app_main) */
static time_t last_now_ts = 0;

static inline void lock(void)   { xSemaphoreTake(schedule_mtx, portMAX_DELAY); }
static inline void unlock(void) { xSemaphoreGive(schedule_mtx); }

void schedule_init(void)
{
    schedule_mtx = xSemaphoreCreateMutex();

    lock();
    schedules[SERVO_A] = (schedule_item_t){ .hour=7,  .minute=0,  .active_until=0, .is_open=false, .fired_yday=-1 };
    schedules[SERVO_B] = (schedule_item_t){ .hour=12, .minute=0,  .active_until=0, .is_open=false, .fired_yday=-1 };
    schedules[SERVO_C] = (schedule_item_t){ .hour=18, .minute=0,  .active_until=0, .is_open=false, .fired_yday=-1 };
    last_now_ts = 0;
    unlock();
}

void schedule_update_time(const struct tm *now)
{
    time_t now_ts = mktime((struct tm *)now);

    lock();
    last_now_ts = now_ts;

    // Reset mỗi ngày (theo tm_yday)
    static int last_yday = -1;
    if (last_yday != now->tm_yday) {
        last_yday = now->tm_yday;
        for (int i = 0; i <= SERVO_C; i++) {
            schedules[i].active_until = 0;
            schedules[i].is_open      = false;
            schedules[i].fired_yday   = -1;
        }
        // sang ngày mới: tắt nhắc an toàn
        unlock();
        alarm_stop_all();
        return;
    }

    // 1) Nếu tới giờ -> mở cửa sổ TIME_WINDOW_SEC (chỉ 1 lần / ngày / servo)
    for (int i = 0; i <= SERVO_C; i++) {
        schedule_item_t *s = &schedules[i];

        bool is_time_match = (now->tm_hour == s->hour && now->tm_min == s->minute);

        if (is_time_match && s->fired_yday != now->tm_yday) {
            // kích hoạt lần đầu trong ngày
            s->fired_yday   = now->tm_yday;
            s->active_until = now_ts + TIME_WINDOW_SEC;
            s->is_open      = false;

            // bật nhắc liên tục đúng ngăn
            // (0001/0002/0003 loop trong alarm_service)
            unlock();
            alarm_start_for_servo((servo_id_t)i);
            lock();
        }
    }

    // 2) Hết cửa sổ -> khóa + đóng servo + tắt nhắc
    for (int i = 0; i <= SERVO_C; i++) {
        schedule_item_t *s = &schedules[i];

        if (s->active_until != 0 && now_ts > s->active_until) {
            // hết thời gian
            s->active_until = 0;

            bool was_open = s->is_open;
            s->is_open = false;

            // đóng servo thật nếu còn đang mở
            if (was_open) {
                unlock();
                servo_rotate_close((servo_id_t)i);
                lock();
            }

            // tắt nhắc (nếu đang nhắc)
            unlock();
            alarm_stop_all();
            lock();
        }
    }

    unlock();
}

bool schedule_can_press(servo_id_t servo)
{
    if (servo > SERVO_C) return false;

    lock();
    schedule_item_t *s = &schedules[servo];

    bool ok = (s->active_until != 0 &&
               last_now_ts != 0 &&
               last_now_ts <= s->active_until);

    unlock();
    return ok;
}

bool schedule_try_toggle(servo_id_t servo, bool *out_is_open)
{
    if (out_is_open) *out_is_open = false;
    if (servo > SERVO_C) return false;

    lock();
    schedule_item_t *s = &schedules[servo];

    bool allowed = (s->active_until != 0 &&
                    last_now_ts != 0 &&
                    last_now_ts <= s->active_until);

    if (!allowed) {
        unlock();
        return false;
    }

    // toggle
    s->is_open = !s->is_open;
    if (out_is_open) *out_is_open = s->is_open;

    unlock();
    return true;
}

/* ===== API WEB ===== */

void schedule_set_time(servo_id_t servo, int hour, int minute)
{
    if (servo > SERVO_C) return;
    if (hour < 0 || hour > 23) return;
    if (minute < 0 || minute > 59) return;

    lock();
    schedules[servo].hour = hour;
    schedules[servo].minute = minute;

    // reset để áp dụng lịch mới
    schedules[servo].active_until = 0;
    schedules[servo].is_open = false;
    schedules[servo].fired_yday = -1;
    unlock();

    // đổi lịch: tắt nhắc để tránh nhắc sai
    alarm_stop_all();
}

void schedule_get_all(schedule_time_t *a,
                      schedule_time_t *b,
                      schedule_time_t *c)
{
    lock();
    if (a) { a->hour = schedules[SERVO_A].hour; a->minute = schedules[SERVO_A].minute; }
    if (b) { b->hour = schedules[SERVO_B].hour; b->minute = schedules[SERVO_B].minute; }
    if (c) { c->hour = schedules[SERVO_C].hour; c->minute = schedules[SERVO_C].minute; }
    unlock();
}
