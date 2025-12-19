#include "alarm_service.h"
#include "dfplayer_service.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static SemaphoreHandle_t mtx;

/* trạng thái alarm */
static bool active = false;
static bool wrong_playing = false;
static servo_id_t active_servo = SERVO_A;

static uint16_t servo_to_mp3(servo_id_t s)
{
    switch (s) {
        case SERVO_A: return 1;  // /mp3/0001.mp3
        case SERVO_B: return 2;  // /mp3/0002.mp3
        case SERVO_C: return 3;  // /mp3/0003.mp3
        default:      return 1;
    }
}

void alarm_service_init(void)
{
    mtx = xSemaphoreCreateMutex();
}

bool alarm_is_active(servo_id_t *out_servo)
{
    xSemaphoreTake(mtx, portMAX_DELAY);
    bool ok = active;
    if (ok && out_servo) {
        *out_servo = active_servo;
    }
    xSemaphoreGive(mtx);
    return ok;
}

void alarm_start_for_servo(servo_id_t servo)
{
    xSemaphoreTake(mtx, portMAX_DELAY);

    /* nếu đang nhắc đúng servo này rồi -> không làm gì */
    if (active && active_servo == servo) {
        xSemaphoreGive(mtx);
        return;
    }

    active = true;
    wrong_playing = false;
    active_servo = servo;

    xSemaphoreGive(mtx);

    /* play + loop */
    dfp_stop();
    vTaskDelay(pdMS_TO_TICKS(50));

    dfp_play_mp3(servo_to_mp3(servo));
    vTaskDelay(pdMS_TO_TICKS(100));
    dfp_loop_current();
}

void alarm_stop_all(void)
{
    xSemaphoreTake(mtx, portMAX_DELAY);
    active = false;
    wrong_playing = false;
    xSemaphoreGive(mtx);

    dfp_stop();
}

void alarm_wrong_press(void)
{
    servo_id_t s;

    xSemaphoreTake(mtx, portMAX_DELAY);

    if (!active || wrong_playing) {
        xSemaphoreGive(mtx);
        return;
    }

    wrong_playing = true;
    s = active_servo;
    xSemaphoreGive(mtx);

    // phát báo sai
    dfp_stop();
    vTaskDelay(pdMS_TO_TICKS(50));
    dfp_play_mp3(10);   // /mp3/0010.mp3

    // 🔴 CHỜ BUSY XUỐNG LOW = BẮT ĐẦU PHÁT
    int wait_start = 500;
    while (!dfplayer_is_playing() && wait_start > 0) {
        vTaskDelay(pdMS_TO_TICKS(10));
        wait_start -= 10;
    }

    // 🔴 CHỜ BUSY LÊN HIGH = PHÁT XONG
    dfplayer_wait_finished(3500);

    xSemaphoreTake(mtx, portMAX_DELAY);
    wrong_playing = false;
    bool still_active = active;
    xSemaphoreGive(mtx);

    if (still_active) {
        // quay lại nhắc ngăn đúng
        dfp_stop();
        vTaskDelay(pdMS_TO_TICKS(50));
        dfp_play_mp3(servo_to_mp3(s));
        vTaskDelay(pdMS_TO_TICKS(100));
        dfp_loop_current();
    }
}
