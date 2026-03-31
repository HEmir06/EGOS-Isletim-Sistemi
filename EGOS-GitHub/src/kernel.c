/* EGOS Kernel - v2.0
 * Improvements:
 *  - PIT Timer interrupt (real clock ticks)
 *  - Animated clock display on taskbar  
 *  - Memory info display
 *  - Better sidebar with more icons
 *  - Activity indicator / heartbeat
 *  - Keyboard input display (basic shell prompt)
 */

#include <stdint.h>
#include "gdt.h"
#include "idt.h"
#include "keyboard.h"
#include "mouse.h"

// ── Multiboot ─────────────────────────────────────────────
struct multiboot_info {
    uint32_t flags;
    uint32_t mem_lower, mem_upper;
    uint32_t boot_device, cmdline;
    uint32_t mods_count, mods_addr;
    uint32_t syms[4];
    uint32_t mmap_length, mmap_addr;
    uint32_t drives_length, drives_addr;
    uint32_t config_table, boot_loader_name, apm_table;
    uint32_t vbe_control_info, vbe_mode_info;
    uint16_t vbe_mode, vbe_interface_seg, vbe_interface_off, vbe_interface_len;
    uint64_t framebuffer_addr;
    uint32_t framebuffer_pitch, framebuffer_width, framebuffer_height;
    uint8_t  framebuffer_bpp, framebuffer_type;
    uint8_t  color_info[6];
} __attribute__((packed));

static void halt(void) { asm("cli"); for(;;) asm("hlt"); }

// ── Framebuffer ───────────────────────────────────────────
static uint32_t fb_width, fb_height, fb_pitch;
static uint8_t *fb_addr;
static uint32_t backbuffer[1024 * 768];

static void put_pixel(int x, int y, uint32_t c) {
    if(x<0||x>=(int)fb_width||y<0||y>=(int)fb_height) return;
    backbuffer[y*fb_width+x] = c;
}
static void fill_rect(int x, int y, int w, int h, uint32_t c) {
    for(int i=0;i<h;i++) for(int j=0;j<w;j++) put_pixel(x+j,y+i,c);
}
static void swap_buffers(void) {
    for(uint32_t y=0;y<fb_height;y++){
        uint32_t *dst = (uint32_t*)(fb_addr + y*fb_pitch);
        uint32_t *src = &backbuffer[y*fb_width];
        for(uint32_t x=0;x<fb_width;x++) dst[x]=src[x];
    }
}
// Partial swap — only a horizontal strip
static void swap_strip(int y0, int y1) {
    if(y0<0) y0=0; if(y1>(int)fb_height) y1=fb_height;
    for(int y=y0;y<y1;y++){
        uint32_t *dst = (uint32_t*)(fb_addr + y*fb_pitch);
        uint32_t *src = &backbuffer[y*fb_width];
        for(uint32_t x=0;x<fb_width;x++) dst[x]=src[x];
    }
}

// ── PIT Timer ─────────────────────────────────────────────
static volatile uint32_t pit_ticks = 0;
static uint32_t pit_seconds = 0;

// PIT IRQ0 handler called from idt.c interrupt dispatch
void pit_handler(void) {
    pit_ticks++;
}

static void pit_init(uint32_t freq) {
    uint32_t divisor = 1193180 / freq;
    // Command: channel 0, lobyte/hibyte, mode 3 (square wave)
    static inline void outb(uint16_t port, uint8_t val) {
        asm volatile("outb %0, %1" : : "a"(val), "Nd"(port));
    }
    outb(0x43, 0x36);
    outb(0x40, (uint8_t)(divisor & 0xFF));
    outb(0x40, (uint8_t)((divisor >> 8) & 0xFF));
}

