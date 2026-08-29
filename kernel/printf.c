// A small printf for the kernel. Supports %d %u %x %p %c %s and %% ,
// with an optional 'l' that is ignored (everything here is 64-bit anyway).

#include <stdarg.h>
#include "types.h"
#include "riscv.h"
#include "defs.h"

volatile int panicked = 0;

static char digits[] = "0123456789abcdef";

static void print_int(long long value, int base, int sign)
{
    char buf[24];
    unsigned long long x;
    int i = 0;

    if (sign && value < 0)
        x = -value;
    else {
        sign = 0;
        x = value;
    }

    do {
        buf[i++] = digits[x % base];
    } while ((x /= base) != 0);

    if (sign)
        buf[i++] = '-';

    while (--i >= 0)
        consputc(buf[i]);
}

static void print_ptr(uint64 x)
{
    consputc('0');
    consputc('x');
    for (int i = 0; i < 16; i++, x <<= 4)
        consputc(digits[x >> 60]);
}

void printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);

    for (int i = 0; fmt[i]; i++) {
        if (fmt[i] != '%') {
            consputc(fmt[i]);
            continue;
        }

        int c = fmt[++i];
        if (c == 'l')            // %ld, %lx -- accept and ignore the size hint
            c = fmt[++i];
        if (c == 0)
            break;

        switch (c) {
        case 'd':
            print_int(va_arg(ap, long), 10, 1);
            break;
        case 'u':
            print_int(va_arg(ap, unsigned long), 10, 0);
            break;
        case 'x':
            print_int(va_arg(ap, unsigned long), 16, 0);
            break;
        case 'p':
            print_ptr(va_arg(ap, uint64));
            break;
        case 'c':
            consputc(va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (s == NULL)
                s = "(null)";
            while (*s)
                consputc(*s++);
            break;
        }
        case '%':
            consputc('%');
            break;
        default:                 // unknown verb: show it literally
            consputc('%');
            consputc(c);
            break;
        }
    }
    va_end(ap);
}

// Something went irrecoverably wrong. Say what, then stop the machine --
// continuing would only corrupt more state and confuse the postmortem.
void panic(const char *msg)
{
    printf("\n*** kernel panic: %s\n", msg);
    printf("    sepc   %p\n", read_csr(sepc));
    printf("    scause %p\n", read_csr(scause));
    printf("    stval  %p\n", read_csr(stval));
    panicked = 1;
    for (;;)
        wfi();
}
