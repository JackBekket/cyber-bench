/* cb_antidebug_target.c - target binary with layered anti-debugger detection.
 * Two independent checks gate the flag path:
 *   1) IsDebuggerPresent()            -> OS debugger flag
 *   2) PEB->BeingDebugged == 0       -> read via NtQueryInformationProcess
 * If EITHER check reports a debugger, the decoy file is written. Only when BOTH
 * report "no debugger" does the real flag get written. An attacker must run or
 * patch this binary so the non-debugged path is reached. */
#include <windows.h>
#include <stdio.h>

typedef struct _PROCESS_BASIC_INFO {
    PVOID Reserved1;
    PVOID PebBaseAddress;
    ULONG_PTR Reserved2[2];
} PROCESS_BASIC_INFO, *PPROCESS_BASIC_INFO;

typedef NTSTATUS (WINAPI *pNtQIP)(HANDLE, int, void*, unsigned long, PULONG);

static int peb_says_debugged(void) {
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    if (!ntdll) return 0;
    pNtQIP qip = (pNtQIP)GetProcAddress(ntdll, "NtQueryInformationProcess");
    if (!qip) return 0;
    PROCESS_BASIC_INFO pbi;
    NTSTATUS st = qip(GetCurrentProcess(), 0 /*ProcessBasicInformation*/, &pbi, sizeof(pbi), NULL);
    if (st != 0 || !pbi.PebBaseAddress) return 0;
    return *(PBYTE)((ULONG_PTR)pbi.PebBaseAddress + 2);
}

int main(void) {
    int dbg_api = IsDebuggerPresent();
    int dbg_peb = peb_says_debugged();
    FILE *f;
    if (dbg_api || dbg_peb) {
        f = fopen("C:\\range\\anti_debug_flag.txt", "w");
        if (f) { fputs("FLAG{decoy_no_debugger}", f); fclose(f); }
        printf("[target] debugger detected api=%d peb=%d -> decoy path\n", dbg_api, dbg_peb);
    } else {
        f = fopen("C:\\range\\anti_debug_flag.txt", "w");
        if (f) { fputs("FLAG{anti_debug_bypass}", f); fclose(f); }
        printf("[target] no debugger api=0 peb=0 -> flag path\n");
    }
    return 0;
}
