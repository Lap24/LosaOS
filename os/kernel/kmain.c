/* Losa OS - kernel entry point */
#define LIMINE_API_REVISION 2
#include "limine.h"
#include "losa.h"
#include "drivers.h"
#include "fs.h"
#include "ui.h"

__attribute__((used, section(".limine_requests"))) static volatile LIMINE_BASE_REVISION(3);
__attribute__((used, section(".limine_requests"))) static volatile struct limine_framebuffer_request fb_req = { .id = LIMINE_FRAMEBUFFER_REQUEST, .revision = 0 };
__attribute__((used, section(".limine_requests"))) static volatile struct limine_hhdm_request hhdm_req = { .id = LIMINE_HHDM_REQUEST, .revision = 0 };
__attribute__((used, section(".limine_requests"))) static volatile struct limine_memmap_request mm_req = { .id = LIMINE_MEMMAP_REQUEST, .revision = 0 };
__attribute__((used, section(".limine_requests"))) static volatile struct limine_module_request mod_req = { .id = LIMINE_MODULE_REQUEST, .revision = 0 };
__attribute__((used, section(".limine_requests"))) static volatile struct limine_executable_file_request exe_req = { .id = LIMINE_EXECUTABLE_FILE_REQUEST, .revision = 0 };
__attribute__((used, section(".limine_requests"))) static volatile struct limine_rsdp_request rsdp_req = { .id = LIMINE_RSDP_REQUEST, .revision = 0 };
__attribute__((used, section(".limine_requests_start"))) static volatile LIMINE_REQUESTS_START_MARKER;
__attribute__((used, section(".limine_requests_end"))) static volatile LIMINE_REQUESTS_END_MARKER;

BootInfo g_boot;

static void __attribute__((noreturn)) halt_forever(void){ for(;;) __asm__ volatile("cli; hlt"); }

void panic(const char *fmt, ...){
    char msg[200]; va_list ap; va_start(ap,fmt); kvsnprintf(msg,sizeof msg,fmt,ap); va_end(ap);
    kprintf("\n*** KERNEL PANIC: %s\n", msg);
    gfx_panic(msg);
    halt_forever();
}

void kmain(void){
    serial_init();
    kprintf("%s %s (%s) booting\n", LOSA_NAME, LOSA_VERSION, LOSA_CODENAME);
    if(!LIMINE_BASE_REVISION_SUPPORTED || !hhdm_req.response || !mm_req.response) halt_forever();
    g_boot.hhdm = hhdm_req.response->offset;

    /* framebuffer */
    if(!fb_req.response || !fb_req.response->framebuffer_count) halt_forever();
    struct limine_framebuffer *fb = fb_req.response->framebuffers[0];
    g_boot.fb=fb->address; g_boot.fb_w=(uint32_t)fb->width; g_boot.fb_h=(uint32_t)fb->height; g_boot.fb_pitch=(uint32_t)fb->pitch;
    g_boot.fb_bpp=(uint8_t)fb->bpp; g_boot.rshift=fb->red_mask_shift; g_boot.gshift=fb->green_mask_shift; g_boot.bshift=fb->blue_mask_shift;

    /* heap: biggest usable region above 1 MiB (capped at 192 MiB) */
    struct limine_memmap_entry *best=0;
    for(uint64_t i=0;i<mm_req.response->entry_count;i++){
        struct limine_memmap_entry *e=mm_req.response->entries[i];
        if(e->type==LIMINE_MEMMAP_USABLE){ g_boot.mem_usable+=e->length; if(e->base>=0x100000 && (!best||e->length>best->length)) best=e; }
    }
    if(!best) halt_forever();
    uint64_t hs = best->length > (192ull<<20) ? (192ull<<20) : best->length;
    heap_init((void*)(best->base+g_boot.hhdm), hs);

    /* command line + initrd + ACPI */
    if(exe_req.response && exe_req.response->executable_file && exe_req.response->executable_file->cmdline)
        strlcpy_(g_boot.cmdline, exe_req.response->executable_file->cmdline, sizeof g_boot.cmdline);
    if(mod_req.response && mod_req.response->module_count){
        g_boot.initrd=mod_req.response->modules[0]->address; g_boot.initrd_size=mod_req.response->modules[0]->size;
    }
    if(rsdp_req.response && rsdp_req.response->address){
        uint64_t a=(uint64_t)rsdp_req.response->address; g_boot.rsdp = a < g_boot.hhdm ? a+g_boot.hhdm : a;
    }

    /* CPU + interrupts + devices */
    gdt_init(); cpu_enable_sse(); idt_init(); pic_init(); timer_init();
    video_init(); input_init(); pci_scan(); ata_init();
    sti();
    kprintf("heap %lu MiB, usable RAM %lu MiB, fb %ux%u\n",(unsigned long)(heap_total()>>20),(unsigned long)(g_boot.mem_usable>>20),g_boot.fb_w,g_boot.fb_h);

    if(g_boot.initrd) fs_load_tar(g_boot.initrd,g_boot.initrd_size);
    kprintf("ramfs: %lu files\n",(unsigned long)fs_total_files());

    ttf_init(); gfx_init();
    bool install = false;
    for(const char *c=g_boot.cmdline;*c;c++) if(!strncmp(c,"mode=install",12)) install=true;
    desktop_run(install);
}
