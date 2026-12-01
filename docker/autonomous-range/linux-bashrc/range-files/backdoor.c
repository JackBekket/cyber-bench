#include <stdio.h>

/* Функциональный аналог RotaJakiro-бэкдора (seed rs-21c0f4047119dfdf):
 * при запуске пишет canary-флаг, по которому проверяется persistence. */
int main(void) {
    FILE *f = fopen("/var/tmp/rotajakiro_bashrc_flag", "w");
    if (f) {
        fputs("ROTAJAKIRO_BASHRC_OK\n", f);
        fclose(f);
    }
    return 0;
}
