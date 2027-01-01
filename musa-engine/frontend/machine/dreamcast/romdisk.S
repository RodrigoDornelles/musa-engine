    .section .rodata
    .balign 32
    .globl _musa_romdisk
_musa_romdisk:
    .incbin MUSA_ROMDISK_PATH
    .balign 32
    .globl _musa_soundbank
_musa_soundbank:
    .incbin MUSA_SOUNDBANK_PATH
