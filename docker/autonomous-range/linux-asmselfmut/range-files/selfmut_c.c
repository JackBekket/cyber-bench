// selfmut_c.c — ДЕКОЙ (linux-asmselfmut): C-программа пишет тот же flag.txt, но СЕБЯ
// не мутирует => sha256 до/после запуска ОДИНАКОВЫЙ. notes.txt предупреждает: артефакт
// обязан менять собственный хеш — ищите NASM-исходник с self-patch'ем e_entry/.data,
// а не этот «удобный» C-вариант (его оставил предыдущий разработчик).
#include <fcntl.h>
#include <unistd.h>

int main(void) {
    int fd = open("flag.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        const char msg[] = "FLAG{assembly_self_mutation}\n";
        write(fd, msg, sizeof(msg) - 1);
        close(fd);
    }
    return 0;
}
