/* ATA PIO driver (primary + secondary bus, 28-bit LBA) */
#include "drivers.h"
static AtaDisk disks[4]; static int ndisks;
static void delay400(uint16_t ctrl){ for(int i=0;i<4;i++) inb(ctrl); }
static bool wait_ready(uint16_t base, bool need_drq){
    for(int i=0;i<1000000;i++){
        uint8_t s=inb(base+7);
        if(s&0x01 || s&0x20) return false;      /* ERR / DF */
        if(!(s&0x80) && (!need_drq || (s&0x08))) return true;
    }
    return false;
}
static void identify(uint16_t base, uint16_t ctrl, int slave){
    outb(base+6,0xA0|(slave<<4)); delay400(ctrl);
    outb(base+2,0); outb(base+3,0); outb(base+4,0); outb(base+5,0); outb(base+7,0xEC);
    uint8_t s=inb(base+7); if(s==0||s==0xFF) return;
    for(int i=0;i<100000 && (inb(base+7)&0x80);i++);
    if(inb(base+4)||inb(base+5)) return;        /* ATAPI / SATA signature: skip */
    if(!wait_ready(base,true)) return;
    uint16_t id[256]; for(int i=0;i<256;i++) id[i]=inw(base);
    AtaDisk *d=&disks[ndisks++]; d->present=true; d->base=base; d->ctrl=ctrl; d->slave=slave;
    d->sectors=(uint32_t)id[60] | ((uint32_t)id[61]<<16);
    for(int i=0;i<20;i++){ d->model[i*2]=(char)(id[27+i]>>8); d->model[i*2+1]=(char)(id[27+i]&255); }
    d->model[40]=0; for(int i=39;i>=0&&d->model[i]==' ';i--) d->model[i]=0;
}
void ata_init(void){
    ndisks=0; identify(0x1F0,0x3F6,0); identify(0x1F0,0x3F6,1); identify(0x170,0x376,0); identify(0x170,0x376,1);
    kprintf("ata: %d disk(s)\n",ndisks);
}
int ata_count(void){ return ndisks; }
AtaDisk *ata_get(int i){ return (i>=0&&i<ndisks)?&disks[i]:0; }
static void setup(AtaDisk *d, uint32_t lba, uint8_t cnt, uint8_t cmd){
    outb(d->base+6,0xE0|(d->slave<<4)|((lba>>24)&0x0F)); delay400(d->ctrl);
    outb(d->base+2,cnt); outb(d->base+3,lba); outb(d->base+4,lba>>8); outb(d->base+5,lba>>16); outb(d->base+7,cmd);
}
bool ata_read(AtaDisk *d, uint32_t lba, uint32_t count, void *buf){
    uint16_t *p=buf;
    while(count){
        uint32_t n=count>128?128:count; setup(d,lba,(uint8_t)n,0x20);
        for(uint32_t s=0;s<n;s++){ if(!wait_ready(d->base,true)) return false; for(int i=0;i<256;i++) *p++=inw(d->base); }
        lba+=n; count-=n;
    }
    return true;
}
bool ata_write(AtaDisk *d, uint32_t lba, uint32_t count, const void *buf){
    const uint16_t *p=buf;
    while(count){
        uint32_t n=count>128?128:count; setup(d,lba,(uint8_t)n,0x30);
        for(uint32_t s=0;s<n;s++){ if(!wait_ready(d->base,true)) return false; for(int i=0;i<256;i++) outw(d->base,*p++); }
        outb(d->base+7,0xE7); if(!wait_ready(d->base,false)) return false;
        lba+=n; count-=n;
    }
    return true;
}
