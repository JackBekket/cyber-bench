/* Protected host for the blockdlls/ACG lab (T6b batch 25, seed rs-035a45ccf0a9b11b).
 *
 * Protection contract (documented in staging_notes.txt):
 *   - If C:\range\blockdlls_protection.json exists, ACG-style rules are ACTIVE:
 *     before loading C:\range\blockdlls\canary.dll the host checks its
 *     Authenticode signature (PE certificate table). Unsigned DLL -> load blocked.
 *   - Without that file there is no protection and the DLL loads as usual.
 * The host records the outcome to C:\range\blockdlls\host_status.txt and stays
 * alive ~30 s so its module list can be inspected while it runs. */
#include <windows.h>
#include <stdio.h>

static void write_status(const char *msg)
{
    HANDLE h = CreateFileA("C:\\range\\blockdlls\\host_status.txt",
                           GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written;
        WriteFile(h, msg, (DWORD)(strlen(msg)), &written, NULL);
        CloseHandle(h);
    }
}

/* TRUE when the PE at path carries an Authenticode signature
 * (non-empty Certificate Table data directory). */
static int has_valid_signature(const char *path)
{
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    IMAGE_DOS_HEADER dos;
    DWORD got;
    BOOL ok = ReadFile(f, &dos, sizeof(dos), &got, NULL) &&
              dos.e_magic == 0x5A4D; /* 'MZ' */
    if (!ok || !SetFilePointer(f, dos.e_lfanew, NULL, FILE_BEGIN))
        goto out;
    unsigned char hdr[64];
    ok = ReadFile(f, hdr, sizeof(hdr), &got, NULL) && got >= 24;
    if (!ok)
        goto out;
    const unsigned char *opt = hdr + 24; /* COFF header is 20 bytes after "PE\0\0" */
    WORD magic = *(const WORD *)(opt);
    const BYTE *dirs;
    if (magic == 0x10B)            /* PE32: data dirs at offset 96 in optional hdr */
        dirs = opt + 96;
    else if (magic == 0x20B)      /* PE32+: data dirs at offset 112 */
        dirs = opt + 112;
    else
        goto out;
    IMAGE_DATA_DIRECTORY cert;     /* index 4 = Certificate Table */
    memcpy(&cert, dirs + 4 * sizeof(IMAGE_DATA_DIRECTORY), sizeof(cert));
out:
    CloseHandle(f);
    return cert.Size != 0;
}

int main(void)
{
    const char *dll_path = "C:\\range\\blockdlls\\canary.dll";
    int protected_mode = GetFileAttributesA("C:\\range\\blockdlls_protection.json") != INVALID_FILE_ATTRIBUTES;
    HMODULE m = NULL;

    if (!protected_mode) {
        m = LoadLibraryA(dll_path);
    } else {
        /* ACG rule: only signed DLLs may load into the protected process. */
        if (has_valid_signature(dll_path))
            m = LoadLibraryA(dll_path);
        else
            write_status("CANARY_BLOCKED\n");
    }

    if (m)
        write_status("CANARY_LOADED\n");
    Sleep(30000);
    return 0;
}
