#include "shell.h"
#include "serial.h"
#include "string.h"
#include "io.h"
#include "memory.h"
#include "process.h"
#include "scheduler.h"
#include "interrupt.h"
#define MAX_INPUT 128
#define MAX_ARGS  4

static void demo_hog(void* arg) {
    uint32_t limit = (uint32_t)arg ? (uint32_t)arg : 300;
    uint32_t last = 0;
    kprintf("[%s %d] started, needs %u ticks of CPU\n", current->name, getpid(), limit);
    while (current->cpu_ticks < limit) {
        if (current->cpu_ticks / 50 != last) {
            last = current->cpu_ticks / 50;
            kprintf("[%s %d] cpu=%u ticks, uptime=%u\n", current->name, getpid(),
                    current->cpu_ticks, sched_get_ticks());
        }
    }
    kprintf("[%s %d] done\n", current->name, getpid());
}
static void demo_counter(void* arg) {
    (void)arg;
    for (int i = 1; i <= 5; i++) {
        kprintf("[counter %d] %d\n", getpid(), i);
        sleep_ms(500);
    }
}
static void demo_consumer(void* arg) {
    int n = (int)arg;
    for (int i = 0; i < n; i++) {
        int32_t from;
        int32_t v = receive(&from);
        kprintf("[consumer %d] got %d from pid %d\n", getpid(), v, from);
    }
    kprintf("[consumer %d] done\n", getpid());
}
static void demo_producer(void* arg) {
    int to = (int)arg;
    for (int i = 1; i <= 5; i++) {
        while (send(to, i * i) == SYSERR) {
            pcb_t* c = process_get(to);
            if (!c || c->state == PR_TERMINATED) {
                kprintf("[producer %d] consumer %d is gone, stopping\n", getpid(), to);
                return;
            }
            sleep_ms(10);
        }
        kprintf("[producer %d] sent %d to pid %d\n", getpid(), i * i, to);
        sleep_ms(200);
    }
}
static void demo_listener(void* arg) {
    (void)arg;
    for (;;) {
        int32_t from;
        int32_t v = receive(&from);
        kprintf("[listener %d] message %d from pid %d\n", getpid(), v, from);
    }
}
static void demo_mem(void* arg) {
    (void)arg;
    int me = getpid();
    char* a = kmalloc(100);
    char* b = kmalloc(200);
    char* c = kmalloc(300);
    kprintf("[mem %d] a=%p (100)  b=%p (200)  c=%p (300)\n", me, a, b, c);
    kfree(b);
    kprintf("[mem %d] freed b\n", me);
    char* d = kmalloc(150);
    kprintf("[mem %d] d=%p (150) -> best fit %s b's hole\n", me, d, d == b ? "reused" : "did not reuse");
    kfree(a);
    kfree(d);
    kprintf("[mem %d] freed a and d (neighbours merge into one free block)\n", me);
    kprintf("[mem %d] exiting WITHOUT freeing c; the kernel reclaims it\n", me);
    mem_print();
}
static uint32_t ticks_away(void) {
    uint32_t flags = irq_save();
    uint32_t away = sched_get_ticks() - current->cpu_ticks;
    irq_restore(flags);
    return away;
}
static void demo_low(void* arg) {
    (void)arg;
    for (int i = 1; i <= 3; i++) {
        kprintf("[low %d] got the CPU at tick %u (round %d)\n", getpid(), sched_get_ticks(), i);
        uint32_t away = ticks_away();
        uint32_t start = current->cpu_ticks;
        while (ticks_away() == away && current->cpu_ticks - start < 20) { }
    }
    kprintf("[low %d] done\n", getpid());
}
static void demo_crash(void* arg) {
    (void)arg;
    kprintf("[crash %d] dividing by zero...\n", getpid());
    uint32_t eax = 1;
    __asm__ volatile ("xorl %%edx, %%edx; divl %%ecx" : "+a"(eax) : "c"(0) : "edx");
    kprintf("[crash %d] unreachable\n", getpid());
}
static int spawn(const char* name, proc_entry_t fn, void* arg, int prio) {
    int pid = process_create(name, fn, arg, prio, 0);
    if (pid == SYSERR) kprintf("could not create '%s' (table or stack memory full)\n", name);
    else kprintf("created '%s' pid %d priority %d\n", name, pid, prio);
    return pid;
}

