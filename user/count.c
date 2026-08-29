// A CPU-bound program that never gives up the CPU voluntarily.
//
// It counts, printing as it goes, and between prints it spins. Nothing here
// cooperates with the scheduler -- there is no yield(), no sleep(), no
// blocking call. So if two copies run at once and their output interleaves,
// that interleaving can only be the timer interrupt taking the CPU away by
// force. This is the difference between preemptive and cooperative
// multitasking, made visible.
//
// The spin is bounded by the clock rather than by an iteration count, so the
// demonstration works the same on a slow emulator and a fast one. Reading the
// clock is a system call, but a system call is not a yield: the process stays
// runnable throughout, and only the timer can unseat it.

#include "user.h"

static void burn(int ticks)
{
    int start = uptime();
    while (uptime() - start < ticks)
        ;
}

int main(void)
{
    int pid = getpid();

    for (int i = 1; i <= 5; i++) {
        printf("  [pid %d] count %d\n", pid, i);
        burn(2);   // hold the CPU across at least two 100 ms timer ticks
    }

    printf("  [pid %d] done\n", pid);
    return 0;
}
