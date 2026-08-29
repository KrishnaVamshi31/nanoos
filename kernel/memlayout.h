#pragma once

// Physical memory layout of the QEMU 'virt' machine.
//
//   0x0200_0000 -- CLINT   (timer / software interrupts)
//   0x0c00_0000 -- PLIC    (external interrupt controller)
//   0x1000_0000 -- UART0   (16550A serial port)
//   0x1000_1000 -- virtio disk
//   0x8000_0000 -- RAM begins; OpenSBI firmware lives in the first 2 MiB
//   0x8020_0000 -- our kernel is loaded here
//   ...         -- free physical pages, handed out by kalloc()
//   0x8800_0000 -- top of RAM (128 MiB)

#define UART0       0x10000000L
#define UART0_IRQ   10

#define VIRTIO0     0x10001000L
#define VIRTIO0_IRQ 1

#define CLINT       0x02000000L
#define PLIC        0x0c000000L

#define KERNBASE    0x80200000L
#define PHYSTOP     (0x80000000L + 128L * 1024 * 1024)

// ---------------------------------------------------------------------------
// User address space. Everything a process can see lives in root[1] of its
// page table, the 1 GiB window starting here.
// ---------------------------------------------------------------------------

#define USERBASE      0x40000000L            // program image is loaded here
#define USERSTACK_TOP 0x40100000L            // stack grows down from here
#define MAXUSERSZ     (USERSTACK_TOP - USERBASE)
