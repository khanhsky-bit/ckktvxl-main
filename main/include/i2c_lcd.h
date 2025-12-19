#pragma once
#include <stdint.h>

void lcd_init(void);
void lcd_clear(void);
void lcd_gotoxy(uint8_t col, uint8_t row);
void lcd_puts(const char *s);
