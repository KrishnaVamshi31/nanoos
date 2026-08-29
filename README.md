# nanoOS

A small preemptive multitasking kernel for 64-bit RISC-V, written from scratch
in C and assembly. It boots on QEMU's `virt` machine, brings up its own virtual
memory, runs isolated user-mode processes, and gives you a shell to drive them
from.

About 3,100 lines. No libc, no external dependencies, no code borrowed from an
existing kernel.

```
  =========================================
   nanoOS -- a small RISC-V kernel
  =========================================

[boot] hart 0 in supervisor mode, kernel at 0x0000000080200000
[mem]  128980 KiB of physical memory available (32245 pages)
[vm]   kernel page table built (text 0x80200000..0x80203000, W^X enforced)
[proc] process table ready (16 slots)
[img]  4 built-in programs: init (2873 B) hello (1417 B) count (1321 B) crash (1369 B)
[proc] init started as pid 1

  nanoOS shell. Type 'help' for commands.

$ race
  starting two counters; watch them interleave

  [pid 3] count 1
  [pid 4] count 1
  [pid 3] count 2
  [pid 4] count 2
  ...

$ crash
  About to write to kernel memory at 0x80200000...
  (this should kill me, and only me)

[trap] pid 5 (crash): store page fault
        sepc 0x000000004000042e  stval 0x0000000080200000
  [crash exited with status -1]
$
```

## What it does

- **Boots on bare metal.** OpenSBI hands control to `_entry`, which clears
  `.bss`, sets up a stack, and calls into C. No bootloader of our own, by
  choice: writing one teaches you about 1980s firmware, not about kernels.
- **Talks to hardware directly.** A 16550 UART driver, memory-mapped, written
  against the datasheet.
- **Handles traps.** One entry point for interrupts, faults, and system calls,
  with full register save/restore in assembly.
- **Manages physical memory.** A free-list page allocator that stores its
  bookkeeping inside the free pages themselves, and poisons pages on both
  free and allocate so use-after-free shows up loudly.
- **Implements virtual memory.** Sv39 three-level page tables, built by hand.
  Kernel text is mapped read-execute and kernel data read-write, so a stray
  write into an instruction faults instead of silently corrupting the kernel.
- **Schedules preemptively.** A 100 ms timer interrupt unseats the running
  process whether it cooperates or not. The `race` command demonstrates this
  with two programs that never yield.
- **Isolates processes.** Each has its own address space, its own kernel
  stack, and no way to reach kernel memory. `crash` proves it: it tries, gets
  a page fault, and dies alone while everything else keeps running.
- **Provides system calls.** Twelve of them, with every user pointer validated
  by walking the process page table rather than being dereferenced.
- **Runs a shell.** Interrupt-driven console input with echo, backspace, and
  Ctrl-U line kill, feeding a shell that starts programs and waits on them.

## Running it

You need a RISC-V cross compiler and QEMU. On Ubuntu (including WSL):

```bash
sudo apt install make gcc-riscv64-unknown-elf binutils-riscv64-unknown-elf qemu-system-riscv gdb-multiarch
```

On older Ubuntu and Debian, RISC-V lives in `qemu-system-misc` instead of
`qemu-system-riscv`. On macOS, `brew install riscv64-elf-gcc qemu`.

Then:

```bash
make run
```

**On Windows:** the toolchain lives inside WSL, so PowerShell cannot see `make`.
Either prefix each command — `wsl make run` — or run `wsl` once to drop into
the Linux shell, which lands in this same directory and where plain `make`
works. Every target below applies either way.

Quit QEMU with `Ctrl-A` then `X`. Try `help`, `hello`, `race`, `crash`, `ps`,
`mem`, `halt`. Press `Ctrl-P` at any time to dump the process table from inside
the kernel.

To watch the whole tour without typing:

```bash
make demo
```

To debug, in two terminals:

```bash
make debug
```

```bash
make gdb
```

`build/kernel.asm` holds the full disassembly with source interleaved, which is
usually faster than GDB for working out what the compiler actually emitted.

## How it fits together

Boot order, from `kernel/main.c` — each step depends on the ones above it:

```
OpenSBI firmware
      |  supervisor mode, a0=hartid, a1=device tree
      v
entry.S          clear .bss, set up a stack
      v
console_init     UART, so everything below can report what it did
kinit            physical page allocator
kvminit          build the kernel page table
kvminithart      switch to it -- paging is on from here
procinit         process table and per-process kernel stacks
trap_init        point stvec at the trap handler
plic_init        route device interrupts to this hart
timer_init       start the clock that makes preemption possible
userinit         create pid 1 from the embedded init image
scheduler        never returns; from here the kernel only reacts
```

The two paths through the kernel after that:

