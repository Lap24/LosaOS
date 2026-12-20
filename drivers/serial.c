/* COM1 debug console (115200 8N1) */
#include "drivers.h"
#define COM1 0x3F8
void serial_init(void){
    outb(COM1+1,0); outb(COM1+3,0x80); outb(COM1+0,1); outb(COM1+1,0);
    outb(COM1+3,0x03); outb(COM1+2,0xC7); outb(COM1+4,0x0B);
}
void serial_putc(char c){
    for(int i=0;i<100000 && !(inb(COM1+5)&0x20);i++);
    if(c=='\n') outb(COM1,'\r');
    outb(COM1,(uint8_t)c);
}
