/* types.h - Basic type definitions */
#ifndef TYPES_H
#define TYPES_H

typedef unsigned int   uint32_t;
typedef unsigned short uint16_t;
typedef unsigned char  uint8_t;
typedef int            int32_t;
typedef short          int16_t;
typedef signed char    int8_t;

typedef uint32_t size_t;
typedef uint32_t uintptr_t;

#define NULL  ((void*)0)

/* Return codes used by every kernel API (same convention as XINU) */
#define OK      0
#define SYSERR  (-1)

#endif
