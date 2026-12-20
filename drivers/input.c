/* Shared input event queue + PS/2 controller IRQ routing */
#include "ps2.h"
#define QN 256
static InputEvent q[QN]; static volatile int qh, qt;
void input_push(const InputEvent *e){ int n=(qt+1)%QN; if(n==qh) return; q[qt]=*e; qt=n; }
bool input_pop(InputEvent *e){
    cli(); bool ok = qh!=qt; if(ok){ *e=q[qh]; qh=(qh+1)%QN; } sti(); return ok;
}
void kbc_wait_write(void){ for(int i=0;i<100000 && (inb(0x64)&2);i++); }
bool kbc_wait_read(void){ for(int i=0;i<100000;i++) if(inb(0x64)&1) return true; return false; }
static void ps2_irq(void){
    for(int guard=0;guard<16;guard++){
        uint8_t st=inb(0x64); if(!(st&1)) break;
        uint8_t b=inb(0x60);
        if(st&0x20) mouse_byte(b); else kbd_byte(b);
    }
}
void input_init(void){
    while(inb(0x64)&1) inb(0x60);              /* flush */
    kbd_init(); mouse_init();
    irq_register(1,ps2_irq); irq_register(12,ps2_irq);
    pic_unmask(1); pic_unmask(12);
}
bool input_pending(void){ return qh!=qt; }
