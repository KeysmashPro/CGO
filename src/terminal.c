/* terminal.c - (c) 2026 KeysmashPro. All rights reserved. */

#include <sys/ioctl.h>
#include <termios.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <errno.h>

#include "terminal.h"
#include "keylib.h"

typedef struct {
    char *data;
    size_t len;
    size_t cap;
} fbuf;

struct terminal_info {
    struct termios orig_termios;
    i32 size_x;
    i32 size_y;
    fbuf fb;
    cli_resize_cb on_resize;
};
 
static struct terminal_info term_info;
static volatile sig_atomic_t resized = 0;

static void handle_sigwinch(i32 sig) {
    (void)sig;
    resized = 1;
}


/*** --------  raw mode -------- ***/

static void die(const char *s) {
    write(STDOUT_FILENO, "\x1b[2J\x1b[H", 7);
    perror(s);
    exit(1);
}

static void disable_raw_mode() {
    write(STDOUT_FILENO, "\x1b[?25h\x1b[?1049l", 14);
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &term_info.orig_termios) == -1) die("tcsetattr");
}

static void enable_raw_mode() {
    if (tcgetattr(STDIN_FILENO, &term_info.orig_termios) == -1) die("thgetattr");
    atexit(disable_raw_mode);

    struct termios raw = term_info.orig_termios;
    raw.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG );
    raw.c_oflag &= ~(OPOST);
    raw.c_cflag |= (CS8);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) die("tcsetattr");

    write(STDOUT_FILENO, "\x1b[?1049h\x1b[?25l", 14);
}


/*** -------- draw buffer -------- ***/

static void fb_init(fbuf *fb, size_t size) {
    fb->data = malloc(size);
    fb->len = 0;
    fb->cap = fb->data ? size : 0;
}

static void fb_append(fbuf *fb, const char *s, size_t n) {
    if (fb->len + n > fb->cap) {
        size_t new_cap = (fb->len + n) * 2;
        char *new_data = realloc(fb->data, new_cap);
        if (!new_data) return;
        fb->data = new_data;
        fb->cap = new_cap;
    }
    memcpy(fb->data + fb->len, s, n);
    fb->len += n;
}

/*** -------- window size -------- ***/

static i32 get_cursor_position(i32 *rows, i32 *cols) {
    char buf[32];
    u32 i = 0;
    if (write(STDOUT_FILENO, "\x1b[6n", 4) != 4) return -1;
    while (i < sizeof(buf) - 1) {
        if (read(STDIN_FILENO, &buf[i], 1) != 1) break;
        if (buf[i] == 'R') break;
        i++;
    }
    buf[i] = '\0';
    if (buf[0] != '\x1b' || buf[1] != '[') return -1;
    if (sscanf(&buf[2], "%d;%d", rows, cols) != 2) return -1;
    return 0;
}

static i32 get_winsize(i32 *rows, i32 *cols) {
    struct winsize ws;

    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == -1 || ws.ws_col == 0) {
        if (write(STDOUT_FILENO, "\x1b[999C\x1b[999B", 12) != 12) return -1;
        return get_cursor_position(rows, cols);
    } else {
        *cols = ws.ws_col;
        *rows = ws.ws_row;
        return 0;
    }
}


/*** -------- render -------- ***/

static inline size_t utf8_encode(u32 cp, char out[4]) {
    if (cp <= 0x7F) {
        out[0] = (char)cp;
        return 1;
    } else if (cp <= 0x7FF) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    } else if (cp <= 0xFFFF) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    } else if (cp <= 0x10FFFF) {
        out[0] = (char)(0xF0 | (cp >> 18));
        out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[3] = (char)(0x80 | (cp & 0x3F));
        return 4;
    }
    out[0] = '?';
    return 1;
}


static void render_frame(fbuf *fb, const u32 *matrix) {
    fb->len = 0;
    fb_append(fb, "\x1b[H", 3);

    i32 sx = term_info.size_x;
    i32 sy = term_info.size_y;
    char utfbuf[4];

    for (i32 y = 0; y < sy; ++y) {
        for (i32 x = 0; x < sx; ++x) {
            u32 codepoint = matrix[y * sx + x];
            if (codepoint == 0) codepoint = ' ';
            size_t bytes = utf8_encode(codepoint, utfbuf);
            fb_append(fb, utfbuf, bytes);
        }
        fb_append(fb, "\x1b[K", 3);
        if (y < sy - 1) fb_append(fb, "\r\n", 2);
    }

    write(STDOUT_FILENO, fb->data, fb->len);
}



/*** -------- external -------- ***/

void term_init(cli_resize_cb on_resize) {
    term_info.on_resize = on_resize;
    enable_raw_mode();
    if (get_winsize(&term_info.size_y, &term_info.size_x) == -1) die("get_winsize");

    fb_init(&term_info.fb, (size_t)term_info.size_x * term_info.size_y * 4);

    struct sigaction sa = {0};
    sa.sa_handler = handle_sigwinch;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGWINCH, &sa, NULL);
}

void term_get_size(i32 *out_x, i32 *out_y) {
    *out_x = term_info.size_x;
    *out_y = term_info.size_y;
}

void term_poll_events(void) {
    if (!resized) return;
    resized = 0;

    if (get_winsize(&term_info.size_y, &term_info.size_x) == 0) {
        if (term_info.on_resize) {
            term_info.on_resize(term_info.size_x, term_info.size_y);
        }
    }
}

i32 term_read_key(void) {
    char c = 0;
    ssize_t nread = read(STDIN_FILENO, &c, 1);
    if (nread == -1 && errno != EAGAIN && errno != EINTR) die("read");
    if (nread <= 0) return 0;

    if (c != '\x1b') return (i32)c;

    char seq[3];
    if (read(STDIN_FILENO, &seq[0], 1) != 1) return '\x1b';
    if (read(STDIN_FILENO, &seq[1], 1) != 1) return '\x1b';

    if (seq[0] == '[') {
        switch (seq[1]) {
            case 'A': return AR_U;
            case 'B': return AR_D;
            case 'C': return AR_R;
            case 'D': return AR_L;
        }
    }
    return '\x1b';
}

void term_render(const u32 *matrix) {
    render_frame(&term_info.fb, matrix);
}
