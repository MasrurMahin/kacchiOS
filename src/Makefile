# Makefile for kacchiOS
# Uses an i686-elf cross compiler when installed (macOS: brew install i686-elf-gcc),
# otherwise the host gcc in 32-bit mode (Linux: apt install gcc-multilib).
ifneq ($(shell command -v i686-elf-gcc 2>/dev/null),)
CC = i686-elf-gcc
LD = i686-elf-ld
AS = i686-elf-as
else
CC = gcc
LD = ld
AS = as
endif

CFLAGS = -m32 -ffreestanding -O2 -g -Wall -Wextra -nostdinc \
         -fno-builtin -fno-stack-protector -fno-pie -fno-pic -I.
ASFLAGS = --32
LDFLAGS = -m elf_i386

OBJS = boot.o kernel.o serial.o \
       string.o interrupt.o isr.o \
       memory.o process.o scheduler.o \
       ctxsw.o

all: kernel.elf

kernel.elf: $(OBJS) link.ld
	$(LD) $(LDFLAGS) -T link.ld -o $@ $(OBJS)

%.o: %.c *.h
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(AS) $(ASFLAGS) $< -o $@

run: kernel.elf
	qemu-system-i386 -kernel kernel.elf -m 64M -serial stdio -display none

run-vga: kernel.elf
	qemu-system-i386 -kernel kernel.elf -m 64M -serial mon:stdio

# QEMU waits (-S) for a debugger on port 1234 (-s); the console stays in this terminal
debug: kernel.elf
	@echo "Waiting for GDB on port 1234. In another terminal run:"
	@echo "  gdb -ex 'target remote localhost:1234' -ex 'symbol-file kernel.elf'"
	qemu-system-i386 -kernel kernel.elf -m 64M -serial stdio -display none -s -S

clean:
	rm -f *.o kernel.elf

# Boot in QEMU, type commands, check the output (needs python3 and qemu)
test: kernel.elf
	python3 ../tests/qemu_test.py kernel.elf

.PHONY: all run run-vga debug clean test
