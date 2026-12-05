#ifndef MEMORY_H
#define MEMORY_H

#include "types.h"

#define HEAP_SIZE        (1024 * 1024)
#define STACK_SLOT_SIZE  4096
#define STACK_SLOTS      64
#define HEAP_ALIGN       8
#define BLOCK_MAGIC      0xC0FFEE42u
#define STACK_ROUND(sz)  ((((sz) + STACK_SLOT_SIZE - 1) / STACK_SLOT_SIZE) * STACK_SLOT_SIZE)
typedef struct {
    uint32_t heap_total;
    uint32_t heap_used;
    uint32_t heap_free;
    uint32_t largest_free;
    uint32_t used_blocks;
    uint32_t free_blocks;
    uint32_t stack_slots_used;
    uint32_t stack_slots_total;
} mem_stats_t;
void  memory_init(void);
void* kmalloc(size_t size);
void  kfree(void* ptr);
int   kfree_all(int pid);
void* stack_alloc(size_t size);
int   stack_free(void* base);

void  mem_get_stats(mem_stats_t* s);
void  mem_print(void);
int   mem_selftest(void);
#endif
