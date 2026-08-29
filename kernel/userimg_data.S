# User programs, baked into the kernel image.
#
# There is no filesystem yet, so there is nowhere to load a program from. The
# build compiles each user program to a flat binary and .incbin splices it
# straight into the kernel's .rodata, where the loader can find it by symbol.
#
# This is exactly how a real kernel carries its initramfs, minus the archive
# format. When a disk driver and filesystem arrive, this file goes away.

    .section .rodata
    .balign 16

    .globl _img_init_start
_img_init_start:
    .incbin "build/user/init.bin"
    .globl _img_init_end
_img_init_end:

    .balign 16
    .globl _img_hello_start
_img_hello_start:
    .incbin "build/user/hello.bin"
    .globl _img_hello_end
_img_hello_end:

    .balign 16
    .globl _img_count_start
_img_count_start:
    .incbin "build/user/count.bin"
    .globl _img_count_end
_img_count_end:

    .balign 16
    .globl _img_crash_start
_img_crash_start:
    .incbin "build/user/crash.bin"
    .globl _img_crash_end
_img_crash_end:
