#include "memory.h"
#include "interrupt.h"
#include "serial.h"
#define BLOCK_MAGIC 0xC0FFEE42u
typedef struct block {
    uint32_t magic;
    uint32_t size;
    struct block* next;
    struct block* prev;
    int32_t owner;
    uint32_t free;
} block_t;
#define HDR        sizeof(block_t)
#define MIN_SPLIT  (HDR + HEAP_ALIGN)
extern char __kernel_end[];
static block_t* heap_head;
static uint8_t* heap_start;
static uint32_t align_up(uint32_t v, uint32_t a) {
    return (v + a - 1) & ~(a - 1);
}
void memory_init(void) {
    heap_start = (uint8_t*)align_up((uint32_t)__kernel_end, 4096);

    heap_head = (block_t*)heap_start;
    heap_head->magic = BLOCK_MAGIC;
    heap_head->size = HEAP_SIZE - HDR;
    heap_head->next = NULL;
    heap_head->prev = NULL;
    heap_head->owner = -1;
    heap_head->free = 1;

    kprintf("[mem] heap   %p - %p (%u KB)\n", heap_start, heap_start + HEAP_SIZE, HEAP_SIZE / 1024);
}
void* kmalloc(size_t size) {
    if (size == 0 || size > HEAP_SIZE) return NULL;
    size = align_up(size, HEAP_ALIGN);
    uint32_t flags = irq_save();
    block_t* best = NULL;
    for (block_t* b = heap_head; b; b = b->next) {
        if (b->free && b->size >= size && (!best || b->size < best->size)) {
            best = b;
            if (b->size == size) break;
        }
    }
    if (!best) {
        irq_restore(flags);
        return NULL;
    }

    if (best->size >= size + MIN_SPLIT) {
        block_t* rest = (block_t*)((uint8_t*)best + HDR + size);
        rest->magic = BLOCK_MAGIC;
        rest->size = best->size - size - HDR;
        rest->free = 1;
        rest->owner = -1;
        rest->prev = best;
        rest->next = best->next;
        if (best->next) best->next->prev = rest;
        best->next = rest;
        best->size = size;
    }
    best->free = 0;
    best->owner = -1;   /* real ownership is set once processes exist */
    irq_restore(flags);
    return (uint8_t*)best + HDR;
}
static void merge_with_next(block_t* b) {
    block_t* n = b->next;
    b->size += HDR + n->size;
    b->next = n->next;
    if (n->next) n->next->prev = b;
    n->magic = 0;
}
static void release(block_t* b) {
    b->free = 1;
    b->owner = -1;
    if (b->next && b->next->free) merge_with_next(b);
    if (b->prev && b->prev->free) merge_with_next(b->prev);
}
static int valid_block(block_t* b) {
    return (uint8_t*)b >= heap_start && (uint8_t*)b < heap_start + HEAP_SIZE &&
           b->magic == BLOCK_MAGIC;
}
void kfree(void* ptr) {
    if (!ptr) return;
    block_t* b = (block_t*)((uint8_t*)ptr - HDR);
    uint32_t flags = irq_save();
    if (!valid_block(b)) {
        kprintf("[mem] kfree: invalid pointer %p ignored\n", ptr);
    } else if (b->free) {
        kprintf("[mem] kfree: double free of %p ignored\n", ptr);
    } else {
        release(b);
    }
    irq_restore(flags);
}

int kfree_all(int pid) {
    int count = 0;
    uint32_t flags = irq_save();
    block_t* b = heap_head;
    while (b) {
        if (!b->free && b->owner == pid) {
            block_t* prev = b->prev;
            release(b);
            count++;
            b = (prev && prev->free) ? prev : b;
        }
        b = b->next;
    }
    irq_restore(flags);
    return count;
}
