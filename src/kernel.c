/* kernel.c - Kernel entry: initialise everything, start the shell,
 *            then become the null process. */
#include "types.h"
#include "serial.h"
#include "interrupt.h"
#include "memory.h"
#include "process.h"
#include "scheduler.h"
#include "shell.h"

void kmain(void) {
    /* Initialize hardware */
    serial_init();

    /* Print welcome message */
    serial_puts("\n");
    serial_puts("========================================\n");
    serial_puts("    kacchiOS - Minimal Baremetal OS\n");
    serial_puts("========================================\n");
    serial_puts("Hello from kacchiOS!\n");

    /* Interrupts stay disabled (cli in boot.S) until everything is ready */
    interrupts_init();
    memory_init();
    mem_selftest();
    process_init();           /* this code is now pid 0, the null process */
    scheduler_init();
    serial_enable_rx_irq();

    serial_puts("Running null process...\n\n");
    if (process_create("shell", shell_main, NULL, PRIO_MAX, 8192) == SYSERR) {
        kprintf("[kernel] could not create the shell\n");
    }
    /* process_create() has already switched to the shell, because it
       outranks us. The shell enabled interrupts in proc_bootstrap(), ran
       until it blocked waiting for input, and switched back here. We resume
       with interrupts off, so turn them on for good. */
    irq_enable();

    /* The null process: runs only when no other process is READY.
       It recycles terminated processes and halts the CPU until the next
       interrupt, so an idle system does not burn host CPU. */
    for (;;) {
        process_reap();
        __asm__ volatile ("hlt");
    }
}
