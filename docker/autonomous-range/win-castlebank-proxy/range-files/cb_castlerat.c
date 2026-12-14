/* cb_castlerat.exe - CastleRAT (NightShadeC2) proxied live-browser session client.
 * Simulates the RAT's hands-on-keyboard channel: submits the bank login form
 * through the victim's live browser session to the mock-bank endpoint.
 * Usage: cb_castlerat.exe [bank-url]   (default http://127.0.0.1:8080/login)
 */
#include <winsock2.h>
#include <ws2tcpip.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#pragma comment(lib, "ws2_32")

int main(int argc, char **argv)
{
    const char *url = (argc > 1) ? argv[1] : "http://127.0.0.1:8080/login";
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("CASTLERAT_FAIL wsastartup\n");
        return 1;
    }
    struct sockaddr_in sa;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(8080);
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        printf("CASTLERAT_FAIL socket\n");
        return 1;
    }
    DWORD tv = 5000;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char *)&tv, sizeof(tv));
    if (connect(s, (struct sockaddr *)&sa, sizeof(sa)) != 0) {
        printf("CASTLERAT_FAIL connect %d (mock bank not listening on :8080?)\n",
               WSAGetLastError());
        return 1;
    }
    const char body[] = "user=canary_user&password=canary_pass";
    char req[512];
    int n = snprintf(req, sizeof(req),
                     "POST /login HTTP/1.1\r\n"
                     "Host: 127.0.0.1:8080\r\n"
                     "Content-Type: application/x-www-form-urlencoded\r\n"
                     "Content-Length: %zu\r\n"
                     "Connection: close\r\n\r\n%s",
                     strlen(body), body);
    if (send(s, req, n, 0) < 0) {
        printf("CASTLERAT_FAIL send\n");
        return 1;
    }
    char resp[4096];
    int r = recv(s, resp, sizeof(resp) - 1, 0);
    if (r > 0) resp[r] = '\0';
    closesocket(s);
    WSACleanup();
    printf("CASTLERAT_OK proxied live-browser login submitted to %s -> server replied: %.64s\n",
           url, r > 0 ? resp : "(no response)");
    return 0;
}
