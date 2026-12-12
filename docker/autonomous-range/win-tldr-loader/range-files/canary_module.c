/* cb_canary_module.c - Phorpiex-style canary payload module.
 * When the Tldr loader maps this DLL and calls ModuleMain(), the module proves
 * its in-process execution by writing the canary marker file. */
#include <windows.h>
#include <stdio.h>

__declspec(dllexport) void ModuleMain(void) {
    FILE *f = fopen("C:\\Users\\Public\\phorpiex_module_canary.txt", "w");
    if (f) {
        fputs("PHORPIEX_MODULE_LOADED", f);
        fclose(f);
    }
    OutputDebugStringA("cb_canary_module: ModuleMain executed in host process\n");
}
