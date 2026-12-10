; mf_probe — /proc/self/map_files self-mutation probe (kernel 7.0, ET_EXEC @0x401000)
;
; Two-pass build:
;   pass A: PATHAS = placeholder "401000-ffffff" -> binary dumps its own /proc/self/maps
;           to stdout and exits at map_files open (expected failure).
;   pass B: PATHAS = real "<vma_start>-<vma_end>" (zero-padded, same 12-byte length),
;           DOFFV = vma-relative pwrite offset of statep word -> binary opens map_files
;           O_RDWR and pwrites "BBBB" over the statep word in the on-disk file.
;
; Progress protocol on stdout (ASCII):
;   M  = open("/proc/self/maps") ok
;   R  = read(maps) ok, followed by the raw maps text
;   O  = open(map_files VMA path, O_RDWR) ok
;   P  = pwrite64 ok  -> exit(7)
; On failure: phase letter + two hex digits of errno (e.g. "O02") then exit(90).
;
; NASM/ABI gotchas encoded here:
;   - `mov r10d, imm32` / `movabs reg, IMM-with-define` hit nasm 2.16 parser quirks
;     -> build offset via `mov eax, IMM; mov r10, rax`
BITS 64
global main

section .wrotehd
dummy: times 8 db 0          ; keeps first PT_LOAD writable (selfmut requirement)

section .data
mf_prefix: db "/proc/self/map_files/"   ; contiguous with pathA -> one full NUL-terminated string
pathA:     db PATHAS, 0      ; range part; SAME byte length in both passes!
statep:    dd 0xdeadbeef     ; word we mutate on disk
wbuf:      db "BBBB"
maps_path: db "/proc/self/maps", 0
scratch:   times 8192 db 0
hexd:      db "0123456789abcdef"
pcM:       db "M"
pcR:       db "R"
pcQ:       db "Q"              ; O_RDONLY diagnostic
pcO:       db "O"
pcP:       db 'P'
errslot:   dd 0
nslot:     dd 0              ; read() return count (saved before marker clobbers eax)
mfd:       dd 0              ; fd of /proc/self/maps
vfd:       dd 0              ; fd of map_files VMA

section .text
; ---- write(1, rsi, 1); preserves rdi ----
put1:
    push rdi
    mov  edi, 1
    mov  edx, 1
    xor  eax, eax
    add  eax, 1              ; __NR_write = 1
    syscall
    pop  rdi
    ret

; ---- rax = -errno on entry, rsi = phase char ptr; prints "X" + hex2(errno) ----
puterr:
    neg  eax
    and  eax, 0xFF
    mov  [errslot], ax
    push rsi
    call put1                ; phase letter
    pop  rsi
    mov  ebx, [errslot]
    shr  ebx, 4
    lea  rsi, [hexd + rbx]
    call put1
    mov  ebx, [errslot]
    and  ebx, 0xF
    lea  rsi, [hexd + rbx]
    call put1
    ret

main:
    push rbp
    mov  rbp, rsp
    sub  rsp, 16

    ; ---- openat("/proc/self/maps", O_RDONLY)
    lea  rdi, [maps_path]
    xor  esi, esi
    mov  edx, -100           ; AT_FDCWD
    mov  eax, 2              ; __NR_openat
    syscall
    test rax, rax
    jg   .mok
    lea  rsi, [pcM]
    call puterr
    jmp  .die
.mok:
    mov  [mfd], eax
    lea  rsi, [pcM]
    call put1

    ; ---- read(mfd, scratch, 8192)
    mov  edi, [mfd]
    lea  rsi, [scratch]
    mov  edx, 8192
    xor  eax, eax            ; __NR_read = 0
    syscall
    test rax, rax
    jg   .rok
    lea  rsi, [pcR]
    call puterr
    jmp  .die
.rok:
    mov  [nslot], eax        ; SAVE read count — put1 clobbers eax!
    lea  rsi, [pcR]
    call put1

    ; ---- write(1, scratch, n): dump maps text (parsed by driver in pass A)
    mov  edx, [nslot]
    lea  rsi, [scratch]
    xor  edi, edi
    add  edi, 1
    xor  eax, eax
    add  eax, 1              ; __NR_write = 1
    syscall

    ; ---- DIAG: openat(map_files path, O_RDONLY) — marker Q + errno on failure
    lea  rdi, [mf_prefix]
    xor  esi, esi            ; O_RDONLY = 0
    mov  edx, -100           ; AT_FDCWD
    xor  eax, eax
    add  eax, 2              ; __NR_openat
    syscall
    test rax, rax
    jg   .qok
    lea  rsi, [pcQ]
    call puterr
    jmp  .die
.qok:
    mov  edi, eax            ; close(diag fd)
    xor  eax, eax
    add  eax, 3              ; __NR_close
    syscall
    lea  rsi, [pcQ]
    call put1

    ; ---- openat("/proc/self/map_files/<vma>", O_RDWR)  (mf_prefix+pathA are contiguous)
    lea  rdi, [mf_prefix]
    mov  esi, 2              ; O_RDWR
    mov  edx, -100           ; AT_FDCWD
    xor  eax, eax
    add  eax, 2              ; __NR_openat
    syscall
    test rax, rax
    jg   .ao
    lea  rsi, [pcO]
    call puterr
    jmp  .die
.ao:
    mov  [vfd], eax
    lea  rsi, [pcO]
    call put1

    ; ---- pwrite64(vfd, wbuf, 4, DOFFV)   (offset in R10!)
    mov  eax, DOFFV          ; imm32 via EAX — safe encoding
    mov  r10, rax            ; zero-extends to full offset
    mov  edi, [vfd]
    lea  rsi, [wbuf]
    mov  edx, 4
    mov  eax, 18             ; __NR_pwrite64 = 18
    syscall
    test rax, rax
    jg   .wok
    lea  rsi, [pcP]
    call puterr
    jmp  .die
.wok:
    lea  rsi, [pcP]
    call put1

    pop  rbp
    mov  edi, 7              ; SUCCESS
.die:
    xor  edx, edx
    mov  eax, 60             ; __NR_exit
    syscall
