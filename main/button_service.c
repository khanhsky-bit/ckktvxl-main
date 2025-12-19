#include "button_service.h"

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "schedule.h"
#include "servo_service.h"

// NEW
#include "alarm_service.h"

/* ===== GPIO nút ===== */
#define BTN_A_GPIO 0
#define BTN_B_GPIO 1
#define BTN_C_GPIO 2

#define BUTTON_DEBOUNCE_MS 200
#define BUTTON_LOCK_MS     800

static QueueHandle_t button_queue;

/* debounce từng nút */
static uint32_t last_press_tick[3] = {0};
/* lock toàn cục */
static uint32_t last_action_tick = 0;

/* ISR chỉ báo có sự kiện */
static void IRAM_ATTR button_isr(void *arg)
{
    uint32_t dummy = 1;
    (void)xQueueSendFromISR(button_queue, &dummy, NULL);
}

/* map GPIO → servo */
static const int btn_gpio[3]         = {BTN_A_GPIO, BTN_B_GPIO, BTN_C_GPIO};
static const servo_id_t servo_map[3] = {SERVO_A, SERVO_B, SERVO_C};

static void button_task(void *arg)
{
    uint32_t dummy;

    while (1) {
        if (xQueueReceive(button_queue, &dummy, portMAX_DELAY)) {

            /* debounce chung */
            vTaskDelay(pdMS_TO_TICKS(BUTTON_DEBOUNCE_MS));

            uint32_t now = xTaskGetTickCount();

            /* lock toàn cục */
            if (now - last_action_tick < pdMS_TO_TICKS(BUTTON_LOCK_MS)) {
                continue;
            }

            for (int i = 0; i < 3; i++) {
                /* chỉ xử lý nút đang bấm thật (active-low) */
                if (gpio_get_level(btn_gpio[i]) == 0) {

                    /* debounce riêng từng nút */
                    if (now - last_press_tick[i] < pdMS_TO_TICKS(BUTTON_DEBOUNCE_MS)) {
                        continue;
                    }
                    last_press_tick[i] = now;

                    servo_id_t servo = servo_map[i];

                    bool is_open = false;
                    bool ok = schedule_try_toggle(servo, &is_open);

                    if (ok) {
                        if (is_open) {
                            // ✅ mở đúng ngăn trong khung giờ
                            servo_rotate_open(servo);

                            // ✅ tắt nhắc liên tục khi đã mở đúng ngăn
                            alarm_stop_all();
                        } else {
                            // đóng ngăn (toggle)
                            servo_rotate_close(servo);
                        }

                        last_action_tick = xTaskGetTickCount();
                    } else {
                        // ❌ ngoài khung giờ / sai ngăn
                        // kêu 0010 1 lần rồi quay lại nhắc ngăn đúng
                        alarm_wrong_press();

                        last_action_tick = xTaskGetTickCount();
                    }

                    break; // chỉ xử lý 1 nút mỗi lần
                }
            }
        }
    }
}

void button_service_init(void)
{
    button_queue = xQueueCreate(5, sizeof(uint32_t));

    gpio_config_t cfg = {
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_NEGEDGE,
        .pin_bit_mask =
            (1ULL << BTN_A_GPIO) |
            (1ULL << BTN_B_GPIO) |
            (1ULL << BTN_C_GPIO),
    };
    gpio_config(&cfg);

    gpio_install_isr_service(0);

    gpio_isr_handler_add(BTN_A_GPIO, button_isr, NULL);
    gpio_isr_handler_add(BTN_B_GPIO, button_isr, NULL);
    gpio_isr_handler_add(BTN_C_GPIO, button_isr, NULL);

    xTaskCreate(button_task, "button_task", 3072, NULL, 10, NULL);
}