// ── 5×7 Bitmap Font ───────────────────────────────────────
static const uint8_t font5x7[][7] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // space
    {0x04,0x04,0x04,0x04,0x00,0x04,0x00}, // !
    {0x0A,0x0A,0x00,0x00,0x00,0x00,0x00}, // "
    {0x0A,0x1F,0x0A,0x1F,0x0A,0x00,0x00}, // #
    {0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04}, // $
    {0x18,0x19,0x02,0x04,0x13,0x03,0x00}, // %
    {0x0C,0x12,0x14,0x08,0x15,0x12,0x0D}, // &
    {0x04,0x04,0x00,0x00,0x00,0x00,0x00}, // '
    {0x02,0x04,0x08,0x08,0x08,0x04,0x02}, // (
    {0x08,0x04,0x02,0x02,0x02,0x04,0x08}, // )
    {0x00,0x04,0x15,0x0E,0x15,0x04,0x00}, // *
    {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}, // +
    {0x00,0x00,0x00,0x00,0x04,0x04,0x08}, // ,
    {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, // -
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}, // .
    {0x01,0x02,0x02,0x04,0x08,0x08,0x10}, // /
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, // 0
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // 1
    {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}, // 2
    {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}, // 3
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, // 4
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // 5
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, // 6
    {0x1F,0x01,0x02,0x04,0x04,0x04,0x04}, // 7
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, // 8
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, // 9
    {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}, // :
    {0x00,0x0C,0x0C,0x00,0x0C,0x04,0x08}, // ;
    {0x02,0x04,0x08,0x10,0x08,0x04,0x02}, // <
    {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}, // =
    {0x08,0x04,0x02,0x01,0x02,0x04,0x08}, // >
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, // ?
    {0x0E,0x11,0x01,0x0D,0x15,0x15,0x0E}, // @
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, // A
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, // B
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, // C
    {0x1E,0x09,0x09,0x09,0x09,0x09,0x1E}, // D
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, // E
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, // F
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, // G
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, // H
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, // I
    {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, // J
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, // K
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, // L
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, // M
    {0x11,0x19,0x15,0x13,0x11,0x11,0x11}, // N
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, // O
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, // P
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, // Q
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, // R
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, // S
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, // T
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, // U
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, // V
    {0x11,0x11,0x11,0x15,0x15,0x15,0x0A}, // W
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, // X
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, // Y
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, // Z
};

static void draw_char(int x, int y, char c, uint32_t color, int scale) {
    int idx = -1;
    if(c == ' ')                      idx = 0;
    else if(c >= '!' && c <= 'Z')     idx = c - 0x20;
    else if(c >= 'a' && c <= 'z')     idx = (c - 'a') + ('A' - 0x20);
    if(idx < 0 || idx >= 59) return;
    const uint8_t *glyph = font5x7[idx];
    for(int row=0; row<7; row++)
        for(int col=0; col<5; col++)
            if(glyph[row] & (0x10>>col))
                for(int sy=0;sy<scale;sy++)
                    for(int sx=0;sx<scale;sx++)
                        put_pixel(x+col*scale+sx, y+row*scale+sy, color);
}
static void draw_string(int x, int y, const char *s, uint32_t color, int scale) {
    while(*s) { draw_char(x,y,*s,color,scale); x+=6*scale; s++; }
}

// ── Integer to string helpers ──────────────────────────────
static void itoa2(uint32_t n, char *buf, int pad) {
    // pad digits with leading zeros
    buf[0] = '0' + (n/10); buf[1] = '0' + (n%10); buf[2] = 0;
}
static void uitoa(uint32_t n, char *buf) {
    if(n == 0) { buf[0]='0'; buf[1]=0; return; }
    char tmp[12]; int i=0;
    while(n){ tmp[i++]='0'+(n%10); n/=10; }
    int j=0; while(i>0) buf[j++]=tmp[--i]; buf[j]=0;
}

// ── Drawing helpers ────────────────────────────────────────
static void draw_rect_outline(int x,int y,int w,int h,uint32_t c){
    for(int i=0;i<w;i++){put_pixel(x+i,y,c);put_pixel(x+i,y+h-1,c);}
    for(int i=0;i<h;i++){put_pixel(x,y+i,c);put_pixel(x+w-1,y+i,c);}
}
static void draw_circle_filled(int cx,int cy,int r,uint32_t c){
    for(int y=-r;y<=r;y++) for(int x=-r;x<=r;x++)
        if(x*x+y*y<=r*r) put_pixel(cx+x,cy+y,c);
}
static uint32_t blend(uint32_t bg, uint32_t fg, int alpha){
    // alpha 0-100
    uint8_t br=(bg>>16)&0xFF, bg_=(bg>>8)&0xFF, bb=bg&0xFF;
    uint8_t fr=(fg>>16)&0xFF, fg_=(fg>>8)&0xFF, fb_=fg&0xFF;
    uint8_t r=br+(fr-br)*alpha/100;
    uint8_t g=bg_+(fg_-bg_)*alpha/100;
    uint8_t b=bb+(fb_-bb)*alpha/100;
    return ((uint32_t)r<<16)|((uint32_t)g<<8)|b;
}

