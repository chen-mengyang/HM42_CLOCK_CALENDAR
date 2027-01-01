ENTRY(Reset_Handler)
MEMORY {
    RAM (rwx) : ORIGIN = 0x07fc0000, LENGTH = 0x7000
    /* 4 KiB stack, then debug mailbox at 0x07fc8000 */
    PLANES (rw) : ORIGIN = 0x07fc8400, LENGTH = 30000
}
SECTIONS {
 .text : { KEEP(*(.isr_vector)) *(.text*) *(.rodata*) . = ALIGN(4); } > RAM
 .data : { *(.data*) . = ALIGN(4); } > RAM
 .bss : { _sbss = .; *(.bss*) *(COMMON) . = ALIGN(4); _ebss = .; } > RAM
 .planes (NOLOAD) : { KEEP(*(.planes.bw)) KEEP(*(.planes.rr)) } > PLANES
 _estack = 0x07fc7ff0;
}
