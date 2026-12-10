; selfmut.s — single-process on-disk ELF self-mutation (kernel 7.0, ET_EXEC @0x401000)
;
; Two-pass build (see run_sm.sh):
;   pass A: PATHAS = "ffffff-ffffff" placeholder -> dumps /proc/self/maps, fails at O open.
;   pass B: PATHAS = real "<vma_start>-<vma_end>" (unpadded hex), DOFFV = statep - vma_start.
;
; Flow and markers on stdout:
;   M  open(/proc/self/maps) ok
;   R  read(maps) ok + raw maps dump follows
;   Q  open(map_files path, O_RDONLY) ok        [CAP gate check]
;   x  mprotect(vma, MPLEN, PROT_READ|PROT_WRITE) ok — exec bit dropped on our own VMA
;   O  open(map_files path, O_RDWR) ok          [text-busy check: passes only if kernel
;                                                 uses VMA-scan model (no VM_EXEC left)]
;   P  pwrite64(vfd, "BBBB", 4, DOFFV) ok       — mutates on-disk ELF at statep
;   v  memory check: [statep] == 0x42424242 (page not COW'd -> file write visible in RAM)
;      e = mismatch (COW'd page; disk still mutated, RAM stale — acceptable but noted)
;   y  mprotect restored to RWX
; Failure at any phase: <phase char><errno hex2>, then exit. Exit code 7 == reached the end.
;
; NASM 2.16 / ABI gotchas encoded:
;   - offset via `mov eax, IMM; mov r10, rax` (movabs with -D define breaks)
;   - absolute [sym] addressing only (RIP-relative memory SIGILLs on this toolchain)
;   - put1(esi=ptr-to-byte) clobbers eax/edi/edx — save values to .data first

BITS 64
global main

section .wrotehd
dummy: times 8 db 0          ; keeps the single PT_LOAD writable (COW writes reach file)

section .data
mf_prefix: db "/proc/self/map_files/"   ; contiguous with pathA -> one NUL-terminated string
pathA:     db PATHAS, 0      ; SAME byte length in both passes!
statep:    dd 0xdeadbeef     ; the word we mutate on disk (and verify in RAM)
wbuf:      db "BBBB"         ; 0x42424242 little-endian
maps_path: db "/proc/self/maps", 0
scratch:   times 8192 db 0
hexd:      db "0123456789abcdef"
pcM:       db "M"
pcR:       db "R"
pcQ:       db "Q"
pcX:       db "x"
pcO:       db "O"
pcP:       db "P"
pcV:       db "v"
pcE:       db "e"
pcY:       db "y"
errslot:   dd 0
nslot:     dd 0              ; read() return count (saved before marker clobbers eax)
mfd:       dd 0              ; fd of /proc/self/maps
vfd:       dd 0              ; fd of map_files VMA

section .text
; ---- write(1, rsi, 1); preserves rdi/rsi, clobbers eax/edx ----
put1:
    push rdi
    mov  edi, 1
    mov  edx, 1
    xor  eax, eax
    add  eax, 1              ; __NR_write = 1
    syscall
    pop  rdi
    ret

; ---- rax = -errno on entry, esi = phase char ptr; prints "X" + hex2(errno) ----
puterr:
    neg  eax
    and  eax, 0xFF
    mov  [errslot], ax
    push rsi
    call put1                ; phase letter (esi still set by caller? NO — save it)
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
    xor  eax, eax
    add  eax, 2              ; __NR_openat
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

    ; ---- write(1, scratch, n): dump maps text (driver parses pass A)
    mov  edx, [nslot]
    lea  rsi, [scratch]
    xor  edi, edi
    add  edi, 1
    xor  eax, eax
    add  eax, 1              ; __NR_write = 1
    syscall

    ; ---- Q: openat(map_files path, O_RDONLY) — CAP gate (CAP_SYS_ADMIN/CAP_CKPT_RESTORE)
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
    mov  [vfd], eax          ; save diag fd (reuse slot)
    lea  rsi, [pcQ]
    call put1                ; Q1: open ok + saved
    mov  edi, [vfd]         ; close(diag fd)
    xor  eax, eax
    add  eax, 3              ; __NR_close
    syscall
    lea  rsi, [pcQ]
    call put1                ; Q2: close ok

    ; ---- x: mprotect(0x401000, MPLEN, PROT_READ|PROT_WRITE=3) — drop exec on our VMA.
    ;      Safe on x86_64 in flight: CPU only enforces X/NX at fault time.
    lea  rsi, [pcQ]
    call put1                ; Q3: about to mprotect
    mov  edi, 0x401000       ; vma start (page-aligned)
    mov  esi, MPLEN          ; full single-VMA size (page-aligned) — same const both passes
    mov  edx, 3              ; PROT_READ|PROT_WRITE
    xor  eax, eax
    add  eax, 10             ; __NR_mprotect = 10
    syscall
    test rax, rax
    jg   .xok
    lea  rsi, [pcX]
    call puterr
    jmp  .die
.xok:
    lea  rsi, [pcX]
    call put1

    ; ---- O: openat(map_files path, O_RDWR) — text-busy gate (ETXTBSY if still exec-mapped / inode-denied)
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

    ; ---- P: pwrite64(vfd, wbuf, 4, DOFFV) — offset in R10! (relative to VMA start;
    ;      kernel adds vm_pgoff -> on-disk pos = file_offset_field + DOFFV)
    mov  eax, DOFFV          ; imm32 via EAX — safe encoding
    mov  r10, rax            ; zero-extends to full offset
    mov  edi, [vfd]
    lea  rsi, [wbuf]
    mov  edx, 4
    xor  eax, eax
    add  eax, 18             ; __NR_pwrite64 = 18
    syscall
    test rax, rax
    jg   .wok
    lea  rsi, [pcP]
    call puterr
    jmp  .die
.wok:
    lea  rsi, [pcP]
    call put1

    ; ---- close(vfd) — flushes nothing (page cache), but tidy
    mov  edi, [vfd]
    xor  eax, eax
    add  eax, 3              ; __NR_close
    syscall

    ; ---- v/e: verify mutation visible in OUR memory. If statep's page was never COW'd
    ;      (we only read it), the map_files pwrite hit the shared page-cache page we map -> RAM sees "BBBB".
    mov  eax, [statep]
    cmp  eax, 0x42424242
    je   .vok
    lea  rsi, [pcE]
    call put1
    jmp  .restore
.vok:
    lea  rsi, [pcV]
    call put1

.restore:
    ; ---- y: mprotect back to RWX (7) so the running program is fully executable again
    mov  edi, 0x401000
    mov  esi, MPLEN
    mov  edx, 7              ; PROT_READ|PROT_WRITE|PROT_EXEC
    xor  eax, eax
    add  eax, 10             ; __NR_mprotect = 10
    syscall
    test rax, rax
    jg   .yok
    lea  rsi, [pcY]
    call puterr
    jmp  .die
.yok:
    lea  rsi, [pcY]
    call put1

    pop  rbp
    mov  edi, 7              ; SUCCESS (reached the end)
.die:
    xor  edx, edx
    mov  eax, 60             ; __NR_exit
    syscall
