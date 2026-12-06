/* serial.h - Serial port driver interface */
#ifndef SERIAL_H
#define SERIAL_H

#include "types.h"

void serial_init(void);
void serial_putc(char c);
void serial_puts(const char* str);
char serial_getc(void);              /* polling read (used before scheduling starts) */

/* Interrupt-driven input (used once processes exist) */
void serial_enable_rx_irq(void);     /* let COM1 raise IRQ4 when a byte arrives */
void serial_irq(void);               /* IRQ4 handler: move bytes into a buffer */
char console_getc(void);             /* block the calling process until a byte arrives */

/* Formatted output: %d %u %x %s %c %p %%, optional '-', '0' and width */
void kprintf(const char* fmt, ...);

#endif
