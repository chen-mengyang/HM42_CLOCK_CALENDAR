ENTRY(Reset_Handler)

MEMORY
{
  RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 0x22800   /* 138KB SRAM */
}

SECTIONS
{
  .text :
  {
    KEEP(*(.isr_vector))
    *(.text*)
    *(.rodata*)
    . = ALIGN(4);
  } > RAM

  .data :
  {
    . = ALIGN(4);
    *(.data*)
    . = ALIGN(4);
  } > RAM

  .bss :
  {
    . = ALIGN(4);
    _sbss = .;
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
  } > RAM

  .dbgbuf 0x20022400 :
  {
    KEEP(*(.dbgbuf))
  } > RAM

  _estack = ORIGIN(RAM) + 0x22000;
}
