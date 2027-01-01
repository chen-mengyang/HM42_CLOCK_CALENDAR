#pragma once
#include <stdint.h>
#include <stdbool.h>
void screen_boot(void);
void screen_set(unsigned days, unsigned h, unsigned m);
void screen_minute(void);
void sync_advertise(void);
extern volatile uint32_t diag[16];
