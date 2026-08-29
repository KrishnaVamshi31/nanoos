# Entering and leaving user mode.
#
# These two routines are the narrowest, most safety-critical code in the
# kernel: every system call and every user fault passes through them, and on
# entry every register still holds a value chosen by untrusted code.
#
# The bootstrap problem is that we arrive with no usable stack -- sp belongs to
# the user program and may be garbage or hostile. The way out is `sscratch`, a
# CSR the hardware reserves for exactly this: while user code runs we keep the
# address of this process's trapframe there, and a single atomic swap gets us a
# pointer to safe kernel memory to spill into.
#
# Offsets below must match struct trapframe in proc.h; static assertions in
# proc.c check them at compile time.

    .globl uservec
    .align 4
uservec:
    # Swap: a0 now points at the trapframe, sscratch holds the user's a0.
    csrrw a0, sscratch, a0

    sd ra,  16(a0)
    sd sp,  24(a0)
    sd gp,  32(a0)
    sd tp,  40(a0)
    sd t0,  48(a0)
    sd t1,  56(a0)
    sd t2,  64(a0)
    sd s0,  72(a0)
    sd s1,  80(a0)
    # a0 itself is parked in sscratch; saved below.
    sd a1,  96(a0)
    sd a2,  104(a0)
    sd a3,  112(a0)
    sd a4,  120(a0)
    sd a5,  128(a0)
    sd a6,  136(a0)
    sd a7,  144(a0)
    sd s2,  152(a0)
    sd s3,  160(a0)
    sd s4,  168(a0)
    sd s5,  176(a0)
    sd s6,  184(a0)
    sd s7,  192(a0)
    sd s8,  200(a0)
    sd s9,  208(a0)
    sd s10, 216(a0)
    sd s11, 224(a0)
    sd t3,  232(a0)
    sd t4,  240(a0)
    sd t5,  248(a0)
    sd t6,  256(a0)

    # Rescue the user's a0 out of sscratch.
    csrr t0, sscratch
    sd   t0, 88(a0)

    # Record where user execution stopped, so we can resume there later.
    csrr t1, sepc
    sd   t1, 8(a0)

    # Now we can have a stack: the kernel stack for this process.
    ld sp, 0(a0)

    # usertrap() does not return -- it ends by calling usertrapret(), which
    # jumps to userret below.
    call usertrap


# void userret(struct trapframe *tf);
#
# Restore user registers and drop back to user mode. Called with a0 pointing at
# the trapframe. sstatus and sepc have already been set up by usertrapret().
    .globl userret
userret:
    # Leave the trapframe address in sscratch for the next trap to find.
    csrw sscratch, a0

    ld ra,  16(a0)
    ld sp,  24(a0)
    ld gp,  32(a0)
    ld tp,  40(a0)
    ld t0,  48(a0)
    ld t1,  56(a0)
    ld t2,  64(a0)
    ld s0,  72(a0)
    ld s1,  80(a0)
    ld a1,  96(a0)
    ld a2,  104(a0)
    ld a3,  112(a0)
    ld a4,  120(a0)
    ld a5,  128(a0)
    ld a6,  136(a0)
    ld a7,  144(a0)
    ld s2,  152(a0)
    ld s3,  160(a0)
    ld s4,  168(a0)
    ld s5,  176(a0)
    ld s6,  184(a0)
    ld s7,  192(a0)
    ld s8,  200(a0)
    ld s9,  208(a0)
    ld s10, 216(a0)
    ld s11, 224(a0)
    ld t3,  232(a0)
    ld t4,  240(a0)
    ld t5,  248(a0)
    ld t6,  256(a0)

    # a0 last: it is the pointer we have been reading through.
    ld a0,  88(a0)

    # Back to user mode, at sepc, with interrupts re-enabled.
    sret
