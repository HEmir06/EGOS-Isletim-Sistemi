#include "mouse.h"
#include "io.h"
#include "idt.h"

int mouse_x = 512;
int mouse_y = 384;
int mouse_clicks = 0;

static uint8_t mouse_cycle = 0;
static int8_t mouse_byte[3];

static void mouse_wait(uint8_t a_type) {
    uint32_t timeout = 100000;
    if(a_type == 0) {
        while(timeout--) {
            if((inb(0x64) & 1) == 1) return;
        }
    } else {
        while(timeout--) {
            if((inb(0x64) & 2) == 0) return;
        }
    }
}

static void mouse_write(uint8_t a_write) {
    mouse_wait(1);
    outb(0x64, 0xD4);
    mouse_wait(1);
    outb(0x60, a_write);
}

static uint8_t mouse_read(void) {
    mouse_wait(0);
    return inb(0x60);
}

__attribute__((interrupt)) static void mouse_handler(struct interrupt_frame *frame) {
    (void)frame;
    uint8_t status = inb(0x64);
    if (!(status & 0x20)) { // Verify it's from the mouse
        // EOI to both PICs
        outb(0xA0, 0x20);
        outb(0x20, 0x20);
        return;
    }
    
    int8_t mouse_in = inb(0x60);
    switch(mouse_cycle) {
        case 0:
            mouse_byte[0] = mouse_in;
            if(mouse_in & 0x08) mouse_cycle++; // bit 3 must be 1
            break;
        case 1:
            mouse_byte[1] = mouse_in;
            mouse_cycle++;
            break;
        case 2:
            mouse_byte[2] = mouse_in;
            mouse_x += mouse_byte[1];
            mouse_y -= mouse_byte[2]; // Y axis is inverted
            
            // Limit bounds (assuming 1024x768 framebuffer for now)
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_x > 1024) mouse_x = 1024;
            if (mouse_y > 768) mouse_y = 768;
            
            // Check left click (bit 0 of byte 0)
            if (mouse_byte[0] & 0x01) {
                mouse_clicks++;
            }
            
            mouse_cycle = 0;
            break;
    }
    
    // End of Interrupt to Slave and Master PIC
    outb(0xA0, 0x20);
    outb(0x20, 0x20);
}

void mouse_init() {
    uint8_t status;
    
    mouse_wait(1);
    outb(0x64, 0xA8); // Enable auxiliary PS/2 device
    
    // Enable interrupts
    mouse_wait(1);
    outb(0x64, 0x20);
    mouse_wait(0);
    status = (inb(0x60) | 2);
    mouse_wait(1);
    outb(0x64, 0x60);
    mouse_wait(1);
    outb(0x60, status);
    
    // Set mouse to use default settings
    mouse_write(0xF6);
    mouse_read();
    
    // Enable packet streaming
    mouse_write(0xF4);
    mouse_read();

    set_idt_gate(44, (uint32_t)mouse_handler); // IRQ 12 -> INT 44
}
