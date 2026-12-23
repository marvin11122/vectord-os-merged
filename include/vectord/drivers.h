#pragma once
#include "types.h"

/* PIT timer on channel 0 (polling; no IRQ routing needed for a frame loop). */
void pit_init(void);
u32  pit_ticks(void);          /* accumulated 10 ms ticks (poll-driven) */

/* PS/2 keyboard, scancode set 1, polling. Returns -1 when nothing queued. */
int  kbd_getchar(void);

/* PS/2 mouse (aux device), polling packet reader.
   Returns 1 and fills dx/dy/buttons when a full 3-byte packet arrived. */
int  mouse_poll(int *dx, int *dy, int *buttons);
void mouse_init(void);
