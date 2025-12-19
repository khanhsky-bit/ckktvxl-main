#include "servo_service.h"

#include "driver/ledc.h"
#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SERVO_A_GPIO 4
#define SERVO_B_GPIO 5
#define SERVO_C_GPIO 6

// Servo PWM 50Hz: chu kỳ 20ms = 20000us
#define SERVO_FREQ_HZ      50
#define SERVO_PERIOD_US    20000

// Tùy servo bạn, thường ok: 500..2500us
#define SERVO_MIN_US       500
#define SERVO_MAX_US       2500

// Góc đóng/mở
#define SERVO_CLOSE_ANGLE  0
#define SERVO_OPEN_ANGLE   90

// Anti-jitter
#define SERVO_BOOT_HOLD_MS   300
#define SERVO_RAMP_STEP_DEG    3
#define SERVO_RAMP_STEP_MS    10

static const char *TAG = "SERVO";

// 14-bit duty => max = 2^14 - 1
#define LEDC_DUTY_RES      LEDC_TIMER_14_BIT
#define LEDC_DUTY_MAX      ((1 << 14) - 1)

static int g_current_angle[3] = { SERVO_CLOSE_ANGLE, SERVO_CLOSE_ANGLE, SERVO_CLOSE_ANGLE };

static ledc_channel_t servo_to_channel(servo_id_t s)
{
    switch (s) {
        case SERVO_A: return LEDC_CHANNEL_0;
        case SERVO_B: return LEDC_CHANNEL_1;
        case SERVO_C: return LEDC_CHANNEL_2;
        default:      return LEDC_CHANNEL_0;
    }
}

static int servo_to_gpio(servo_id_t s)
{
    switch (s) {
        case SERVO_A: return SERVO_A_GPIO;
        case SERVO_B: return SERVO_B_GPIO;
        case SERVO_C: return SERVO_C_GPIO;
        default:      return SERVO_A_GPIO;
    }
}

static uint32_t angle_to_duty(int angle)
{
    if (angle < 0) angle = 0;
    if (angle > 180) angle = 180;

    uint32_t us = SERVO_MIN_US + (uint32_t)((SERVO_MAX_US - SERVO_MIN_US) * angle) / 180;
    return (us * LEDC_DUTY_MAX) / SERVO_PERIOD_US;
}

static void servo_set_angle_immediate(servo_id_t servo, int angle)
{
    ledc_channel_t ch = servo_to_channel(servo);
    uint32_t duty = angle_to_duty(angle);

    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, ch, duty));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, ch));
}

static void servo_set_angle_smooth(servo_id_t servo, int target_angle)
{
    int idx = (int)servo;
    if (idx < 0 || idx > 2) return;

    int cur = g_current_angle[idx];
    int step = (target_angle >= cur) ? SERVO_RAMP_STEP_DEG : -SERVO_RAMP_STEP_DEG;

    while ((step > 0 && cur < target_angle) || (step < 0 && cur > target_angle)) {
        cur += step;

        if ((step > 0 && cur > target_angle) || (step < 0 && cur < target_angle)) {
            cur = target_angle;
        }

        servo_set_angle_immediate(servo, cur);
        vTaskDelay(pdMS_TO_TICKS(SERVO_RAMP_STEP_MS));
    }

    g_current_angle[idx] = target_angle;
}

void servo_service_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode       = LEDC_LOW_SPEED_MODE,
        .duty_resolution  = LEDC_DUTY_RES,
        .timer_num        = LEDC_TIMER_0,
        .freq_hz          = SERVO_FREQ_HZ,
        .clk_cfg          = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));

    for (int i = 0; i < 3; i++) {
        servo_id_t s = (servo_id_t)i;

        ledc_channel_config_t ch = {
            .gpio_num   = servo_to_gpio(s),
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel    = servo_to_channel(s),
            .intr_type  = LEDC_INTR_DISABLE,
            .timer_sel  = LEDC_TIMER_0,
            .duty       = angle_to_duty(SERVO_CLOSE_ANGLE),
            .hpoint     = 0,
        };
        ESP_ERROR_CHECK(ledc_channel_config(&ch));
        g_current_angle[i] = SERVO_CLOSE_ANGLE;
    }

    vTaskDelay(pdMS_TO_TICKS(SERVO_BOOT_HOLD_MS));

    // “Khóa” về CLOSE lần nữa cho chắc
    for (int i = 0; i < 3; i++) {
        servo_set_angle_smooth((servo_id_t)i, SERVO_CLOSE_ANGLE);
    }

    ESP_LOGI(TAG, "servo_service_init done (anti-jitter enabled)");
}

void servo_rotate_open(servo_id_t servo)
{
    ESP_LOGI(TAG, "Servo %d OPEN", (int)servo);
    servo_set_angle_smooth(servo, SERVO_OPEN_ANGLE);
}

void servo_rotate_close(servo_id_t servo)
{
    ESP_LOGI(TAG, "Servo %d CLOSE", (int)servo);
    servo_set_angle_smooth(servo, SERVO_CLOSE_ANGLE);
}
