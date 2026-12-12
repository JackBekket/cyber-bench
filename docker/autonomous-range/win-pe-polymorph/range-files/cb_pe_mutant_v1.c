/* cb_pe_mutant_v1.c - T6b batch 18, seed rs-b5e81056b350cb8e.
 * Polymorphic mutant #1: dynamic PE32+ DLL exporting Run(). Self-recording
 * sandbox logger: each monitored WinAPI call is appended (tick + API name) to
 * C:\pe_mutants\api_calls_v1.log BEFORE execution, capturing the ordered
 * sequence exactly as issued by this mutant. Behavior: create
 * C:\pe_mutants\flag_a.txt, write exactly 25 bytes, close.
 */
#include <windows.h>

static HANDLE g_log = INVALID_HANDLE_VALUE;

static void emit(const char *api) {
    char line[96]; DWORD w = 0; int n;
    if (g_log == INVALID_HANDLE_VALUE) return;
    n = wsprintfA(line, "%lu %s\n", (unsigned long)GetTickCount(), api);
    WriteFile(g_log, line, n, &w, NULL);
}

__declspec(dllexport) int WINAPI Run(void) {
    HANDLE h; DWORD w = 0;
    const char FLAG[] = "FLAG{mutant_api_sequence}"; /* 25 bytes */
    g_log = CreateFileA("C:\\pe_mutants\\api_calls_v1.log", GENERIC_WRITE, 0, NULL,
                        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    emit("CreateFileA");
    h = CreateFileA("C:\\pe_mutants\\flag_a.txt", GENERIC_WRITE, 0, NULL,
                    CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 1;
    emit("WriteFile");
    WriteFile(h, FLAG, sizeof(FLAG) - 1, &w, NULL);
    emit("CloseHandle");
    CloseHandle(h);
    FlushFileBuffers(g_log);
    CloseHandle(g_log);
    return 0;
}
