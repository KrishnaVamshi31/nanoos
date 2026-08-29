// System calls: the kernel's public interface.
//
// A user program loads arguments into a0..a5, a call number into a7, and
// executes `ecall`. The hardware traps into the kernel, uservec.S saves the
// registers, and we arrive here to read them back out of the trapframe.
//
// Every argument is attacker-controlled. Pointers get validated by the copyin
// / copyout helpers, which walk the process page table rather than
// dereferencing anything directly, and lengths are bounded before use. This
// file is where a kernel earns or loses its security.

#include "types.h"
#include "riscv.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "syscall.h"
#include "sbi.h"
#include "defs.h"

// ---------------------------------------------------------------------------
// Fetching arguments.
// ---------------------------------------------------------------------------

static uint64 argraw(int n)
{
    struct trapframe *tf = myproc()->trapframe;

    switch (n) {
    case 0: return tf->a0;
    case 1: return tf->a1;
    case 2: return tf->a2;
    case 3: return tf->a3;
    case 4: return tf->a4;
    case 5: return tf->a5;
    }
    panic("argraw: bad argument index");
}

static int argint(int n)
{
    return (int)argraw(n);
}

static uint64 argaddr(int n)
{
    return argraw(n);
}

// Copy a NUL-terminated string argument in from user space.
static int argstr(int n, char *buf, int max)
{
    return copyinstr(myproc()->pagetable, buf, argaddr(n), max);
}

// ---------------------------------------------------------------------------
// The calls themselves.
// ---------------------------------------------------------------------------

static uint64 sys_exit(void)
{
    exit(argint(0));
    return 0;   // not reached
}

static uint64 sys_getpid(void)
{
    return myproc()->pid;
}

static uint64 sys_yield(void)
{
    yield();
    return 0;
}

static uint64 sys_write(void)
{
    int    fd  = argint(0);
    uint64 buf = argaddr(1);
    int    n   = argint(2);

    if (fd != 1 && fd != 2)   // only stdout and stderr exist so far
        return -1;
    if (n < 0)
        return -1;

    return consolewrite(buf, n);
}

static uint64 sys_read(void)
{
    int    fd  = argint(0);
    uint64 buf = argaddr(1);
    int    n   = argint(2);

    if (fd != 0)              // only stdin
        return -1;
    if (n < 0)
        return -1;

    return consoleread(buf, n);
}

// Sleep for n timer ticks (one tick is 100 ms).
static uint64 sys_sleep(void)
{
    int n = argint(0);

    acquire(&tickslock);
    uint64 start = ticks;
    while (ticks - start < (uint64)n) {
        if (killed(myproc())) {
            release(&tickslock);
            return -1;
        }
        sleep((void *)&ticks, &tickslock);
    }
    release(&tickslock);
    return 0;
}

static uint64 sys_spawn(void)
{
    char name[PROCNAME];

    if (argstr(0, name, PROCNAME) < 0)
        return -1;
    return spawn(name, myproc());
}

static uint64 sys_wait(void)
{
    return wait(argaddr(0));
}

static uint64 sys_uptime(void)
{
    acquire(&tickslock);
    uint64 t = ticks;
    release(&tickslock);
    return t;
}

static uint64 sys_ps(void)
{
    procdump();
    return 0;
}

static uint64 sys_meminfo(void)
{
    uint64 dst = argaddr(0);

    struct {
        uint64 free_pages;
        uint64 total_pages;
        uint64 page_size;
    } info = { kmem_free_pages(), kmem_total_pages(), PGSIZE };

    if (copyout(myproc()->pagetable, dst, (char *)&info, sizeof(info)) != 0)
        return -1;
    return 0;
}

static uint64 sys_shutdown(void)
{
    printf("\n[sys]  shutting down.\n");
    sbi_shutdown();
    return 0;   // not reached
}

// ---------------------------------------------------------------------------
// Dispatch.
// ---------------------------------------------------------------------------

static uint64 (*syscalls[NSYSCALL])(void) = {
    [SYS_exit]     = sys_exit,
    [SYS_write]    = sys_write,
    [SYS_read]     = sys_read,
    [SYS_getpid]   = sys_getpid,
    [SYS_yield]    = sys_yield,
    [SYS_sleep]    = sys_sleep,
    [SYS_spawn]    = sys_spawn,
    [SYS_wait]     = sys_wait,
    [SYS_uptime]   = sys_uptime,
    [SYS_ps]       = sys_ps,
    [SYS_meminfo]  = sys_meminfo,
    [SYS_shutdown] = sys_shutdown,
};

void syscall(void)
{
    struct proc *p = myproc();
    uint64 num = p->trapframe->a7;

    if (num > 0 && num < NSYSCALL && syscalls[num] != NULL) {
        // The return value goes back in a0, exactly where C expects it.
        p->trapframe->a0 = syscalls[num]();
    } else {
        printf("[sys]  pid %d (%s): unknown system call %d\n",
               p->pid, p->name, (int)num);
        p->trapframe->a0 = -1;
    }
}
