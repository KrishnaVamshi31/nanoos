// Virtual memory: Sv39 page tables.
//
// A virtual address is split into three 9-bit indexes plus a 12-bit offset.
// Translating one means walking three levels of table, each a 4 KiB page
// holding 512 entries. The hardware does this walk on every memory access;
// our job is to build the tables it walks.
//
//   VA:  [ 25 unused ][ L2: 9 ][ L1: 9 ][ L0: 9 ][ offset: 12 ]
//
// Address-space layout we chose, in terms of the 512 root entries:
//
//   root[0] -> memory-mapped devices           (kernel only)
//   root[1] -> the running process's memory    (user accessible)
//   root[2] -> the kernel and all of RAM       (kernel only)
//
// Entries 0 and 2 are identical in every page table, so creating a process
// address space means copying two 8-byte words. The kernel stays mapped even
// while user code runs, but without PTE_U, so user code cannot reach it. That
// is the pre-Meltdown design: simple and fast, and safe against everything
// short of speculative side channels.

#include "types.h"
#include "riscv.h"
#include "memlayout.h"
#include "spinlock.h"
#include "defs.h"

pagetable_t kernel_pagetable;

extern char etext[];   // end of kernel text, from kernel.ld

// Find the address of the PTE for va, allocating missing tables if alloc.
pte_t *walk(pagetable_t pagetable, uint64 va, int alloc)
{
    if (va >= MAXVA)
        panic("walk: virtual address out of range");

    for (int level = 2; level > 0; level--) {
        pte_t *pte = &pagetable[PX(level, va)];

        if (*pte & PTE_V) {
            // Descend into the next table, which this PTE points at.
            pagetable = (pagetable_t)PTE2PA(*pte);
        } else {
            if (!alloc)
                return NULL;
            pagetable_t next = (pagetable_t)kalloc();
            if (next == NULL)
                return NULL;
            memset(next, 0, PGSIZE);
            // A PTE with none of R/W/X set points at another table rather
            // than mapping an actual page.
            *pte = PA2PTE(next) | PTE_V;
            pagetable = next;
        }
    }
    return &pagetable[PX(0, va)];
}

// Translate a user virtual address to a physical one, or 0 if unmapped.
uint64 walkaddr(pagetable_t pagetable, uint64 va)
{
    if (va >= MAXVA)
        return 0;

    pte_t *pte = walk(pagetable, va, 0);
    if (pte == NULL || (*pte & PTE_V) == 0 || (*pte & PTE_U) == 0)
        return 0;
    return PTE2PA(*pte);
}

// Install mappings for [va, va+size) onto [pa, pa+size).
int mappages(pagetable_t pagetable, uint64 va, uint64 size, uint64 pa, int perm)
{
    if (size == 0)
        panic("mappages: zero size");

    uint64 a    = PGROUNDDOWN(va);
    uint64 last = PGROUNDDOWN(va + size - 1);

    for (;;) {
        pte_t *pte = walk(pagetable, a, 1);
        if (pte == NULL)
            return -1;
        if (*pte & PTE_V)
            panic("mappages: address is already mapped");

        *pte = PA2PTE(pa) | perm | PTE_V;

        if (a == last)
            break;
        a  += PGSIZE;
        pa += PGSIZE;
    }
    return 0;
}

// Remove npages mappings starting at va. Optionally free the physical pages
// too: device mappings must not be freed, process memory must.
void unmappages(pagetable_t pagetable, uint64 va, uint64 npages, int do_free)
{
    if ((va % PGSIZE) != 0)
        panic("unmappages: unaligned address");

    for (uint64 a = va; a < va + npages * PGSIZE; a += PGSIZE) {
        pte_t *pte = walk(pagetable, a, 0);
        if (pte == NULL || (*pte & PTE_V) == 0)
            continue;               // never mapped; nothing to undo
        if (PTE_FLAGS(*pte) == PTE_V)
            panic("unmappages: not a leaf");

        if (do_free)
            kfree((void *)PTE2PA(*pte));
        *pte = 0;
    }
}

static void kvmmap(pagetable_t kpt, uint64 va, uint64 pa, uint64 sz, int perm)
{
    if (mappages(kpt, va, sz, pa, perm) != 0)
        panic("kvmmap");
}

// Build the kernel page table. Everything here is identity-mapped -- virtual
// address equals physical address -- which keeps every pointer we already hold
// valid across the instant paging is switched on.
void kvminit(void)
{
    kernel_pagetable = (pagetable_t)kalloc();
    if (kernel_pagetable == NULL)
        panic("kvminit: out of memory");
    memset(kernel_pagetable, 0, PGSIZE);

    // Devices, all inside root[0].
    kvmmap(kernel_pagetable, UART0,   UART0,   PGSIZE,   PTE_R | PTE_W);
    kvmmap(kernel_pagetable, VIRTIO0, VIRTIO0, PGSIZE,   PTE_R | PTE_W);
    kvmmap(kernel_pagetable, CLINT,   CLINT,   0x10000,  PTE_R | PTE_W);
    kvmmap(kernel_pagetable, PLIC,    PLIC,    0x400000, PTE_R | PTE_W);

    // Kernel code: readable and executable, but not writable. A stray write
    // into an instruction now faults instead of silently succeeding.
    kvmmap(kernel_pagetable, KERNBASE, KERNBASE,
           (uint64)etext - KERNBASE, PTE_R | PTE_X);

    // Kernel data and every free page: readable, writable, never executable.
    kvmmap(kernel_pagetable, (uint64)etext, (uint64)etext,
           PHYSTOP - (uint64)etext, PTE_R | PTE_W);

    printf("[vm]   kernel page table built (text %p..%p, W^X enforced)\n",
           (uint64)KERNBASE, (uint64)etext);
}

