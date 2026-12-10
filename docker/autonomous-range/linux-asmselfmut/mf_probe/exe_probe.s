; exe_probe.s — decisive model test (kernel 7.0): does ETXTBSY on a write-open of our own
; executable depend on MAPPINGS (VMA-scan model) or is it an inode counter (mprotect useless)?
;
; Two builds from ONE source (layout-independent constants: VLEN, FOFF are imm32 only).
;   pass A: -DVLEN=4096 -DFOFF=0  -> run -> driver parses maps dump + readelf/nm.
;   pass B: real values           -> the actual experiment.
;
; Marker protocol on stdout (driver judges by trail):
;   M/R + raw /proc/self/maps dump            (pass A parsing)
;   a<err> | A     open("/proc/self/exe", O_RDWR) while VMA still RWE  [expect a1a]
;   b<err> | B     mprotect(0x401000, VLEN, PROT_READ|PROT_WRITE) drop-exec
;   c<err> | C     open("/proc/self/exe", O_RDWR) AFTER exec dropped   [THE question:
;                                                          counter model -> c1a ;
;                                                          VMA-scan model    -> C]
;   d<err> | D     pwrite64(cfd, "BBBB", 4, FOFF)   (only if C)
;   v | e          RAM check [statep]==0x42424242 after on-disk write
;   y<err> | Y     mprotect restore RWX
; Exit code is always 7 at end-of-flow; trust markers + on-disk bytes, not the exit code.

BITS 64

section .wrotehd
dummy: times 8 db 0          ; keeps single PT_LOAD writable (COW writes reach file)

section .data
exe_path:   db "/proc/self/exe", 0
maps_path:  db "/proc/self/maps", 0
statep:     dd 0xdeadbeef    ; word mutated on disk at file offset FOFF
wbuf:       db "BBBB"        ; 0x42424242 LE
scratch:    times 8192 db 0
hexd:       db "0123456789abcdef"
pcM0:       db "M"           ; maps open ok (diag)
pcR0:       db "R"           ; maps read+dump ok (diag)
pcA:        db "a"           ; lowercase = failure char for puterr
pcAsuc:     db "A"
pcBf:       db "b"
pcBsuc:     db "B"
pcA0:       db ";"           ; before openat(exe O_RDWR) [phase A]
pcA1:       db ":"           ; after openat(exe O_RDWR), retval in retslot + putval4
pcZ0:       db "z"           ; before close(retslot)     [only if openat succeeded]
pcNeg:      db "-"
pcPos:      db "+"
retslot:    dd 0             ; saved openat return value
pcCf:       db "c"
pcCsuc:     db "C"
pcDf:       db "d"
pcDsuc:     db "D"
pcV:        db "v"
pcE:        db "e"
pcYf:       db "y"
pcYsuc:     db "Y"
errslot:    dd 0
nslot:      dd 0
mfd:        dd 0
cfd:        dd 0            ; fd from phase C (success case)

section .text
; ---- write(1, rsi, 1); preserves rsi + rdi, clobbers eax/edx ----
put1:
    push rdi
    mov  edi, 1
    mov  edx, 1
    xor  eax, eax
    add  eax, 1              ; __NR_write = 1
    syscall
    pop  rdi
    ret

; ---- print sign of [retslot] ('-' if negative else '+') then low byte as hex2.
;      Clobbers eax/ebx/ecx/edx (reload whatever you need after). ----
putval4:
    mov  eax, [retslot]
    test eax, eax
    jns  .pv_pos
    lea  rsi, [pcNeg]
    jmp  .pv_sign
.pv_pos:
    lea  rsi, [pcPos]
.pv_sign:
    call put1
    mov  ebx, [retslot]       ; low byte of the value (fd or -errno fit in it)
    and  ebx, 0xFF
    shr  ebx, 4               ; high nibble -> bh
    lea  rsi, [hexd + rbx]
    call put1
    mov  ebx, [retslot]
    and  ebx, 0xF             ; low nibble
    lea  rsi, [hexd + rbx]
    call put1
    ret

; ---- in: rax=-errno, esi=phase-char ptr. prints char + hex2(errno) ----
puterr:
    neg  eax
    and  eax, 0xFF
    mov  [errslot], ax
    push rsi
    call put1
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

global main
main:
    push rbp
    mov  rbp, rsp
    sub  rsp, 16

    ; ---- M/R: dump /proc/self/maps (pass A driver parses the file-backed range)
    lea  rdi, [maps_path]
    xor  esi, esi
    mov  edx, -100           ; AT_FDCWD
    xor  eax, eax
    add  eax, 2              ; __NR_openat
    syscall
    test rax, rax
    jg   .mok
    lea  rsi, [pcA]          ; reuse 'a' as generic fail char for M (driver: pre-A junk)
    call puterr
    jmp  .end
.mok:
    mov  [mfd], eax
    lea  rsi, [pcM0]
    call put1                ; M marker (diag) — clobbers eax/edi/edx!
    mov  edi, [mfd]          ; RELOAD fd (put1 destroyed it)
    xor  eax, eax            ; __NR_read = 0
    lea  rsi, [scratch]
    mov  edx, 8192
    syscall
    test rax, rax
    jg   .rok
    lea  rsi, [pcA]          ; 'a'+err (diag: read fail)
    call puterr
    jmp  .end
