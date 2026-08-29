// Processes and scheduling.
//
// A process here is: a page table, a trapframe holding its user registers, a
// kernel stack to run on when it traps, and a context recording where its
// kernel half is parked. The scheduler is a plain round-robin loop -- it walks
// the process table looking for someone RUNNABLE and switches to them.
//
// Locking rule: p->lock guards state, chan, killed, xstate and pid. It is held
// across the context switch in sched(), and released by whoever runs next.
// That looks strange -- a lock acquired in one thread and released in another
// -- but it is what keeps a process from being scheduled on a second CPU while
// it is still saving its registers.

#include "types.h"
#include "riscv.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

struct proc proc[NPROC];
struct cpu  cpu0;

struct proc *initproc;

static int nextpid = 1;
static struct spinlock pid_lock;
static struct spinlock wait_lock;   // held while inspecting parent/child links

extern void forkret(void);
extern void userret(struct trapframe *);

struct cpu *mycpu(void)
{
    return &cpu0;
}

struct proc *myproc(void)
{
    push_off();
    struct proc *p = cpu0.proc;
    pop_off();
    return p;
}

static int allocpid(void)
{
    acquire(&pid_lock);
    int pid = nextpid++;
    release(&pid_lock);
    return pid;
}

void procinit(void)
{
    initlock(&pid_lock, "nextpid");
    initlock(&wait_lock, "wait");

    for (struct proc *p = proc; p < &proc[NPROC]; p++) {
        initlock(&p->lock, "proc");
        p->state = UNUSED;

        // Every process needs a kernel stack it can trap onto. One page is
        // plenty: the kernel never recurses deeply.
        char *stack = kalloc();
        if (stack == NULL)
            panic("procinit: out of memory for kernel stacks");
        p->kstack = (uint64)stack;
    }
    printf("[proc] process table ready (%d slots)\n", NPROC);
}

// Find a free slot and set it up far enough to be scheduled.
// Returns with p->lock held, or NULL if the table is full.
static struct proc *allocproc(void)
{
    struct proc *p;

    for (p = proc; p < &proc[NPROC]; p++) {
        acquire(&p->lock);
        if (p->state == UNUSED)
            break;
        release(&p->lock);
    }
    if (p == &proc[NPROC])
        return NULL;

    p->pid    = allocpid();
    p->killed = 0;
    p->xstate = 0;
    p->chan   = NULL;

    p->trapframe = (struct trapframe *)kalloc();
    if (p->trapframe == NULL) {
        release(&p->lock);
        return NULL;
    }
    memset(p->trapframe, 0, sizeof(*p->trapframe));

    p->pagetable = uvmcreate();
    if (p->pagetable == NULL) {
        kfree(p->trapframe);
        p->trapframe = NULL;
        release(&p->lock);
        return NULL;
    }

    // Set up the kernel context so that the first swtch() into this process
    // "returns" into forkret(), which then drops it into user mode.
    memset(&p->context, 0, sizeof(p->context));
    p->context.ra = (uint64)forkret;
    p->context.sp = p->kstack + PGSIZE;

    return p;
}

// Release a process's resources. Caller must hold p->lock.
static void freeproc(struct proc *p)
{
    if (p->trapframe)
        kfree(p->trapframe);
    p->trapframe = NULL;

    if (p->pagetable)
        uvmfree(p->pagetable, p->sz);
    p->pagetable = NULL;

    p->sz     = 0;
    p->pid    = 0;
    p->parent = NULL;
    p->name[0] = 0;
    p->chan   = NULL;
    p->killed = 0;
    p->xstate = 0;
    p->state  = UNUSED;
}

