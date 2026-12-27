/* Simple go engine - (c) 2026 KeysmashPro. All rights reserved. */

#ifndef CGO_ENGINE_H
#define CGO_ENGINE_H

#include "keylib.h"

enum { EMPTY = 0, BLACK = 1, WHITE = 2 };
enum { KO_HISTORY = 32 };
enum {
    KO = -1,
    SUICIDE = -2,
    OCCUPIED = -3,
    NON_PLAYER = -4,
    OUT_OF_BOARD = -5,
};

typedef union {
    struct { u8 x; u8 y; };
    u16 id;
} point;

typedef struct {
    u32 captured_b;
    u32 captured_w;
    u32 area_b;
    u32 area_w;
} go_result;

typedef struct {
    u64 ring_history[KO_HISTORY];
    u64 *table;     /* xor hashes table */
    u16 *captured;  /* last cap stn ids */
    u16 *queue;     /* static bfs queue */
    u8  *visit;     /* bfs visited pnts */
    u8  *field;     /* just board field */
    u8 size;        /* field size       */
    u8 ring;        /* ring buf counter */
    go_result res;  /* game results     */
} go_state;

i32 go_move(go_state *go, u8 x, u8 y, u8 player);
void go_compute_score(go_state *go);
void go_init(go_state *go, u8 size);
void go_free(go_state *go);

#endif
