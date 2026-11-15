SECTIONS {
  . = 0x5bf000;
  .text : { *(.text*) }
  .rdata : { *(.rdata*) }
  .data : { *(.data*) }
  .bss : { *(.bss*) *(COMMON) }
  /DISCARD/ : { *(*) }
}
