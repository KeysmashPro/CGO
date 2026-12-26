/* Simple go engine - (c) 2026 KeysmashPro. All rights reserved. */

#include "keylib.h"
#include "cgo.h"

/* -------------------- functions ---------------------- */

static inline u64 splitmix64(u32 key) {
    u64 z = key + 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static inline u64 move_hash(u64 *table, point p, u8 opponent) {
    return table[(2 * p.id) + (opponent - 1)];
}

static inline u64* go_gen_table(u8 size) {
    u32 len = size * size * 2;
    u64 *ptr =  xmalloc(len * sizeof(u64));
    for (u32 i = 0; i < len; ++i) { ptr[i] = splitmix64(i); }
    return ptr;
}

void go_init(go_state *go, u8 size) {
    u16 num = size * size;
    go->captured = (u16*) xcalloc(num, sizeof(u16));
    go->queue    = (u16*) xcalloc(num, sizeof(u16));
    go->field    = (u8* ) xcalloc(num, sizeof(u8));
    go->visit    = (u8* ) xcalloc(num, sizeof(u8));
    go->size     = size;
    go->table    = go_gen_table(size);

    go->res = (go_result){0};
    go->ring = 0;

    for (u32 i = 0; i < KO_HISTORY; ++i) {
        go->ring_history[i] = splitmix64(i + (1<<24));
    }
}

void go_free(go_state *go) {
    free(go->table);
    free(go->visit);
    free(go->queue);
    free(go->field);
    free(go->captured);
}

static u8 bfs_dame_search(const u8 *field, u8 *visit, u16 *queue, u8 size, u8 sx, u8 sy) {
    memset(visit, 0, size * size);
    u32 color = field[sy * size + sx];
    u32 start = sy * size + sx;
    u32 left = 0, right = 0;
    if (color == 0) return 0;

    queue[right++] = start; 
    visit[start] = 1;

    while (left < right) {
        u16 cur = queue[left++];
        u8 x = cur % size;
        u8 y = cur / size;

        u8 n[4]; u8 nc = 0;

        if (x) n[nc++] = cur - 1; 
        if (y) n[nc++] = cur - size;
        if (x < (size - 1)) n[nc++] = cur + 1;
        if (y < (size - 1)) n[nc++] = cur + size;

        for (u8 i = 0; i < nc; ++i) {
            u16 c = n[i];
            if (field[c] == 0) return 1;
            if (field[c] == color && !visit[c]) {
                queue[right++] = c;
                visit[c] = 1;
            }
        }
    }
    return 0;
}

static u32 bfs_demolish(u8 *field, u8 *visit, u16 *queue, u8 size, u8 sx, u8 sy) {
    memset(visit, 0, size * size);
    u32 color = field[sy * size + sx];
    u32 start = sy * size + sx;
    u32 left = 0, right = 0;

    if (color == 0) return 0;
    queue[right++] = start; 
    visit[start] = 1;

    while (left < right) {
        u16 cur = queue[left++];
        u8 x = cur % size;
        u8 y = cur / size;
        field[cur] = 0;

        u8 n[4]; u8 nc = 0;
        if (x) n[nc++] = cur - 1; 
        if (y) n[nc++] = cur - size;
        if (x < (size - 1)) n[nc++] = cur + 1;
        if (y < (size - 1)) n[nc++] = cur + size;

        for (u8 i = 0; i < nc; ++i) {
            u16 c = n[i];
            if (field[c] == color && !visit[c]) {
                queue[right++] = c;
                visit[c] = 1;
            }
        }
    }
    return right;
}

void go_compute_score(go_state *go) {
    go_result *res = &go->res;
    u16 *queue = go->queue;
    u8  *field = go->field;
    u8  *visit = go->visit;
    u8   size  = go->size;

    memset(visit, 0, size * size);
    res->area_w = 0;
    res->area_b = 0;

    for (u32 start = 0; start < size * size; ++start) {
        if (field[start] || visit[start]) continue;
        u32 left = 0, right = 0;
        u8 color = 0;
        queue[right++] = start; 
        visit[start] = 1;

        while (left < right) {
            u16 cur = queue[left++];
            u8 x = cur % size;
            u8 y = cur / size;

            u8 n[4]; u8 nc = 0;
            if (x) n[nc++] = cur - 1; 
            if (y) n[nc++] = cur - size;
            if (x < (size - 1)) n[nc++] = cur + 1;
            if (y < (size - 1)) n[nc++] = cur + size;

            for (u8 i = 0; i < nc; ++i) {
                u16 c = n[i];
                if (!field[c]) {
                    if (visit[c]) continue;
                    queue[right++] = c;
                    visit[c] = 1;
                } else {
                    if (!color) color = field[c];
                    if (color && field[c] != color) color = EMPTY;
                }
            }
        }
        if (color == EMPTY) right = 0;
        if (color == BLACK) res->area_b += right;
        if (color == WHITE) res->area_w += right;
    }
}


i32 go_move(go_state *go, u8 x, u8 y, u8 player) {   
    u16 *captured = go->captured;
    u64 *hashes = go->ring_history;
    u64 *table = go-> table;
    u16 *queue = go->queue;
    u8 *visit = go->visit;
    u8 *field = go->field;
    u8 size = go->size;

    if (x >= size || y >= size) return OUT_OF_BOARD;
    if (field[y * size + x] != EMPTY) return OCCUPIED;
    if (player != BLACK && player != WHITE) return NON_PLAYER;

    field[y * size + x] = player;
    u64 new_hash = hashes[go->ring] ^ move_hash(table, (point){ .id = (y * size + x) }, player);

    u8 n[4] = {2, 2, 2, 2};
    u8 color[4] = {3, 3, 3, 3};
    if (x) { n[0] = bfs_dame_search(field, visit, queue, size, x-1, y); color[0] = field[y * size + x - 1]; }
    if (y) { n[1] = bfs_dame_search(field, visit, queue, size, x, y-1); color[1] = field[(y-1) * size + x]; }
    if (x < (size-1)) { n[2] = bfs_dame_search(field, visit, queue, size, x+1, y); color[2] = field[y * size + x + 1]; }
    if (y < (size-1)) { n[3] = bfs_dame_search(field, visit, queue, size, x, y+1); color[3] = field[(y+1) * size + x]; }

    u8 opponent = (player == BLACK) ? WHITE : BLACK;
    u8 allow = 0;

    for (u8 i = 0; i < 4; ++i) {
        if (color[i] == 0) { allow = 1; break; }
        if (n[i] && color[i] == player) { allow = 1; break; }
        if (!n[i] && color[i] == opponent) { allow = 1; break; }
    }

    if (!allow) {
        field[y * size + x] = 0;
        return SUICIDE;
    }

    i32 score = 0;
    for (u8 i = 0; i < 4; ++i) {
        if (!n[i] && color[i] == opponent) {
            u8 cx = x, cy = y;
            switch(i) {
                case 0: cx--; break;
                case 1: cy--; break;
                case 2: cx++; break;
                case 3: cy++; break;
            }
            u32 c = bfs_demolish(field, visit, queue, size, cx, cy);
            for (u32 i = 0; i < c; ++i) {
                new_hash ^= move_hash(table, (point){ .id = queue[i] }, opponent);
                captured[score++] = queue[i];
            }
        }
    }

    for (u32 i = 0; i < KO_HISTORY; ++i) {
        if (hashes[i] == new_hash) {
            for (i32 i = 0; i < score; ++i) {
                field[captured[i]] = opponent;
            }
            field[y * size + x] = 0;
            return KO;
        }
    }

    go->ring = (go->ring + 1) % KO_HISTORY;
    hashes[go->ring] = new_hash;
    if (player == 1) go->res.captured_b += score;
    if (player == 2) go->res.captured_w += score;
    return score;
}