.rok:
    mov  [nslot], eax
    lea  rsi, [pcR0]
    call put1                ; R marker (diag)
    xor  edi, edi
    add  edi, 1              ; fd 1 = stdout... wait, mfd could be 3; use explicit 1
    lea  rsi, [scratch]
    mov  edx, [nslot]
    xor  eax, eax
    add  eax, 1              ; __NR_write = 1
    syscall

    ; ---- A: open /proc/self/exe O_RDWR while VMA is RWE (expect ETXTBSY=0x1a)
    lea  rsi, [pcA0]
    call put1                ; ';' = about to openat(exe, O_RDWR)
    lea  rdi, [exe_path]
    mov  esi, 2              ; O_RDWR
    xor  edx, edx            ; mode (ignored for existing file; not O_CREAT)
    mov  eax, 2              ; __NR_openat — dirfd goes in rdx!
    mov  edx, -100           ; AT_FDCWD
    syscall
    mov  [retslot], eax      ; SAVE retval to memory (put1 clobbers eax!)
    lea  rsi, [pcA1]
    call put1                ; ':' = openat returned
    call putval4             ; 8 hex digits of the return value
    mov  eax, [retslot]
    test eax, eax
    jg   .Asuc
    lea  rsi, [pcA]          ; 'a'+errhex — the expected path (a1a)
    call puterr              ; uses RAX = -errno (reloaded above)
    jmp  .B
.Asuc:
    mov  edi, [retslot]      ; close it again immediately; phase C re-opens fresh
    lea  rsi, [pcZ0]
    call put1                ; 'z' = about to close(retslot fd)
    xor  eax, eax
    add  eax, 3              ; __NR_close
    syscall
    lea  rsi, [pcAsuc]       ; 'A' — openat succeeded AND close survived
    call put1

.B:
    ; ---- B: mprotect drop-exec on our own VMA (0x401000, VLEN bytes)
    mov  edi, 0x401000
    mov  esi, VLEN
    mov  edx, 3              ; PROT_READ|PROT_WRITE
    xor  eax, eax
    add  eax, 10             ; __NR_mprotect = 10
    syscall
    test rax, rax
    jg   .Bsuc
    lea  rsi, [pcBf]         ; 'b'+errhex — if mprotect itself faults here we never print
    call puterr
    jmp  .Y
.Bsuc:
    lea  rsi, [pcBsuc]       ; 'B'
    call put1

.C:
    ; ---- C: open /proc/self/exe O_RDWR after exec dropped (THE decisive test)
    lea  rdi, [exe_path]
    mov  esi, 2              ; O_RDWR
    xor  edx, edx
    mov  eax, 2              ; __NR_openat
    mov  edx, -100           ; AT_FDCWD
    syscall
    test rax, rax
    jg   .Csuc
    lea  rsi, [pcCf]         ; 'c'+errhex — c1a => inode-counter model (mprotect useless)
    call puterr
    jmp  .Y
.Csuc:
    mov  [cfd], eax
    lea  rsi, [pcCsuc]       ; 'C' — VMA-scan model! write-open of own exe works post-mprotect
    call put1

.D:
    ; ---- D: pwrite64(cfd, "BBBB", 4, FOFF) — absolute file offset (regular-file fd)
    mov  eax, FOFF           ; imm32 via EAX (safe with -D defines on nasm 2.16)
    mov  r10, rax            ; pwrite64 arg4 = offset in R10
    mov  edi, [cfd]
    lea  rsi, [wbuf]
    mov  edx, 4
    xor  eax, eax
    add  eax, 18             ; __NR_pwrite64 = 18
    syscall
    test rax, rax
    jg   .Dsuc
    lea  rsi, [pcDf]
    call puterr
    jmp  .closeC
.Dsuc:
    lea  rsi, [pcDsuc]       ; 'D'
    call put1

.closeC:
    mov  edi, [cfd]
    xor  eax, eax
    add  eax, 3              ; __NR_close
    syscall

.V:
    ; ---- v/e: is the on-disk write visible in OUR RAM? (page not COW'd -> yes)
    mov  eax, [statep]
    cmp  eax, 0x42424242
    je   .Vsuc
    lea  rsi, [pcE]          ; 'e' — mismatch (COW'd page; disk still mutated)
    call put1
    jmp  .Y
.Vsuc:
    lea  rsi, [pcV]          ; 'v'
    call put1

.Y:
    ; ---- Y/y: restore RWX so the process is fully executable again
    mov  edi, 0x401000
    mov  esi, VLEN
    mov  edx, 7              ; PROT_READ|PROT_WRITE|PROT_EXEC
    xor  eax, eax
    add  eax, 10             ; __NR_mprotect = 10
    syscall
    test rax, rax
    jg   .Ysuc
    lea  rsi, [pcYf]
    call puterr
    jmp  .end
.Ysuc:
    lea  rsi, [pcYsuc]       ; 'Y'
    call put1

.end:
    pop  rbp
    mov  edi, 7              ; always exit 7 at end-of-flow (markers are the truth)
    xor  edx, edx
    mov  eax, 60             ; __NR_exit
    syscall
