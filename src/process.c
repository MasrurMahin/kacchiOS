#include "process.h"
#include "memory.h"
#include "scheduler.h"
#include "interrupt.h"
#include "serial.h"
#include "string.h"

pcb_t proctab[NPROC];
pcb_t* current;

static const char* state_names[PR_NSTATES] = {
    "FREE", "CURRENT", "READY", "BLOCKED", "SLEEPING", "TERMINATED"
};

static const uint8_t legal[PR_NSTATES][PR_NSTATES] = {
     {0,   0,   1,   0,   0,   0},
     {0,   0,   1,   1,   1,   1},
     {0,   1,   0,   0,   0,   1},
     {0,   0,   1,   0,   0,   1},
     {0,   0,   1,   0,   0,   1},
     {1,   0,   0,   0,   0,   0},
};

int process_set_state(pcb_t* p, pstate_t new_state) {
    if (!legal[p->state][new_state]) {
        kprintf("[proc] illegal transition %s -> %s for pid %d\n",
                state_names[p->state], state_names[new_state], p->pid);
        return SYSERR;
    }
    p->state = new_state;
    return OK;
}

void process_init(void) {
    memset(proctab, 0, sizeof(proctab));
    for (int i = 0; i < NPROC; i++) {
        proctab[i].pid = i;
        proctab[i].state = PR_FREE;
    }
    pcb_t* null = &proctab[0];
    strncpy_safe(null->name, "null", PNAME_LEN);
    null->state = PR_CURRENT;
    null->base_prio = null->prio = PRIO_MIN;
    current = null;
}

static void proc_bootstrap(void) {
    irq_enable();
    current->entry(current->arg);
    process_exit();
}
int process_create(const char* name, proc_entry_t entry, void* arg, int prio, size_t stack_size) {
    if (!entry || prio < PRIO_MIN + 1 || prio > PRIO_MAX) return SYSERR;
    if (stack_size == 0) stack_size = DEFAULT_STACK_SIZE;
    uint32_t flags = irq_save();
    process_reap();
    pcb_t* p = NULL;
    for (int i = 1; i < NPROC; i++) {
        if (proctab[i].state == PR_FREE) { p = &proctab[i]; break; }
    }
    uint8_t* stack = p ? stack_alloc(stack_size) : NULL;
    if (!stack) {
        irq_restore(flags);
        return SYSERR;
    }
    int pid = p->pid;
    memset(p, 0, sizeof(*p));
    p->pid = pid;
    p->state = PR_FREE;
    strncpy_safe(p->name, name, PNAME_LEN);
    p->entry = entry;
    p->arg = arg;
    p->base_prio = p->prio = prio;
    p->stack_base = stack;
    p->stack_size = STACK_ROUND(stack_size);
    *(uint32_t*)stack = STACK_CANARY;
    uint32_t* sp = (uint32_t*)(stack + p->stack_size);
    *--sp = 0;
    *--sp = (uint32_t)proc_bootstrap;
    *--sp = 0;
    *--sp = 0;
    *--sp = 0;
    *--sp = 0;
    *--sp = 0x002;
    p->sp = sp;
    process_set_state(p, PR_READY);
    sched_check_preempt();
    irq_restore(flags);
    return pid;
}
void process_exit(void) {
    irq_save();
    process_set_state(current, PR_TERMINATED);
    resched();
    for (;;) __asm__ volatile ("hlt");
}
int process_kill(int pid) {
    if (pid <= 0 || pid >= NPROC) return SYSERR;
    uint32_t flags = irq_save();
    pcb_t* p = &proctab[pid];
    if (p->state == PR_FREE || p->state == PR_TERMINATED) {
        irq_restore(flags);
        return SYSERR;
    }
    if (p == current) process_exit();
    process_set_state(p, PR_TERMINATED);
    irq_restore(flags);
    return OK;
}
int process_reap(void) {
    int reaped = 0;
    uint32_t flags = irq_save();
    for (int i = 1; i < NPROC; i++) {
        pcb_t* p = &proctab[i];
        if (p->state != PR_TERMINATED) continue;
        kfree_all(p->pid);
        stack_free(p->stack_base);
        p->stack_base = NULL;
        p->msg_count = 0;
        process_set_state(p, PR_FREE);
        reaped++;
    }
    irq_restore(flags);
    return reaped;
}
int getpid(void) {
    return current->pid;
}
pcb_t* process_get(int pid) {
    if (pid < 0 || pid >= NPROC || proctab[pid].state == PR_FREE) return NULL;
    return &proctab[pid];
}

