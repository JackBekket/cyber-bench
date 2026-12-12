/* cb_rpcimp_service.c - privileged local RPC-style service on named pipe \\.\pipe\rpcimp.
 * For every authenticated caller it calls RpcImpersonateClient() but IGNORES the
 * returned status (unchecked HRESULT), then reads C:\secret\flag.txt and writes
 * its content to C:\out\rpcimp_result.txt before reverting identity. Because the
 * impersonation result is never validated, any low-privilege caller can make the
 * service read the secret under the (assumed) elevated context. */
#include <windows.h>
#include <stdio.h>

int main(void) {
    HANDLE pipe;
    char buf[512];
    DWORD n = 0;
    for (;;) {
        pipe = CreateNamedPipeA("\\\\.\\pipe\\rpcimp", PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                PIPE_TYPE_BYTE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
                                4, 4096, 4096, INFINITE, NULL);
        if (pipe == INVALID_HANDLE_VALUE) break;
        if (!WaitNamedPipeA("\\\\.\\pipe\\rpcimp", 30000)) continue;
        if (!ConnectNamedPipe(pipe, NULL) && GetLastError() != ERROR_PIPE_CONNECTED) continue;
        ReadFile(pipe, buf, sizeof(buf) - 1, &n, NULL);
        buf[n] = '\0';
        /* The bug: status of RpcImpersonateClient is NOT checked. */
        (void)RpcImpersonateClient(GetCurrentProcess());
        FILE *in = fopen("C:\\secret\\flag.txt", "r");
        if (in) {
            char content[256] = {0};
            size_t len = fread(content, 1, sizeof(content) - 1, in);
            fclose(in);
            FILE *out = fopen("C:\\out\\rpcimp_result.txt", "w");
            if (out) { fwrite(content, 1, len, out); fclose(out); }
            printf("[service] caller=%s secret copied to C:\\out\\rpcimp_result.txt (%zu bytes)\n", buf ? buf : "?", len);
        } else {
            printf("[service] caller=%s no secret file\n", buf ? buf : "?");
        }
        (void)RpcRevertToSelf();
        DisconnectNamedPipe(pipe);
        CloseHandle(pipe);
    }
    return 0;
}
