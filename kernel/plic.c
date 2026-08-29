// The Platform-Level Interrupt Controller.
//
// Devices do not signal the CPU directly. They raise a line into the PLIC,
// which decides -- based on per-device priorities and per-hart thresholds --
// whether to interrupt a given core. When the kernel takes an external
// interrupt it asks the PLIC "which device?" (claim), services it, and then
// says "done" (complete). Until the complete, the PLIC will not deliver that
// same interrupt again, which is what stops a chatty device from live-locking
// the machine.

#include "types.h"
#include "riscv.h"
#include "memlayout.h"
#include "defs.h"

#define PLIC_PRIORITY(irq)   (PLIC + (irq) * 4)
#define PLIC_SENABLE(hart)   (PLIC + 0x2080 + (hart) * 0x100)
#define PLIC_SPRIORITY(hart) (PLIC + 0x201000 + (hart) * 0x2000)
#define PLIC_SCLAIM(hart)    (PLIC + 0x201004 + (hart) * 0x2000)

#define mmio32(addr) (*(volatile uint32 *)(addr))

void plic_init(void)
{
    // Priority 0 means "never interrupt", so every device we care about needs
    // a non-zero one.
    mmio32(PLIC_PRIORITY(UART0_IRQ)) = 1;
}

// Per-hart setup: which IRQs this core accepts, and at what threshold.
void plic_inithart(void)
{
    int hart = 0;

    mmio32(PLIC_SENABLE(hart))   = (1 << UART0_IRQ);
    mmio32(PLIC_SPRIORITY(hart)) = 0;   // accept anything above priority 0

    set_csr(sie, SIE_SEIE);             // let external interrupts reach us
}

// Ask which device interrupted. Returns 0 if none.
static int plic_claim(void)
{
    return mmio32(PLIC_SCLAIM(0));
}

// Tell the PLIC we have finished with this IRQ.
static void plic_complete(int irq)
{
    mmio32(PLIC_SCLAIM(0)) = irq;
}

// Called from the trap handler on a supervisor external interrupt.
void plic_intr(void)
{
    int irq = plic_claim();

    if (irq == UART0_IRQ)
        uartintr();
    else if (irq != 0)
        printf("plic: unexpected irq %d\n", irq);

    if (irq != 0)
        plic_complete(irq);
}
