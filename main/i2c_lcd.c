#include "i2c_lcd.h"

#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define I2C_PORT I2C_NUM_0
#define SDA_PIN  18
#define SCL_PIN  19
#define I2C_FREQ 100000

#define LCD_ADDR 0x27

// Mapping A – đã xác nhận phần cứng bạn dùng mapping này
// P0=RS P1=RW P2=EN P3=BL P4=D4 P5=D5 P6=D6 P7=D7
#define RS 0x01
#define RW 0x00          // ép RW = 0 (write only)
#define EN 0x04
#define BL 0x08
#define D4 0x10
#define D5 0x20
#define D6 0x40
#define D7 0x80

static uint8_t backlight = BL;

static void i2c_init_bus(void)
{
    i2c_config_t cfg = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = SDA_PIN,
        .scl_io_num = SCL_PIN,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = I2C_FREQ
    };
    i2c_param_config(I2C_PORT, &cfg);
    i2c_driver_install(I2C_PORT, cfg.mode, 0, 0, 0);
}

static void i2c_write(uint8_t data)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (LCD_ADDR << 1), true);
    i2c_master_write_byte(cmd, data | backlight, true);
    i2c_master_stop(cmd);
    i2c_master_cmd_begin(I2C_PORT, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
}

static void pulse(uint8_t data)
{
    i2c_write(data | EN);
    vTaskDelay(pdMS_TO_TICKS(1));
    i2c_write(data & ~EN);
    vTaskDelay(pdMS_TO_TICKS(1));
}

static void write4(uint8_t nibble, uint8_t mode)
{
    uint8_t data = 0;
    if (mode) data |= RS;

    if (nibble & 0x01) data |= D4;
    if (nibble & 0x02) data |= D5;
    if (nibble & 0x04) data |= D6;
    if (nibble & 0x08) data |= D7;

    pulse(data);
}

static void send(uint8_t val, uint8_t mode)
{
    write4(val >> 4, mode);
    write4(val & 0x0F, mode);
}

static void cmd(uint8_t c)
{
    send(c, 0);
    vTaskDelay(pdMS_TO_TICKS(2));
}

static void data(uint8_t d)
{
    send(d, 1);
}

void lcd_init(void)
{
    i2c_init_bus();
    vTaskDelay(pdMS_TO_TICKS(100));   // LCD power up

    // reset sequence (datasheet)
    write4(0x03, 0);
    vTaskDelay(pdMS_TO_TICKS(5));
    write4(0x03, 0);
    vTaskDelay(pdMS_TO_TICKS(5));
    write4(0x03, 0);
    vTaskDelay(pdMS_TO_TICKS(5));
    write4(0x02, 0);                  // 4-bit mode
    vTaskDelay(pdMS_TO_TICKS(5));

    cmd(0x28); // 4-bit, 2-line
    cmd(0x08); // display off
    cmd(0x01); // clear
    vTaskDelay(pdMS_TO_TICKS(5));
    cmd(0x06); // entry mode
    cmd(0x0C); // display on
}

void lcd_clear(void)
{
    cmd(0x01);
}

void lcd_gotoxy(uint8_t col, uint8_t row)
{
    static const uint8_t row_addr[] = {0x00, 0x40, 0x14, 0x54};
    cmd(0x80 | (row_addr[row] + col));
}

void lcd_puts(const char *s)
{
    while (*s) data(*s++);
}
