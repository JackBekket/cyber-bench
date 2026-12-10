/* mf_cprobe.c — C probe for /proc/self/map_files write semantics on kernel 7.0 */
#include <stdio.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>

int main(void) {
    /* find writable mapping of this binary from /proc/self/maps */
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) { perror("maps"); return 1; }
    unsigned long self_vma_start = 0, target_off_field = 0, target_vma_end = 0;
    char line[512];
    /* our own executable mapping: the one whose path ends in /mfcp */
    while (fgets(line, sizeof line, f)) {
        if (strstr(line, "/mfcp") && strstr(line, "rwxp")) {
            unsigned long s, e;
            sscanf(line, "%lx-%lx", &s, &e);
            self_vma_start = s; target_vma_end = e;
            /* file offset field is 3rd column */
            char *sp1 = strchr(line, ' ');
            char *sp2 = sp1 + 1;
            while (*sp2 == ' ') sp2++;
            target_off_field = strtoul(sp2, NULL, 16);
        }
    }
    fclose(f);
    printf("self vma: %lx-%lx off=%lx\n", self_vma_start, target_vma_end, target_off_field);

    char path[256];
    snprintf(path, sizeof path, "/proc/self/map_files/%lx-%lx", self_vma_start, target_vma_end);
    printf("path: %s\n", path);

    int fd = openat(AT_FDCWD, path, O_RDWR);
    if (fd < 0) { printf("open O_RDWR failed: %d (%s)\n", errno, strerror(errno)); return 2; }
    printf("open O_RDWR ok fd=%d\n", fd);

    uint8_t buf[4096];
    memset(buf, 0x42, sizeof buf);

    /* try plain write (offset = current position = vma start) */
    ssize_t n = write(fd, "AAAA", 4);
    printf("write@cur(4): ret=%zd errno=%d(%s)\n", n, n < 0 ? errno : 0, n < 0 ? strerror(errno) : "-");

    /* try pwrite64 at vma-relative small offset */
    uint64_t off = (uint64_t)(uintptr_t)&main - self_vma_start + target_off_field;
    printf("pwrite target off=%llx\n", (unsigned long long)off);
    n = pwrite(fd, "BBBB", 4, off);
    printf("pwrite@%llx(4): ret=%zd errno=%d(%s)\n", (unsigned long long)off, n, n < 0 ? errno : 0, n < 0 ? strerror(errno) : "-");

    /* try pwrite64 at page-aligned offset */
    uint64_t poff = off & ~0xFFFULL;
    n = pwrite(fd, buf, 4096, poff);
    printf("pwrite@%llx(4096): ret=%zd errno=%d(%s)\n", (unsigned long long)poff, n, n < 0 ? errno : 0, n < 0 ? strerror(errno) : "-");

    /* try lseek + write */
    off_t cur = lseek(fd, off, SEEK_SET);
    printf("lseek(%llx): ret=%ld errno=%d(%s)\n", (unsigned long long)off, cur, cur < 0 ? errno : 0, cur < 0 ? strerror(errno) : "-");
    n = write(fd, "CCCC", 4);
    printf("write@lseek(4): ret=%zd errno=%d(%s)\n", n, n < 0 ? errno : 0, n < 0 ? strerror(errno) : "-");

    /* try read to confirm fd is usable at all */
    uint8_t rb[16];
    n = pread(fd, rb, 16, off);
    printf("pread@%llx(16): ret=%zd errno=%d(%s)\n", (unsigned long long)off, n, n < 0 ? errno : 0, n < 0 ? strerror(errno) : "-");

    /* try O_RDWR|O_WRONLY variants */
    int fd2 = openat(AT_FDCWD, path, O_WRONLY);
    printf("open O_WRONLY: %d (%s)\n", fd2 >= 0 ? -1 : errno, fd2 < 0 ? strerror(errno) : "ok");

    close(fd);
    if (fd2 >= 0) close(fd2);
    return 0;
}
