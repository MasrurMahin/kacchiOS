#include "process.h"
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
