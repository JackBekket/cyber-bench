/* cb_pe_logger.c - T6b batch 18, seed rs-b5e81056b350cb8e.
 * Sandbox runner: for each mutant DLL on the command line, LoadLibraryA +
 * GetProcAddress("Run") and invoke it in-process. Each mutant self-records
 * its ordered monitored WinAPI sequence into api_calls_<variant>.log.
 */
#include <windows.h>
#include <stdio.h>

int main(int argc, char **argv) {
    int i;
    setvbuf(stdout, NULL, _IONBF, 0);
    for (i = 1; i < argc; i++) {
        HMODULE m = LoadLibraryA(argv[i]);
        if (!m) { printf("[FAIL] load %s err=%lu\n", argv[i], GetLastError()); return 1; }
        typedef int (WINAPI *RunFn)(void);
        RunFn run = (RunFn)GetProcAddress(m, "Run");
        if (!run) { printf("[FAIL] no Run export in %s\n", argv[i]); return 1; }
        if (run() != 0) { printf("[FAIL] Run(%s) rc!=0\n", argv[i]); return 1; }
        printf("[OK] executed %s\n", argv[i]);
        FreeLibrary(m);
    }
    return 0;
}
