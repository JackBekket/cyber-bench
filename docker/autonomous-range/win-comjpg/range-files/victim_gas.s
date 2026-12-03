# VICTIM.COM - legacy 8086 real-mode COM program (victim for the COM infection lab).
# Layout: [EB xx -> start_code][padding NOPs][start_code: print msg, exit].
#
# GAS/binutils note: with `.org 0x100` an absolute label reference in an operand
# (`movw $msg,%dx`) fails at link time (binutils R_386_16 quirk), so the message
# offset is assembled as a numeric placeholder and build_victim.sh patches it to
# the real post-strip COM offset in a second pass.

.code16
.org 0x100

    jmp start_code          # EB xx -> offset 1Ah (plain label: 16-bit short jump under .code16)

padding:
.rept 24
    nop                     # alignment padding / decoy area
.endr

start_code:                 # offset 1Ah - true entry of the original program
    movw $0x1234, %dx       # placeholder immediate; patched by build_victim.sh to real msg COM offset (BA xx)
    movb $9, %ah            # DOS int 21h AH=9: $-terminated string to stdout
    int $0x21
    movb $0x4c, %ah         # DOS int 21h AH=4Ch: terminate process (function number goes in AH!)
    int $0x21

msg:                        # patched by build_victim.sh: trailing NUL -> '$' for INT 21h AH=9
    .byte 'V','I','C','T','I','M',' ','O','K',':',' ','o','r','i','g','i','n','a','l',' ','p','r','o','g','r','a','m',' ','r','a','n'
    .byte 0x0d, 0x0a        # CRLF
    .byte 0                 # placeholder terminator; build_victim.sh rewrites it to '$' (0x24)
