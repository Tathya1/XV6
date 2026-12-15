OUTPUT_ARCH( "riscv" )
ENTRY( _main )


SECTIONS
{
 . = 0x0;
 
  .text : {
    *(.text .text.*)
  }

  .rodata : {
    . = ALIGN(16);
    *(.srodata .srodata.*) /* do not need to distinguish this from .rodata */
    . = ALIGN(16);
    *(.rodata .rodata.*)
  }

  /* Keep .eh_frame with the read-only sections. Left to the linker, newer binutils (2.40+) place it
     after the page alignment below and merge text and data into one RWX segment, so exec() maps
     the program text writable (usertests' textwrite then fails). */
  .eh_frame : {
    *(.eh_frame)
    *(.eh_frame.*)
  }

  . = ALIGN(0x1000);

  .data : {
    . = ALIGN(16);
    *(.sdata .sdata.*) /* do not need to distinguish this from .data */
    . = ALIGN(16);
    *(.data .data.*)
  }

  .bss : {
    . = ALIGN(16);
    *(.sbss .sbss.*) /* do not need to distinguish this from .bss */
    . = ALIGN(16);
    *(.bss .bss.*)
  }

  PROVIDE(end = .);
}
