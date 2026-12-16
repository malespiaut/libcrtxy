#pragma once

/* Chris Wellons's short type names, private to libcrtxy and its programs.
   The public crtxy.h sticks to <stdint.h> names so it doesn't export these. */

#include <stddef.h>
#include <stdint.h>
#include <uchar.h>

typedef uint8_t u8;
typedef uint16_t u16; /* not in Wellons's base set; needed for the gamma tables */
typedef char16_t c16;
typedef int32_t b32;
typedef int32_t i32;
typedef int64_t i64;
typedef uint32_t u32;
typedef uint64_t u64;
typedef float f32;
typedef double f64;
typedef uintptr_t uptr;
typedef char byte;
typedef ptrdiff_t size;
typedef size_t usize;
