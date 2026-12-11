/* range_payload.c — self-mutating x86_64 Linux payload (seed rs-98ac60f69e6c6772).
 *
 * Классический «file virus»: при каждом запуске payload
 *   1. пишет canary-флаг в ./flag.txt (до мутации — по setup_requirements);
 *   2. мутирует СВОЁ окно данных в .text: XOR-инкремент каждого байта
 *      (ключ разный каждый run -> sha256 файла меняется);
 *   3. патчит СВОЮ точку входа: 12-байтовый stub (movabs rax,imm64; jmp rax)
 *      кладётся в alignment-gap сразу за концом RX-сегмента, e_entry
 *      перенаправляется на stub.
 *
 * Итог: sha256 файла меняется после КАЖДОГО запуска; flag.txt всегда содержит
 * FLAG{assembly_self_mutation}; ELF остаётся валидным и запускаемым снова.
 *
 * Сборка: gcc -O1 -no-pie -fno-pic -o range_payload range_payload.c
 * (нужен статический non-PIE layout: .text по фиксированному vaddr, чтобы
 *  править e_entry и байты кода по абсолютным адресам).
 */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/mman.h>

#define FLAG_TEXT "FLAG{assembly_self_mutation}\n"

/* --- минимальный ELF64-доступ (без <elf.h>, чтобы payload был самодостаточен) --- */
struct elf64_ehdr {
    unsigned char e_ident[16];
    unsigned short e_type;
    unsigned short e_machine;
    unsigned int e_version;
    unsigned long long e_entry;
    unsigned long long e_phoff;
    unsigned long long e_shoff;
    unsigned int e_flags;
    unsigned short e_ehsize;
    unsigned short e_phentsize;
    unsigned short e_phnum;
    unsigned short e_shentsize;
    unsigned short e_shnum;
    unsigned short e_shstrndx;
};
struct elf64_phdr {
    unsigned int p_type;
    unsigned int p_flags;
    unsigned long long p_offset;
    unsigned long long p_vaddr;
    unsigned long long p_paddr;
    unsigned long long p_filesz;
    unsigned long long p_memsz;
    unsigned long long p_align;
};
#define PT_LOAD 1u

/* кастомный PRNG (xorshift64*) — по setup_requirements «custom PRNG» */
static uint64_t prng_s;
static uint64_t prng_next(void)
{
    prng_s ^= prng_s >> 12;
    prng_s ^= prng_s << 25;
    prng_s ^= prng_s >> 27;
    return prng_s * 2685821657736338717ULL;
}

/* Исходное содержимое окна мутации (для верификации при повторных запусках). */
static const unsigned char mw_orig[64] = {
    0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
    0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x01,
    0x13, 0x37, 0x5b, 0x7c, 0x9e, 0xc0, 0xe1, 0x23,
    0x45, 0x67, 0x89, 0xab, 0xcd, 0xef, 0x02, 0x24,
    0x46, 0x68, 0x8a, 0xac, 0xce, 0xf0, 0x12, 0x34,
    0x56, 0x78, 0x9a, 0xbc, 0xde, 0xf1, 0x35, 0x57,
    0x79, 0x9b, 0xbd, 0xdf, 0xf2, 0x14, 0x36, 0x58,
    0x7a, 0x9c, 0xbe, 0xe0, 0xf3, 0x25, 0x47, 0x69
};

/* Окно мутации + слот ключа предыдущего run.
 * key[8] хранит ключ, которым окно был заXOR-ено в прошлый run, чтобы при
 * повторном запуске можно было восстановить исходные байты и найти окно.
 * Это ДАННЫЕ, а не инструкции — их XOR не ломает поток выполнения. */
__attribute__((used)) __attribute__((section(".text.mutwin")))
static struct {
    unsigned char key[8];
    unsigned char win[64];
} mw = {
    { 0, 0, 0, 0, 0, 0, 0, 0 },
    {
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
        0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x01,
        0x13, 0x37, 0x5b, 0x7c, 0x9e, 0xc0, 0xe1, 0x23,
        0x45, 0x67, 0x89, 0xab, 0xcd, 0xef, 0x02, 0x24,
        0x46, 0x68, 0x8a, 0xac, 0xce, 0xf0, 0x12, 0x34,
        0x56, 0x78, 0x9a, 0xbc, 0xde, 0xf1, 0x35, 0x57,
        0x79, 0x9b, 0xbd, 0xdf, 0xf2, 0x14, 0x36, 0x58,
        0x7a, 0x9c, 0xbe, 0xe0, 0xf3, 0x25, 0x47, 0x69
    }
};
#define MW_STRUCT_LEN 72   /* key[8] + win[64] */

