#include "keyboard.h"
#include "io.h"
#include "idt.h"

char last_key = 0;

// Basic US QWERTY Scancode map (Press only)
const char kbd_us[128] = {
    0,  27, '1','2','3','4','5','6','7','8','9','0','-','=','\b',
  '\t', 'q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0,  'a','s','d','f','g','h','j','k','l',';','\'','`',
    0, '\\','z','x','c','v','b','n','m',',','.','/', 0,
    '*', 0, ' ', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, '-'
};

__attribute__((interrupt)) static void keyboard_handler(struct interrupt_frame *frame) {
    (void)frame; // Unused
    uint8_t scancode = inb(0x60);
    
    // If it is a key press (top bit not set)
    if (!(scancode & 0x80)) {
        if (scancode < 128) {
            last_key = kbd_us[scancode];
        }
    }
    
    // End of Interrupt to Master PIC
    outb(0x20, 0x20);
}

void keyboard_init(void) {
    set_idt_gate(33, (uint32_t)keyboard_handler); // IRQ 1 -> INT 33
}
