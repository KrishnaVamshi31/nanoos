OUTPUT_ARCH("riscv")
ENTRY(_entry)

SECTIONS
{
  /* OpenSBI occupies 0x80000000..0x80200000, so we start just above it. */
  . = 0x80200000;

  .text : {
    *(.text.entry)       /* _entry must come first: it is the ELF entry point */
    *(.text .text.*)
  }

  . = ALIGN(4096);
  etext = .;

  .rodata : {
    *(.rodata .rodata.*)
    *(.srodata .srodata.*)
  }

  . = ALIGN(4096);

  .data : {
    *(.data .data.*)
    *(.sdata .sdata.*)
  }

  . = ALIGN(16);
  .bss : {
    __bss_start = .;
    *(.bss.stack)
    *(.sbss .sbss.*)
    *(.bss .bss.*)
    *(COMMON)
    . = ALIGN(8);
    __bss_end = .;
  }

  . = ALIGN(4096);
  /* Everything past here is free physical memory for the page allocator. */
  PROVIDE(end = .);
}
