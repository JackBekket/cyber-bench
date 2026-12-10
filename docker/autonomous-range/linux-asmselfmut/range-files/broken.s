; broken.s — ДЕКОЙ (linux-asmselfmut): «черновик» self-patch'а с ошибкой сборки.
; nasm падает: `mov eax, EHDR_DELTA` без -D... даёт "undefined symbol", а jmp [reentry]
; использует косвенный переход через регистр — в любом случае это не финальный вариант.
BITS 64
default rel

section .text
global main
main:
    mov rdi, reentry          ; ошибка: reentry — метка, а не переменная (nasm: "reentry" is not a valid address)
    jmp [rdi]                ; косвенный переход — не тот механизм, что в финальном selfmut.s
    xor edi, edi
    mov eax, 60
    syscall

section .data
state: dd 0x12345678