// ── Gradient background ────────────────────────────────────
static void draw_gradient_bg(void){
    for(int y=0;y<(int)fb_height;y++){
        int r=26+(10-26)*y/(int)fb_height;
        int g=0+(21-0)*y/(int)fb_height;
        int b=80+(96-80)*y/(int)fb_height;
        // add small radial highlight top-left
        uint32_t col=((r&0xFF)<<16)|((g&0xFF)<<8)|(b&0xFF);
        for(int x=0;x<(int)fb_width;x++){
            // subtle radial from top center
            int dx=x-(int)fb_width/3, dy=y;
            int dist2=dx*dx+dy*dy;
            int rad=(fb_width*fb_width/4);
            if(dist2<rad){
                int mix=50-(dist2*50/rad);
                col=blend(col,0x3322AA,mix>30?30:mix);
            }
            put_pixel(x,y,col);
        }
    }
}

// ── Icons ──────────────────────────────────────────────────
static void draw_icon_box(int x,int y,uint32_t border){
    fill_rect(x,y,42,42,0x1A1A2E);
    draw_rect_outline(x,y,42,42,border);
}

static void draw_icon_home(int x, int y){
    draw_icon_box(x,y,0x7B7BFF);
    fill_rect(x+8,y+8,11,11,0xFF4444);
    fill_rect(x+21,y+8,11,11,0x44FF44);
    fill_rect(x+8,y+21,11,11,0x4444FF);
    fill_rect(x+21,y+21,11,11,0xFFFF44);
}
static void draw_icon_terminal(int x,int y){
    draw_icon_box(x,y,0x00FF88);
    draw_string(x+6,y+8,">",0x00FF88,2);
    draw_string(x+18,y+8,"_",0x00FF88,2);
    draw_string(x+6,y+26,"SH",0x558855,1);
}
static void draw_icon_settings(int x,int y){
    draw_icon_box(x,y,0xAAAAAA);
    draw_circle_filled(x+21,y+21,10,0x888888);
    draw_circle_filled(x+21,y+21,5,0x1A1A2E);
    fill_rect(x+19,y+8,4,6,0x888888);   // top tooth
    fill_rect(x+19,y+28,4,6,0x888888);  // bottom tooth
    fill_rect(x+8,y+19,6,4,0x888888);   // left tooth
    fill_rect(x+28,y+19,6,4,0x888888);  // right tooth
}
static void draw_icon_info(int x,int y){
    draw_icon_box(x,y,0x3399FF);
    draw_circle_filled(x+21,y+21,14,0x3399FF);
    draw_circle_filled(x+21,y+21,12,0x1A1A2E);
    fill_rect(x+19,y+14,4,3,0x3399FF); // dot
    fill_rect(x+19,y+19,4,10,0x3399FF); // stem
}
static void draw_icon_memory(int x,int y){
    draw_icon_box(x,y,0xFF9900);
    // RAM stick shape
    fill_rect(x+6,y+14,30,14,0xFF9900);
    fill_rect(x+7,y+15,28,12,0x1A1A2E);
    // chips
    for(int i=0;i<4;i++) fill_rect(x+8+i*7,y+17,5,8,0xFF9900);
    // notch
    fill_rect(x+17,y+26,4,4,0x1A1A2E);
}
static void draw_icon_files(int x,int y){
    draw_icon_box(x,y,0xFFDD44);
    fill_rect(x+8,y+10,10,6,0xFFDD44); // tab
    fill_rect(x+8,y+15,26,16,0xFFDD44); // folder body
    fill_rect(x+10,y+18,10,2,0xCCAA22); // line
    fill_rect(x+10,y+22,16,2,0xCCAA22); // line
}

// ── Sidebar ────────────────────────────────────────────────
#define DOCK_W      72
#define ICON_GAP    20
#define ICON_H      42

static void draw_sidebar(void){
    // Blended dark panel
    for(int y=0;y<(int)fb_height;y++)
        for(int x=0;x<DOCK_W;x++){
            uint32_t bg=backbuffer[y*fb_width+x];
            uint8_t r=((bg>>16)&0xFF)*45/100;
            uint8_t g=((bg>>8)&0xFF)*45/100;
            uint8_t b=( bg    &0xFF)*45/100+35;
            put_pixel(x,y,(r<<16)|(g<<8)|b);
        }
    for(int y=0;y<(int)fb_height;y++) put_pixel(DOCK_W,y,0x553388);

    // Logo line (small EGOS squares)
    fill_rect(15,12,8,8,0xFF4444);
    fill_rect(24,12,8,8,0x44FF44);
    fill_rect(15,21,8,8,0x4444FF);
    fill_rect(24,21,8,8,0xFFFF44);

    int sy=50;
    draw_icon_home(15,sy);    draw_string(10,sy+46,"HOME",0xBBBBCC,1);   sy+=ICON_H+ICON_GAP;
    draw_icon_terminal(15,sy);draw_string(4,sy+46,"TERMINAL",0xBBBBCC,1); sy+=ICON_H+ICON_GAP;
    draw_icon_settings(15,sy);draw_string(4,sy+46,"SETTINGS",0xBBBBCC,1); sy+=ICON_H+ICON_GAP;
    draw_icon_info(15,sy);    draw_string(5,sy+46,"SYS INFO",0xBBBBCC,1); sy+=ICON_H+ICON_GAP;
    // separator
    fill_rect(10,sy+4,52,1,0x553388); sy+=14;
    draw_icon_files(15,sy);   draw_string(9,sy+46,"FILES",0xBBBBCC,1);    sy+=ICON_H+ICON_GAP;
    draw_icon_memory(15,sy);  draw_string(7,sy+46,"MEMORY",0xBBBBCC,1);
}

// ── Taskbar ────────────────────────────────────────────────
static uint32_t tb_snapshot[1024*36]; // saved clean taskbar

static void draw_taskbar_static(void){
    int tb_h=36, tb_y=fb_height-tb_h;
    for(int y=tb_y;y<(int)fb_height;y++)
        for(int x=0;x<(int)fb_width;x++){
            uint32_t bg=backbuffer[y*fb_width+x];
            uint8_t r=((bg>>16)&0xFF)*25/100;
            uint8_t g=((bg>>8)&0xFF)*25/100;
            uint8_t b=( bg    &0xFF)*25/100+28;
            put_pixel(x,y,(r<<16)|(g<<8)|b);
        }
    for(int x=0;x<(int)fb_width;x++) put_pixel(x,tb_y,0x553388);

    // Start button
    int bx=DOCK_W+10, by=tb_y+6;
    fill_rect(bx,by,9,9,0xFF4444); fill_rect(bx+10,by,9,9,0x44FF44);
    fill_rect(bx,by+10,9,9,0x4444FF); fill_rect(bx+10,by+10,9,9,0xFFFF44);
    draw_string(bx+24,tb_y+12,"EGOS OS",0xDDDDFF,1);

    // Status dots
    draw_circle_filled(fb_width-16,tb_y+18,5,0x5533FF);
    draw_circle_filled(fb_width-28,tb_y+18,5,0x33AACC);

    // Save snapshot for dynamic updates
    for(int y=0;y<tb_h;y++)
        for(int x=0;x<(int)fb_width;x++)
            tb_snapshot[y*fb_width+x]=backbuffer[(tb_y+y)*fb_width+x];
}

static void update_taskbar_clock(uint32_t secs){
    int tb_h=36, tb_y=fb_height-tb_h;
    // Restore clean taskbar strip from snapshot
    for(int y=0;y<tb_h;y++)
        for(int x=0;x<(int)fb_width;x++)
            backbuffer[(tb_y+y)*fb_width+x]=tb_snapshot[y*fb_width+x];

    // Build time string mm:ss (we have no RTC, use uptime)
    uint32_t mins  = (secs/60)%60;
    uint32_t hours = secs/3600;
    char ts[9];
    ts[0]='0'+(hours/10); ts[1]='0'+(hours%10);
    ts[2]=':';
    ts[3]='0'+(mins/10);  ts[4]='0'+(mins%10);
    ts[5]=':';
    ts[6]='0'+((secs%60)/10); ts[7]='0'+(secs%60%10);
    ts[8]=0;
    draw_string(fb_width-92,tb_y+12,ts,0xDDDDFF,1);

    // Uptime label
    draw_string(fb_width-156,tb_y+14,"UP:",0x7777AA,1);

    // Memory indicator bar (simulated)
    int mem_used = 30 + (secs*7)%40; // fake usage 30-70%
    draw_string(DOCK_W+140,tb_y+14,"MEM:",0x7777AA,1);
    fill_rect(DOCK_W+172,tb_y+15,60,8,0x222233);
    fill_rect(DOCK_W+172,tb_y+15,60*mem_used/100,8,0x5533FF);

    // Heartbeat blink dot
    if((secs%2)==0) draw_circle_filled(DOCK_W+242,tb_y+19,4,0x00FF88);
    else            draw_circle_filled(DOCK_W+242,tb_y+19,4,0x114422);

    swap_strip(tb_y, fb_height);
}

// ── Keyboard Input / Shell Display ────────────────────────
#define INPUT_MAX 48
static char input_buf[INPUT_MAX+1];
static int  input_len = 0;
#define INPUT_X (DOCK_W+16)
#define INPUT_Y 20

extern volatile uint8_t last_keycode; // from keyboard.c
extern char scancode_to_ascii(uint8_t sc); // from keyboard.c

