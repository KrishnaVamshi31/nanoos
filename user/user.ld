OUTPUT_ARCH("riscv")
ENTRY(_start)

SECTIONS
{
  /* Must match USERBASE in kernel/memlayout.h: the kernel maps the program
     image here and jumps to the first byte of it. */
  . = 0x40000000;

  .text : {
    *(.text.start)       /* _start first, so entry == USERBASE */
    *(.text .text.*)
  }

  .rodata : {
    *(.rodata .rodata.*)
    *(.srodata .srodata.*)
  }

  .data : {
    *(.data .data.*)
    *(.sdata .sdata.*)
  }

  .bss : {
    *(.sbss .sbss.*)
    *(.bss .bss.*)
    *(COMMON)
  }

  . = ALIGN(16);
  PROVIDE(user_end = .);
}
