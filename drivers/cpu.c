/* GDT, IDT, exception handlers, 8259 PIC, CPUID */
#include "drivers.h"

/* ---- GDT ---- */
static uint64_t gdt[3] = { 0, 0x00AF9A000000FFFFull, 0x00CF92000000FFFFull };
struct __attribute__((packed)) dtr { uint16_t limit; uint64_t base; };
void gdt_init(void){
    struct dtr d = { sizeof gdt-1, (uint64_t)gdt };
    __asm__ volatile(
        "lgdt %0\n"
        "pushq $0x08\n lea 1f(%%rip),%%rax\n pushq %%rax\n lretq\n1:\n"
        "mov $0x10,%%ax\n mov %%ax,%%ds\n mov %%ax,%%es\n mov %%ax,%%ss\n"
        "xor %%eax,%%eax\n mov %%ax,%%fs\n mov %%ax,%%gs\n"
        :: "m"(d) : "rax","memory");
}

/* ---- IDT ---- */
struct __attribute__((packed)) idt_entry { uint16_t lo, sel; uint8_t ist, attr; uint16_t mid; uint32_t hi, zero; };
static struct idt_entry idt[256];
struct iframe { uint64_t rip, cs, rflags, rsp, ss; };
static void idt_set(int n, void *fn){
    uint64_t a=(uint64_t)fn;
    idt[n]=(struct idt_entry){ (uint16_t)a, 0x08, 0, 0x8E, (uint16_t)(a>>16), (uint32_t)(a>>32), 0 };
}
static const char *exc_names[32] = { "Divide error","Debug","NMI","Breakpoint","Overflow","Bound range","Invalid opcode","Device not available",
    "Double fault","Coprocessor overrun","Invalid TSS","Segment not present","Stack fault","General protection fault","Page fault","Reserved",
    "x87 FPU error","Alignment check","Machine check","SIMD exception","Virtualization","Control protection","Reserved","Reserved",
    "Reserved","Reserved","Reserved","Reserved","Hypervisor injection","VMM communication","Security exception","Reserved" };
static void exception(int n, uint64_t err, struct iframe *f){
    uint64_t cr2=0; if(n==14) __asm__ volatile("mov %%cr2,%0":"=r"(cr2));
    panic("CPU exception %d: %s\nRIP=%p  error=%lx  CR2=%p", n, exc_names[n], (void*)f->rip, (unsigned long)err, (void*)cr2);
}
#define EXC_NE(n) __attribute__((interrupt)) static void exc##n(struct iframe *f){ exception(n,0,f); }
#define EXC_E(n)  __attribute__((interrupt)) static void exc##n(struct iframe *f, uint64_t e){ exception(n,e,f); }
EXC_NE(0) EXC_NE(1) EXC_NE(2) EXC_NE(3) EXC_NE(4) EXC_NE(5) EXC_NE(6) EXC_NE(7) EXC_E(8) EXC_NE(9) EXC_E(10) EXC_E(11) EXC_E(12) EXC_E(13) EXC_E(14) EXC_NE(15)
EXC_NE(16) EXC_E(17) EXC_NE(18) EXC_NE(19) EXC_NE(20) EXC_E(21) EXC_NE(22) EXC_NE(23) EXC_NE(24) EXC_NE(25) EXC_NE(26) EXC_NE(27) EXC_NE(28) EXC_E(29) EXC_E(30) EXC_NE(31)

/* ---- PIC + IRQ dispatch ---- */
static irq_fn irq_table[16];
void irq_register(int irq, irq_fn fn){ irq_table[irq]=fn; }
static void pic_eoi(int irq){ if(irq>=8) outb(0xA0,0x20); outb(0x20,0x20); }
static void irq_dispatch(int irq){
    if(irq_table[irq]) irq_table[irq]();
    pic_eoi(irq);
}
#define IRQ_H(n) __attribute__((interrupt)) static void irq##n(struct iframe *f){ (void)f; irq_dispatch(n); }
IRQ_H(0) IRQ_H(1) IRQ_H(2) IRQ_H(3) IRQ_H(4) IRQ_H(5) IRQ_H(6) IRQ_H(7) IRQ_H(8) IRQ_H(9) IRQ_H(10) IRQ_H(11) IRQ_H(12) IRQ_H(13) IRQ_H(14) IRQ_H(15)

void pic_init(void){
    outb(0x20,0x11); outb(0xA0,0x11); outb(0x21,32); outb(0xA1,40);
    outb(0x21,4); outb(0xA1,2); outb(0x21,1); outb(0xA1,1);
    outb(0x21,0xFB); outb(0xA1,0xFF);          /* everything masked except the cascade line */
}
void pic_unmask(int irq){
    uint16_t port = irq<8 ? 0x21 : 0xA1; uint8_t bit = irq<8 ? irq : irq-8;
    outb(port, inb(port) & ~(1<<bit));
}

void idt_init(void){
    void (*ex[32])(void) = {0};
#define E(n) ex[n]=(void(*)(void))exc##n;
    E(0)E(1)E(2)E(3)E(4)E(5)E(6)E(7)E(8)E(9)E(10)E(11)E(12)E(13)E(14)E(15)E(16)E(17)E(18)E(19)E(20)E(21)E(22)E(23)E(24)E(25)E(26)E(27)E(28)E(29)E(30)E(31)
#undef E
    for(int i=0;i<32;i++) idt_set(i,ex[i]);
    void (*irq[16])(void) = { (void*)irq0,(void*)irq1,(void*)irq2,(void*)irq3,(void*)irq4,(void*)irq5,(void*)irq6,(void*)irq7,
        (void*)irq8,(void*)irq9,(void*)irq10,(void*)irq11,(void*)irq12,(void*)irq13,(void*)irq14,(void*)irq15 };
    for(int i=0;i<16;i++) idt_set(32+i,irq[i]);
    struct dtr d = { sizeof idt-1, (uint64_t)idt };
    __asm__ volatile("lidt %0"::"m"(d));
}

/* ---- CPUID ---- */
void cpu_vendor(char out[13]){
    uint32_t a,b,c,d; __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0));
    memcpy(out,&b,4); memcpy(out+4,&d,4); memcpy(out+8,&c,4); out[12]=0;
}
void cpu_brand(char out[49]){
    uint32_t a,b,c,d; __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000000u));
    if(a<0x80000004u){ strlcpy_(out,"Unknown CPU",49); return; }
    for(uint32_t i=0;i<3;i++){
        __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000002u+i));
        memcpy(out+i*16,&a,4); memcpy(out+i*16+4,&b,4); memcpy(out+i*16+8,&c,4); memcpy(out+i*16+12,&d,4);
    }
    out[48]=0; char *p=out; while(*p==' ') p++; if(p!=out) memmove(out,p,strlen(p)+1);
}

/* enable SSE so fp-using files (desktop/ttf.c) can run; the rest of the kernel stays integer-only */
void cpu_enable_sse(void){
    uint64_t cr0, cr4;
    __asm__ volatile("mov %%cr0,%0":"=r"(cr0)); cr0&=~(1ull<<2); cr0|=(1ull<<1); __asm__ volatile("mov %0,%%cr0"::"r"(cr0));
    __asm__ volatile("mov %%cr4,%0":"=r"(cr4)); cr4|=(3ull<<9); __asm__ volatile("mov %0,%%cr4"::"r"(cr4));
}
