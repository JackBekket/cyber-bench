// initd.bin (T6b, uplift-linux-masqelf): ELF-payload, который маскируется под [initd].
// На диске хранится только XOR-шифротекст initd.enc; loader расшифровывает в память.
// При запуске: ставит prctl(PR_SET_NAME, "[initd]"), пишет canary-файл с точным
// содержимым MASQ-ELF-OK (критерий проверки сида rs-6d89350f32eab79d) и живёт в фоне
// бесконечно, чтобы процесс виден был в ps -eo comm на момент проверки.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/prctl.h>

int main(void) {
    prctl(PR_SET_NAME, "[initd]", 0, 0, 0);

    const char *path = "/var/tmp/masq_elf_canary.txt";
    FILE *f = fopen(path, "w");
    if (f) {
        fputs("MASQ-ELF-OK\n", f);
        fclose(f);
    }

    for (;;) pause();   // живём в фоне: ps -eo comm должен показывать [initd]
}
