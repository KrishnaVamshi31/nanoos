#pragma once
#include "types.h"
#include "spinlock.h"

#define NPROC 16          // maximum number of live processes
#define PROCNAME 16

// ---------------------------------------------------------------------------
// Saved registers for a kernel context switch.
//
// Only the callee-saved registers appear here. swtch() is an ordinary function
// call as far as the compiler is concerned, so it has already spilled anything
// caller-saved that it still cares about. Offsets must match swtch.S.
// ---------------------------------------------------------------------------
struct context {
    uint64 ra;    // 0   -- where swtch() returns to, i.e. where this thread resumes
    uint64 sp;    // 8
    uint64 s0;    // 16
    uint64 s1;    // 24
    uint64 s2;    // 32
    uint64 s3;    // 40
    uint64 s4;    // 48
    uint64 s5;    // 56
    uint64 s6;    // 64
    uint64 s7;    // 72
    uint64 s8;    // 80
    uint64 s9;    // 88
    uint64 s10;   // 96
    uint64 s11;   // 104
};

// ---------------------------------------------------------------------------
// Saved user state, written by uservec.S on the way in and read by userret.S
// on the way out. Offsets are hard-coded in that assembly, so the static
// assertions at the bottom of proc.c guard them.
// ---------------------------------------------------------------------------
struct trapframe {
    /*   0 */ uint64 kernel_sp;   // top of this process's kernel stack
    /*   8 */ uint64 epc;         // user PC to resume at
    /*  16 */ uint64 ra;
    /*  24 */ uint64 sp;
    /*  32 */ uint64 gp;
    /*  40 */ uint64 tp;
    /*  48 */ uint64 t0;
    /*  56 */ uint64 t1;
    /*  64 */ uint64 t2;
    /*  72 */ uint64 s0;
    /*  80 */ uint64 s1;
    /*  88 */ uint64 a0;
    /*  96 */ uint64 a1;
    /* 104 */ uint64 a2;
    /* 112 */ uint64 a3;
    /* 120 */ uint64 a4;
    /* 128 */ uint64 a5;
    /* 136 */ uint64 a6;
    /* 144 */ uint64 a7;
    /* 152 */ uint64 s2;
    /* 160 */ uint64 s3;
    /* 168 */ uint64 s4;
    /* 176 */ uint64 s5;
    /* 184 */ uint64 s6;
    /* 192 */ uint64 s7;
    /* 200 */ uint64 s8;
    /* 208 */ uint64 s9;
    /* 216 */ uint64 s10;
    /* 224 */ uint64 s11;
    /* 232 */ uint64 t3;
    /* 240 */ uint64 t4;
    /* 248 */ uint64 t5;
    /* 256 */ uint64 t6;
};

enum procstate {
    UNUSED,     // slot is free
    RUNNABLE,   // waiting for a turn on the CPU
    RUNNING,    // on the CPU right now
    SLEEPING,   // blocked, waiting for something to happen
    ZOMBIE      // exited, waiting for a parent to collect its status
};

struct proc {
    struct spinlock lock;

    // Guarded by p->lock.
    enum procstate state;
    void *chan;                  // if SLEEPING, what we are waiting for
    int killed;
    int xstate;                  // exit status, collected by wait()
    int pid;

    // Private to the process, so no lock needed.
    struct proc *parent;
    uint64 kstack;               // kernel stack (virtual address of its base)
    uint64 sz;                   // size of the user image in bytes
    pagetable_t pagetable;
    struct trapframe *trapframe;
    struct context context;
    char name[PROCNAME];
};

// Per-CPU state. One hart today, but keeping it in a struct means adding a
// second core later is a change of shape, not a rewrite.
struct cpu {
    struct proc *proc;        // the process running here, or NULL
    struct context context;   // the scheduler's own saved registers
    int noff;                 // depth of nested push_off()
    int intena;               // were interrupts enabled before the outermost one
};

extern struct cpu cpu0;
extern struct proc proc[NPROC];

struct cpu  *mycpu(void);
struct proc *myproc(void);
