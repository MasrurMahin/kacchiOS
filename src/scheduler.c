#include "scheduler.h"
#include "process.h"
#include "interrupt.h"
#include "serial.h"
static uint32_t quantum = DEFAULT_QUANTUM;
static uint32_t quantum_left = DEFAULT_QUANTUM;
static int aging_enabled = 1;
static volatile uint32_t ticks;
static uint32_t switches;
void scheduler_init(void) {
    quantum_left = quantum;
    kprintf("[sched] priority + round robin, quantum %u ticks (%u ms), aging %s\n",
            quantum, quantum * 1000 / TICK_HZ, aging_enabled ? "on" : "off");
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
    int woke = 0;
    ticks++;
    current->cpu_ticks++;
    for (int i = 0; i < NPROC; i++) {
        pcb_t* p = &proctab[i];
        if (p->state == PR_SLEEPING) {
            if (--p->sleep_ticks == 0) {
                process_set_state(p, PR_READY);
                p->wait_ticks = 0;
                woke = 1;
            }
        } else if (p->state == PR_READY && aging_enabled && p->pid != 0) {
            if (++p->wait_ticks >= AGING_INTERVAL) {
                p->wait_ticks = 0;
                if (p->prio < AGING_CAP) {
                    p->prio += AGING_STEP;
                    if (p->prio > AGING_CAP) p->prio = AGING_CAP;
                }
            }
        }
    }
    if (quantum_left > 0) quantum_left--;
    if (quantum_left == 0) resched();
    else if (woke) sched_check_preempt();
}
void yield(void) {
    uint32_t flags = irq_save();
    resched();
    irq_restore(flags);
}
void sleep_ticks(uint32_t t) {
    if (t == 0) {
        yield();
        return;
    }
    uint32_t flags = irq_save();
    current->sleep_ticks = t;
    process_set_state(current, PR_SLEEPING);
    resched();
    irq_restore(flags);
}
void sleep_ms(uint32_t ms) {
    sleep_ticks((ms / 1000) * TICK_HZ + ((ms % 1000) * TICK_HZ + 999) / 1000);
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
void     sched_set_aging(int on)  { aging_enabled = on ? 1 : 0; }
int      sched_get_aging(void)    { return aging_enabled; }
uint32_t sched_get_ticks(void)    { return ticks; }
uint32_t sched_get_switches(void) { return switches; }
