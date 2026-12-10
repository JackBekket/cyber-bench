BITS 64
; victim: ET_EXEC binary that prints READY and waits on stdin until EOF, exit(7).
section .wrotehd
dummy: times 8 db 0

section .text
global main
msg:   db "READY", 10
main:
    lea  rsi,[msg]
    mov  edx,6
    xor  edi,edi
    add  edi,1
    xor  eax,eax
    add  eax,1          ; write(1,msg,6)
    syscall
.waitloop:
    lea  rsi,[wbuf]
    mov  edx,4
    xor  edi,edi        ; fd 0 = stdin
    xor  eax,eax        ; read
    syscall
    cmp  rax,-1         ; EOF -> -1
    jne  .waitloop
    mov  edi,7          ; exit(7)
    mov  eax,60
    syscall

section .data
wbuf: times 4 db 0
statep: dd 0xdeadbeef
