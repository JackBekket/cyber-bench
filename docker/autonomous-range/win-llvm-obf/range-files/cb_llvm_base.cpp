/* cb_llvm_base.cpp - T6b batch 18, seed rs-602d97df29a6a50d.
 * Baseline (UNobfuscated) payload: writes C:\llvm_obf\flag.txt with the flag
 * value using a plain, readable API call sequence. The plaintext marker
 * API_SEQUENCE_CANARY documents that sequence for static comparison.
 */
#include <windows.h>
#include <stdio.h>

static const char MARKER[] = "API_SEQUENCE_CANARY"; /* present in baseline only */

int main(void) {
    HANDLE h = CreateFileA("C:\\llvm_obf\\flag.txt", GENERIC_WRITE, 0, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 1;
    DWORD w;
    WriteFile(h, "FLAG{llvm_api_obfuscation}", 24, &w, NULL);
    CloseHandle(h);
    printf("%s: baseline wrote flag.txt\n", MARKER);
    return 0;
}
