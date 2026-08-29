#pragma once
#include "types.h"

// ---------------------------------------------------------------------------
// Control and status register (CSR) access.
// A CSR is a special register inside the CPU that controls privileged
// behaviour: where traps go, which page table is active, and so on.
// ---------------------------------------------------------------------------

#define read_csr(name) ({                       \
    uint64 __v;                                 \
    asm volatile("csrr %0, " #name : "=r"(__v)); \
    __v; })

#define write_csr(name, val) ({                 \
    uint64 __v = (uint64)(val);                 \
    asm volatile("csrw " #name ", %0" :: "r"(__v)); })

#define set_csr(name, val) ({                   \
    uint64 __v = (uint64)(val);                 \
    asm volatile("csrs " #name ", %0" :: "r"(__v)); })

#define clear_csr(name, val) ({                 \
    uint64 __v = (uint64)(val);                 \
    asm volatile("csrc " #name ", %0" :: "r"(__v)); })

// sstatus -- supervisor status
#define SSTATUS_SPP  (1L << 8)  // previous privilege: 1 = came from S-mode, 0 = U-mode
#define SSTATUS_SPIE (1L << 5)  // interrupts were enabled before the trap
#define SSTATUS_SIE  (1L << 1)  // interrupts enabled now

// sie / sip -- which interrupts are enabled / currently pending
#define SIE_SEIE (1L << 9)  // external (devices, via the PLIC)
#define SIE_STIE (1L << 5)  // timer
#define SIE_SSIE (1L << 1)  // software

// scause -- why did we trap? Top bit set means "interrupt", clear means "exception".
#define SCAUSE_INTERRUPT (1UL << 63)

static inline void intr_on(void)  { set_csr(sstatus, SSTATUS_SIE); }
static inline void intr_off(void) { clear_csr(sstatus, SSTATUS_SIE); }
static inline int  intr_get(void) { return (read_csr(sstatus) & SSTATUS_SIE) != 0; }

static inline uint64 r_tp(void) { uint64 x; asm volatile("mv %0, tp" : "=r"(x)); return x; }
static inline void   w_tp(uint64 x) { asm volatile("mv tp, %0" :: "r"(x)); }

// Wait For Interrupt: park the core until something happens. Saves host CPU.
static inline void wfi(void) { asm volatile("wfi"); }

// ---------------------------------------------------------------------------
// Sv39 paging: 39-bit virtual addresses, three levels of page table.
// ---------------------------------------------------------------------------

#define PGSIZE 4096
#define PGSHIFT 12

#define PGROUNDUP(sz)  (((sz) + PGSIZE - 1) & ~(PGSIZE - 1))
#define PGROUNDDOWN(a) (((a)) & ~(PGSIZE - 1))

#define PTE_V (1L << 0) // valid
#define PTE_R (1L << 1) // readable
#define PTE_W (1L << 2) // writable
#define PTE_X (1L << 3) // executable
#define PTE_U (1L << 4) // usable from user mode
#define PTE_A (1L << 6) // accessed
#define PTE_D (1L << 7) // dirty

// A PTE stores a physical page number, not an address: shift by 12, then by 10
// more to leave room for the flag bits.
#define PA2PTE(pa)   ((((uint64)(pa)) >> 12) << 10)
#define PTE2PA(pte)  (((pte) >> 10) << 12)
#define PTE_FLAGS(pte) ((pte) & 0x3FF)

// Extract the 9-bit index for level `l` of the page table walk.
#define PXMASK 0x1FF
#define PXSHIFT(level) (PGSHIFT + 9 * (level))
#define PX(level, va) ((((uint64)(va)) >> PXSHIFT(level)) & PXMASK)

// Sv39 can only address 2^38; one page below that is reserved as a guard.
#define MAXVA (1L << (9 + 9 + 9 + 12 - 1))

// satp: turns paging on. Mode 8 = Sv39.
#define SATP_SV39 (8L << 60)
#define MAKE_SATP(pagetable) (SATP_SV39 | (((uint64)(pagetable)) >> 12))

static inline void sfence_vma(void) { asm volatile("sfence.vma zero, zero"); }
