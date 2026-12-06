# Team work plan

Viva marks are individual, so every member owns one area: they study its
code and documentation until they can explain and change it, present it in
the demo, and answer viva questions on it. Everyone should still understand
the whole system at the level of [OS concepts from zero](https://shu-vro.github.io/kacchiOS/concepts.html)
and [Architecture](https://shu-vro.github.io/kacchiOS/architecture.html).

Changes in an area go through its owner, committed from the owner's own
GitHub account.

Only work added in this project is assigned. The starter code from
[farhan-shakib/kacchiOS](https://github.com/farhan-shakib/kacchiOS) (Multiboot
boot code, linker script, Makefile, the polling serial driver, `io.h`,
`types.h` and the original echo loop) is the shared base, not anyone's work.
The documentation sidebar marks the pages about new files with a NEW badge.

| Member | Area | Files | Docs to master |
|---|---|---|---|
| [@shu-vro](https://github.com/shu-vro) | Interrupts and context switch | `src/interrupt.c/h`, `src/isr.S`, `src/ctxsw.S` | [interrupts](https://shu-vro.github.io/kacchiOS/interrupts.html), [context switch](https://shu-vro.github.io/kacchiOS/ctxsw.html), [Life of a timer tick](https://shu-vro.github.io/kacchiOS/life-of-a-tick.html) |
| [@Sadab-Kibria](https://github.com/Sadab-Kibria) | Memory manager: heap | `src/memory.c` (`kmalloc`, `kfree`, `kfree_all`, self-test), `src/memory.h` | [heap allocator](https://shu-vro.github.io/kacchiOS/memory.html) |
| [@MasrurMahin](https://github.com/MasrurMahin) | Memory manager: stacks; process creation and termination | `src/memory.c` (`stack_alloc`, `stack_free`), `src/process.c` (`process_create`, `process_exit`, `process_kill`, `process_reap`) | [stack allocator](https://shu-vro.github.io/kacchiOS/stacks.html), [process manager](https://shu-vro.github.io/kacchiOS/process.html) |
| [@Rafiul-Ovi](https://github.com/Rafiul-Ovi) | Process table, states, utilities, IPC | `src/process.h`, `src/process.c` (state machine, utility functions, `send`/`receive`) | [process manager](https://shu-vro.github.io/kacchiOS/process.html), [message passing](https://shu-vro.github.io/kacchiOS/ipc.html) |
| [@tanjid303](https://github.com/tanjid303) | Scheduler: policy, quantum, aging, sleep | `src/scheduler.c`, `src/scheduler.h` | [scheduler](https://shu-vro.github.io/kacchiOS/scheduler.html) |
| [@noushadjaman](https://github.com/noushadjaman) | Interrupt-driven console input, `kprintf`, shell, demos, testing | `src/shell.c/h`, `tests/qemu_test.py`; the additions to `src/serial.c` (input buffer, `console_getc`, `kprintf`) and `src/string.c` (`memset`, `memcpy`, `strncpy_safe`, `atoi`) | [serial console](https://shu-vro.github.io/kacchiOS/serial.html), [kmain and shell](https://shu-vro.github.io/kacchiOS/kernel-shell.html), [Shell commands](https://shu-vro.github.io/kacchiOS/shell-commands.html), [Testing](https://shu-vro.github.io/kacchiOS/testing.html) |

## Checklist items per owner

| Checklist item | Owner |
|---|---|
| Stack, heap allocation | Sadab-Kibria (heap), MasrurMahin (stack) |
| Stack deallocation | MasrurMahin |
| Heap deallocation | Sadab-Kibria |
| Optimized memory allocation (best fit, coalescing) | Sadab-Kibria |
| Process table | Rafiul-Ovi |
| Process creation | MasrurMahin |
| State transition | Rafiul-Ovi |
| Process termination | MasrurMahin |
| Utility functions | Rafiul-Ovi |
| Add more states (BLOCKED, SLEEPING) | Rafiul-Ovi, with noushadjaman (`console_getc` blocks on a key) |
| Inter-process communication | Rafiul-Ovi |
| Clear policy to schedule | tanjid303 |
| Configurable time quantum | tanjid303 |
| Implement aging | tanjid303 |
| Context switch | shu-vro |

Every item above is also demonstrated from the shell and checked by the
QEMU test, so all 15 need noushadjaman's `shell.c` demos, `kprintf` output
and `tests/qemu_test.py` assertions to be presentable. His own area -
interrupt-driven console input, `kprintf`, the shell and the test harness -
is the layer the checklist is shown through rather than an item of its own.

See [Checklist mapping](https://shu-vro.github.io/kacchiOS/checklist.html)
for the code behind each item.

## Demo order (about 10 minutes)

Follow the guided demo on [Shell commands](https://shu-vro.github.io/kacchiOS/shell-commands.html).
Each owner runs and explains their part:

1. shu-vro: `run crash` (the exception kills only that process), then how the timer interrupt and `ctxsw` switch processes
2. Rafiul-Ovi: `ps`, the states, `run listener` + `send`, `run ipc`
3. MasrurMahin: `run counter`, `kill`, `ps` after reaping, `mem` stack slots
4. Sadab-Kibria: `run mem`, `mem`, `memtest`
5. tanjid303: `run hog` twice, `quantum 2`, `aging off` / `run aging`, `aging on` / `run aging`
6. noushadjaman: `help`, `stats`, `make test`

## Viva preparation

Each owner answers the questions about their area on
[Viva questions](https://shu-vro.github.io/kacchiOS/viva.html) without
looking. Then the team quizzes each other across areas.

## Still to prepare for submission

- `docs/Checklist.pdf`, `docs/Project_Report.pdf`
- `docs/Individual_Contribution.pdf`: each member writes their own section,
  describing what they actually did
- `video/Demo_Video.mp4`
- `Series_XX_Section_X_Group_XX_kacchiOS.zip` in the required layout