// Switch this hart to the kernel page table and turn paging on.
void kvminithart(void)
{
    // Finish every outstanding memory access before the address space changes.
    sfence_vma();
    write_csr(satp, MAKE_SATP(kernel_pagetable));
    // Flush translations the TLB cached under the old regime.
    sfence_vma();
}

// Create an empty address space for a process, sharing the kernel's mappings.
pagetable_t uvmcreate(void)
{
    pagetable_t pt = (pagetable_t)kalloc();
    if (pt == NULL)
        return NULL;
    memset(pt, 0, PGSIZE);

    // Two words, and the whole kernel is visible. See the note at the top.
    pt[0] = kernel_pagetable[0];   // devices
    pt[2] = kernel_pagetable[2];   // kernel and RAM

    return pt;
}

// Copy a program image into a fresh address space at USERBASE.
//
// filesz is how many bytes the image actually contains; memsz is how much
// address space the program needs. The difference is .bss -- zero-initialised
// data that costs nothing to store on disk but must exist, zeroed, in memory.
int uvmload(pagetable_t pagetable, const uint8 *src, uint64 filesz, uint64 memsz)
{
    uint64 npages = PGROUNDUP(memsz) / PGSIZE;

    for (uint64 i = 0; i < npages; i++) {
        char *mem = kalloc();
        if (mem == NULL)
            return -1;
        memset(mem, 0, PGSIZE);   // anything past filesz stays zero

        uint64 offset = i * PGSIZE;
        uint64 chunk  = (offset < filesz) ? filesz - offset : 0;
        if (chunk > PGSIZE)
            chunk = PGSIZE;
        if (chunk > 0)
            memmove(mem, src + offset, chunk);

        if (mappages(pagetable, USERBASE + i * PGSIZE, PGSIZE, (uint64)mem,
                     PTE_R | PTE_W | PTE_X | PTE_U) != 0) {
            kfree(mem);
            return -1;
        }
    }
    return 0;
}

// Map one page as the user stack, just below USERSTACK_TOP.
int uvmstack(pagetable_t pagetable)
{
    char *mem = kalloc();
    if (mem == NULL)
        return -1;
    memset(mem, 0, PGSIZE);

    if (mappages(pagetable, USERSTACK_TOP - PGSIZE, PGSIZE, (uint64)mem,
                 PTE_R | PTE_W | PTE_U) != 0) {
        kfree(mem);
        return -1;
    }
    return 0;
}

// Tear down a process address space: free its pages, then the tables that
// described them, but never the shared kernel entries.
void uvmfree(pagetable_t pagetable, uint64 sz)
{
    if (sz > 0)
        unmappages(pagetable, USERBASE, PGROUNDUP(sz) / PGSIZE, 1);
    unmappages(pagetable, USERSTACK_TOP - PGSIZE, 1, 1);

    // Only root[1] belongs to this process; 0 and 2 are the kernel's.
    pte_t pte = pagetable[1];
    if (pte & PTE_V) {
        pagetable_t l1 = (pagetable_t)PTE2PA(pte);
        for (int i = 0; i < 512; i++) {
            if (l1[i] & PTE_V)
                kfree((void *)PTE2PA(l1[i]));
        }
        kfree(l1);
    }
    kfree(pagetable);
}

// ---------------------------------------------------------------------------
// Moving data across the user/kernel boundary.
//
// The kernel must never dereference a user pointer directly: it may be
// unmapped, may belong to another process, or may point into the kernel. Walk
// the process page table by hand instead, one page at a time.
// ---------------------------------------------------------------------------

int copyout(pagetable_t pagetable, uint64 dstva, const char *src, uint64 len)
{
    while (len > 0) {
        uint64 va0 = PGROUNDDOWN(dstva);
        uint64 pa0 = walkaddr(pagetable, va0);
        if (pa0 == 0)
            return -1;

        uint64 n = PGSIZE - (dstva - va0);
        if (n > len)
            n = len;
        memmove((void *)(pa0 + (dstva - va0)), src, n);

        len -= n;
        src += n;
        dstva = va0 + PGSIZE;
    }
    return 0;
}

int copyin(pagetable_t pagetable, char *dst, uint64 srcva, uint64 len)
{
    while (len > 0) {
        uint64 va0 = PGROUNDDOWN(srcva);
        uint64 pa0 = walkaddr(pagetable, va0);
        if (pa0 == 0)
            return -1;

        uint64 n = PGSIZE - (srcva - va0);
        if (n > len)
            n = len;
        memmove(dst, (void *)(pa0 + (srcva - va0)), n);

        len -= n;
        dst += n;
        srcva = va0 + PGSIZE;
    }
    return 0;
}

// Copy a NUL-terminated string in from user space, stopping at max bytes.
int copyinstr(pagetable_t pagetable, char *dst, uint64 srcva, uint64 max)
{
    for (uint64 i = 0; i < max; i++) {
        uint64 pa = walkaddr(pagetable, PGROUNDDOWN(srcva + i));
        if (pa == 0)
            return -1;
        char c = *(char *)(pa + ((srcva + i) & (PGSIZE - 1)));
        dst[i] = c;
        if (c == '\0')
            return 0;
    }
    return -1;   // no terminator within max bytes
}
