#ifndef INTERRUPT_H
#define INTERRUPT_H

#include "types.h"

#define TICK_HZ 100

typedef struct {
    uint32_t edi, esi, ebp, esp_dummy, ebx, edx, ecx, eax;
    uint32_t int_no, err_code;
    uint32_t eip, cs, eflags;
} int_frame_t;

void interrupts_init(void);

static inline uint32_t irq_save(void) {
    uint32_t flags;
    __asm__ volatile ("pushfl; popl %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

static inline void irq_restore(uint32_t flags) {
    if (flags & 0x200) {
        __asm__ volatile ("sti" : : : "memory");
    }
}

static inline void irq_enable(void) {
    __asm__ volatile ("sti" : : : "memory");
}

#endif
