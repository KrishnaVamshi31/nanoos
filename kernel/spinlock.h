#pragma once
#include "types.h"

struct spinlock {
    volatile uint64 locked;
    const char *name;
};

void initlock(struct spinlock *lk, const char *name);
void acquire(struct spinlock *lk);
void release(struct spinlock *lk);
int  holding(struct spinlock *lk);

// Disable/enable interrupts, but nested: two push_off()s need two pop_off()s
// before interrupts come back. Without the nesting an inner critical section
// would re-enable interrupts inside an outer one.
void push_off(void);
void pop_off(void);
