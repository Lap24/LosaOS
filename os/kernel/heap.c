/* Losa OS - first-fit heap with block splitting and coalescing */
#include "losa.h"

typedef struct Blk { size_t size; size_t free; struct Blk *next; size_t pad; } Blk;  /* 32 bytes */
static Blk *head; static size_t total, used;

void heap_init(void *base, size_t size){
    head=(Blk*)(((uintptr_t)base+15)&~15ull);
    size-=(uintptr_t)head-(uintptr_t)base;
    head->size=size-sizeof(Blk); head->free=1; head->next=0; total=size; used=0;
}
void *kmalloc(size_t n){
    n=(n+15)&~15ull; if(!n) n=16;
    for(Blk *b=head;b;b=b->next){
        if(!b->free||b->size<n) continue;
        if(b->size>=n+sizeof(Blk)+16){
            Blk *r=(Blk*)((uint8_t*)(b+1)+n);
            r->size=b->size-n-sizeof(Blk); r->free=1; r->next=b->next;
            b->size=n; b->next=r;
        }
        b->free=0; used+=b->size; return b+1;
    }
    return 0;
}
void *kzalloc(size_t n){ void *p=kmalloc(n); if(p) memset(p,0,n); return p; }
void kfree(void *p){
    if(!p) return;
    Blk *b=(Blk*)p-1; b->free=1; used-=b->size;
    for(Blk *c=head;c;c=c->next)
        while(c->free && c->next && c->next->free && (uint8_t*)(c+1)+c->size==(uint8_t*)c->next){
            c->size+=sizeof(Blk)+c->next->size; c->next=c->next->next;
        }
}
size_t heap_total(void){ return total; }
size_t heap_used(void){ return used; }