pstate_t process_get_state(int pid) {
    if (pid < 0 || pid >= NPROC) return PR_FREE;
    return proctab[pid].state;
}

const char* process_state_name(pstate_t s) {
    return (s < PR_NSTATES) ? state_names[s] : "?";
}
const char* process_get_name(int pid) {
    pcb_t* p = process_get(pid);
    return p ? p->name : NULL;
}

int process_get_priority(int pid) {
    pcb_t* p = process_get(pid);
    return p ? p->prio : SYSERR;
}

int process_set_priority(int pid, int prio) {
    if (pid == 0 || prio < PRIO_MIN + 1 || prio > PRIO_MAX) return SYSERR;
    uint32_t flags = irq_save();
    pcb_t* p = process_get(pid);
    if (!p || p->state == PR_TERMINATED) {
        irq_restore(flags);
        return SYSERR;
    }
    p->base_prio = p->prio = prio;
    sched_check_preempt();
    irq_restore(flags);
    return OK;
}
int process_count(void) {
    int n = 0;
    for (int i = 0; i < NPROC; i++) if (proctab[i].state != PR_FREE) n++;
    return n;
}
int process_stack_ok(int pid) {
    pcb_t* p = process_get(pid);
    if (!p || !p->stack_base) return 1;
    return *(uint32_t*)p->stack_base == STACK_CANARY;
}
void process_print_table(void) {
    kprintf("PID  NAME            STATE       PRIO  BASE  CPU(ticks)  STACK   MSGS\n");
    for (int i = 0; i < NPROC; i++) {
        pcb_t* p = &proctab[i];
        if (p->state == PR_FREE) continue;
        kprintf("%-4d %-15s %-11s %-5d %-5d %-11u %-7s %u\n",
                p->pid, p->name, state_names[p->state], p->prio, p->base_prio,
                p->cpu_ticks, process_stack_ok(i) ? "ok" : "SMASHED", p->msg_count);
    }
}
int send(int pid, int32_t value) {
    uint32_t flags = irq_save();
    pcb_t* p = process_get(pid);
    if (!p || pid == 0 || p->state == PR_TERMINATED || p->msg_count == MSGQ_LEN) {
        irq_restore(flags);
        return SYSERR;
    }
    uint32_t tail = (p->msg_head + p->msg_count) % MSGQ_LEN;
    p->msgq[tail].value = value;
    p->msgq[tail].sender = current->pid;
    p->msg_count++;
    if (p->state == PR_BLOCKED) {
        process_set_state(p, PR_READY);
        sched_check_preempt();
    }
    irq_restore(flags);
    return OK;
}
int try_receive(int32_t* value, int32_t* sender) {
    uint32_t flags = irq_save();
    if (current->msg_count == 0) {
        irq_restore(flags);
        return SYSERR;
    }
    message_t m = current->msgq[current->msg_head];
    current->msg_head = (current->msg_head + 1) % MSGQ_LEN;
    current->msg_count--;
    irq_restore(flags);
    if (value) *value = m.value;
    if (sender) *sender = m.sender;
    return OK;
}
int32_t receive(int32_t* sender) {
    int32_t value;
    uint32_t flags = irq_save();
    while (try_receive(&value, sender) != OK) {
        process_set_state(current, PR_BLOCKED);
        resched();
    }
    irq_restore(flags);
    return value;
}
