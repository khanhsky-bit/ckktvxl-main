
#include "lcd_service.h"

#include <stdio.h>
#include <string.h>

#include "i2c_lcd.h"
#include "alarm_service.h"
#include "servo_service.h"

static char last_line2[21] = "";
static char last_line3[21] = "";

static void write_line_if_changed(uint8_t row, const char *text, char *cache)
{
    if (strcmp(text, cache) == 0) return;

    lcd_gotoxy(0, row);
    lcd_puts("                    ");  // clear 20 chars
    lcd_gotoxy(0, row);
    lcd_puts(text);

    strncpy(cache, text, 20);
    cache[20] = 0;
}

static const char *status_from_servo(servo_id_t s)
{
    switch (s) {
        case SERVO_A: return "Den gio: Ngan A";
        case SERVO_B: return "Den gio: Ngan B";
        case SERVO_C: return "Den gio: Ngan C";
        default:      return "Chua den gio";
    }
}

void lcd_service_init(void)
{
    lcd_init();
    lcd_clear();

    lcd_gotoxy(0, 0);
    lcd_puts("Hop Thuoc");

    // clear other rows
    lcd_gotoxy(0, 1); lcd_puts("                    ");
    lcd_gotoxy(0, 2); lcd_puts("                    ");
    lcd_gotoxy(0, 3); lcd_puts("                    ");

    strcpy(last_line2, "");
    strcpy(last_line3, "");
}

void lcd_service_update(const struct tm *now)
{
    char line2[21];
    char line3[21];

    // Line 2: real time
    snprintf(line2, sizeof(line2), "%02d:%02d:%02d",
             now->tm_hour, now->tm_min, now->tm_sec);

    // Line 3: status (3 phút sẽ tự về "Chua den gio" vì alarm tắt)
    servo_id_t s;
    if (alarm_is_active(&s)) {
        snprintf(line3, sizeof(line3), "%s", status_from_servo(s));
    } else {
        snprintf(line3, sizeof(line3), "Chua den gio");
    }

    write_line_if_changed(1, line2, last_line2);
    write_line_if_changed(2, line3, last_line3);
}
