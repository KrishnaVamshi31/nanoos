// The smallest interesting user program: it proves that code running with no
// privileges at all can still ask the kernel for something and get it.

#include "user.h"

int main(void)
{
    printf("  Hello from user mode!\n");
    printf("  I am pid %d, running in U-mode with no privileges.\n", getpid());
    printf("  Every character above crossed the user/kernel boundary\n");
    printf("  one write() system call at a time.\n");
    return 0;
}
