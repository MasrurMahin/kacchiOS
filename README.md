# 🍚 kacchiOS

A minimal, educational bare-metal operating system for x86, extended with a
**memory manager**, a **process manager** and a **preemptive scheduler**
(CSE 3202 Operating Systems Sessional lab project).

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-x86-lightgrey.svg)]()

📘 **Documentation:** <https://shu-vro.github.io/kacchiOS/> explains the whole
code base, from basic OS concepts to every function, with diagrams and
step-by-step walkthroughs.

## Features

| Component | What it does | Files |
|---|---|---|
| Boot | Multiboot entry, 16 KB boot stack, BSS clearing | `src/boot.S`, `src/link.ld` |
| Interrupts | Flat GDT, IDT for 32 CPU exceptions + 16 IRQs, PIC remap, 100 Hz PIT timer | `src/interrupt.c`, `src/isr.S` |
| Serial console | COM1 driver, interrupt-driven input buffer, `kprintf` | `src/serial.c` |
| **Memory manager** | Kernel heap with **best-fit** allocation, block splitting and **coalescing**; per-process stacks from a slot pool; all memory of a process is freed when it terminates | `src/memory.c` |
| **Process manager** | Process table (PCBs), creation, termination, checked **state transitions** (`CURRENT`, `READY`, `TERMINATED` + `BLOCKED`, `SLEEPING`), utility functions, **IPC** message queues | `src/process.c` |
| **Scheduler** | Preemptive **priority scheduling with round robin**, **configurable time quantum**, **aging**, **context switch** in assembly | `src/scheduler.c`, `src/ctxsw.S` |
| Shell | Interactive commands and demo processes | `src/shell.c` |

## Quick start

```bash
# Ubuntu/Debian
sudo apt-get install build-essential qemu-system-x86 gcc-multilib
# macOS
brew install qemu i686-elf-gcc i686-elf-binutils

cd src
make          # build kernel.elf
make run      # boot it in QEMU (serial console in this terminal)
make test     # boot it, type commands automatically, check the output
```

Inside QEMU, quit with `shutdown` (or <kbd>Ctrl</kbd>+<kbd>C</kbd> in the terminal).

```
kacchiOS> help
kacchiOS> run aging          # aging lets a low-priority process run despite a CPU hog
kacchiOS> run ipc            # producer/consumer over message passing
kacchiOS> run mem            # best fit, coalescing, leak reclaimed at exit
kacchiOS> ps                 # process table
kacchiOS> quantum 2          # change the time slice at run time
```

## Shell commands

| Command | Description |
|---|---|
| `help` | List commands |
| `ps` | Process table: pid, name, state, effective/base priority, CPU ticks, stack canary, queued messages |
| `mem` | Heap and stack usage, heap block list |
| `run <demo> [prio]` | Start a demo: `hog`, `counter`, `ipc`, `listener`, `mem`, `aging`, `crash` |
| `kill <pid>` | Terminate a process |
| `prio <pid> <n>` | Change a priority (1–31) |
| `send <pid> <n>` | Send a message to a process |
| `quantum [ticks]` | Show or set the time quantum (1 tick = 10 ms) |
| `aging [on\|off]` | Show or toggle aging |
| `stats` | Uptime, ticks, context switches |
| `memtest` | Run the allocator self-test |
| `shutdown` | Power off QEMU |

## Project structure

```
kacchiOS/
├── src/
│   ├── boot.S          # Multiboot header, stack, jump to kmain
│   ├── link.ld         # Linker script (kernel at 1 MB)
│   ├── kernel.c        # kmain: init everything, start shell, become null process
│   ├── interrupt.c/h   # GDT, IDT, PIC, PIT, exception and IRQ handlers
│   ├── isr.S           # Interrupt entry stubs
│   ├── memory.c/h      # Memory manager (heap + stacks)
│   ├── process.c/h     # Process manager (PCB table, states, IPC)
│   ├── scheduler.c/h   # Scheduler (priority, round robin, quantum, aging)
│   ├── ctxsw.S         # Context switch
│   ├── serial.c/h      # COM1 driver, input buffer, kprintf
│   ├── shell.c/h       # Shell and demo processes
│   ├── string.c/h      # String/memory helpers
│   ├── io.h, types.h   # Port I/O, basic types
│   └── Makefile
├── tests/qemu_test.py  # End-to-end test in QEMU
├── diy/                # Documentation site (published to GitHub Pages)
└── README.md
```

## Documentation site

The site in `diy/` is plain HTML. Its generator indexes every source file and
fails if a page refers to code that no longer exists:

```bash
bun diy/build.ts      # writes diy/assets/data.js
open diy/index.html
```

GitHub Actions rebuilds and publishes it on every push to `main`.

Changed code that a `diy/` page explains? Update that page too; the generator must pass.

## Team

Who owns, presents and answers for each part: see [TEAM.md](TEAM.md).

- [@shu-vro](https://github.com/shu-vro)
- [@Sadab-Kibria](https://github.com/Sadab-Kibria)
- [@MasrurMahin](https://github.com/MasrurMahin)
- [@Rafiul-Ovi](https://github.com/Rafiul-Ovi)
- [@tanjid303](https://github.com/tanjid303)
- [@noushadjaman](https://github.com/noushadjaman)

## Acknowledgments

- Base system by [farhan-shakib/kacchiOS](https://github.com/farhan-shakib/kacchiOS)
- Inspired by [XINU](https://xinu.cs.purdue.edu/) and the [OSDev Wiki](https://wiki.osdev.org/)

## License

MIT, see [LICENSE](LICENSE).
