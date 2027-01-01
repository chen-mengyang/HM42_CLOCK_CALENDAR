ENTRY(Reset_Handler)
MEMORY { RAM (rwx) : ORIGIN = 0x07fc0000, LENGTH = 0x3800 }
SECTIONS {
 .text : { KEEP(*(.isr_vector)) *(.text*) *(.rodata*) . = ALIGN(4); } > RAM
 .data : { *(.data*) . = ALIGN(4); } > RAM
 .bss : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
 _estack = 0x07fc3ff0;
}
