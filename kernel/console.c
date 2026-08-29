// The console: the kernel's terminal.
//
// Output is easy -- push bytes at the UART. Input is where the interesting
// design is. Characters arrive one at a time, at interrupt level, from a
// device that will not wait. A reading process, meanwhile, wants a whole line.
// So the interrupt handler does the minimum (buffer the byte, echo it, handle
// backspace) and hands off to sleeping readers only once a line is complete.
//
// That split -- fast interrupt handler, blocking reader, a buffer between them
// -- is the shape of essentially every device driver.

#include "types.h"
#include "riscv.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"

#define INPUT_BUF 128
#define BACKSPACE 0x100
#define CTRL(x) ((x) - '@')   // Ctrl-A is 1, Ctrl-U is 21, and so on

static struct {
    struct spinlock lock;

    char buf[INPUT_BUF];
    uint64 r;   // bytes consumed by readers
    uint64 w;   // bytes committed by a completed line
    uint64 e;   // bytes typed so far, including the line being edited
} cons;

void consputc(int c)
{
    if (c == BACKSPACE) {
        // Rub out the character the user just deleted: back up, overwrite it
        // with a space, back up again.
        uart_putc('\b');
        uart_putc(' ');
        uart_putc('\b');
        return;
    }
    if (c == '\n')
        uart_putc('\r');   // terminals expect CR before LF
    uart_putc(c);
}

// Called from the UART interrupt handler for each byte that arrives.
void consoleintr(int c)
{
    acquire(&cons.lock);

    switch (c) {
    case CTRL('U'):   // kill the whole line
        while (cons.e != cons.w && cons.buf[(cons.e - 1) % INPUT_BUF] != '\n') {
            cons.e--;
            consputc(BACKSPACE);
        }
        break;

    case CTRL('H'):   // backspace
    case '\x7f':      // delete
        if (cons.e != cons.w) {
            cons.e--;
            consputc(BACKSPACE);
        }
        break;

    case CTRL('P'):   // a debugging convenience: dump the process table
        procdump();
        break;

    default:
        if (c != 0 && cons.e - cons.r < INPUT_BUF) {
            c = (c == '\r') ? '\n' : c;   // Enter arrives as CR
            consputc(c);                  // echo, so typing is visible
            cons.buf[cons.e++ % INPUT_BUF] = c;

            if (c == '\n' || c == CTRL('D') || cons.e - cons.r == INPUT_BUF) {
                // A complete line. Make it visible to readers and wake them.
                cons.w = cons.e;
                wakeup(&cons.r);
            }
        }
        break;
    }

    release(&cons.lock);
}

// Read up to n bytes into a user buffer, blocking until at least one line is
// available. Returns the number of bytes read.
int consoleread(uint64 dst, int n)
{
    struct proc *p = myproc();
    int target = n;

    acquire(&cons.lock);

    while (n > 0) {
        // Nothing committed yet: sleep until consoleintr() finishes a line.
        while (cons.r == cons.w) {
            if (killed(p)) {
                release(&cons.lock);
                return -1;
            }
            sleep(&cons.r, &cons.lock);
        }

        int c = cons.buf[cons.r++ % INPUT_BUF];

        if (c == CTRL('D')) {   // end of file
            if (n < target)
                cons.r--;       // leave it for the next read, which returns 0
            break;
        }

        char ch = c;
        if (copyout(p->pagetable, dst, &ch, 1) != 0)
            break;

        dst++;
        n--;

        if (c == '\n')
            break;   // a line at a time is what callers expect
    }

    release(&cons.lock);
    return target - n;
}

// Write n bytes from a user buffer to the console.
int consolewrite(uint64 src, int n)
{
    struct proc *p = myproc();

    for (int i = 0; i < n; i++) {
        char c;
        if (copyin(p->pagetable, &c, src + i, 1) != 0)
            return i;
        consputc(c);
    }
    return n;
}

void console_init(void)
{
    initlock(&cons.lock, "cons");
    uart_init();
}
