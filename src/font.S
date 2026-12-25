/* Puts the font file into the library. */
    .section .rodata
    .global ac_font_start, ac_font_end
    .hidden ac_font_start, ac_font_end
ac_font_start:
    .incbin AC_FONT
ac_font_end:
    .section .note.GNU-stack, "", @progbits
