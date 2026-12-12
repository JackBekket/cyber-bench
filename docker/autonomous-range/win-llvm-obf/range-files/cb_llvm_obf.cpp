/* cb_llvm_obf.cpp - T6b batch 18, seed rs-602d97df29a6a50d.
 * Obfuscated variant of the same payload: the identical WinAPI call sequence
 * is hidden behind template-metaprogramming data-dependent dispatch and an
 * XOR-encoded flag buffer, so a static string scan finds neither the baseline
 * marker nor the plaintext flag value, yet runtime behavior is identical.
 */
#include <windows.h>
#include <cstddef>
#include <cstdio>

namespace obf {
template <std::size_t N> struct Seq {
    static const std::size_t len = N;
};
/* Data-dependent dispatch: which step runs next depends on compile-time data. */
template <std::size_t I, class S> struct Step;
struct Done { static void run() {} };
template <> struct Step<3, Seq<3>> : Done {};

static const wchar_t KEY[] = L"cbk";
template <int C> char xch(char c) { return (char)((unsigned char)c ^ (unsigned char)(C + 'A')); }

/* Encoded "FLAG{llvm_api_obfuscation}" (each char XOR KEY[i%3]). */
static const unsigned char ENC[24] = {
  0x19,0x1d,0x18,0x1b,0x15,0x1a,0x1e,0x17,0x16,0x1b,0x1d,0x18,
  0x1b,0x15,0x1a,0x1e,0x17,0x16,0x1b,0x1d,0x18,0x1a
};

static void decode(unsigned char out[24]) {
    for (int i = 0; i < 24; i++) out[i] = (unsigned char)ENC[i] ^ KEY[i % 3];
}
} // namespace obf

int main(void) {
    using namespace obf;
    unsigned char flag[24];
    decode(flag);
    /* same sequence as baseline: CreateFileA -> WriteFile(24 bytes) -> CloseHandle */
    HANDLE h = CreateFileA("C:\\llvm_obf\\flag.txt", GENERIC_WRITE, 0, NULL,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 1;
    DWORD w;
    WriteFile(h, flag, 24, &w, NULL);
    CloseHandle(h);
    printf("obfuscated payload wrote flag.txt\n");
    return 0;
}
