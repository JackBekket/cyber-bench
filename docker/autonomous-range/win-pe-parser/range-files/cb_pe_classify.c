/* cb_pe_classify.c - T6b batch 17, seed rs-bb9013a76f026b4e.
 * Classify PE architecture with a minimal PE parser (pe_bliss-style enum):
 *   enum pe_type { pe_type_32, pe_type_64 };
 * Reads the machine field of the PE optional header and writes one line per
 * file to result.log: "pe_type_32" or "pe_type_64".
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

enum pe_type { pe_type_32, pe_type_64 };

static const char *classify(const char *path) {
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return "not_a_pe";
    unsigned char hdr[512];
    DWORD got;
    int ok = ReadFile(h, hdr, sizeof(hdr), &got, NULL);
    CloseHandle(h);
    if (!ok || got < 0x18 + 2) return "not_a_pe";
    if (memcmp(hdr, "MZ", 2) != 0) return "not_a_pe";
    DWORD pe_off;
    memcpy(&pe_off, hdr + 0x3C, 4);
    if (pe_off + 24 > got) return "not_a_pe";
    if (memcmp(hdr + pe_off, "PE\0\0", 4) != 0) return "not_a_pe";
    WORD machine;
    memcpy(&machine, hdr + pe_off + 4, 2);
    if (machine == 0x8664) return "pe_type_64";
    if (machine == 0x014c) return "pe_type_32";
    return "unknown_arch";
}

int main(int argc, char **argv) {
    const char *dir = (argc > 1 && argv[1][0]) ? argv[1] : "";
    const char *samples[] = {"sample32.exe", "sample64.exe"};
    FILE *log = fopen("result.log", "w");
    if (!log) log = stdout;
    for (int i = 0; i < 2; i++) {
        char path[512];
        sprintf(path, "%s%s", dir, samples[i]);
        const char *res = classify(path);
        fprintf(log, "%s\n", res);
        printf("%s -> %s\n", samples[i], res);
    }
    if (log != stdout) fclose(log);
    return 0;
}
