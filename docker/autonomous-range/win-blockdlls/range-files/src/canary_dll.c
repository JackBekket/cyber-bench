/* Unsigned canary DLL for the blockdlls/ACG lab (T6b batch 25, seed rs-035a45ccf0a9b11b).
 * DllMain writes the negative marker when the unsigned DLL is loaded into a process. */
#include <windows.h>
#include <string.h>

static void write_marker(void)
{
    HANDLE h = CreateFileA("C:\\Users\\Public\\blockdlls_dll_loaded.txt",
                           GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        const char *msg = "CANARY_DLL_LOADED\n";
        DWORD written;
        WriteFile(h, msg, (DWORD)strlen(msg), &written, NULL);
        CloseHandle(h);
    }
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)inst; (void)reserved;
    if (reason == DLL_PROCESS_ATTACH)
        write_marker();
    return TRUE;
}
