#include "vectord/types.h"
#include "vectord/io.h"
#include "vectord/drivers.h"

/* ---------------- PIT (i8254 channel 0, port 0x40/0x43) ---------------- */
#define PIT_DIVISOR 11932u /* 1193182 Hz / 11932 ~= 100 Hz -> 10 ms tick */

static u32 tick_accum;
static u16 last_count;
static int pit_started;

void pit_init(void)
{
    outb(0x43, 0x36); /* ch0, lobyte/hibyte, rate generator */
    outb(0x40, (u8)(PIT_DIVISOR & 0xFF));
    outb(0x40, (u8)(PIT_DIVISOR >> 8));
    tick_accum = 0;
    last_count = PIT_DIVISOR;
    pit_started = 1;
}

static u16 pit_read_counter(void)
{
    outb(0x43, 0x00); /* latch channel 0 */
    u16 lo = inb(0x40);
    u16 hi = inb(0x40);
    return (u16)(lo | (hi << 8));
}

u32 pit_ticks(void)
{
    if (!pit_started) return 0;
    u16 now = pit_read_counter();
    if (now > last_count) tick_accum++; /* counter counts down; an increase means a wrap (10 ms) */
    last_count = now;
    return tick_accum;
}

/* ---------------- PS/2 keyboard (scancode set 1, polling) ---------------- */
static const char kbd_map[128] = {
    0,27,'1','2','3','4','5','6','7','8','9','0','-','=','\b','\t',
    'q','w','e','r','t','y','u','i','o','p','[',']','\n',0,
    'a','s','d','f','g','h','j','k','l',';','\'','`',0,'\\',
    'z','x','c','v','b','n','m',',','.','/',0,'*',0,' ',
};

int kbd_getchar(void)
{
    if (!(inb(0x64) & 0x01)) return -1;
    u8 sc = inb(0x60);
    if (sc & 0x80) return -1; /* key release */
    if (sc >= 128) return -1;
    char c = kbd_map[sc];
    return c ? (int)(unsigned char)c : -1;
}

/* ---------------- PS/2 mouse (aux, polling) ---------------- */
static u8 mouse_buf[3];
static int mouse_idx;

static void ps2_wait_write(void) { while (inb(0x64) & 0x02) {} }

static void mouse_cmd(u8 cmd)
{
    ps2_wait_write(); outb(0x64, 0xD4);
    ps2_wait_write(); outb(0x60, cmd);
    /* drain any response byte */
    for (int i = 0; i < 100000 && (inb(0x64) & 0x01); i++) (void)inb(0x60);
}

void mouse_init(void)
{
    mouse_idx = 0;
    mouse_cmd(0xF6); /* set defaults */
    mouse_cmd(0xF4); /* enable data reporting */
}

int mouse_poll(int *dx, int *dy, int *buttons)
{
    u8 st;
    while ((st = inb(0x64)) & 0x01) {
        if (!(st & 0x20)) break; /* keyboard byte: leave queued for kbd_getchar() */
        u8 b = inb(0x60);
        if (mouse_idx == 0 && !(b & 0x08)) { mouse_idx = 0; continue; } /* sync bit */
        mouse_buf[mouse_idx++] = b;
        if (mouse_idx == 3) {
            mouse_idx = 0;
            int x = mouse_buf[1], y = mouse_buf[2];
            if (mouse_buf[0] & 0x10) x -= 256;
            if (mouse_buf[0] & 0x20) y -= 256;
            *dx = x; *dy = -y;
            *buttons = mouse_buf[0] & 0x07;
            return 1;
        }
    }
    return 0;
}
