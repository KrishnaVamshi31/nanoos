#pragma once
#include "types.h"

// The Supervisor Binary Interface: a small set of services the firmware
// (OpenSBI) provides to the kernel, reached with the `ecall` instruction.
// It is how a supervisor-mode kernel asks machine-mode to do things it is
// not privileged to do itself, like arming the timer or powering off.

struct sbiret {
    long error;
    long value;
};

struct sbiret sbi_call(long eid, long fid, long a0, long a1, long a2);

void   sbi_set_timer(uint64 stime_value);
void   sbi_shutdown(void) __attribute__((noreturn));
uint64 sbi_time(void);
