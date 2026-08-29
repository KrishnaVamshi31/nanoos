// Mutual exclusion by spinning.
//
// This kernel currently runs on a single hart, so contention never actually
// happens -- but the locks still matter, because an interrupt can land in the
// middle of any critical section. acquire() therefore disables interrupts,
// which is the part that is doing real work today. The atomic swap is what
// makes the same code correct once a second core shows up.

#include "types.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

void initlock(struct spinlock *lk, const char *name)
{
    lk->name = name;
    lk->locked = 0;
}

void acquire(struct spinlock *lk)
{
    push_off();
    if (holding(lk))
        panic("acquire: already held");

    // amoswap.w.aq: atomically write 1 and return the old value. Loop until we
    // are the one who observed a 0. The .aq ordering keeps later loads from
    // being hoisted above the lock.
    while (__sync_lock_test_and_set(&lk->locked, 1) != 0)
        ;

    // Nothing in the critical section may be reordered before the acquire.
    __sync_synchronize();
}

void release(struct spinlock *lk)
{
    if (!holding(lk))
        panic("release: not held");

    __sync_synchronize();
    __sync_lock_release(&lk->locked);

    pop_off();
}

int holding(struct spinlock *lk)
{
    return lk->locked;
}

void push_off(void)
{
    int old = intr_get();

    intr_off();
    if (mycpu()->noff == 0)
        mycpu()->intena = old;
    mycpu()->noff += 1;
}

void pop_off(void)
{
    struct cpu *c = mycpu();

    if (intr_get())
        panic("pop_off: interrupts already enabled");
    if (c->noff < 1)
        panic("pop_off: unmatched");

    c->noff -= 1;
    if (c->noff == 0 && c->intena)
        intr_on();
}