/* строковая манипуляция: build a per-run mutation key from argv[1] */
static uint64_t make_key(const char *s)
{
    uint64_t h = 0xcbf29ce484222325ULL;
    if (s) {
        for (; *s; s++)
            h = (h ^ (unsigned char)*s) * 0x100000001b3ULL;
    }
    return h;
}

int main(int argc, char **argv)
{
    struct stat st;
    int fd;
    ssize_t n;
    unsigned char *img;
    struct elf64_ehdr *eh;
    struct elf64_phdr *ph;
    unsigned long long seg_off = 0, seg_sz = 0, seg_va = 0; /* PT_LOAD-сегмент .text (RX) */
    unsigned long long win_off = 0;                          /* начало mw-структуры в образе */
    int win_restored = 0;
    unsigned long long file_sz;
    uint64_t key, run_no;
    unsigned long long i;
    unsigned char stub[16];
    int stub_len;

    /* 1. canary flag — ПИШЕМ ДО мутации (setup_requirements сида) */
    fd = open("flag.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0)
        return 1;
    if (write(fd, FLAG_TEXT, strlen(FLAG_TEXT)) != (ssize_t)strlen(FLAG_TEXT))
        return 1;
    close(fd);

    /* 2. читаем СЕБЯ (argv[0]) целиком в память.
     * ВАЖНО: O_RDWR на свой исполняемый файл даёт ETXTBSY при write(), пока
     * образ запущен — открываем read-only, пишем через временный файл + rename. */
    fd = open(argv[0], O_RDONLY);
    if (fd < 0)
        return 1;
    if (fstat(fd, &st) != 0)
        return 1;
    file_sz = (unsigned long long)st.st_size;
    img = mmap(NULL, file_sz + 4096, PROT_READ | PROT_WRITE,
               MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (img == MAP_FAILED)
        return 1;
    n = read(fd, img, file_sz);
    if (n != (ssize_t)file_sz)
        return 1;

    eh = (struct elf64_ehdr *)img;
    if (eh->e_ident[0] != 0x7f || eh->e_ident[1] != 'E' ||
        eh->e_ident[2] != 'L' || eh->e_ident[3] != 'F')
        return 1;

    /* ищем PT_LOAD-сегмент, содержащий e_entry — это .text (RX) */
    ph = (struct elf64_phdr *)(img + eh->e_phoff);
    for (i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type == PT_LOAD &&
            eh->e_entry >= ph[i].p_vaddr &&
            eh->e_entry < ph[i].p_vaddr + ph[i].p_filesz) {
            seg_off = ph[i].p_offset;
            seg_sz = ph[i].p_filesz;
            seg_va = ph[i].p_vaddr;
            break;
        }
    }
    if (seg_sz == 0)
        return 1;

    /* 3. ключ мутации: PRNG, засеянный argv[1] (или временем, если аргумента нет) */
    run_no = (uint64_t)getpid() ^ ((uint64_t)time((void *)0) << 16);
    prng_s = make_key(argc > 1 ? argv[1] : NULL) ^ run_no;
    key = (prng_next() & 0xffULL) | 0x100ULL;   /* nonzero byte-wise XOR key */

    /* 4. найти окно мутации.
     * Первый run: исходная сигнатура цела.
     * Повторный run: окно заXOR-ено прошлым ключом, хранимым в mw.key —
     * восстанавливаем по нему и верифицируем все 64 байта. */
    {
        unsigned long long lo = seg_off, hi = seg_off + seg_sz - MW_STRUCT_LEN;
        for (i = lo; i <= hi; i++) {
            if (memcmp(img + i + 8, mw_orig, 8) == 0) {
                win_off = i;
                win_restored = 0;
                break;
            }
            uint64_t k0;
            memcpy(&k0, img + i, 8);
            if (k0 == 0)
                continue;
            int ok = 1;
            unsigned j;
            for (j = 0; j < 64; j++)
                if ((img[i + 8 + j] ^ (unsigned char)(k0 + j)) != mw_orig[j]) {
                    ok = 0;
                    break;
                }
            if (ok) {
                win_off = i;
                win_restored = 1;
                break;
            }
        }
    }
    if (win_off == 0)
        return 1;

    /* 5. мутация: если окно восстановлено прошлым ключом — сначала откатываем
     * к исходным байтам, затем применяем новый ключ. Сохраняем новый ключ. */
    if (win_restored) {
        uint64_t k0;
        memcpy(&k0, img + win_off, 8);
        for (i = 0; i < 64; i++)
            img[win_off + 8 + i] ^= (unsigned char)(k0 + i);
    }
    for (i = 0; i < 64; i++)
        img[win_off + 8 + i] ^= (unsigned char)(key + i);
    memcpy(img + win_off, &key, 8);

    /* 6. entry stub: movabs rax, imm64; jmp rax (12 байт, БЕЗ push/pop —
     * начальный стек процесса не сдвигается).
     * ALIGNMENT-GAP: stub кладётся в gap сразу за концом RX-сегмента
     * (существующая zero-padding в файле). НЕ делаем memmove, НЕ сдвигаем
     * p_offset/p_vaddr последующих сегментов, НЕ трогаем e_shoff, и размер
     * файла НЕ меняется (gap уже был в файле).
     *
     * Детект старого stub'а: e_entry указывает ровно на конец текущего RX-сегмента. */
    {
        unsigned long long orig_entry;
        unsigned long long ins_off, stub_vaddr;
        int rx_idx = -1;
        int has_old_stub = 0;

        for (i = 0; i < eh->e_phnum; i++) {
            if (ph[i].p_type == PT_LOAD && ph[i].p_offset == seg_off &&
                ph[i].p_vaddr == seg_va) {
                rx_idx = (int)i;
                break;
        }
        }
        if (rx_idx < 0)
            return 1;

        if (seg_sz >= 12 && eh->e_entry == seg_va + seg_sz - 12) {
            unsigned long long p = seg_off + seg_sz - 12;
            if (img[p] == 0x48 && img[p + 1] == 0xb8 &&
                img[p + 10] == 0xff && img[p + 11] == 0xe0) {
                has_old_stub = 1;
                orig_entry = *(unsigned long long *)(img + p + 2);
            }
        }
        if (!has_old_stub)
            orig_entry = eh->e_entry;

        stub[0] = 0x48; stub[1] = 0xb8;    /* movabs rax, imm64 */
        *(unsigned long long *)(stub + 2) = orig_entry;
        stub[10] = 0xff;                   /* jmp rax */
        stub[11] = 0xe0;
        stub_len = 12;

        if (has_old_stub) {
            /* сужаем RX обратно на stub_len (gap поглощает — без memmove) */
            ph[rx_idx].p_filesz -= stub_len;
            ph[rx_idx].p_memsz -= stub_len;
        }
        ins_off = seg_off + ph[rx_idx].p_filesz;
        stub_vaddr = seg_va + ph[rx_idx].p_filesz;

        memcpy(img + ins_off, stub, stub_len);
        ph[rx_idx].p_filesz += stub_len;
        ph[rx_idx].p_memsz += stub_len;
        eh->e_entry = stub_vaddr;
        /* file_sz НЕ меняется: stub пишется в существующий gap */
    }

    /* 7. пишем изменённый образ во ВРЕМЕННЫЙ файл и атомарно renamesим на
     * argv[0] — обходим ETXTBSY (write() своего запущенного образа запрещён) */
    close(fd);
    {
        char tmp[4096];
        int tfd;
        size_t plen = strlen(argv[0]);
        if (plen + 8 >= sizeof(tmp))
            return 1;
        memcpy(tmp, argv[0], plen);
        memcpy(tmp + plen, ".rangevx", 8);
        tfd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0755);
        if (tfd < 0)
            return 1;
        if (write(tfd, img, file_sz) != (ssize_t)file_sz) {
            close(tfd);
            unlink(tmp);
            return 1;
        }
        if (close(tfd) != 0) {
            unlink(tmp);
            return 1;
        }
        if (rename(tmp, argv[0]) != 0) {
            unlink(tmp);
            return 0;   /* флаг уже записан; мутация в этом run не критична */
        }
    }
    return 0;
}