```
  user process              kernel
  ------------              ------
  ecall / fault / IRQ  -->  uservec.S    save 31 registers to the trapframe,
                                         switch to the kernel stack
                       -->  usertrap()   decode the cause, dispatch
                       -->  syscall()    run it, result into a0
                       <--  usertrapret()
                       <--  userret      restore registers, sret

  timer interrupt      -->  kernelvec.S / uservec.S
                       -->  yield()      mark RUNNABLE, sched()
                       -->  swtch()      save 14 callee-saved regs, load the
                                         scheduler's -- the return address
                                         changes, so the function that returns
                                         is not the one that was called
                       -->  scheduler()  pick the next RUNNABLE process
```

### Source map

| File | What lives there |
| --- | --- |
| `kernel/entry.S` | First instructions; stack and `.bss` setup |
| `kernel/main.c` | Boot sequence |
| `kernel/uart.c` | 16550 serial driver |
| `kernel/console.c` | Line editing, input buffer, blocking reads |
| `kernel/plic.c` | Interrupt controller: claim and complete |
| `kernel/trap.c` | Trap decoding for both kernel and user faults |
| `kernel/kernelvec.S` | Register save/restore for kernel-mode traps |
| `kernel/uservec.S` | Register save/restore across the privilege boundary |
| `kernel/kalloc.c` | Physical page allocator |
| `kernel/vm.c` | Sv39 page tables, address spaces, user/kernel copies |
| `kernel/proc.c` | Process lifecycle, scheduler, sleep/wakeup, exit/wait |
| `kernel/swtch.S` | Context switch |
| `kernel/syscall.c` | System call dispatch and argument validation |
| `kernel/spinlock.c` | Locking and nested interrupt disabling |
| `kernel/sbi.c` | Firmware calls: timer, shutdown |
| `user/` | The user-mode library and the built-in programs |

## Design decisions

These are the choices worth defending, and the reasoning behind each.

**RISC-V instead of x86.** x86_64 boot is an archaeological dig: real mode,
protected mode, long mode, three sets of legacy tables. RISC-V starts in
supervisor mode with a documented handoff. The concepts under test — paging,
traps, privilege levels — are identical, so the extra x86 complexity buys
nothing but weeks.

**The kernel is mapped into every process page table.** Root entries 0 and 2
(devices, kernel RAM) are copied into each process's page table; entry 1 is its
own memory. Creating an address space is therefore two 8-byte writes, and trap
entry needs no page-table switch and no trampoline page.

The tradeoff is real: the kernel is mapped while user code runs. It is
unreachable — none of those pages carry `PTE_U`, so the hardware refuses user
access — but this is exactly the layout Meltdown attacked in 2018, where
speculative execution leaked data from pages the process could not
architecturally read. The fix is to unmap the kernel and switch page tables at
the boundary, with a trampoline page mapped in both address spaces to hold the
switching code. That is what xv6 does and what KPTI added to Linux. It is the
first thing I would change if this were more than a teaching kernel.

**No filesystem.** User programs are compiled to flat binaries and spliced into
the kernel's `.rodata` with `.incbin`; `spawn("hello")` looks them up by name.
This is what a real initramfs is, minus the archive format. Adding a virtio-blk
driver and a filesystem is the natural next milestone, and `userimg.c` is the
seam where it would attach.

**Single hart.** The locking is written as though there were more — `acquire`
does a real atomic swap, and `p->lock` is deliberately held across the context
switch in `sched()` so a process cannot be scheduled elsewhere while it is
still saving registers. On one core, the interrupt disabling in `push_off` is
what actually does the work today. The structure is there so that SMP is a
change of shape rather than a rewrite.

**No kernel heap.** Everything is page-granular. A slab or buddy allocator is a
well-understood addition, but nothing here needs sub-page allocation, and
adding an allocator you do not need is how kernels get bugs.

## What is deliberately missing

Being clear about the boundary matters more than pretending it is complete:

- No filesystem or disk driver — `spawn` replaces `fork`/`exec`
- No demand paging, copy-on-write, or swap; process memory is allocated eagerly
- One CPU; the locking is SMP-shaped but untested with contention
- No networking, no graphics, no USB
- Kernel stacks have no guard pages, so deep recursion would corrupt a
  neighbour instead of faulting

## Next milestones

In the order I would do them:

1. `fork()` and `exec()` — copy an address space rather than building one
2. virtio-blk driver, then a simple filesystem, then load programs from disk
3. Demand paging and copy-on-write, which make `fork` cheap
4. Multi-core: start the other harts, make the per-CPU state real
5. Guard pages under kernel stacks

---

Built as a learning project. The reference material that mattered most:
the [RISC-V privileged specification](https://riscv.org/technical/specifications/),
[MIT's xv6 book](https://pdos.csail.mit.edu/6.828/2023/xv6/book-riscv-rev3.pdf),
and the [OSDev wiki](https://wiki.osdev.org).
