#include "idt.h"
#include "io.h"

struct idt_entry {
    uint16_t base_low;
    uint16_t sel;
    uint8_t always0;
    uint8_t flags;
    uint16_t base_high;
} __attribute__((packed));

struct idt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

struct idt_entry idt[256];
struct idt_ptr idtp;

void set_idt_gate(int n, uint32_t handler) {
    idt[n].base_low  = handler & 0xFFFF;
    idt[n].sel       = 0x08;
    idt[n].always0   = 0;
    idt[n].flags     = 0x8E;
    idt[n].base_high = (handler >> 16) & 0xFFFF;
}

static void pic_init(void) {
    outb(0x20,0x11); io_wait(); outb(0xA0,0x11); io_wait();
    outb(0x21,0x20); io_wait(); outb(0xA1,0x28); io_wait();
    outb(0x21,0x04); io_wait(); outb(0xA1,0x02); io_wait();
    outb(0x21,0x01); io_wait(); outb(0xA1,0x01); io_wait();
    outb(0x21,0xF9); // unmask only IRQ1(kbd) + IRQ2(cascade)
    outb(0xA1,0xEF); // unmask only IRQ12(mouse)
}

struct interrupt_frame;
__attribute__((interrupt)) static void dummy_handler(struct interrupt_frame *f) {
    (void)f; outb(0xA0,0x20); outb(0x20,0x20);
}

void idt_init() {
    idtp.limit = sizeof(idt)-1;
    idtp.base  = (uint32_t)&idt;
    for(int i=0;i<256;i++) set_idt_gate(i,(uint32_t)dummy_handler);
    pic_init();
    asm volatile("lidt %0"::"m"(idtp));
}