// Create a process running the embedded program `name`.
// Returns the new pid, or -1.
int spawn(const char *name, struct proc *parent)
{
    const uint8 *image;
    uint64 size;

    if (userimg_lookup(name, &image, &size) != 0)
        return -1;

    struct proc *p = allocproc();
    if (p == NULL)
        return -1;

    // One page beyond the image for .bss and anything else the program
    // expects to find zeroed.
    uint64 memsz = PGROUNDUP(size) + PGSIZE;

    if (uvmload(p->pagetable, image, size, memsz) != 0 ||
        uvmstack(p->pagetable) != 0) {
        freeproc(p);
        release(&p->lock);
        return -1;
    }
    p->sz = memsz;

    // The program starts at the beginning of its image, with an empty stack.
    p->trapframe->epc       = USERBASE;
    p->trapframe->sp        = USERSTACK_TOP;
    p->trapframe->kernel_sp = p->kstack + PGSIZE;

    strncpy(p->name, name, PROCNAME - 1);
    p->name[PROCNAME - 1] = 0;
    p->parent = parent;
    p->state  = RUNNABLE;

    int pid = p->pid;
    release(&p->lock);
    return pid;
}

// The first process. Everything else descends from it.
void userinit(void)
{
    int pid = spawn("init", NULL);
    if (pid < 0)
        panic("userinit: could not start init");

    for (struct proc *p = proc; p < &proc[NPROC]; p++) {
        if (p->pid == pid)
            initproc = p;
    }
    printf("[proc] init started as pid %d\n", pid);
}

// ---------------------------------------------------------------------------
// The scheduler.
// ---------------------------------------------------------------------------

void scheduler(void)
{
    struct cpu *c = mycpu();
    c->proc = NULL;

    for (;;) {
        // Interrupts on while we look for work: if every process is asleep,
        // the only thing that can wake one is a device or timer interrupt.
        intr_on();

        int ran = 0;
        for (struct proc *p = proc; p < &proc[NPROC]; p++) {
            acquire(&p->lock);
            if (p->state == RUNNABLE) {
                p->state = RUNNING;
                c->proc  = p;

                // Move to this process's address space. The kernel is mapped
                // identically in every page table, so the code doing the
                // switch stays valid across the instruction that does it.
                sfence_vma();
                write_csr(satp, MAKE_SATP(p->pagetable));
                sfence_vma();

                swtch(&c->context, &p->context);

                // Back here when the process yields, sleeps, or exits.
                kvminithart();
                c->proc = NULL;
                ran = 1;
            }
            release(&p->lock);
        }

        if (!ran) {
            // Nothing to do. Idle without burning the host CPU.
            intr_on();
            wfi();
        }
    }
}

// Give the CPU back to the scheduler. Must hold p->lock, and p->state must
// already have been set to something other than RUNNING.
void sched(void)
{
    struct proc *p = myproc();

    if (!holding(&p->lock))
        panic("sched: p->lock not held");
    if (p->state == RUNNING)
        panic("sched: process is still marked RUNNING");
    if (intr_get())
        panic("sched: interrupts enabled");

    int intena = mycpu()->intena;
    swtch(&p->context, &mycpu()->context);
    mycpu()->intena = intena;
}

// Voluntarily give up the CPU for one round.
void yield(void)
{
    struct proc *p = myproc();
    acquire(&p->lock);
    p->state = RUNNABLE;
    sched();
    release(&p->lock);
}

// A brand-new process begins life here, in the kernel, one step from user mode.
void forkret(void)
{
    static int first = 1;

    // sched() left our lock held; we are the one who must let go of it.
    release(&myproc()->lock);

    if (first) {
        first = 0;
        printf("[proc] first user process entering user mode\n\n");
    }

    usertrapret();
}

// ---------------------------------------------------------------------------
// Sleep and wakeup: how a process waits for something without spinning.
//
// The subtle part is the lock dance. A sleeper must release the lock guarding
// the condition it is waiting on, but not before it is committed to sleeping
// -- otherwise a wakeup could land in the gap and be lost forever. Holding
// p->lock across the release closes that window.
// ---------------------------------------------------------------------------

void sleep(void *chan, struct spinlock *lk)
{
    struct proc *p = myproc();

    acquire(&p->lock);
    release(lk);

    p->chan  = chan;
    p->state = SLEEPING;

    sched();

    p->chan = NULL;
    release(&p->lock);
    acquire(lk);
}

// Wake every process sleeping on chan.
void wakeup(void *chan)
{
    for (struct proc *p = proc; p < &proc[NPROC]; p++) {
        if (p != myproc()) {
            acquire(&p->lock);
            if (p->state == SLEEPING && p->chan == chan)
                p->state = RUNNABLE;
            release(&p->lock);
        }
    }
}

