#include "memory.h"
#include "interrupt.h"
#include "serial.h"

/* Chunk header. Every block on the heap, free or used, starts with one of
   these so kfree() can find its way back from a user pointer. */
typedef struct block {
    uint32_t magic;
    uint32_t size;
    struct block* next;
    struct block* prev;
    int32_t owner;
    uint32_t free;
} block_t;

#define HDR sizeof(block_t)

extern char __kernel_end[];

static block_t* heap_head;
static uint8_t* heap_start;

static uint32_t align_up(uint32_t v, uint32_t a) {
    return (v + a - 1) & ~(a - 1);
}

void memory_init(void) {
    /* The linker script exports __kernel_end, so the heap starts after the
       kernel image. Stack slots live just past the heap. */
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
    block_t* b = heap_head;
    while (b && !(b->free && b->size >= size)) b = b->next;
    if (!b) {
        irq_restore(flags);
        return NULL;
    }
    b->free = 0;
    b->owner = -1;
    irq_restore(flags);
    return (uint8_t*)b + HDR;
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
        b->free = 1;
        b->owner = -1;
    }
    irq_restore(flags);
}
