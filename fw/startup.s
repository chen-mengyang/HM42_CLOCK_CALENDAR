.syntax unified
.cpu cortex-m0
.thumb

.section .isr_vector, "a", %progbits
.align 2
.global _vectors
_vectors:
  .word _estack
  .word Reset_Handler
  .word Default_Handler
  .word Default_Handler
  .word Default_Handler
  .word Default_Handler
  .word Default_Handler
  .rept 32
  .word Default_Handler
  .endr

.section .text
.thumb_func
.global Reset_Handler
Reset_Handler:
  ldr   r0, =_estack
  msr   MSP, r0
  ldr   r1, =_sbss
  ldr   r2, =_ebss
  movs  r3, #0
.Lbss_loop:
  cmp   r1, r2
  bcs   .Lbss_done
  str   r3, [r1]
  adds  r1, r1, #4
  b     .Lbss_loop
.Lbss_done:
  bl    main
.Lhang:
  b     .Lhang

.thumb_func
Default_Handler:
  b     Default_Handler
