/* Losa OS - tiny libc, printf, kernel log */
#include "losa.h"
#include "drivers.h"

void *memcpy(void *d, const void *s, size_t n){ void *r=d; __asm__ volatile("rep movsb":"+D"(d),"+S"(s),"+c"(n)::"memory"); return r; }
void *memset(void *d, int c, size_t n){ void *r=d; __asm__ volatile("rep stosb":"+D"(d),"+c"(n):"a"(c):"memory"); return r; }
void *memmove(void *d, const void *s, size_t n){
    uint8_t *dd=d; const uint8_t *ss=s;
    if(dd==ss||!n) return d;
    if(dd<ss) return memcpy(d,s,n);
    while(n--) dd[n]=ss[n];
    return d;
}
int memcmp(const void *a, const void *b, size_t n){ const uint8_t *x=a,*y=b; for(size_t i=0;i<n;i++) if(x[i]!=y[i]) return x[i]-y[i]; return 0; }
size_t strlen(const char *s){ size_t n=0; while(s[n]) n++; return n; }
int strcmp(const char *a, const char *b){ while(*a&&*a==*b){a++;b++;} return (uint8_t)*a-(uint8_t)*b; }
int strncmp(const char *a, const char *b, size_t n){ while(n&&*a&&*a==*b){a++;b++;n--;} return n?(uint8_t)*a-(uint8_t)*b:0; }
char *strchr(const char *s, int c){ for(;;s++){ if(*s==(char)c) return (char*)s; if(!*s) return 0; } }
char *strncpy(char *d, const char *s, size_t n){ size_t i=0; for(;i<n&&s[i];i++) d[i]=s[i]; for(;i<n;i++) d[i]=0; return d; }
void strlcpy_(char *d, const char *s, size_t n){ if(!n) return; size_t i=0; for(;i+1<n&&s[i];i++) d[i]=s[i]; d[i]=0; }
int katoi(const char *s){ int sign=1,v=0; while(*s==' ') s++; if(*s=='-'){sign=-1;s++;} while(*s>='0'&&*s<='9') v=v*10+(*s++-'0'); return v*sign; }
static uint32_t rng=0x1badf00d;
uint32_t krand(void){ rng^=rng<<13; rng^=rng>>17; rng^=rng<<5; rng^=(uint32_t)timer_ticks(); return rng; }

int kvsnprintf(char *buf, size_t sz, const char *fmt, va_list ap){
    size_t n=0;
#define PUT(c) do{ if(n+1<sz) buf[n]=(c); n++; }while(0)
    for(;*fmt;fmt++){
        if(*fmt!='%'){ PUT(*fmt); continue; }
        fmt++;
        int zero=0,left=0,width=0,lng=0;
        for(;;fmt++){ if(*fmt=='0') zero=1; else if(*fmt=='-') left=1; else break; }
        while(*fmt>='0'&&*fmt<='9') width=width*10+(*fmt++-'0');
        while(*fmt=='l'||*fmt=='z') { lng=1; fmt++; }
        char tmp[24]; const char *s=tmp; int len=0;
        switch(*fmt){
        case 'd': case 'i': {
            long long v = lng? va_arg(ap,long long) : va_arg(ap,int);
            unsigned long long u = v<0 ? -(unsigned long long)v : (unsigned long long)v;
            char r[24]; int k=0; do{ r[k++]='0'+u%10; u/=10; }while(u);
            if(v<0) tmp[len++]='-';
            while(k) tmp[len++]=r[--k];
            break; }
        case 'u': case 'x': case 'X': case 'p': {
            unsigned long long u;
            if(*fmt=='p'){ u=(unsigned long long)va_arg(ap,void*); lng=1; }
            else u = lng? va_arg(ap,unsigned long long) : va_arg(ap,unsigned);
            unsigned base = *fmt=='u'?10:16; const char *dg = *fmt=='X'?"0123456789ABCDEF":"0123456789abcdef";
            char r[24]; int k=0; do{ r[k++]=dg[u%base]; u/=base; }while(u);
            if(*fmt=='p'){ tmp[len++]='0'; tmp[len++]='x'; }
            while(k) tmp[len++]=r[--k];
            break; }
        case 'c': tmp[0]=(char)va_arg(ap,int); len=1; break;
        case 's': s=va_arg(ap,const char*); if(!s) s="(null)"; len=(int)strlen(s); break;
        case '%': tmp[0]='%'; len=1; break;
        default: tmp[0]='%'; tmp[1]=*fmt; len=2; break;
        }
        int pad = width>len ? width-len : 0;
        if(!left) while(pad--) PUT(zero&&*fmt!='s' ? '0' : ' ');
        for(int i=0;i<len;i++) PUT(s[i]);
        if(left) while(pad-- > 0) PUT(' ');
    }
    if(sz) buf[n<sz?n:sz-1]=0;
    return (int)n;
#undef PUT
}
int ksnprintf(char *buf, size_t sz, const char *fmt, ...){ va_list ap; va_start(ap,fmt); int r=kvsnprintf(buf,sz,fmt,ap); va_end(ap); return r; }

#define LOGSZ 8192
static char klog[LOGSZ]; static size_t klog_len;
const char *klog_buffer(void){ return klog; }
void kprintf(const char *fmt, ...){
    char line[256]; va_list ap; va_start(ap,fmt); kvsnprintf(line,sizeof line,fmt,ap); va_end(ap);
    for(char *p=line;*p;p++){
        serial_putc(*p);
        if(klog_len+1>=LOGSZ){ memmove(klog,klog+LOGSZ/2,LOGSZ/2); klog_len=LOGSZ/2; }
        klog[klog_len++]=*p; klog[klog_len]=0;
    }
}
