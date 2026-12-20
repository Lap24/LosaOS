/* 8253/8254 PIT, 100 Hz system tick */
#include "drivers.h"
static volatile uint64_t ticks;
static void on_tick(void){ ticks++; }
void timer_init(void){
    uint32_t div=1193182/TIMER_HZ;
    outb(0x43,0x36); outb(0x40,div&0xFF); outb(0x40,div>>8);
    irq_register(0,on_tick); pic_unmask(0);
}
uint64_t timer_ticks(void){ return ticks; }
