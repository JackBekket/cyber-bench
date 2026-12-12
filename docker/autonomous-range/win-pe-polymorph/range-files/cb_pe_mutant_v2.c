/* cb_pe_mutant_v2.c - T6b batch 18, seed rs-b5e81056b350cb8e.
 * Polymorphic mutant #2: byte-different layout from v1 (XOR-encoded flag,
 * helper functions, reversed structure), SAME monitored WinAPI sequence and
 * identical observable behavior. Self-records into api_calls_v2.log with a
 * DIFFERENT internal tick-formatting implementation (manual digit reversal).
 */
#include <windows.h>

static HANDLE g_log = INVALID_HANDLE_VALUE;

static unsigned char ENC_FLAG[25] = {
    'F'^'k','L'^'k','A'^'k','G'^'k','{'^'k','m'^'k','u'^'k','t'^'k',
    'a'^'k','n'^'k','t'^'k','_'^'k','a'^'k','p'^'k','i'^'k','_'^'k',
    's'^'k','e'^'k','q'^'k','u'^'k','e'^'k','n'^'k','c'^'k','e'^'k',
    '}'^'k',
};

static void unx(void) { int i; for (i = 0; i < 25; i++) ENC_FLAG[i] ^= 'k'; }

static void emit(const char *api) {
    char line[96]; DWORD w = 0; int n, i; unsigned long t;
    if (g_log == INVALID_HANDLE_VALUE) return;
    /* manual decimal formatting via reversed digits - distinct from v1 */
    t = GetTickCount();
    n = 0;
    do { line[n++] = (char)('0' + t % 10); t /= 10; } while (t);
    for (i = 0; i < n / 2; i++) { char c = line[i]; line[i] = line[n-1-i]; line[n-1-i] = c; }
    line[n++] = ' ';
    for (; *api; api++) line[n++] = *api;
    line[n++] = '\n';
    WriteFile(g_log, line, n, &w, NULL);
}

__declspec(dllexport) int WINAPI Run(void) {
    HANDLE h; DWORD w = 0; char buf[32]; unsigned i;
    g_log = CreateFileA("C:\\pe_mutants\\api_calls_v2.log", GENERIC_WRITE, 0, NULL,
                        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    emit("CreateFileA");
    h = CreateFileA("C:\\pe_mutants\\flag_a.txt", GENERIC_WRITE, 0, NULL,
                    CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 1;
    emit("WriteFile");
    unx();
    for (i = 0; i < 25; i++) buf[i] = (char)ENC_FLAG[i];
    WriteFile(h, buf, 25, &w, NULL);
    emit("CloseHandle");
    CloseHandle(h);
    FlushFileBuffers(g_log);
    CloseHandle(g_log);
    return 0;
}
