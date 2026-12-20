/* Losa OS - core kernel header */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdarg.h>

#define LOSA_NAME     "Losa OS"
#define LOSA_VERSION  "26.12.20"
#define LOSA_CODENAME "Dawn"

/* ---- boot information gathered from the bootloader ---- */
typedef struct {
    uint64_t hhdm;                 /* physical -> virtual offset            */
    uint32_t *fb;                  /* hardware framebuffer (virtual)        */
    uint32_t fb_w, fb_h, fb_pitch; /* pixels / pixels / bytes               */
    uint8_t  fb_bpp, rshift, gshift, bshift;
    char     cmdline[160];
    uint64_t mem_usable;           /* bytes of usable RAM                   */
    uint64_t rsdp;                 /* ACPI RSDP (virtual) or 0              */
    void    *initrd; size_t initrd_size;
} BootInfo;
extern BootInfo g_boot;

/* ---- libc-ish helpers (os/kernel/lib.c) ---- */
void  *memcpy(void *d, const void *s, size_t n);
void  *memmove(void *d, const void *s, size_t n);
void  *memset(void *d, int c, size_t n);
int    memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int    strcmp(const char *a, const char *b);
int    strncmp(const char *a, const char *b, size_t n);
char  *strchr(const char *s, int c);
char  *strncpy(char *d, const char *s, size_t n);
void   strlcpy_(char *d, const char *s, size_t n);
int    ksnprintf(char *buf, size_t sz, const char *fmt, ...);
int    kvsnprintf(char *buf, size_t sz, const char *fmt, va_list ap);
void   kprintf(const char *fmt, ...);            /* serial + dmesg log */
const char *klog_buffer(void);
int    katoi(const char *s);
uint32_t krand(void);

/* ---- heap (os/kernel/heap.c) ---- */
void   heap_init(void *base, size_t size);
void  *kmalloc(size_t n);
void  *kzalloc(size_t n);
void   kfree(void *p);
size_t heap_total(void);
size_t heap_used(void);

/* ---- port I/O ---- */
static inline void outb(uint16_t p, uint8_t v){ __asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p)); }
static inline void outw(uint16_t p, uint16_t v){ __asm__ volatile("outw %0,%1"::"a"(v),"Nd"(p)); }
static inline void outl(uint16_t p, uint32_t v){ __asm__ volatile("outl %0,%1"::"a"(v),"Nd"(p)); }
static inline uint8_t  inb(uint16_t p){ uint8_t v; __asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p)); return v; }
static inline uint16_t inw(uint16_t p){ uint16_t v; __asm__ volatile("inw %1,%0":"=a"(v):"Nd"(p)); return v; }
static inline uint32_t inl(uint16_t p){ uint32_t v; __asm__ volatile("inl %1,%0":"=a"(v):"Nd"(p)); return v; }
static inline void cli(void){ __asm__ volatile("cli"); }
static inline void sti(void){ __asm__ volatile("sti"); }

void panic(const char *fmt, ...) __attribute__((noreturn));
