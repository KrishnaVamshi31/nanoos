#pragma once
#include "types.h"

struct spinlock;
struct proc;
struct trapframe;
struct context;

// console.c
void console_init(void);
void consputc(int c);
void consoleintr(int c);
int  consoleread(uint64 dst, int n);
int  consolewrite(uint64 src, int n);

// uart.c
void uart_init(void);
void uart_putc(char c);
int  uart_getc(void);
void uartintr(void);

// printf.c
void printf(const char *fmt, ...);
void panic(const char *msg) __attribute__((noreturn));
extern volatile int panicked;

// string.c
void *memset(void *dst, int c, uint64 n);
void *memmove(void *dst, const void *src, uint64 n);
void *memcpy(void *dst, const void *src, uint64 n);
int   memcmp(const void *a, const void *b, uint64 n);
int   strlen(const char *s);
int   strncmp(const char *a, const char *b, uint64 n);
char *strncpy(char *dst, const char *src, int n);

// kalloc.c
void   kinit(void);
void  *kalloc(void);
void   kfree(void *pa);
uint64 kmem_free_pages(void);
uint64 kmem_total_pages(void);

// vm.c
void        kvminit(void);
void        kvminithart(void);
pte_t      *walk(pagetable_t pagetable, uint64 va, int alloc);
uint64      walkaddr(pagetable_t pagetable, uint64 va);
int         mappages(pagetable_t pagetable, uint64 va, uint64 size, uint64 pa, int perm);
void        unmappages(pagetable_t pagetable, uint64 va, uint64 npages, int do_free);
pagetable_t uvmcreate(void);
int         uvmload(pagetable_t pagetable, const uint8 *src, uint64 filesz, uint64 memsz);
int         uvmstack(pagetable_t pagetable);
void        uvmfree(pagetable_t pagetable, uint64 sz);
int         copyout(pagetable_t pagetable, uint64 dstva, const char *src, uint64 len);
int         copyin(pagetable_t pagetable, char *dst, uint64 srcva, uint64 len);
int         copyinstr(pagetable_t pagetable, char *dst, uint64 srcva, uint64 max);
extern pagetable_t kernel_pagetable;

// trap.c
void trap_init(void);
void timer_init(void);
void kerneltrap(void);
void usertrap(void);
void usertrapret(void) __attribute__((noreturn));
int  devintr(void);
const char *exception_name(uint64 code);
extern struct spinlock tickslock;
extern volatile uint64 ticks;

// plic.c
void plic_init(void);
void plic_inithart(void);
void plic_intr(void);

// proc.c
void procinit(void);
void userinit(void);
void scheduler(void) __attribute__((noreturn));
void sched(void);
void yield(void);
void sleep(void *chan, struct spinlock *lk);
void wakeup(void *chan);
void exit(int status) __attribute__((noreturn));
int  wait(uint64 addr_status);
int  kill(int pid);
int  killed(struct proc *p);
void setkilled(struct proc *p);
int  spawn(const char *name, struct proc *parent);
void procdump(void);

// swtch.S
void swtch(struct context *old, struct context *new);

// syscall.c
void syscall(void);

// userimg.c
int  userimg_lookup(const char *name, const uint8 **image, uint64 *size);
void userimg_list(void);

// main.c
void start(void) __attribute__((noreturn));
