#ifndef IDT_H
#define IDT_H
#include <stdint.h>

struct interrupt_frame {
    uint32_t eip, cs, eflags;
};

void idt_init(void);
void set_idt_gate(int n, uint32_t handler);
#endif
