// A program that deliberately breaks the rules, to show that the rules exist.
//
// It reaches for kernel memory. The page tables mark those pages without
// PTE_U, so the hardware refuses the access, traps to the kernel, and the
// kernel kills this process -- while everything else keeps running. Without
// virtual memory this same write would have quietly corrupted the kernel.

#include "user.h"

int main(void)
{
    printf("  About to write to kernel memory at 0x80200000...\n");
    printf("  (this should kill me, and only me)\n");

    volatile int *kernel_memory = (int *)0x80200000L;
    *kernel_memory = 0xdead;

    printf("  If you can read this, memory protection is broken.\n");
    return 0;
}
