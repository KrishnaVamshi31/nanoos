#pragma once

// System call numbers. A user program puts one of these in register a7 and
// executes `ecall`; the kernel reads it back out of the trapframe.
//
// This header is shared with user/ so the two sides cannot drift apart.

#define SYS_exit      1
#define SYS_write     2
#define SYS_read      3
#define SYS_getpid    4
#define SYS_yield     5
#define SYS_sleep     6
#define SYS_spawn     7
#define SYS_wait      8
#define SYS_uptime    9
#define SYS_ps       10
#define SYS_meminfo  11
#define SYS_shutdown 12

#define NSYSCALL     13
