// Freestanding replacements for the handful of libc functions we need.
// There is no libc here: nothing has been linked in but our own code.

#include "types.h"
#include "defs.h"

void *memset(void *dst, int c, uint64 n)
{
    char *p = dst;
    while (n-- > 0)
        *p++ = c;
    return dst;
}

void *memmove(void *dst, const void *src, uint64 n)
{
    const char *s = src;
    char *d = dst;

    if (s < d && s + n > d) {   // overlapping, copy backwards
        s += n;
        d += n;
        while (n-- > 0)
            *--d = *--s;
    } else {
        while (n-- > 0)
            *d++ = *s++;
    }
    return dst;
}

void *memcpy(void *dst, const void *src, uint64 n)
{
    return memmove(dst, src, n);
}

int memcmp(const void *a, const void *b, uint64 n)
{
    const unsigned char *p = a, *q = b;
    while (n-- > 0) {
        if (*p != *q)
            return *p - *q;
        p++, q++;
    }
    return 0;
}

int strlen(const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    return n;
}

int strncmp(const char *a, const char *b, uint64 n)
{
    while (n > 0 && *a && *a == *b)
        n--, a++, b++;
    if (n == 0)
        return 0;
    return (unsigned char)*a - (unsigned char)*b;
}

char *strncpy(char *dst, const char *src, int n)
{
    char *out = dst;
    while (n-- > 0 && (*dst++ = *src++) != 0)
        ;
    while (n-- > 0)
        *dst++ = 0;
    return out;
}
