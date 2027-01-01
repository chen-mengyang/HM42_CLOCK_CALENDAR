#pragma once
#include <stdint.h>
#include <stdbool.h>
void screen_boot(void);
bool screen_set(unsigned days,const uint8_t *stamp);
bool screen_receive(const uint8_t *p,unsigned n,bool start);
void screen_abort(void);
void screen_minute(void);
void sync_advertise(void);
extern volatile uint32_t diag[16];
