#include "interrupt.h"
#include "io.h"
#include "serial.h"
#include "process.h"
#include "scheduler.h"

typedef struct __attribute__((packed)) {
    uint16_t limit_low, base_low;
    uint8_t  base_mid, access, granularity, base_high;
} gdt_entry_t;

typedef struct __attribute__((packed)) {
    uint16_t limit;
    uint32_t base;
} table_ptr_t;

static gdt_entry_t gdt[3];
static table_ptr_t gdt_ptr;

extern void gdt_flush(table_ptr_t* ptr);

static void gdt_set(int i, uint8_t access) {
    gdt[i].limit_low = 0xFFFF;
    gdt[i].base_low = 0;
    gdt[i].base_mid = 0;
    gdt[i].access = access;
    gdt[i].granularity = 0xCF;
    gdt[i].base_high = 0;
}

typedef struct __attribute__((packed)) {
    uint16_t offset_low, selector;
    uint8_t  zero, type_attr;
    uint16_t offset_high;
} idt_entry_t;

static idt_entry_t idt[48];
static table_ptr_t idt_ptr;

extern uint32_t isr_stub_table[32];
extern uint32_t irq_stub_table[16];
extern void idt_load(table_ptr_t* ptr);

static void idt_set(int vector, uint32_t handler) {
    idt[vector].offset_low = handler & 0xFFFF;
    idt[vector].selector = 0x08;
    idt[vector].zero = 0;
    idt[vector].type_attr = 0x8E;
    idt[vector].offset_high = handler >> 16;
}

#define PIC1_CMD  0x20
#define PIC1_DATA 0x21
#define PIC2_CMD  0xA0
#define PIC2_DATA 0xA1

static void pic_remap(void) {
    outb(PIC1_CMD, 0x11);  io_wait();
    outb(PIC2_CMD, 0x11);  io_wait();
    outb(PIC1_DATA, 32);   io_wait();
    outb(PIC2_DATA, 40);   io_wait();
    outb(PIC1_DATA, 0x04); io_wait();
    outb(PIC2_DATA, 0x02); io_wait();
    outb(PIC1_DATA, 0x01); io_wait();
    outb(PIC2_DATA, 0x01); io_wait();
    outb(PIC1_DATA, 0xEE);
    outb(PIC2_DATA, 0xFF);
}
static void pic_eoi(uint32_t irq) {
    if (irq >= 8) outb(PIC2_CMD, 0x20);
    outb(PIC1_CMD, 0x20);
}

static void pit_init(uint32_t hz) {
    uint32_t divisor = 1193182 / hz;
    outb(0x43, 0x36);
    outb(0x40, divisor & 0xFF);
    outb(0x40, (divisor >> 8) & 0xFF);
}
void interrupts_init(void) {
    gdt[0] = (gdt_entry_t){0, 0, 0, 0, 0, 0};
    gdt_set(1, 0x9A);
    gdt_set(2, 0x92);
    gdt_ptr.limit = sizeof(gdt) - 1;
    gdt_ptr.base = (uint32_t)&gdt;
    gdt_flush(&gdt_ptr);
    for (int i = 0; i < 32; i++) idt_set(i, isr_stub_table[i]);
    for (int i = 0; i < 16; i++) idt_set(32 + i, irq_stub_table[i]);
    idt_ptr.limit = sizeof(idt) - 1;
    idt_ptr.base = (uint32_t)&idt;
    idt_load(&idt_ptr);
    pic_remap();
    pit_init(TICK_HZ);
}

static const char* exception_names[32] = {
    "Divide by zero", "Debug", "NMI", "Breakpoint", "Overflow", "Bound range",
    "Invalid opcode", "Device not available", "Double fault", "Coprocessor overrun",
    "Invalid TSS", "Segment not present", "Stack fault", "General protection",
    "Page fault", "Reserved", "x87 FPU error", "Alignment check", "Machine check",
    "SIMD FP", "Virtualization", "Control protection", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved", "Hypervisor injection",
    "VMM communication", "Security", "Reserved"
};
void exception_handler(int_frame_t* f) {
    kprintf("\n[CPU] exception %u (%s) in process %d '%s' at eip=%p\n",
            f->int_no, exception_names[f->int_no], current->pid, current->name, f->eip);
    if (current->pid == 0) {
        kprintf("[CPU] the null process faulted - system halted\n");
        for (;;) __asm__ volatile ("cli; hlt");
    }
    kprintf("[CPU] terminating process %d\n", current->pid);
    process_set_state(current, PR_TERMINATED);
    resched();
}
void irq_handler(uint32_t irq) {
    if (irq == 4) serial_irq();
    pic_eoi(irq);
    if (irq == 0) sched_tick();
    else sched_check_preempt();
}
