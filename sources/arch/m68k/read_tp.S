#if defined(__ptos__) && defined(__ELF__) && !defined(__mcoldfire__)
/* GCC's TLS helper convention returns the pointer in A0. */
#include "libc-symbols.h"

    .text
    .even
    .globl C_SYMBOL_NAME(__m68k_read_tp)
#ifdef __ELF__
    .type C_SYMBOL_NAME(__m68k_read_tp), @function
#endif
C_SYMBOL_NAME(__m68k_read_tp):
    movem.l %d2/%a2,-(%sp)
    clr.l   -(%sp)
    move.l  %sp,%a0
    move.l  %a0,-(%sp)
    move.w  #0x1c4,-(%sp)
    trap    #1
    addq.l  #6,%sp
    move.l  (%sp)+,%a0
    movem.l (%sp)+,%d2/%a2
    rts
#ifdef __ELF__
    .size C_SYMBOL_NAME(__m68k_read_tp), .-C_SYMBOL_NAME(__m68k_read_tp)
    .section .note.GNU-stack,"",@progbits
#endif
#endif