// ---------------------------------------------------------------------------
// Exit and wait.
// ---------------------------------------------------------------------------

void exit(int status)
{
    struct proc *p = myproc();

    if (p == initproc)
        panic("init exited");

    acquire(&wait_lock);

    // Hand any children to init, which is always around to reap them.
    for (struct proc *c = proc; c < &proc[NPROC]; c++) {
        if (c->parent == p) {
            c->parent = initproc;
            wakeup(initproc);
        }
    }

    wakeup(p->parent);

    acquire(&p->lock);
    p->xstate = status;
    p->state  = ZOMBIE;
    release(&wait_lock);

    sched();
    panic("exit: returned from sched");
}

// Wait for a child to exit. Returns its pid, or -1 if there are no children.
int wait(uint64 addr_status)
{
    struct proc *p = myproc();

    acquire(&wait_lock);

    for (;;) {
        int havekids = 0;

        for (struct proc *c = proc; c < &proc[NPROC]; c++) {
            if (c->parent != p)
                continue;
            havekids = 1;

            acquire(&c->lock);
            if (c->state == ZOMBIE) {
                int pid = c->pid;
                if (addr_status != 0 &&
                    copyout(p->pagetable, addr_status,
                            (char *)&c->xstate, sizeof(c->xstate)) != 0) {
                    release(&c->lock);
                    release(&wait_lock);
                    return -1;
                }
                freeproc(c);
                release(&c->lock);
                release(&wait_lock);
                return pid;
            }
            release(&c->lock);
        }

        if (!havekids || p->killed) {
            release(&wait_lock);
            return -1;
        }

        // Wait for a child to call exit(), which wakes us on our own address.
        sleep(p, &wait_lock);
    }
}

int kill(int pid)
{
    for (struct proc *p = proc; p < &proc[NPROC]; p++) {
        acquire(&p->lock);
        if (p->pid == pid) {
            p->killed = 1;
            if (p->state == SLEEPING)
                p->state = RUNNABLE;   // let it run so it can notice and die
            release(&p->lock);
            return 0;
        }
        release(&p->lock);
    }
    return -1;
}

void setkilled(struct proc *p)
{
    acquire(&p->lock);
    p->killed = 1;
    release(&p->lock);
}

int killed(struct proc *p)
{
    acquire(&p->lock);
    int k = p->killed;
    release(&p->lock);
    return k;
}

// Print the process table -- the kernel's own `ps`.
void procdump(void)
{
    static const char *names[] = {
        [UNUSED]   = "unused",
        [RUNNABLE] = "runnable",
        [RUNNING]  = "running",
        [SLEEPING] = "sleeping",
        [ZOMBIE]   = "zombie",
    };

    printf("\n  PID  STATE     NAME\n");
    for (struct proc *p = proc; p < &proc[NPROC]; p++) {
        if (p->state == UNUSED)
            continue;
        const char *st = names[p->state] ? names[p->state] : "???";
        printf("  %d    %s", p->pid, st);
        for (int pad = strlen(st); pad < 10; pad++)
            printf(" ");
        printf("%s\n", p->name);
    }
}

// ---------------------------------------------------------------------------
// The assembly in uservec.S hard-codes trapframe offsets. If someone reorders
// a field, the kernel would corrupt user registers in ways that are miserable
// to debug. Fail the build instead.
// ---------------------------------------------------------------------------

_Static_assert(__builtin_offsetof(struct trapframe, kernel_sp) == 0,   "trapframe layout");
_Static_assert(__builtin_offsetof(struct trapframe, epc)       == 8,   "trapframe layout");
_Static_assert(__builtin_offsetof(struct trapframe, ra)        == 16,  "trapframe layout");
_Static_assert(__builtin_offsetof(struct trapframe, a0)        == 88,  "trapframe layout");
_Static_assert(__builtin_offsetof(struct trapframe, a7)        == 144, "trapframe layout");
_Static_assert(__builtin_offsetof(struct trapframe, t6)        == 256, "trapframe layout");
_Static_assert(__builtin_offsetof(struct context,   ra)        == 0,   "context layout");
_Static_assert(__builtin_offsetof(struct context,   s11)       == 104, "context layout");
