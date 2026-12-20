/* CMOS real-time clock */
#include "drivers.h"
static uint8_t cmos(uint8_t r){ outb(0x70,r); return inb(0x71); }
void rtc_read(DateTime *dt){
    while(cmos(0x0A)&0x80);
    int s=cmos(0),m=cmos(2),h=cmos(4),d=cmos(7),mo=cmos(8),y=cmos(9); uint8_t b=cmos(0x0B);
    if(!(b&4)){
#define BCD(x) (((x)&15)+((x)>>4)*10)
        s=BCD(s); m=BCD(m); h=BCD(h&0x7F)|(h&0x80); d=BCD(d); mo=BCD(mo); y=BCD(y);
    }
    if(!(b&2) && (h&0x80)) h=((h&0x7F)+12)%24;
    dt->sec=s; dt->min=m; dt->hour=h; dt->day=d; dt->month=mo; dt->year=2000+y;
}
