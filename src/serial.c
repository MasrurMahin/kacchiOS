/* serial.c - Serial port driver (COM1) */
#include "serial.h"
#include "io.h"
#include "interrupt.h"
#include "process.h"
#include "scheduler.h"

#define COM1 0x3F8   /* I/O port base address for COM1 */

/*
You can find more information here: https://caro.su/msx/ocm_de1/16550.pdf

Your Keyboard
    ↓
Terminal (stdin)
    ↓
QEMU (-serial stdio)
    ↓
Emulated COM1 port (0x3F8)
    ↓
serial_getc() reads from COM1
    ↓
Your OS receives the character

If you want real keyboard input, you'd need to add a keyboard driver.
*/

void serial_init(void) {
    outb(COM1 + 1, 0x00);    /* Disable interrupts */
    outb(COM1 + 3, 0x80);    /* Enable DLAB (set baud rate divisor) */
    outb(COM1 + 0, 0x03);    /* Divisor low byte (38400 baud) */
    outb(COM1 + 1, 0x00);    /* Divisor high byte */
    outb(COM1 + 3, 0x03);    /* 8 bits, no parity, 1 stop bit */
    outb(COM1 + 2, 0xC7);    /* Enable FIFO, clear, 14-byte threshold */
    outb(COM1 + 4, 0x0B);    /* DTR, RTS and OUT2 (OUT2 lets the UART raise IRQ4) */
}

static int is_transmit_empty(void) {
    return inb(COM1 + 5) & 0x20;
}

void serial_putc(char c) {
    if (c == '\n') {
        serial_putc('\r');  /* Add carriage return */
    }
    while (!is_transmit_empty());
    outb(COM1, c);
}

void serial_puts(const char* str) {
    while (*str) {
        serial_putc(*str++);
    }
}

static int serial_received(void) {
    return inb(COM1 + 5) & 0x01;
}

char serial_getc(void) {
    while (!serial_received());
    return inb(COM1);
}

/* ------------------------------------------------------------------ */
/* Interrupt-driven input                                              */
/* ------------------------------------------------------------------ */

#define RX_BUF_SIZE 128

static char rx_buf[RX_BUF_SIZE];
static uint32_t rx_head;          /* next slot the IRQ handler writes */
static uint32_t rx_tail;          /* next slot console_getc reads */
static pcb_t* rx_waiter;          /* process blocked in console_getc, if any */

void serial_enable_rx_irq(void) {
    outb(COM1 + 1, 0x01);         /* IER bit 0: "received data available" */
}

/* Runs inside the IRQ4 handler with interrupts disabled */
void serial_irq(void) {
    while (serial_received()) {
        char c = inb(COM1);
        uint32_t next = (rx_head + 1) % RX_BUF_SIZE;
        if (next != rx_tail) {    /* drop the byte if the buffer is full */
            rx_buf[rx_head] = c;
            rx_head = next;
        }
    }
    if (rx_waiter && rx_waiter->state == PR_BLOCKED) {
        process_set_state(rx_waiter, PR_READY);
    }
    rx_waiter = NULL;
}

char console_getc(void) {
    uint32_t flags = irq_save();
    while (rx_head == rx_tail) {
        /* Nothing typed yet: sleep in BLOCKED state instead of spinning */
        rx_waiter = current;
        process_set_state(current, PR_BLOCKED);
        resched();
    }
    char c = rx_buf[rx_tail];
    rx_tail = (rx_tail + 1) % RX_BUF_SIZE;
    irq_restore(flags);
    return c;
}

/* ------------------------------------------------------------------ */
/* kprintf                                                             */
/* ------------------------------------------------------------------ */

typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, type)   __builtin_va_arg(ap, type)
#define va_end(ap)         __builtin_va_end(ap)

static void put_padded(const char* s, int width, int left, char pad) {
    int len = 0;
    while (s[len]) len++;
    if (!left) for (int i = len; i < width; i++) serial_putc(pad);
    serial_puts(s);
    if (left) for (int i = len; i < width; i++) serial_putc(' ');
}

/* Write value in the given base into buf (big enough for 32-bit + sign) */
static void utoa(uint32_t value, uint32_t base, int negative, char* buf) {
    char tmp[12];
    int n = 0;
    do {
        tmp[n++] = "0123456789abcdef"[value % base];
        value /= base;
    } while (value);
    if (negative) tmp[n++] = '-';
    while (n) *buf++ = tmp[--n];
    *buf = '\0';
}

void kprintf(const char* fmt, ...) {
    char num[16];
    va_list ap;
    /* Print the whole line with interrupts off so processes never interleave */
    uint32_t flags = irq_save();
    va_start(ap, fmt);
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            serial_putc(*fmt);
            continue;
        }
        fmt++;
        int left = 0, width = 0;
        char pad = ' ';
        if (*fmt == '-') { left = 1; fmt++; }
        if (*fmt == '0') { pad = '0'; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        switch (*fmt) {
        case 'd': {
            int v = va_arg(ap, int);
            if (v < 0 && pad == '0') {          /* "-0005": sign before the zeros */
                serial_putc('-');
                utoa((uint32_t)(-(v + 1)) + 1, 10, 0, num);
                put_padded(num, width > 0 ? width - 1 : 0, left, pad);
            } else {
                utoa(v < 0 ? (uint32_t)(-(v + 1)) + 1 : (uint32_t)v, 10, v < 0, num);
                put_padded(num, width, left, pad);
            }
            break;
        }
        case 'u': utoa(va_arg(ap, uint32_t), 10, 0, num); put_padded(num, width, left, pad); break;
        case 'x': utoa(va_arg(ap, uint32_t), 16, 0, num); put_padded(num, width, left, pad); break;
        case 'p': serial_puts("0x"); utoa(va_arg(ap, uint32_t), 16, 0, num); put_padded(num, 8, 0, '0'); break;
        case 's': { const char* s = va_arg(ap, const char*); put_padded(s ? s : "(null)", width, left, ' '); break; }
        case 'c': serial_putc((char)va_arg(ap, int)); break;
        case '%': serial_putc('%'); break;
        case '\0': fmt--; break;   /* lone '%' at end of string */
        default: serial_putc('%'); serial_putc(*fmt); break;
        }
    }
    va_end(ap);
    irq_restore(flags);
}
