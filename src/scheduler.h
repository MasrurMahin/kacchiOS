#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "types.h"

#define DEFAULT_QUANTUM  5
#define AGING_INTERVAL   10
#define AGING_STEP       1
#define AGING_CAP        30

void     scheduler_init(void);
void     resched(void);
void     sched_check_preempt(void);
void     sched_tick(void);
void     yield(void);
void     sleep_ticks(uint32_t ticks);
void     sleep_ms(uint32_t ms);

int      sched_set_quantum(uint32_t ticks);
uint32_t sched_get_quantum(void);
void     sched_set_aging(int enabled);
int      sched_get_aging(void);
uint32_t sched_get_ticks(void);
uint32_t sched_get_switches(void);

void ctxsw(uint32_t** old_sp, uint32_t* new_sp);
#endif
