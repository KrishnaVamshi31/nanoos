# Program entry point and system call stubs.
#
# Each stub is three instructions: put the call number in a7, execute `ecall`,
# and return. `ecall` traps into the kernel; when the kernel returns, a0 holds
# the result -- already in the register the C ABI uses for return values, so
# there is nothing to move.

#include "../kernel/syscall.h"

# _start must be the first byte of the image: the kernel maps the program at
# USERBASE and jumps straight there.
    .section .text.start
    .globl _start
_start:
    call main
    # If main returns, its value is already in a0. Exit with it.
    li   a7, SYS_exit
    ecall
1:  j 1b

    .section .text

.macro SYSCALL name, num
    .globl \name
\name:
    li a7, \num
    ecall
    ret
.endm

SYSCALL exit,     SYS_exit
SYSCALL write,    SYS_write
SYSCALL read,     SYS_read
SYSCALL getpid,   SYS_getpid
SYSCALL yield,    SYS_yield
SYSCALL sleep,    SYS_sleep
SYSCALL spawn,    SYS_spawn
SYSCALL wait,     SYS_wait
SYSCALL uptime,   SYS_uptime
SYSCALL ps,       SYS_ps
SYSCALL meminfo,  SYS_meminfo
SYSCALL shutdown, SYS_shutdown