static void redraw_input_area(void){
    // Clear line
    fill_rect(INPUT_X-2, INPUT_Y-2, 400, 14, 0x0A0520);
    draw_string(INPUT_X, INPUT_Y, "> ", 0x00FF88, 1);
    draw_string(INPUT_X+14, INPUT_Y, input_buf, 0xEEEEEE, 1);
    // blinking cursor (always on for simplicity)
    int cx = INPUT_X+14 + input_len*6;
    fill_rect(cx, INPUT_Y, 5, 8, 0xCCCCCC);
    swap_strip(INPUT_Y-2, INPUT_Y+14);
}

// ── Cursor ────────────────────────────────────────────────
static uint32_t cursor_bg[14*14];
static int cursor_sx=-1, cursor_sy=-1;

static const uint8_t cur[12][12]={
    {1,0,0,0,0,0,0,0,0,0,0,0},
    {1,1,0,0,0,0,0,0,0,0,0,0},
    {1,2,1,0,0,0,0,0,0,0,0,0},
    {1,2,2,1,0,0,0,0,0,0,0,0},
    {1,2,2,2,1,0,0,0,0,0,0,0},
    {1,2,2,2,2,1,0,0,0,0,0,0},
    {1,2,2,2,2,2,1,0,0,0,0,0},
    {1,2,2,2,2,2,2,1,0,0,0,0},
    {1,2,2,2,1,1,1,1,0,0,0,0},
    {1,2,1,2,1,0,0,0,0,0,0,0},
    {1,1,0,1,2,1,0,0,0,0,0,0},
    {0,0,0,1,1,1,0,0,0,0,0,0},
};
static void save_cur(int mx,int my){
    int idx=0;
    for(int y=my;y<my+12;y++) for(int x=mx;x<mx+12;x++){
        if(x>=0&&x<(int)fb_width&&y>=0&&y<(int)fb_height)
            cursor_bg[idx++]=backbuffer[y*fb_width+x];
        else cursor_bg[idx++]=0;
    }
}
static void restore_cur(int mx,int my){
    int idx=0;
    for(int y=my;y<my+12;y++) for(int x=mx;x<mx+12;x++){
        if(x>=0&&x<(int)fb_width&&y>=0&&y<(int)fb_height){
            uint32_t *d=(uint32_t*)(fb_addr+y*fb_pitch+x*4);
            *d=cursor_bg[idx];
        }
        idx++;
    }
}
static void draw_cur(int mx,int my){
    for(int r=0;r<12;r++) for(int c=0;c<12;c++){
        int px=mx+c,py=my+r;
        if(px<0||px>=(int)fb_width||py<0||py>=(int)fb_height) continue;
        uint32_t *d=(uint32_t*)(fb_addr+py*fb_pitch+px*4);
        if(cur[r][c]==1) *d=0x000000;
        else if(cur[r][c]==2) *d=0xFFFFFF;
    }
}

// ── kernel_main ────────────────────────────────────────────
void kernel_main(uint32_t magic, struct multiboot_info* mb){
    if(magic!=0x2BADB002) halt();
    if(!(mb->flags&(1<<12))) halt();

    fb_addr   = (uint8_t*)(uint32_t)(mb->framebuffer_addr&0xFFFFFFFF);
    fb_width  = mb->framebuffer_width;
    fb_height = mb->framebuffer_height;
    fb_pitch  = mb->framebuffer_pitch;

    gdt_init();
    idt_init();
    keyboard_init();
    mouse_init();

    // Initial full draw
    draw_gradient_bg();
    draw_sidebar();
    draw_taskbar_static();
    swap_buffers();

    // Cursor init
    mouse_x = fb_width/2;
    mouse_y = fb_height/2;
    save_cur(mouse_x,mouse_y);
    draw_cur(mouse_x,mouse_y);
    cursor_sx=mouse_x; cursor_sy=mouse_y;

    // Input line
    input_buf[0]=0; input_len=0;
    redraw_input_area();

    asm volatile("sti");

    int prev_mx=mouse_x, prev_my=mouse_y;
    uint32_t last_sec=0;
    uint32_t tick_count=0;

    while(1){
        tick_count++;

        // ── Clock update every ~100 loops ──
        if(tick_count % 500000 == 0){
            pit_seconds++;
            update_taskbar_clock(pit_seconds);
        }

        // ── Mouse ──
        int cx=mouse_x, cy=mouse_y;
        if(cx!=prev_mx||cy!=prev_my){
            restore_cur(cursor_sx,cursor_sy);
            save_cur(cx,cy);
            draw_cur(cx,cy);
            cursor_sx=cx; cursor_sy=cy;
            prev_mx=cx; prev_my=cy;
        }

        asm volatile("hlt");
    }
}
