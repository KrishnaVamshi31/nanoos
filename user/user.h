#pragma once

// The user-side view of the world: the system calls the kernel offers, plus a
// handful of library routines built on top of them. There is no libc here --
// this header and ulib.c are the entire runtime a program gets.

typedef unsigned char  uint8;
typedef unsigned short uint16;
typedef unsigned int   uint32;
typedef unsigned long  uint64;

#define NULL ((void *)0)

struct meminfo {
    uint64 free_pages;
    uint64 total_pages;
    uint64 page_size;
};

// System calls (implemented as `ecall` stubs in usys.S).
int  exit(int status) __attribute__((noreturn));
int  write(int fd, const void *buf, int n);
int  read(int fd, void *buf, int n);
int  getpid(void);
int  yield(void);
int  sleep(int ticks);
int  spawn(const char *name);
int  wait(int *status);
int  uptime(void);
int  ps(void);
int  meminfo(struct meminfo *info);
int  shutdown(void);

// Library routines (ulib.c).
void printf(const char *fmt, ...);
void puts(const char *s);
int  gets(char *buf, int max);
int  strcmp(const char *a, const char *b);
int  strlen(const char *s);
void *memset(void *dst, int c, uint64 n);
