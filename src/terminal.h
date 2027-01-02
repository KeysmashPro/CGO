/* terminal.h - (c) 2026 KeysmashPro. All rights reserved. */

#ifndef TERMINAL_H
#define TERMINAL_H

#include "keylib.h"

#define CTRL_KEY(k) ((k) & 0x1f)

enum nonchareter_key {
    AR_L = 1000,
    AR_R = 1001,
    AR_U = 1002,
    AR_D = 1003,
};

typedef void (*cli_resize_cb)(i32 new_x, i32 new_y);

void term_init(cli_resize_cb on_resize);
void term_get_size(i32 *out_x, i32 *out_y);
i32  term_read_key(void);
void term_render(const u32 *matrix);
void term_poll_events(void);

#endif
