/* PS/2 mouse (3-byte packets) */
#include "ps2.h"
static int mx, my, mw=1024, mh=768, buttons, idx; static uint8_t pk[3];
int mouse_x(void){ return mx; } int mouse_y(void){ return my; }
void input_mouse_bounds(int w, int h){ mw=w; mh=h; mx=w/2; my=h/2; }
static bool mwrite(uint8_t v){
    kbc_wait_write(); outb(0x64,0xD4); kbc_wait_write(); outb(0x60,v);
    if(!kbc_wait_read()) return false; return inb(0x60)==0xFA;
}
void mouse_init(void){
    kbc_wait_write(); outb(0x64,0xA8);
    kbc_wait_write(); outb(0x64,0x20); kbc_wait_read(); uint8_t st=inb(0x60);
    st|=2; st&=~0x20;
    kbc_wait_write(); outb(0x64,0x60); kbc_wait_write(); outb(0x60,st);
    bool a=mwrite(0xF6), b=mwrite(0xF4);
    kprintf("mouse: %s\n",(a&&b)?"ready":"not responding");
    mx=mw/2; my=mh/2; idx=0;
}
void mouse_byte(uint8_t b){
    if(idx==0 && !(b&8)) return;                 /* resync */
    pk[idx++]=b; if(idx<3) return; idx=0;
    if(pk[0]&0xC0) return;                       /* overflow */
    int dx=(int)pk[1]-((pk[0]<<4)&0x100), dy=(int)pk[2]-((pk[0]<<3)&0x100);
    mx+=dx; my-=dy; if(mx<0)mx=0; if(my<0)my=0; if(mx>=mw)mx=mw-1; if(my>=mh)my=mh-1;
    buttons=pk[0]&7;
    InputEvent e={ .type=EV_MOUSE, .x=mx, .y=my, .buttons=buttons }; input_push(&e);
}
