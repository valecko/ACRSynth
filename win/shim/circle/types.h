// ACRSynth for Windows: stand-in for Circle's <circle/types.h>.
#ifndef _circle_types_h
#define _circle_types_h

#include <cassert> // Circle code expects assert() without including it
#include <cstddef>
#include <cstdint>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;
typedef uintptr_t uintptr;
typedef bool boolean;
#define TRUE true
#define FALSE false

#define PACKED __attribute__((packed))

#define MEGABYTE 0x100000 // circle/sysconfig.h

#endif
