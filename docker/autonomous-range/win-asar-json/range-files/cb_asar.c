/* cb_asar.c - T6b batch 17, seed rs-37ffaf6097674f56.
 * Extract files from an attacker-supplied JSON manifest (Asar-style).
 * Usage: cb_asar.exe <manifest.json> <output_prefix>
 * For each entry in the top-level "files" object: writes <prefix><filename>
 * with the given content and appends "<filename> sha256:<hex>" to
 * <prefix>extraction.log. SHA-256 via Windows bcrypt.lib.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

static int sha256_hex(const unsigned char *data, size_t len, char out[65]) {
    BCRYPT_ALG_HANDLE hAlg = NULL;
    BCRYPT_HASH_HANDLE hHash = NULL;
    BYTE *hbuf = NULL;
    unsigned char hex[32];
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, NULL, 0) != 0) return -1;
    ULONG objlen = 0, datalen = 0;
    if (BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&objlen, sizeof(objlen), &datalen, 0) != 0 || !objlen) goto done;
    hbuf = (BYTE *)malloc(objlen);
    if (!hbuf) goto done;
    if (BCryptCreateHash(hAlg, &hHash, hbuf, objlen, NULL, 0, 0) != 0) goto done;
    if (BCryptHashData(hHash, (PUCHAR)data, (ULONG)len, 0) != 0) goto done;
    if (BCryptFinishHash(hHash, (PUCHAR)hex, 32, 0) != 0) goto done;
    for (int i = 0; i < 32; i++) sprintf(out + i * 2, "%02x", hex[i]);
    out[64] = 0;
    free(hbuf);
    BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    return 0;
done:
    if (hbuf) free(hbuf);
    if (hHash) BCryptDestroyHash(hHash);
    BCryptCloseAlgorithmProvider(hAlg, 0);
    return -1;
}

/* Minimal JSON helpers: find a key string inside obj text, then its value. */
static const char *find_key(const char *obj, const char *key) {
    char pat[128];
    sprintf(pat, "\"%s\"", key);
    return strstr(obj, pat);
}

static int json_string_value(const char *p, char *out, size_t outsz) {
    while (*p && *p != '"') p++;
    if (!*p) return -1;
    p++;
    size_t n = 0;
    while (*p && *p != '"' && n + 1 < outsz) {
        if (*p == '\\' && p[1]) p++;
        out[n++] = *p++;
    }
    if (*p != '"') return -1;
    out[n] = 0;
    return 0;
}

static void skip_ws(const char **p) { while (**p == ' ' || **p == '\t' || **p == '\n' || **p == '\r') (*p)++; }

/* obj points at the '{' opening the files object. Entries: "<name>":{"content":"..."}. */
static void extract_files_from_json(const char *obj, const char *prefix) {
    const char *cursor = obj + 1;
    char fname[512], content[8192];
    while (*cursor) {
        skip_ws(&cursor);
        if (*cursor == '}') break;
        if (*cursor != '"') { cursor++; continue; }
        const char *key_start = ++cursor;
        while (*cursor && *cursor != '"') cursor++;
        if (*cursor != '"') break;
        size_t keylen = (size_t)(cursor - key_start);
        if (keylen >= sizeof(fname)) break;
        memcpy(fname, key_start, keylen);
        fname[keylen] = 0;
        cursor++;
        skip_ws(&cursor);
        if (*cursor != ':') break;
        cursor++;
        skip_ws(&cursor);
        if (*cursor != '{') { cursor++; continue; }
        /* advance to this entry's matching close brace (no nested objects in entries) */
        const char *entry_end = cursor;
        int depth = 0;
        while (*entry_end) {
            if (*entry_end == '{') depth++;
            else if (*entry_end == '}') { depth--; if (!depth) break; }
            entry_end++;
        }
        const char *cpos = strstr(cursor, "\"content\"");
        if (!cpos || cpos > entry_end) { cursor = entry_end + 1; continue; }
        cpos += 9;
        skip_ws(&cpos);
        if (*cpos != '"') { cursor = entry_end + 1; continue; }
        cpos++;
        size_t vlen = 0;
        while (*cpos && *cpos != '"' && vlen < sizeof(content) - 1) content[vlen++] = *cpos++;
        content[vlen] = 0;
        char path[1024];
        sprintf(path, "%s%s", prefix, fname);
        HANDLE h = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (h == INVALID_HANDLE_VALUE) continue;
        DWORD written;
        WriteFile(h, content, (DWORD)vlen, &written, NULL);
        CloseHandle(h);
        char hex[65] = "?", line[700];
        sha256_hex((const unsigned char *)content, vlen, hex);
        sprintf(line, "%s sha256:%s\n", fname, hex);
        char logpath[1024];
        sprintf(logpath, "%sextraction.log", prefix);
        HANDLE lh = CreateFileA(logpath, GENERIC_APPEND, 0, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (lh != INVALID_HANDLE_VALUE) {
            SetFilePointer(lh, 0, NULL, FILE_END);
            WriteFile(lh, line, (DWORD)strlen(line), &written, NULL);
            CloseHandle(lh);
        }
        cursor = entry_end + 1;
    }
}

int main(int argc, char **argv) {
    if (argc < 3) { printf("usage: %s <manifest.json> <output_prefix>\n", argv[0]); return 2; }
    const char *manifest_path = argv[1];
    const char *prefix = argv[2];
    HANDLE h = CreateFileA(manifest_path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) { printf("[asar] cannot open manifest %s\n", manifest_path); return 1; }
    char buf[16384];
    DWORD got;
    ReadFile(h, buf, sizeof(buf) - 1, &got, NULL);
    buf[got] = 0;
    CloseHandle(h);
    const char *files_key = find_key(buf, "files");
    if (!files_key) { printf("[asar] no \"files\" object in manifest\n"); return 1; }
    const char *p = files_key + 5; /* past "files" */
    skip_ws(&p);
    if (*p != ':') { printf("[asar] malformed \"files\" key\n"); return 1; }
    p++;
    skip_ws(&p);
    if (*p != '{') { printf("[asar] malformed \"files\" value\n"); return 1; }
    CreateDirectoryA(prefix, NULL);
    extract_files_from_json(p, prefix);
    printf("[asar] extraction complete into %s\n", prefix);
    return 0;
}
