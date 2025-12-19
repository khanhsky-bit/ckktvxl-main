#include <stdio.h>
#include <time.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "time_service.h"
#include "schedule.h"
#include "servo_service.h"
#include "button_service.h"
#include "web_server.h"
#include "dfplayer_service.h"
#include "alarm_service.h"
#include "lcd_service.h"
static const char *TAG = "MAIN";

void app_main(void)
{
    ESP_LOGI(TAG, "System starting...");

    time_service_init();
    servo_service_init();
    schedule_init();
    
    dfplayer_service_init(9, 8, 9600); // TX=21 RX=20 (gợi ý)
    dfplayer_set_busy_gpio(7);
    alarm_service_init();
    button_service_init();
    web_server_start();
    lcd_service_init();
    ESP_LOGI(TAG, "System initialized");

    while (1) {
        struct tm now;
        if (time_service_get_time(&now)) {
            schedule_update_time(&now);
            lcd_service_update(&now); 
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
