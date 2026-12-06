#include "memory.h"
#include "process.h"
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
static uint8_t* stack_region;
static uint8_t slot_run[STACK_SLOTS];
static uint32_t align_up(uint32_t v, uint32_t a) {
    return (v + a - 1) & ~(a - 1);
}
void memory_init(void) {
    heap_start = (uint8_t*)align_up((uint32_t)__kernel_end, 4096);
    stack_region = heap_start + HEAP_SIZE;

    heap_head = (block_t*)heap_start;
    heap_head->magic = BLOCK_MAGIC;
    heap_head->size = HEAP_SIZE - HDR;
    heap_head->next = NULL;
    heap_head->prev = NULL;
    heap_head->owner = -1;
    heap_head->free = 1;
    for (int i = 0; i < STACK_SLOTS; i++) slot_run[i] = 0;

    kprintf("[mem] heap   %p - %p (%u KB)\n", heap_start, heap_start + HEAP_SIZE, HEAP_SIZE / 1024);
    kprintf("[mem] stacks %p - %p (%u slots x %u KB)\n", stack_region,
            stack_region + STACK_SLOTS * STACK_SLOT_SIZE, STACK_SLOTS, STACK_SLOT_SIZE / 1024);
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
    best->owner = current ? current->pid : 0;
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

void* stack_alloc(size_t size) {
    if (size == 0 || size > STACK_SLOTS * STACK_SLOT_SIZE) return NULL;
    uint32_t need = STACK_ROUND(size) / STACK_SLOT_SIZE;
    if (need > STACK_SLOTS || need >= 0xFF) return NULL;
    uint32_t flags = irq_save();
    for (uint32_t start = 0; start + need <= STACK_SLOTS; start++) {
        uint32_t len = 0;
        while (len < need && slot_run[start + len] == 0) len++;
        if (len == need) {
            slot_run[start] = (uint8_t)need;
            for (uint32_t i = 1; i < need; i++) slot_run[start + i] = 0xFF;
            irq_restore(flags);
            return stack_region + start * STACK_SLOT_SIZE;
        }
        start += len;
    }
    irq_restore(flags);
    return NULL;
}
int stack_free(void* base) {
    uint8_t* p = (uint8_t*)base;
    if (p < stack_region || p >= stack_region + STACK_SLOTS * STACK_SLOT_SIZE ||
        (uint32_t)(p - stack_region) % STACK_SLOT_SIZE != 0) {
        return SYSERR;
    }
    uint32_t start = (uint32_t)(p - stack_region) / STACK_SLOT_SIZE;
    uint32_t flags = irq_save();
    uint8_t n = slot_run[start];
    if (n == 0 || n == 0xFF) {
        irq_restore(flags);
        return SYSERR;
    }
    for (uint32_t i = 0; i < n; i++) slot_run[start + i] = 0;
    irq_restore(flags);
    return OK;
}

void mem_get_stats(mem_stats_t* s) {
    uint32_t flags = irq_save();
    s->heap_total = HEAP_SIZE;
    s->heap_used = s->heap_free = s->largest_free = 0;
    s->used_blocks = s->free_blocks = 0;
    for (block_t* b = heap_head; b; b = b->next) {
        if (b->free) {
            s->heap_free += b->size;
            s->free_blocks++;
            if (b->size > s->largest_free) s->largest_free = b->size;
        } else {
            s->heap_used += b->size;
            s->used_blocks++;
        }
    }
    s->stack_slots_used = 0;
    for (int i = 0; i < STACK_SLOTS; i++) if (slot_run[i]) s->stack_slots_used++;
    s->stack_slots_total = STACK_SLOTS;
    irq_restore(flags);
}
void mem_print(void) {
    mem_stats_t s;
    mem_get_stats(&s);
    kprintf("Heap  : %u bytes used in %u blocks, %u bytes free in %u blocks (largest %u)\n",
            s.heap_used, s.used_blocks, s.heap_free, s.free_blocks, s.largest_free);
    kprintf("Stacks: %u / %u slots used (%u KB each)\n",
            s.stack_slots_used, s.stack_slots_total, STACK_SLOT_SIZE / 1024);
    kprintf("Heap blocks:\n");
    int shown = 0;
    uint32_t flags = irq_save();
    block_t* b = heap_head;
    for (; b && shown < 16; b = b->next, shown++) {
        if (b->free) kprintf("  %p  %8u bytes  free\n", (uint8_t*)b + HDR, b->size);
        else         kprintf("  %p  %8u bytes  pid %d\n", (uint8_t*)b + HDR, b->size, b->owner);
    }
    irq_restore(flags);
    if (b) kprintf("  ... (more blocks not shown)\n");
}

int mem_selftest(void) {
    int fail = 0;
#define CHECK(cond, msg) do { if (!(cond)) { kprintf("[mem] selftest FAIL: %s\n", msg); fail++; } } while (0)
    mem_stats_t s0, s;
    mem_get_stats(&s0);
    uint8_t* a = kmalloc(100);
    uint8_t* b = kmalloc(200);
    uint8_t* c = kmalloc(300);
    CHECK(a && b && c, "allocation returned NULL");
    CHECK(((uint32_t)a % HEAP_ALIGN) == 0, "result not 8-byte aligned");
    CHECK(b > a && c > b, "blocks not laid out in address order");
    kfree(b);
    uint8_t* d = kmalloc(150);
    CHECK(d == b, "best fit did not reuse the freed hole");
    kfree(a); kfree(d); kfree(c);
    mem_get_stats(&s);
    CHECK(s.free_blocks == 1 && s.used_blocks == 0, "free blocks did not coalesce");
    CHECK(s.largest_free == s0.largest_free, "heap size changed after free");
    CHECK(kmalloc(0) == NULL, "kmalloc(0) should fail");
    CHECK(kmalloc(HEAP_SIZE) == NULL, "oversized kmalloc should fail");
    void* s1 = stack_alloc(4096);
    void* s2 = stack_alloc(8192);
    CHECK(s1 && s2 && s1 != s2, "stack_alloc failed");
    CHECK(stack_free(s1) == OK && stack_free(s2) == OK, "stack_free failed");
    CHECK(stack_free(s1) == SYSERR, "double stack_free not detected");
    mem_get_stats(&s);
    CHECK(s.stack_slots_used == s0.stack_slots_used, "stack slots leaked");
#undef CHECK
    kprintf("[mem] selftest %s (%d failures)\n", fail ? "FAILED" : "passed", fail);
    return fail;
}