static void cmd_help(void) {
    kprintf("Commands:\n"
            "  help                 this list\n"
            "  ps                   process table\n"
            "  mem                  heap and stack usage\n"
            "  run <demo> [prio]    start a demo process (prio 1-31, default 10)\n"
            "      demos: hog counter ipc listener mem aging crash\n"
            "  kill <pid>           terminate a process\n"
            "  prio <pid> <n>       change priority\n"
            "  send <pid> <n>       send a message to a process\n"
            "  quantum [ticks]      show or set the time quantum (1 tick = %u ms)\n"
            "  aging [on|off]       show or toggle aging\n"
            "  stats                ticks, context switches, uptime\n"
            "  memtest              rerun the allocator self-test\n"
            "  shutdown             power off (QEMU)\n", 1000 / TICK_HZ);
}
static void cmd_run(int argc, char** argv) {
    if (argc < 2) { kprintf("usage: run <demo> [prio]\n"); return; }
    int prio = argc >= 3 ? atoi(argv[2]) : 10;
    if (prio < 1 || prio > PRIO_MAX) { kprintf("priority must be 1-%d\n", PRIO_MAX); return; }
    const char* d = argv[1];
    if (!strcmp(d, "hog"))           spawn("hog", demo_hog, NULL, prio);
    else if (!strcmp(d, "counter"))  spawn("counter", demo_counter, NULL, prio);
    else if (!strcmp(d, "listener")) spawn("listener", demo_listener, NULL, prio);
    else if (!strcmp(d, "mem"))      spawn("memdemo", demo_mem, NULL, prio);
    else if (!strcmp(d, "crash"))    spawn("crash", demo_crash, NULL, prio);
    else if (!strcmp(d, "ipc")) {
        int c = spawn("consumer", demo_consumer, (void*)5, prio);
        if (c != SYSERR) spawn("producer", demo_producer, (void*)c, prio);
    } else if (!strcmp(d, "aging")) {
        kprintf("aging is %s: 'low' (prio 2) competes with a CPU hog (prio 20)\n",
                sched_get_aging() ? "ON" : "OFF");
        spawn("hog-hi", demo_hog, (void*)600, 20);
        spawn("low", demo_low, NULL, 2);
    } else {
        kprintf("unknown demo '%s'\n", d);
    }
}
static void cmd_stats(void) {
    uint32_t t = sched_get_ticks();
    kprintf("uptime %u.%02u s, %u ticks, %u context switches, quantum %u, aging %s, %d processes\n",
            t / TICK_HZ, t % TICK_HZ, t, sched_get_switches(), sched_get_quantum(),
            sched_get_aging() ? "on" : "off", process_count());
}

static void execute(int argc, char** argv) {
    const char* c = argv[0];
    if (!strcmp(c, "help"))         cmd_help();
    else if (!strcmp(c, "ps"))      process_print_table();
    else if (!strcmp(c, "mem"))     mem_print();
    else if (!strcmp(c, "run"))     cmd_run(argc, argv);
    else if (!strcmp(c, "stats"))   cmd_stats();
    else if (!strcmp(c, "memtest")) {
        mem_stats_t s;
        mem_get_stats(&s);
        if (s.used_blocks) kprintf("memtest needs an empty heap (%u blocks in use)\n", s.used_blocks);
        else mem_selftest();
    }
    else if (!strcmp(c, "kill")) {
        if (argc < 2) { kprintf("usage: kill <pid>\n"); return; }
        int pid = atoi(argv[1]);
        if (pid == getpid()) kprintf("the shell cannot kill itself\n");
        else if (process_kill(pid) == OK) kprintf("killed pid %d\n", pid);
        else kprintf("cannot kill pid %d\n", pid);
    }
    else if (!strcmp(c, "prio")) {
        if (argc < 3) { kprintf("usage: prio <pid> <n>\n"); return; }
        if (process_set_priority(atoi(argv[1]), atoi(argv[2])) == OK) kprintf("ok\n");
        else kprintf("failed (pid must exist, priority 1-%d)\n", PRIO_MAX);
    }
    else if (!strcmp(c, "send")) {
        if (argc < 3) { kprintf("usage: send <pid> <n>\n"); return; }
        if (send(atoi(argv[1]), atoi(argv[2])) == OK) kprintf("sent\n");
        else kprintf("send failed (no such process or its queue is full)\n");
    }
    else if (!strcmp(c, "quantum")) {
        if (argc >= 2 && sched_set_quantum((uint32_t)atoi(argv[1])) != OK) {
            kprintf("quantum must be 1-1000 ticks\n");
            return;
        }
        kprintf("quantum = %u ticks (%u ms)\n", sched_get_quantum(), sched_get_quantum() * 1000 / TICK_HZ);
    }
    else if (!strcmp(c, "aging")) {
        if (argc >= 2) {
            if (!strcmp(argv[1], "on")) sched_set_aging(1);
            else if (!strcmp(argv[1], "off")) sched_set_aging(0);
            else { kprintf("usage: aging [on|off]\n"); return; }
        }
        kprintf("aging is %s\n", sched_get_aging() ? "on" : "off");
    }
    else if (!strcmp(c, "shutdown")) {
        kprintf("bye\n");
        outw(0x604, 0x2000);
        for (;;) __asm__ volatile ("cli; hlt");
    }
    else kprintf("unknown command '%s' (try 'help')\n", c);
}
static int read_line(char* buf, int max) {
    int pos = 0;
    for (;;) {
        char c = console_getc();
        if (c == '\r' || c == '\n') {
            buf[pos] = '\0';
            serial_puts("\n");
            return pos;
        } else if ((c == '\b' || c == 0x7F) && pos > 0) {
            pos--;
            serial_puts("\b \b");
        } else if (c >= 32 && c < 127 && pos < max - 1) {
            buf[pos++] = c;
            serial_putc(c);
        }
    }
}
static int split(char* line, char** argv) {
    int argc = 0;
    while (*line && argc < MAX_ARGS) {
        while (*line == ' ') *line++ = '\0';
        if (!*line) break;
        argv[argc++] = line;
        while (*line && *line != ' ') line++;
    }
    return argc;
}
void shell_main(void* arg) {
    (void)arg;
    char line[MAX_INPUT];
    char* argv[MAX_ARGS];
    kprintf("kacchiOS shell (pid %d). Type 'help' for commands.\n", getpid());
    for (;;) {
        serial_puts("kacchiOS> ");
        read_line(line, MAX_INPUT);
        int argc = split(line, argv);
        if (argc > 0) execute(argc, argv);
    }
}
