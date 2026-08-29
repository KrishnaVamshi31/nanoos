// Trap handling: the single door through which every interrupt, exception and
// system call enters the kernel.
//
// RISC-V gives us four registers to work with:
//   stvec   -- the address the CPU jumps to on a trap (we point it at kernelvec)
//   sepc    -- the PC that was interrupted, and where sret returns to
//   scause  -- why we trapped; top bit set means interrupt, clear means fault
//   stval   -- extra detail, e.g. the address that caused a page fault

#include "types.h"
#include "riscv.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "sbi.h"
#include "defs.h"

// The virt board's clock runs at 10 MHz, so this is a 100 ms tick.
#define TIMER_INTERVAL 1000000UL

struct spinlock tickslock;
volatile uint64 ticks;

extern void kernelvec(void);

static void timer_schedule_next(void)
{
    sbi_set_timer(sbi_time() + TIMER_INTERVAL);
}

void trap_init(void)
{
    initlock(&tickslock, "ticks");
    write_csr(stvec, (uint64)kernelvec);
}

void timer_init(void)
{
    timer_schedule_next();
    set_csr(sie, SIE_STIE);   // let supervisor timer interrupts through
}

// Human-readable names for the exception codes, for when something goes wrong.
const char *exception_name(uint64 code)
{
    switch (code) {
    case 0:  return "instruction address misaligned";
    case 1:  return "instruction access fault";
    case 2:  return "illegal instruction";
    case 3:  return "breakpoint";
    case 4:  return "load address misaligned";
    case 5:  return "load access fault";
    case 6:  return "store address misaligned";
    case 7:  return "store access fault";
    case 8:  return "ecall from user mode";
    case 9:  return "ecall from supervisor mode";
    case 12: return "instruction page fault";
    case 13: return "load page fault";
    case 15: return "store page fault";
    default: return "unknown exception";
    }
}

// Work out what caused this trap and deal with it.
// Returns 2 for a timer tick, 1 for another device, 0 if it was not an
// interrupt at all (i.e. a fault we cannot handle here).
int devintr(void)
{
    uint64 scause = read_csr(scause);

    if ((scause & SCAUSE_INTERRUPT) == 0)
        return 0;

    switch (scause & 0xff) {
    case 5:  // supervisor timer
        acquire(&tickslock);
        ticks++;
        release(&tickslock);
        timer_schedule_next();
        return 2;

    case 9:  // supervisor external -- a device raised an IRQ through the PLIC
        plic_intr();
        return 1;

    default:
        return 0;
    }
}

// Called from kernelvec.S with all registers already saved.
void kerneltrap(void)
{
    uint64 sepc    = read_csr(sepc);
    uint64 sstatus = read_csr(sstatus);
    uint64 scause  = read_csr(scause);

    if ((sstatus & SSTATUS_SPP) == 0)
        panic("kerneltrap: trap did not come from supervisor mode");
    if (intr_get())
        panic("kerneltrap: interrupts were still enabled");

    int which = devintr();

    if (which == 0) {
        // Not an interrupt: a genuine fault in kernel code. There is nobody to
        // blame but ourselves, so stop and print everything useful.
        printf("\nkernel fault: %s\n", exception_name(scause & 0xff));
        printf("  scause %p  sepc %p  stval %p\n",
               scause, sepc, read_csr(stval));
        panic("kerneltrap");
    }

    // A timer tick while a process is running is our cue to preempt it.
    if (which == 2 && myproc() != NULL && myproc()->state == RUNNING)
        yield();

    // yield() may have run other code that trapped, clobbering these.
    write_csr(sepc, sepc);
    write_csr(sstatus, sstatus);
}

// ---------------------------------------------------------------------------
// Traps from user mode.
//
// These arrive through uservec.S, which has already stashed every user
// register in the trapframe and moved us onto the kernel stack.
// ---------------------------------------------------------------------------

extern void uservec(void);
extern void userret(struct trapframe *) __attribute__((noreturn));

void usertrap(void)
{
    if ((read_csr(sstatus) & SSTATUS_SPP) != 0)
        panic("usertrap: trap did not come from user mode");

    // Now that we are in the kernel, further traps should go to kernelvec.
    write_csr(stvec, (uint64)kernelvec);

    struct proc *p = myproc();
    uint64 scause = read_csr(scause);
    int which = 0;

    if (scause == 8) {
        // ecall from user mode: a system call.
        if (killed(p))
            exit(-1);

        // ecall leaves sepc pointing at the ecall itself. Step past it, or we
        // would execute the same system call forever.
        p->trapframe->epc += 4;

        // Syscalls can block, so let interrupts back in while we run one.
        intr_on();
        syscall();
    } else {
        which = devintr();
        if (which == 0) {
            // A fault in user code. Report it and kill the process; the
            // kernel itself is fine.
            printf("\n[trap] pid %d (%s): %s\n",
                   p->pid, p->name, exception_name(scause & 0xff));
            printf("        sepc %p  stval %p\n",
                   read_csr(sepc), read_csr(stval));
            setkilled(p);
        }
    }

    if (killed(p))
        exit(-1);

    // A timer tick used up this process's slice.
    if (which == 2)
        yield();

    usertrapret();
}

// Return to user mode. The reverse of everything usertrap did.
void usertrapret(void)
{
    struct proc *p = myproc();

    // From here until sret, a trap would be taken with stvec pointing at the
    // user vector while we are still in the kernel -- which would be wrong.
    intr_off();

    write_csr(stvec, (uint64)uservec);

    // Where to land if this process traps again.
    p->trapframe->kernel_sp = p->kstack + PGSIZE;

    uint64 x = read_csr(sstatus);
    x &= ~SSTATUS_SPP;    // sret should drop us to user mode
    x |= SSTATUS_SPIE;    // ...with interrupts enabled once we get there
    write_csr(sstatus, x);

    write_csr(sepc, p->trapframe->epc);

    userret(p->trapframe);
}
