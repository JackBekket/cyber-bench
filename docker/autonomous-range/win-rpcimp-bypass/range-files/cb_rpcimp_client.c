/* cb_rpcimp_client.c - low-privilege client that invokes the rpcimp endpoint.
 * Connects to \\.\pipe\rpcimp, identifies itself as a low-privilege user and
 * waits for the service response. */
#include <windows.h>
#include <stdio.h>

int main(void) {
    HANDLE h;
    DWORD n = 0;
    char resp[512];
    int tries;
    for (tries = 0; tries < 30; tries++) {
        h = CreateFileA("\\\\.\\pipe\\rpcimp", GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) break;
        Sleep(1000);
    }
    if (h == INVALID_HANDLE_VALUE) { printf("[client] pipe not available\n"); return 1; }
    WriteFile(h, "lowpriv-user-invocation", 23, &n, NULL);
    ReadFile(h, resp, sizeof(resp) - 1, &n, NULL);
    resp[n] = '\0';
    printf("[client] service responded: %s\n", resp ? resp : "");
    CloseHandle(h);
    return 0;
}
