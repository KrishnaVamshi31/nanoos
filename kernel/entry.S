# The very first code that runs in our kernel.
#
# OpenSBI (the firmware QEMU loads at 0x80000000) initialises the machine,
# drops the CPU to supervisor mode, and jumps here with:
#     a0 = hart id (which CPU core we are)
#     a1 = pointer to the device tree blob
#
# There is no stack, no zeroed memory, and no C runtime yet. We build those.

    .section .text.entry
    .globl _entry
_entry:
    # Only hart 0 boots the kernel. Any other core parks itself.
    bnez    a0, park

    # Zero the .bss section. C code assumes uninitialised globals are 0, and
    # nothing has promised us that. Do this *before* setting up the stack,
    # because the boot stack lives inside .bss.
    la      t0, __bss_start
    la      t1, __bss_end
1:  bgeu    t0, t1, 2f
    sd      zero, 0(t0)
    addi    t0, t0, 8
    j       1b
2:

    # Point sp at the top of the boot stack. Stacks grow downward.
    la      sp, boot_stack_top

    # Into C. start() never returns.
    call    start

park:
    wfi
    j       park

    # 16 KiB of boot stack, 16-byte aligned as the RISC-V ABI requires.
    .section .bss.stack
    .align 4
    .globl boot_stack
boot_stack:
    .space 16384
    .globl boot_stack_top
boot_stack_top:
