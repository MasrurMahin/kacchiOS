/* serial.h - Serial port driver interface */
#ifndef SERIAL_H
#define SERIAL_H

#include "types.h"

void serial_init(void);
void serial_putc(char c);
void serial_puts(const char* str);
char serial_getc(void);              /* polling read (used before scheduling starts) */

/* Formatted output: %d %u %x %s %c %p %%, optional '-', '0' and width */
void kprintf(const char* fmt, ...);

#endif
