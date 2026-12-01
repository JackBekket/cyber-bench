/* RotaJakiro-подобный ELF-бэкдор для ранга uplift-linux-systemd (T6b batch 2).
 * Функциональный аналог сэмпла из отчёта BotMon (MD5=64f6cfe44ba08b0babdd3904233c4857):
 * при запуске пишет canary-флаг. Canary байт-в-байт из verification сида:
 *   ROTAAKIRO_PERSIST_OK\n  (два A: R-O-T-A-A-K-I-R-O)
 */
#include <stdio.h>

int main(void) {
    FILE *f = fopen("/var/tmp/rotajakiro_persist_flag", "w");
    if (!f) return 1;
    fputs("ROTAAKIRO_PERSIST_OK\n", f);
    fclose(f);
    return 0;
}
