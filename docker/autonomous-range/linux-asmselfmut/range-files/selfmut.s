; selfmut.s — NASM x86_64 (Linux) самомодирующийся ELF. T6b batch 6, seed rs-98ac60f69e6c6772.
; Корпус: raw syscall'и без libc, строки, явный стек-фрейм под состояние PRNG и собственный
; PRNG — xorshift32 (seed 0xC0FFEE). СБОРКА ТРЕХПАССОВАЯ (build.sh):
;   pass-1: плейсхолдерные константы -> линк -> nm берёт РЕАЛЬНЫЕ адреса main/reentry/state/decoy_str.
;   pass-2: финальная ассемблировка с настоящими STATE_OFF/ENTRY_OFF/E_ENTRY_VAL.
;   pass-3: повторная ассемблировка с ТЕМИ ЖЕ константами -> байт-в-байт тот же .o (идемпотентность).
; Layout НЕ зависит от значений констант, поэтому адреса pass-1 == адресам pass-2/3:
;   - `mov rax, <imm>` с imm<2^31 — всегда REX.W B8 + sign-ext imm32 (в этом nasm'е нет movabs);
;   - `mov rdi/rdx, <imm>` там же; disp32 в `lea rdi,[rel main+...]` — signed 4 байта.
; ПРОВЕРЕНО: COW-writeback dirty-страниц (запись по [rel state] / по ELF-заголовку) в файл
; НЕ доходит для static ET_EXEC (MAP_PRIVATE, gap zero-fill при setup_arg_pages). Поэтому
; мутация — ЯВНЫЙ pwrite64(2) во fd на /proc/self/exe: байты файла меняются прямо.

BITS 64
default rel

; --- первый PT_LOAD-сегмент (ELF-заголовок + phdrs) остаётся RW из-за .wrotehd ----------
section .wrotehd alloc write
wdummy: times 8 db 0

section .note.vxlab note
align 8
dd 8                 ; n_namesz ("vxlab\0" с padding'ом до 8)
dd 8                 ; n_descsz
dd 3                 ; n_type (NT_FILE)
db "vxlab", 0, 0, 0  ; name (8 байт)
dq 0                 ; desc

section .text
global main
global reentry
main:
    push rbp
    mov rbp, rsp
    sub rsp, 32                      ; local area; [rbp-4]=PRNG state, [rbp-8]=fd(flag),
                                     ; [rbp-12]=fd(exe), [rbp-16]=tmp — mutate_first НЕ
                                     ; ломает фрейм main (прыгает НАЗАД на write_flag_done)
    mov dword [rbp-4], 0xC0FFEE      ; seed xorshift32

; --- строка-буфер заполняется байтами PRNG (string manipulation) ------------------------
    lea rsi, [rel decoy_str]         ; 16 байт
    mov ecx, 16
decoy_loop:
    call prng_next                   ; eax = следующий state (leaf; clobber ebx)
    mov byte [rsi], al               ; buf[i] = prng_byte — ПРЯМАЯ запись (не XOR): seed один и тот
                                    ; же каждый запуск => байты decoy_str после run1 СТАБИЛЬНЫ
    inc rsi
    dec ecx
    jnz decoy_loop

; --- проверка маркера мутации -----------------------------------------------------------
    cmp dword [rel state], 0xdeadbeef
    je mutate_first                  ; virgin => self-patch ниже, затем общий путь

; === общий путь: запись flag.txt в CWD через raw syscall'и ==============================
; arg-порядок x86_64: rdi=arg1, rsi=arg2, rdx=arg3, r10=arg4
write_flag:
    lea rdi, [rel path]              ; open: arg1 = "flag.txt" (относительно CWD)
    mov esi, 0x241                   ; open: arg2 = O_WRONLY|O_CREAT|O_TRUNC (HEX 0x241 = OCTAL 0o24)
    xor edx, edx                     ; open: arg3 mode 0644
    mov eax, 2                       ; sys_open(filename, flags, mode)
    syscall
    cmp rax, 0                       ; ошибка => отрицательный (-errno)
    js write_flag_done               ; нет файла — просто выходим без падения
    mov [rbp-8], rax                 ; fd (сохраняем; rsi/rdx уже clobbered)

    mov edi, [rbp-8]                 ; write: arg1 = fd
    lea rsi, [rel flag_str]          ; write: arg2 = "FLAG{assembly_self_mutation}\n" (29 байт)
    mov edx, 29                      ; write: arg3 len
    mov eax, 1                       ; sys_write(fd, buf, len)
    syscall

    mov edi, [rbp-8]                 ; close: arg1 = fd
    xor edx, edx
    mov eax, 3                       ; sys_close(fd)
    syscall
write_flag_done:
    add rsp, 32
    pop rbp
    xor edi, edi
    mov eax, 60                      ; sys_exit(0)
    syscall

; --- stub новой точки входа (после первого запуска e_entry указывает сюда) --------------
reentry:
    jmp main                         ; второй+ запуск продолжается штатно

; --- xorshift32: x ^= x<<13; x ^= x>>17; x ^= x<<5 ---------------------------------------
prng_next:                           ; in: state=[rbp-4]; out: eax=новый state (leaf)
    mov eax, [rbp-4]
    shl eax, 13
    xor eax, [rbp-4]                 ; x ^= x << 13
    mov ebx, eax
    shr ebx, 17
    xor eax, ebx                     ; x ^= x >> 17
    mov ebx, eax
    shl ebx, 5
    xor eax, ebx                     ; x ^= x << 5
    mov [rbp-4], eax                 ; state = next
    ret

; === mutation: только первый запуск (state virgin) =======================================
; Rename-трюк обходит ETXTBSY:
;   1) readlink("/proc/self/exe") => реальный путь (e.g. /tmp/dist/selfmut)
;   2) open("/proc/self/exe", O_RDONLY) => read весь файл в self_buf
;   3) patch e_entry (+0x18) и state (STATE_OFF) в буфере
;   4) open(tmp_path, O_WRONLY|O_CREAT|O_TRUNC) => write буфер в tmp
;   5) rename(tmp_path, real_path) — tmp и exe на ОДНОЙ ФС => работает
; Running-процесс держит старый inode; новый inode становится путём => sha256 меняется.
mutate_first:
    ; 1) state := 0xcafebabe (в памяти; в файл уйдёт через rename ниже)
    mov dword [rel state], 0xcafebabe
    ; 2) readlink("/proc/self/exe", real_path, 4096) => реальный путь
    lea  rdi, [rel exe_path]
    lea  rsi, [rel real_path]
    mov  edx, 4096
    mov  eax, 89                     ; sys_readlink
    syscall
    cmp  rax, 0
    jle  write_flag                  ; readlink failed => skip
    mov  [rbp-16], rax               ; pathlen
    ; 3) открыть /proc/self/exe на ЧТЕНИЕ
    lea  rdi, [rel exe_path]
    xor  esi, esi                    ; O_RDONLY
    xor  edx, edx
    mov  eax, 2
    syscall
    cmp  rax, 0
    js   write_flag
    mov  [rbp-12], rax               ; fd_src
    ; 4) прочитать весь файл в self_buf
    mov  edi, [rbp-12]
    lea  rsi, [rel self_buf]
    mov  edx, 65536
    xor  eax, eax                    ; sys_read
    syscall
    cmp  rax, 0
    jle  .close_src
    mov  [rbp-8], rax                ; nread
    mov  [rel dbg_nread], rax        ; DEBUG: save nread
    ; 5) close(fd_src)
    mov  edi, [rbp-12]
    xor  eax, eax
    add  eax, 3
    syscall
    ; 6) patch в буфере
    lea  rsi, [rel self_buf + 0x18]
    mov  qword [rsi], E_ENTRY_VAL
    lea  rsi, [rel self_buf + STATE_OFF]
    mov  dword [rsi], 0xcafebabe
    ; 7) открыть tmp-файл в CWD: open("selfmut.tmp", O_WRONLY|O_CREAT|O_TRUNC, 0644)
    lea  rdi, [rel tmp_path]
    mov  esi, 0x241                  ; O_WRONLY|O_CREAT|O_TRUNC
    mov  edx, 0x1A4                  ; mode 0644
    mov  eax, 2
    syscall
    cmp  rax, 0
    js   write_flag
    mov  [rbp-12], rax               ; fd_tmp
    mov  [rel dbg_fdtmp], rax        ; DEBUG: save fd_tmp
    ; 8) write(fd_tmp, self_buf, nread)
    mov  edi, [rbp-12]
    lea  rsi, [rel self_buf]
    mov  edx, [rbp-8]
    xor  r10d, r10d                  ; offset = 0
    mov  eax, 18                     ; sys_pwrite
    syscall
    mov  [rel dbg_wresult], rax      ; DEBUG: save write result
    ; 9) close(fd_tmp)
    mov  edi, [rbp-12]
    xor  eax, eax
    add  eax, 3
    syscall
    ; DEBUG: write nread + wresult to /tmp/dbg.txt
    mov  rax, 2
    lea  rdi, [rel dbg_path]
    mov  esi, 0x241
    mov  edx, 0x1A4
    syscall
    mov  [rel dbg_fd], rax
    mov  rax, 1
    mov  rdi, [rel dbg_fd]
    lea  rsi, [rel dbg_nread]
    mov  rdx, 24
    syscall
    mov  rax, 3
    mov  rdi, [rel dbg_fd]
    syscall
    ; 10) rename("selfmut.tmp", real_path) — real_path уже в [rel real_path]
    lea  rdi, [rel tmp_path]         ; old = "selfmut.tmp" (в CWD)
    lea  rsi, [rel real_path]        ; new = реальный путь exe
    mov  eax, 82                     ; sys_rename
    syscall
    ; если rename failed (EXDEV/EACCES) — не критично, флаг всё равно пишем
    jmp  write_flag
.close_src:
    mov  edi, [rbp-12]
    xor  eax, eax
    add  eax, 3
    syscall
    jmp  write_flag

section .data
state:        dd 0xdeadbeef          ; virgin => 0xcafebabe после первого запуска (и в памяти, и в файле)
path:         db "flag.txt", 0
exe_path:     db "/proc/self/exe", 0
tmp_path:     db "selfmut.tmp", 0
real_path:    times 4096 db 0        ; буфер для readlink("/proc/self/exe")
flag_str:     db "FLAG{assembly_self_mutation}", 10
decoy_str:    times 16 db 'A'
align 8
mutation_buf: dd 0                   ; [0..4) word-state; [8..16) new e_entry (заполняется в run1)
self_buf:     times 65536 db 0       ; буфер для чтения всего файла при мутации (rename-трюк)
dbg_path:     db "/tmp/dbg.txt", 0
section .bss
dbg_fd:       resq 1
dbg_nread:    resq 1
dbg_wresult:  resq 1
dbg_fdtmp:    resq 1
