# Trap entry for traps taken while already in supervisor mode.
#
# When a trap fires the hardware does very little for us: it records the cause,
# the faulting PC, and jumps here. Every register still holds the interrupted
# code's values, so before we can run any C we must save all of them -- C is
# free to clobber the caller-saved ones, and the interrupted code did not
# consent to that.

    .globl kerneltrap
    .globl kernelvec
    .align 4
kernelvec:
    addi sp, sp, -256

    sd ra,  0(sp)
    sd sp,  8(sp)
    sd gp,  16(sp)
    sd tp,  24(sp)
    sd t0,  32(sp)
    sd t1,  40(sp)
    sd t2,  48(sp)
    sd s0,  56(sp)
    sd s1,  64(sp)
    sd a0,  72(sp)
    sd a1,  80(sp)
    sd a2,  88(sp)
    sd a3,  96(sp)
    sd a4,  104(sp)
    sd a5,  112(sp)
    sd a6,  120(sp)
    sd a7,  128(sp)
    sd s2,  136(sp)
    sd s3,  144(sp)
    sd s4,  152(sp)
    sd s5,  160(sp)
    sd s6,  168(sp)
    sd s7,  176(sp)
    sd s8,  184(sp)
    sd s9,  192(sp)
    sd s10, 200(sp)
    sd s11, 208(sp)
    sd t3,  216(sp)
    sd t4,  224(sp)
    sd t5,  232(sp)
    sd t6,  240(sp)

    call kerneltrap

    ld ra,  0(sp)
    # sp is restored by the addi below -- reloading it here would undo our work
    ld gp,  16(sp)
    # tp holds the hart id; kerneltrap may have switched us to another CPU's
    # stack, so keep whatever tp says now rather than the stale saved copy.
    ld t0,  32(sp)
    ld t1,  40(sp)
    ld t2,  48(sp)
    ld s0,  56(sp)
    ld s1,  64(sp)
    ld a0,  72(sp)
    ld a1,  80(sp)
    ld a2,  88(sp)
    ld a3,  96(sp)
    ld a4,  104(sp)
    ld a5,  112(sp)
    ld a6,  120(sp)
    ld a7,  128(sp)
    ld s2,  136(sp)
    ld s3,  144(sp)
    ld s4,  152(sp)
    ld s5,  160(sp)
    ld s6,  168(sp)
    ld s7,  176(sp)
    ld s8,  184(sp)
    ld s9,  192(sp)
    ld s10, 200(sp)
    ld s11, 208(sp)
    ld t3,  216(sp)
    ld t4,  224(sp)
    ld t5,  232(sp)
    ld t6,  240(sp)

    addi sp, sp, 256

    # Return to whatever was interrupted: restores the PC from sepc and the
    # interrupt-enable state from sstatus, in one atomic step.
    sret
