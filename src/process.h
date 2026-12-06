#ifndef PROCESS_H
#define PROCESS_H

#include "types.h"

#define NPROC               16
#define PNAME_LEN           16
#define DEFAULT_STACK_SIZE  8192
#define MSGQ_LEN            8
#define PRIO_MIN            0
#define PRIO_MAX            31
#define STACK_CANARY        0xDEADBEEFu

typedef enum {
    PR_FREE = 0,
    PR_CURRENT,
    PR_READY,
    PR_BLOCKED,
    PR_SLEEPING,
    PR_TERMINATED,
    PR_NSTATES
} pstate_t;
typedef void (*proc_entry_t)(void* arg);
typedef struct {
    int32_t value;
    int32_t sender;
} message_t;
typedef struct {
    int pid;
    pstate_t state;
    char name[PNAME_LEN];
    uint32_t* sp;
    uint8_t* stack_base;
    uint32_t stack_size;
    proc_entry_t entry;
    void* arg;
    int base_prio;
    int prio;
    uint32_t wait_ticks;
    uint32_t sleep_ticks;
    volatile uint32_t cpu_ticks;

    message_t msgq[MSGQ_LEN];
    uint32_t msg_head;
    uint32_t msg_count;
} pcb_t;
extern pcb_t proctab[NPROC];
extern pcb_t* current;
void process_init(void);
int  process_create(const char* name, proc_entry_t entry, void* arg, int prio, size_t stack_size);
void process_exit(void) __attribute__((noreturn));
int  process_kill(int pid);
int  process_set_state(pcb_t* p, pstate_t new_state);
int  process_reap(void);

int         getpid(void);
pcb_t*      process_get(int pid);
pstate_t    process_get_state(int pid);
const char* process_state_name(pstate_t s);
const char* process_get_name(int pid);
int         process_get_priority(int pid);
int         process_set_priority(int pid, int prio);
int         process_count(void);
int         process_stack_ok(int pid);
void        process_print_table(void);
int     send(int pid, int32_t value);
int32_t receive(int32_t* sender);
int     try_receive(int32_t* value, int32_t* sender);
#endif
