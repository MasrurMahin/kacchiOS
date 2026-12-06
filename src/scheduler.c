#include "scheduler.h"
#include "process.h"
#include "interrupt.h"
#include "serial.h"
static uint32_t quantum = DEFAULT_QUANTUM;
static uint32_t quantum_left = DEFAULT_QUANTUM;
static volatile uint32_t ticks;
static uint32_t switches;
void scheduler_init(void) {
    quantum_left = quantum;
    kprintf("[sched] priority + round robin, quantum %u ticks (%u ms)\n",
            quantum, quantum * 1000 / TICK_HZ);
}
static pcb_t* pick_next(int after) {
    pcb_t* best = NULL;
    for (int k = 1; k <= NPROC; k++) {
        pcb_t* p = &proctab[(after + k) % NPROC];
        if (p->state == PR_READY && (!best || p->prio > best->prio)) best = p;
    }
    return best;
}
void resched(void) {
    pcb_t* old = current;
    pcb_t* next = pick_next(old->pid);

    if (old->state == PR_CURRENT) {
        if (!next || next->prio < old->prio) {
            quantum_left = quantum;
            return;
        }
        process_set_state(old, PR_READY);
        old->wait_ticks = 0;
    }
    if (!next) {
        kprintf("[sched] no runnable process - halting\n");
        for (;;) __asm__ volatile ("cli; hlt");
    }
    process_set_state(next, PR_CURRENT);
    next->prio = next->base_prio;
    next->wait_ticks = 0;
    quantum_left = quantum;
    current = next;
    if (next != old) {
        switches++;
        ctxsw(&old->sp, next->sp);
    }
}
void sched_check_preempt(void) {
    pcb_t* best = pick_next(current->pid);
    if (best && best->prio > current->prio) resched();
}
void sched_tick(void) {
    ticks++;
    current->cpu_ticks++;
    if (quantum_left > 0) quantum_left--;
    if (quantum_left == 0) resched();
}
void yield(void) {
    uint32_t flags = irq_save();
    resched();
    irq_restore(flags);
}
int sched_set_quantum(uint32_t t) {
    if (t == 0 || t > 1000) return SYSERR;
    uint32_t flags = irq_save();
    quantum = t;
    if (quantum_left > quantum) quantum_left = quantum;
    irq_restore(flags);
    return OK;
}
uint32_t sched_get_quantum(void)  { return quantum; }
uint32_t sched_get_ticks(void)    { return ticks; }
uint32_t sched_get_switches(void) { return switches; }
