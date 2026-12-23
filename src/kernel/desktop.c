#include "vectord/types.h"
#include "vectord/io.h"
#include "vectord/serial.h"
#include "vectord/drivers.h"
#include "vectord/desktop.h"

#define VGA_W 80
#define VGA_H 25
static volatile u16 *vga = (volatile u16 *)(uptr)0xB8000;

static void cell(int x, int y, char c, u8 attr)
{
    if (x < 0 || y < 0 || x >= VGA_W || y >= VGA_H) return;
    vga[y * VGA_W + x] = (u16)((attr << 8) | (u8)c);
}
static void rect(int x0, int y0, int x1, int y1, char c, u8 attr)
{
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) cell(x, y, c, attr);
}
static void text(int x, int y, const char *s, u8 attr)
{
    for (int i = 0; s[i]; i++) cell(x + i, y, s[i], attr);
}
static void dec_at(int x, int y, u32 v, u8 attr)
{
    char b[16]; int n = 0;
    if (!v) { cell(x, y, '0', attr); return; }
    while (v) { b[n++] = (char)('0' + v % 10); v /= 10; }
    while (n) cell(x++, y, b[--n], attr);
}

void desktop_run(void)
{
    pit_init();
    mouse_init();
    serial_puts("DESKTOP=START (q = quit to shell)\r\n");

    int mx = 40, my = 12, buttons = 0;
    u32 last_tick = 0xFFFFFFFFu;

    rect(0, 0, 79, 24, ' ', 0x17);                 /* desktop background */
    rect(10, 3, 69, 18, 'X', 0x2F);                /* window fill marker overwritten below */
    rect(10, 3, 69, 18, ' ', 0x2F);
    for (int x = 10; x <= 69; x++) { cell(x, 3, '-', 0x2F); cell(x, 18, '-', 0x2F); }
    for (int y = 3; y <= 18; y++) { cell(10, y, '|', 0x2F); cell(69, y, '|', 0x2F); }
    text(12, 4, "VECTORD OS stage3 - VGA text desktop", 0x2F);
    text(12, 6, "Move mouse. Press q to quit.", 0x2F);
    text(12, 8, "Vector-AI: see shell command: muir", 0x2F);
    rect(0, 23, 79, 24, ' ', 0x70);                /* taskbar */
    text(2, 24, "VECTORD", 0x70);
    cell(mx, my, '+', 0x4F);

    for (;;) {
        int dx, dy, btn;
        while (mouse_poll(&dx, &dy, &btn)) {
            cell(mx, my, ' ', 0x17);
            mx += dx / 8; my += dy / 8; buttons = btn;
            if (mx < 0) mx = 0;
            if (mx > 79) mx = 79;
            if (my < 0) my = 0;
            if (my > 24) my = 24;
            cell(mx, my, '+', buttons ? 0x4F : 0xEF);
        }
        int c = kbd_getchar();
        if (c == 'q' || c == 27) break;
        if (inb(0x3FD) & 0x01) { int sc2 = inb(0x3F8); if (sc2 == 'q' || sc2 == 27) break; }
        u32 t = pit_ticks();
        if (t != last_tick) {
            last_tick = t;
            text(60, 24, "t=", 0x70);
            dec_at(62, 24, t / 100, 0x70);
            text(68, 24, "s  ", 0x70);
            text(30, 24, "mouse:", 0x70);
            dec_at(37, 24, (u32)mx, 0x70);
            text(41, 24, ",", 0x70);
            dec_at(42, 24, (u32)my, 0x70);
        }
    }
    rect(0, 0, 79, 24, ' ', 0x07);
    serial_puts("DESKTOP=QUIT\r\n");
}
