; VICTIM.COM — legacy 8086 real-mode COM program (victim for COM infection lab).
; Layout: [EB xx jmp start_code][padding NOPs][start_code: print msg, exit via INT 20h].
; The first instruction is a relative jump so an infector can overwrite the
; leading bytes with its own JMP to an appended payload and let the original
; code run from start_code (offset 1Bh) afterwards.
.code16
.org 0x100

    jmp start_code          ; EB xx -> offset 1Bh

padding:
.rept 24
    nop                     ; alignment padding / decoy area
.endr

start_code:                 ; offset 1Bh — true entry of the original program
    lea dx, msg             ; DS == CS in COM; org 0x100 bakes in PSP displacement
    mov ah, 9               ; DOS: $-terminated string to stdout
    int 21h
    int 20h                 ; terminate process (return to DOS)

msg: db 'VICTIM OK: original program ran', 13, 10, '$'
