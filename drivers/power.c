/* Reboot and power-off (ACPI S5 via FADT/DSDT, with hypervisor fallbacks) */
#include "drivers.h"
static uint32_t rd32(const uint8_t *p){ uint32_t v; memcpy(&v,p,4); return v; }
static const uint8_t *phys(uint32_t a){ return (const uint8_t*)((uint64_t)a+g_boot.hhdm); }

static bool acpi_poweroff(void){
    if(!g_boot.rsdp) return false;
    const uint8_t *rsdp=(const uint8_t*)g_boot.rsdp;
    const uint8_t *rsdt=phys(rd32(rsdp+16));
    if(memcmp(rsdt,"RSDT",4)) return false;
    uint32_t n=(rd32(rsdt+4)-36)/4;
    for(uint32_t i=0;i<n;i++){
        const uint8_t *t=phys(rd32(rsdt+36+i*4));
        if(memcmp(t,"FACP",4)) continue;
        uint32_t smi=rd32(t+48); uint8_t en=t[52]; uint16_t pm1a=(uint16_t)rd32(t+64), pm1b=(uint16_t)rd32(t+68);
        const uint8_t *dsdt=phys(rd32(t+40));
        if(memcmp(dsdt,"DSDT",4)) return false;
        uint32_t len=rd32(dsdt+4);
        for(uint32_t k=36;k+8<len;k++){
            if(memcmp(dsdt+k,"_S5_",4)) continue;
            const uint8_t *s=dsdt+k+4; if(*s!=0x12) continue;
            s++; s+=((*s&0xC0)>>6)+1; s++;              /* PkgLength, NumElements */
            if(*s==0x0A) s++; uint16_t a=(uint16_t)(*s<<10); s++;
            if(*s==0x0A) s++; uint16_t b=(uint16_t)(*s<<10);
            if(smi && en && !(inw(pm1a)&1)){ outb((uint16_t)smi,en); for(int w=0;w<3000000 && !(inw(pm1a)&1);w++); }
            outw(pm1a,a|(1<<13)); if(pm1b) outw(pm1b,b|(1<<13));
            return true;
        }
    }
    return false;
}
void power_off(void){
    cli(); acpi_poweroff();
    outw(0x604,0x2000); outw(0xB004,0x2000); outw(0x4004,0x3400);   /* QEMU, Bochs, VirtualBox */
    for(;;) __asm__ volatile("hlt");
}
void power_reboot(void){
    cli();
    for(int i=0;i<100000 && (inb(0x64)&2);i++);
    outb(0x64,0xFE);
    struct { uint16_t l; uint64_t b; } __attribute__((packed)) z={0,0};
    __asm__ volatile("lidt %0; int3"::"m"(z));
    for(;;) __asm__ volatile("hlt");
}
