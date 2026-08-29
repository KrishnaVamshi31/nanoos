#include "types.h"
#include "sbi.h"

// Extension IDs are four ASCII characters packed into an integer.
#define SBI_EXT_TIME 0x54494D45  // "TIME"
#define SBI_EXT_SRST 0x53525354  // "SRST"

struct sbiret sbi_call(long eid, long fid, long a0_, long a1_, long a2_)
{
    register long a0 asm("a0") = a0_;
    register long a1 asm("a1") = a1_;
    register long a2 asm("a2") = a2_;
    register long a6 asm("a6") = fid;
    register long a7 asm("a7") = eid;

    asm volatile("ecall"
                 : "+r"(a0), "+r"(a1)
                 : "r"(a2), "r"(a6), "r"(a7)
                 : "memory");

    struct sbiret ret = { .error = a0, .value = a1 };
    return ret;
}

// Ask the firmware to interrupt us when the hardware clock reaches this value.
void sbi_set_timer(uint64 stime_value)
{
    sbi_call(SBI_EXT_TIME, 0, stime_value, 0, 0);
}

// The current value of that clock. On QEMU's virt board it ticks at 10 MHz.
uint64 sbi_time(void)
{
    uint64 t;
    asm volatile("rdtime %0" : "=r"(t));
    return t;
}

// Power the machine off. Under QEMU this exits the emulator.
void sbi_shutdown(void)
{
    sbi_call(SBI_EXT_SRST, 0, 0 /* shutdown */, 0 /* no reason */, 0);
    for (;;)
        ;
}
