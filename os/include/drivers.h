/* Losa OS - driver interfaces (implemented in drivers/) */
#pragma once
#include "losa.h"

/* serial.c */
void serial_init(void); void serial_putc(char c);
/* cpu.c : GDT, IDT, exceptions, PIC */
void gdt_init(void); void idt_init(void); void pic_init(void); void cpu_enable_sse(void);
typedef void (*irq_fn)(void);
void irq_register(int irq, irq_fn fn); void pic_unmask(int irq);
void cpu_vendor(char out[13]); void cpu_brand(char out[49]);
/* timer.c : PIT @ 100 Hz */
#define TIMER_HZ 100
void timer_init(void); uint64_t timer_ticks(void);
/* video.c */
void video_init(void); void video_present(const uint32_t *backbuffer);
/* input: keyboard.c + mouse.c share one event queue (input.c) */
enum { EV_KEY = 1, EV_MOUSE = 2 };
enum { MOD_SHIFT = 1, MOD_CTRL = 2, MOD_ALT = 4 };
enum { KEY_UP = 0x100, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_HOME, KEY_END, KEY_DEL, KEY_PGUP, KEY_PGDN, KEY_PRTSC };
typedef struct { int type; int key, mods; int x, y, buttons; } InputEvent;
void input_init(void);                  /* keyboard + mouse */
bool input_pop(InputEvent *e);          /* interrupt-safe   */
bool input_pending(void);
void input_push(const InputEvent *e);
void input_mouse_bounds(int w, int h);
int  mouse_x(void); int mouse_y(void);
/* pci.c */
typedef struct { uint8_t bus, slot, func, cls, sub, prog; uint16_t vendor, device; } PciDev;
void pci_scan(void); int pci_count(void); const PciDev *pci_get(int i);
const char *pci_class_name(uint8_t cls, uint8_t sub);
/* ata.c */
typedef struct { bool present; uint16_t base, ctrl; int slave; uint64_t sectors; char model[41]; } AtaDisk;
void ata_init(void); int ata_count(void); AtaDisk *ata_get(int i);
bool ata_read(AtaDisk *d, uint32_t lba, uint32_t count, void *buf);
bool ata_write(AtaDisk *d, uint32_t lba, uint32_t count, const void *buf);
/* rtc.c */
typedef struct { int year, month, day, hour, min, sec; } DateTime;
void rtc_read(DateTime *dt);
/* power.c */
void power_off(void) __attribute__((noreturn)); void power_reboot(void) __attribute__((noreturn));
