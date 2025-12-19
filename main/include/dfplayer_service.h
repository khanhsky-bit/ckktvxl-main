// #pragma once
// #include <stdint.h>

// void dfplayer_service_init(int tx_gpio, int rx_gpio, int baud);
// void dfp_set_volume(uint8_t vol_0_30);

// void dfp_play_mp3(uint16_t num);     // /mp3/0001.mp3 => num=1
// void dfp_stop(void);
// void dfp_loop_current(void);         // loop bài đang phát
#pragma once
#include <stdint.h>
#include <stdbool.h>

void dfplayer_service_init(int tx_gpio, int rx_gpio, int baud);

void dfplayer_set_busy_gpio(int busy_gpio);
bool dfplayer_is_playing(void);
bool dfplayer_wait_finished(int timeout_ms);

void dfp_set_volume(uint8_t vol_0_30);
void dfp_play_mp3(uint16_t num);
void dfp_stop(void);
void dfp_loop_current(void);
