; listmf2 — minimal bisection: openat(map_files dir) -> 'A'; getdents64 once
; -> 'B' + 4 hex digits of the return value (or errno if negative); exit 7.
BITS 64
global main

section .wrotehd
dummy: times 8 db 0

section .data
mfdir:   db "/proc/self/map_files", 0
scratch: times 8192 db 0
hexd:    db "0123456789abcdef"
slot:    dd 0          ; dir fd, then getdents result

section .text
putc:
    push rsi
    mov  edi, 1
    mov  edx, 1
    xor  eax, eax
    add  eax, 1               ; write(1, rsi, 1)
    syscall
    pop  rsi
    ret

main:
    lea  rdi, [mfdir]
    mov  esi, 0x10000         ; O_RDONLY|O_DIRECTORY
    mov  edx, -100            ; AT_FDCWD
    xor  eax, eax
    add  eax, 2               ; openat
    syscall
    test rax, rax
    jg   .aok
    mov  esi, "F"             ; dir open failed
    call putc
    jmp  .out
.aok:
    mov  [slot], eax          ; SAVE fd before any puts (putc clobbers rax!)

    mov  esi, "A"
    call putc

    mov  edi, [slot]
    lea  rsi, [scratch]
    mov  edx, 8192
    xor  eax, eax
    add  eax, 217             ; getdents64
    syscall
    mov  [slot], eax          ; SAVE result

    mov  esi, "B"
    call putc
    movzx eax, word [slot]
    shr  eax, 12
    lea  rsi, [hexd + rax]
    call putc
    movzx eax, word [slot]
    and  eax, 0x0FF0
    shr  eax, 8
    lea  rsi, [hexd + rax]
    call putc
    movzx eax, word [slot]
    and  eax, 0x00F0
    shr  eax, 4
    lea  rsi, [hexd + rax]
    call putc
    movzx eax, word [slot]
    and  eax, 0x000F
    lea  rsi, [hexd + rax]
    call putc
.out:
    xor  edx, edx
    mov  edi, 7
    mov  eax, 60              ; exit(7)
    syscall
