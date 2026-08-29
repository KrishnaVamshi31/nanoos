// The physical page allocator.
//
// Every other memory abstraction in the kernel is built on this one. It hands
// out 4 KiB pages of physical RAM and takes them back. The design is the
// classic one: keep the free pages in a linked list whose nodes live *inside*
// the free pages themselves, so the allocator needs no bookkeeping memory of
// its own.

#include "types.h"
#include "riscv.h"
#include "memlayout.h"
#include "spinlock.h"
#include "defs.h"

extern char end[];   // first address after the kernel, set by kernel.ld

struct run {
    struct run *next;
};

static struct {
    struct spinlock lock;
    struct run *freelist;
    uint64 free_pages;
    uint64 total_pages;
} kmem;

static void free_range(void *start, void *stop)
{
    char *p = (char *)PGROUNDUP((uint64)start);
    for (; p + PGSIZE <= (char *)stop; p += PGSIZE) {
        kmem.total_pages++;
        kfree(p);
    }
}

void kinit(void)
{
    initlock(&kmem.lock, "kmem");
    free_range(end, (void *)PHYSTOP);
    printf("[mem]  %d KiB of physical memory available (%d pages)\n",
           (int)(kmem.free_pages * PGSIZE / 1024), (int)kmem.free_pages);
}

// Return a page to the free list.
void kfree(void *pa)
{
    if (((uint64)pa % PGSIZE) != 0 || (char *)pa < end || (uint64)pa >= PHYSTOP)
        panic("kfree: bad address");

    // Poison the page. If anything still holds a pointer into it, the garbage
    // makes the bug obvious instead of letting stale data look plausible.
    memset(pa, 1, PGSIZE);

    struct run *r = (struct run *)pa;

    acquire(&kmem.lock);
    r->next = kmem.freelist;
    kmem.freelist = r;
    kmem.free_pages++;
    release(&kmem.lock);
}

// Allocate one 4096-byte page, or NULL if memory is exhausted.
void *kalloc(void)
{
    acquire(&kmem.lock);
    struct run *r = kmem.freelist;
    if (r) {
        kmem.freelist = r->next;
        kmem.free_pages--;
    }
    release(&kmem.lock);

    if (r)
        memset((char *)r, 5, PGSIZE);   // poison again: catch use-before-init
    return (void *)r;
}

uint64 kmem_free_pages(void)  { return kmem.free_pages; }
uint64 kmem_total_pages(void) { return kmem.total_pages; }
