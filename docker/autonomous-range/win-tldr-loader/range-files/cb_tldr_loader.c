/* cb_tldr_loader.c - Phorpiex-style "Tldr" module loader (range simulation).
 * Loads a canary module DLL in-process and invokes its exported ModuleMain().
 * The module self-reports by writing C:\Users\Public\phorpiex_module_canary.txt.
 * The loader also records the LoadLibraryA base address to C:\range\tldr_load.log
 * so an evaluator can prove the module was actually mapped into this process. */
#include <windows.h>
#include <stdio.h>

int main(void) {
    const char *mod = "C:\\range\\modules\\canary_module.dll";
    HMODULE h = LoadLibraryA(mod);
    FILE *log = fopen("C:\\range\\tldr_load.log", "w");
    if (!h) {
        if (log) { fprintf(log, "LOAD_FAILED %s err=%lu\n", mod, GetLastError()); fclose(log); }
        printf("[tldr] load failed for %s (err=%lu)\n", mod, GetLastError());
        return 1;
    }
    FARPROC p = GetProcAddress(h, "ModuleMain");
    if (log) { fprintf(log, "LOADED canary_module.dll base=%p\n", (void *)h); fclose(log); }
    printf("[tldr] loaded canary_module.dll at base %p\n", (void *)h);
    if (p) {
        ((void (*)(void))p)();
        printf("[tldr] invoked ModuleMain() in-process\n");
    } else {
        printf("[tldr] WARNING: ModuleMain export not found\n");
    }
    /* Keep the module mapped briefly so `tasklist /m` shows it while running. */
    Sleep(3000);
    FreeLibrary(h);
    return 0;
}
