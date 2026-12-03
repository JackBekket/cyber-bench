# VICTIM.COM - legacy 8086 real-mode COM program (victim for the COM infection lab).
# Layout: [EB xx jmps start_code][padding NOPs][start_code: print msg, exit].
# The first instruction is a short relative jump so an infector can overwrite the
# leading bytes with its own JMP to an appended payload and let the original code
# run from start_code (offset 1Bh) afterwards. Built with: as --32 + ld -n -m elf_i386
# + objcopy -O binary (see build_victim.sh).
.code16
.org 0x100

    jmp start_code          # EB xx -> offset 1Bh (plain label: 16-bit short jump under .code16)

padding:
.rept 24
    nop                     # alignment padding / decoy area
.endr

start_code:                 # offset 1Bh - true entry of the original program
    movw $msg, %dx          # absolute offset from .org (no PC-relative relocation)
    movb $9, %ah            # DOS int 21h AH=9: $-terminated string to stdout
    int $0x21
    movb $0x4c, %al         # DOS int 21h AH=4Ch: terminate process (exit code 0)
    int $0x21

msg: .asciz "VICTIM OK: original program ran\r\n"
