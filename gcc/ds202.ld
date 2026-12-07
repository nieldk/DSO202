ENTRY(Reset_Handler)
MEMORY
{
  ROM (rx)  : ORIGIN = 0x08008000, LENGTH = 0x35000
  RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 0xA000
}
_Min_Stack = 0x600;
_Min_Heap  = 0;
SECTIONS
{
  .isr_vector : { KEEP(*(.isr_vector)) } > ROM
  .text : { *(.text .text.*) *(.rodata .rodata.*) . = ALIGN(4); } > ROM
  _sidata = LOADADDR(.data);
  .data : { _sdata = .; *(.data .data.*) . = ALIGN(4); _edata = .; } > RAM AT > ROM
  .bss (NOLOAD) : { _sbss = .; *(.bss .bss.*) *(COMMON) . = ALIGN(4); _ebss = .; PROVIDE(end = .); } > RAM
  ._stack (NOLOAD) : { . = ALIGN(8); . = . + _Min_Heap + _Min_Stack; . = ALIGN(8); } > RAM
  _estack = ORIGIN(RAM) + LENGTH(RAM);
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) }
}
