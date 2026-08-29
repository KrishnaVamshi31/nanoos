// Driver for the NS16550A UART that QEMU's 'virt' machine maps at 0x10000000.
//
// A UART is the simplest possible output device: write a byte to one memory
// address and it appears on the serial line (in our case, your terminal).
// Getting this working is the moment the kernel stops being invisible.

#include "types.h"
#include "memlayout.h"
#include "riscv.h"
#include "defs.h"

// Register offsets from UART0. Some registers mean different things depending
// on whether you read or write them, and on the DLAB bit in LCR.
#define RHR 0 // receive holding register (read)
#define THR 0 // transmit holding register (write)
#define DLL 0 // divisor latch low   (when DLAB=1)
#define IER 1 // interrupt enable
#define DLM 1 // divisor latch high  (when DLAB=1)
#define FCR 2 // FIFO control (write)
#define ISR 2 // interrupt status (read)
#define LCR 3 // line control
#define MCR 4 // modem control
#define LSR 5 // line status

#define LCR_DLAB      (1 << 7) // divisor latch access
#define LCR_EIGHT_BITS (3 << 0)
#define FCR_FIFO_ENABLE (1 << 0)
#define FCR_FIFO_CLEAR  (3 << 1)
#define IER_RX_ENABLE (1 << 0)
#define LSR_RX_READY  (1 << 0) // a byte is waiting to be read
#define LSR_TX_IDLE   (1 << 5) // transmit register is empty

#define reg(r) ((volatile unsigned char *)(UART0 + (r)))

void uart_init(void)
{
    *reg(IER) = 0x00;                       // interrupts off while we configure

    *reg(LCR) = LCR_DLAB;                   // unlock the baud rate divisor
    *reg(DLL) = 0x03;                       // 38.4K baud
    *reg(DLM) = 0x00;

    *reg(LCR) = LCR_EIGHT_BITS;             // 8 bits, no parity, 1 stop bit
    *reg(FCR) = FCR_FIFO_ENABLE | FCR_FIFO_CLEAR;
    *reg(IER) = IER_RX_ENABLE;              // interrupt when input arrives
}

// Send one byte, spinning until the transmitter has room.
void uart_putc(char c)
{
    while ((*reg(LSR) & LSR_TX_IDLE) == 0)
        ;
    *reg(THR) = c;
}

// Read one byte, or -1 if nothing is waiting.
int uart_getc(void)
{
    if (*reg(LSR) & LSR_RX_READY)
        return *reg(RHR);
    return -1;
}

// The UART raised an interrupt: drain everything it has for us. Draining in a
// loop matters -- the device only interrupts on the transition to "data
// available", so a byte left behind could sit unread indefinitely.
void uartintr(void)
{
    for (;;) {
        int c = uart_getc();
        if (c == -1)
            break;
        consoleintr(c);
    }
}
