#pragma once
#include "drivers.h"
void kbc_wait_write(void); bool kbc_wait_read(void);
void kbd_init(void); void kbd_byte(uint8_t b);
void mouse_init(void); void mouse_byte(uint8_t b);
