// The user-mode library: printf and friends, built on write() and read().
//
// Note what is *not* here. No buffering, no malloc, no locale handling. Every
// character eventually becomes a write() system call, which means a trap into
// the kernel. Real libcs buffer for exactly this reason -- this one does not,
// because watching each character cross the boundary is the point.

#include <stdarg.h>
#include "user.h"

int strlen(const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return (unsigned char)*a - (unsigned char)*b;
}

void *memset(void *dst, int c, uint64 n)
{
    char *p = dst;
    while (n-- > 0)
        *p++ = c;
    return dst;
}

static void putc(char c)
{
    write(1, &c, 1);
}

void puts(const char *s)
{
    write(1, s, strlen(s));
}

static void print_int(long value, int base, int sign)
{
    static const char digits[] = "0123456789abcdef";
    char buf[24];
    unsigned long x;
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
        putc(buf[i]);
}

void printf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);

    for (int i = 0; fmt[i]; i++) {
        if (fmt[i] != '%') {
            putc(fmt[i]);
            continue;
        }

        int c = fmt[++i];
        if (c == 'l')
            c = fmt[++i];
        if (c == 0)
            break;

        switch (c) {
        case 'd': print_int(va_arg(ap, long), 10, 1); break;
        case 'u': print_int(va_arg(ap, unsigned long), 10, 0); break;
        case 'x': print_int(va_arg(ap, unsigned long), 16, 0); break;
        case 'c': putc(va_arg(ap, int)); break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            puts(s ? s : "(null)");
            break;
        }
        case '%': putc('%'); break;
        default:  putc('%'); putc(c); break;
        }
    }
    va_end(ap);
}

// Read one line into buf. Returns its length, or 0 at end of input.
// The kernel has already handled echo and backspace for us.
int gets(char *buf, int max)
{
    int i = 0;

    while (i + 1 < max) {
        char c;
        int n = read(0, &c, 1);
        if (n < 1)
            break;
        if (c == '\n')
            break;
        buf[i++] = c;
    }
    buf[i] = '\0';
    return i;
}
