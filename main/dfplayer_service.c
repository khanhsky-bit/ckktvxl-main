// #include "dfplayer_service.h"
// #include "driver/uart.h"
// #include "freertos/FreeRTOS.h"
// #include "freertos/task.h"

// static uart_port_t s_uart = UART_NUM_1;

// static void dfp_send(uint8_t cmd, uint16_t param)
// {
//     uint8_t f[10] = {
//         0x7E, 0xFF, 0x06, cmd, 0x00,
//         (uint8_t)(param >> 8),
//         (uint8_t)(param & 0xFF),
//         0x00, 0x00,
//         0xEF
//     };

//     uint16_t sum = 0;
//     for (int i = 1; i <= 6; i++) sum += f[i];
//     uint16_t cs = (uint16_t)(0 - sum);
//     f[7] = (uint8_t)(cs >> 8);
//     f[8] = (uint8_t)(cs & 0xFF);

//     uart_write_bytes(s_uart, (const char*)f, 10);
// }

// void dfplayer_service_init(int tx_gpio, int rx_gpio, int baud)
// {
//     uart_config_t cfg = {
//         .baud_rate = baud,
//         .data_bits = UART_DATA_8_BITS,
//         .parity    = UART_PARITY_DISABLE,
//         .stop_bits = UART_STOP_BITS_1,
//         .flow_ctrl = UART_HW_FLOWCTRL_DISABLE
//     };

//     uart_driver_install(s_uart, 1024, 0, 0, NULL, 0);
//     uart_param_config(s_uart, &cfg);
//     uart_set_pin(s_uart, tx_gpio, rx_gpio, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

//     vTaskDelay(pdMS_TO_TICKS(800));
//     dfp_set_volume(26);
// }

// void dfp_set_volume(uint8_t vol_0_30)
// {
//     if (vol_0_30 > 30) vol_0_30 = 30;
//     dfp_send(0x06, vol_0_30);
// }

// void dfp_play_mp3(uint16_t num)
// {
//     dfp_send(0x12, num); // play /mp3/NNNN.mp3 :contentReference[oaicite:4]{index=4}
// }

// void dfp_stop(void)
// {
//     dfp_send(0x16, 0);   // stop :contentReference[oaicite:5]{index=5}
// }

// void dfp_loop_current(void)
// {
//     dfp_send(0x19, 0);   // single loop current :contentReference[oaicite:6]{index=6}
// }
#include "dfplayer_service.h"

#include "driver/uart.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"

static uart_port_t s_uart = UART_NUM_1;

/* ===== BUSY pin =====
 * DFPlayer BUSY thường:
 *   - LOW (0): đang phát
 *   - HIGH(1): idle
 */
static int s_busy_gpio = -1;
static SemaphoreHandle_t s_busy_sem = NULL;

static void IRAM_ATTR dfp_busy_isr(void *arg)
{
    BaseType_t hp = pdFALSE;
    if (s_busy_sem) {
        xSemaphoreGiveFromISR(s_busy_sem, &hp);
        if (hp) portYIELD_FROM_ISR();
    }
}

/* ===== UART send frame ===== */
static void dfp_send(uint8_t cmd, uint16_t param)
{
    uint8_t f[10] = {
        0x7E, 0xFF, 0x06, cmd, 0x00,
        (uint8_t)(param >> 8),
        (uint8_t)(param & 0xFF),
        0x00, 0x00,
        0xEF
    };

    // checksum = 0 - sum(bytes[1..6])
    uint16_t sum = 0;
    for (int i = 1; i <= 6; i++) sum += f[i];
    uint16_t cs = (uint16_t)(0 - sum);
    f[7] = (uint8_t)(cs >> 8);
    f[8] = (uint8_t)(cs & 0xFF);

    uart_write_bytes(s_uart, (const char *)f, 10);
}

/* ===== Public API ===== */

void dfplayer_service_init(int tx_gpio, int rx_gpio, int baud)
{
    uart_config_t cfg = {
        .baud_rate = baud,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE
    };

    uart_driver_install(s_uart, 1024, 0, 0, NULL, 0);
    uart_param_config(s_uart, &cfg);
    uart_set_pin(s_uart, tx_gpio, rx_gpio, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);

    vTaskDelay(pdMS_TO_TICKS(800));
    dfp_set_volume(26);
}

void dfplayer_set_busy_gpio(int busy_gpio)
{
    s_busy_gpio = busy_gpio;

    if (!s_busy_sem) {
        s_busy_sem = xSemaphoreCreateBinary();
    }

    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << busy_gpio),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,

        // POS EDGE: 0->1 (đang phát -> idle) = phát xong
        .intr_type = GPIO_INTR_POSEDGE,
    };
    gpio_config(&cfg);

    // ⚠️ Không gọi gpio_install_isr_service() ở đây
    // vì bạn đã gọi ở button_service_init() rồi.
    gpio_isr_handler_add((gpio_num_t)busy_gpio, dfp_busy_isr, NULL);
}

/* true nếu đang phát (BUSY low) */
bool dfplayer_is_playing(void)
{
    if (s_busy_gpio < 0) return false;
    return gpio_get_level((gpio_num_t)s_busy_gpio) == 0;
}

/* Chờ phát xong (BUSY lên 1), timeout để khỏi treo */
bool dfplayer_wait_finished(int timeout_ms)
{
    if (s_busy_gpio < 0 || !s_busy_sem) return false;

    // nếu đã idle sẵn thì coi như xong
    if (gpio_get_level((gpio_num_t)s_busy_gpio) == 1) return true;

    // clear semaphore cũ (nếu có)
    xSemaphoreTake(s_busy_sem, 0);

    TickType_t to = pdMS_TO_TICKS(timeout_ms);
    return xSemaphoreTake(s_busy_sem, to) == pdTRUE;
}

void dfp_set_volume(uint8_t vol_0_30)
{
    if (vol_0_30 > 30) vol_0_30 = 30;
    dfp_send(0x06, vol_0_30);
}

void dfp_play_mp3(uint16_t num)
{
    // /mp3/0001.mp3 => num=1
    dfp_send(0x12, num);
}

void dfp_stop(void)
{
    dfp_send(0x16, 0);
}

void dfp_loop_current(void)
{
    dfp_send(0x19, 0);
}
