// Where the C half of the kernel begins.
//
// entry.S has given us a stack and a zeroed .bss. Everything else -- memory,
// address spaces, interrupts, processes -- gets built here, in an order that
// matters: each step depends on the ones above it, and none of them can be
// moved without something breaking.

#include "types.h"
#include "riscv.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

static void banner(void)
{
    printf("\n");
    printf("  =========================================\n");
    printf("   nanoOS -- a small RISC-V kernel\n");
    printf("  =========================================\n");
    printf("\n");
}

void start(void)
{
    console_init();      // so that everything below can report what it did
    banner();

    printf("[boot] hart 0 in supervisor mode, kernel at %p\n", (uint64)KERNBASE);

    kinit();             // physical page allocator -- everything needs memory
    kvminit();           // build the kernel page table
    kvminithart();       // ...and switch to it. Paging is on from here.

    procinit();          // process table and kernel stacks
    trap_init();         // point stvec at our handler
    plic_init();         // route device interrupts
    plic_inithart();     // ...to this hart
    timer_init();        // start the clock that makes preemption possible

    userimg_list();
    userinit();          // create the first process

    scheduler();         // never returns: from here the kernel only reacts
}
