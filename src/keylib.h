/* kelib - (c) 2026 KeysmashPro. All rights reserved. */

#ifndef KEYLIB_H
#define KEYLIB_H

#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <stdint.h>
#include <stdio.h>

typedef uint64_t u64;
typedef uint32_t u32;
typedef uint16_t u16;
typedef uint8_t  u8;

typedef int64_t i64;
typedef int32_t i32;
typedef int16_t i16;
typedef int8_t  i8;

typedef double f64;
typedef float  f32;

void *xmalloc(size_t size);
void *xcalloc(size_t nmemb, size_t size);
void *xrealloc(void *p, size_t size);

typedef struct {
    u64 *data;
    size_t capacity;
    size_t size;
} vec_u64;

void vec_u64_resize(vec_u64 *v, size_t size);
void vec_u64_reserve(vec_u64 *v, size_t cap);
void vec_u64_growth(vec_u64 *v);
void vec_u64_push(vec_u64 *v, u64 x);
void vec_u64_init(vec_u64 *v, size_t size);

#endif
