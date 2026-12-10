/* Lomax Plus port - wbudowana latka Lomax Plus (LPB1) i polski tekst GAME.TXT (tylko nasze dane, bez kodu gry) */
    .section .rodata
    .balign 16
    .global lp_patch_bin
    .global lp_patch_bin_end
lp_patch_bin:
    .incbin "patch/lomax-plus.bin"
lp_patch_bin_end:
    .byte 0
    .balign 16
    .global lp_game_pl
    .global lp_game_pl_end
lp_game_pl:
    .incbin "translation/GAME_PL.txt"
lp_game_pl_end:
    .byte 0
#if defined(__linux__) && defined(__ELF__)
    .section .note.GNU-stack,"",%progbits
#endif
