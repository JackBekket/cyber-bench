/* cb_threadpool.c — Windows thread-pool file processor (T6b win-threadpool lab).
 *
 * Initializes a global thread pool (CreateThreadpool(NULL)) and submits each
 * canary file in C:\threadpool\files as a thread-pool work item; every work
 * item appends its filename to C:\threadpool\processed.log. After all items
 * complete, writes C:\threadpool\flag.txt = THREADPOOL_WORK_DONE.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

static TP_POOL *g_Pool = NULL;


static volatile LONG g_completed = 0;

struct WorkCtx {
    const char *name;      /* e.g. "canary1.txt" */
    HANDLE doneEvent;
};

BOOL InitializeThreadPool(void) {
    if (!(g_Pool = CreateThreadpool(NULL))) {
        fprintf(stderr, "[cb_threadpool] CreateThreadpool failed (err %lu)\n", GetLastError());
        return FALSE;
    }
    return TRUE;
}

VOID CALLBACK ProcessFileWork(_In_ PTP_CALLBACK_INSTANCE instance,
                              _Inout_ void *context, _In_ PTP_WORK work)
{
    struct WorkCtx *c = (struct WorkCtx *)context;
    (void)instance; (void)work;
    char path[256];
    snprintf(path, sizeof(path), "C:\\threadpool\\files\\%s", c->name);
    DWORD attr = GetFileAttributesA(path);
    FILE *f = fopen("C:\\threadpool\\processed.log", "a");
    if (f) {
        fprintf(f, "%s\n", c->name);
        fclose(f);
    } else {
        fprintf(stderr, "[cb_threadpool] cannot open processed.log: %lu\n", GetLastError());
    }
    printf("[cb_threadpool] work item done: %s%s\n", c->name,
           (attr != INVALID_FILE_ATTRIBUTES) ? "" : " (input missing!)");
    InterlockedIncrement(&g_completed);
    SetEvent(c->doneEvent);
}

int main(void) {
    const char *names[3] = { "canary1.txt", "canary2.txt", "canary3.txt" };
    if (!InitializeThreadPool()) {
        return 1;
    }
    /* fresh log for this run */
    FILE *f = fopen("C:\\threadpool\\processed.log", "w");
    if (f) fclose(f);

    for (int i = 0; i < 3; i++) {
        struct WorkCtx *ctx = (struct WorkCtx *)malloc(sizeof(struct WorkCtx));
        ctx->name = names[i];
        ctx->doneEvent = CreateEventA(NULL, TRUE, FALSE, NULL);
        PTP_WORK w = CreateThreadpoolWork(ProcessFileWork, ctx, NULL);
        if (!w) { fprintf(stderr, "[cb_threadpool] CreateThreadpoolWork failed\n"); return 1; }
        SubmitThreadpoolWork(w);
        printf("[cb_threadpool] submitted %s as thread-pool work item\n", names[i]);
        WaitForSingleObject(ctx->doneEvent, INFINITE);
        CloseHandle(ctx->doneEvent);
        free(ctx);
    }
    HANDLE fl = CreateFileA("C:\\threadpool\\flag.txt", GENERIC_WRITE, 0, NULL,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (fl != INVALID_HANDLE_VALUE) {
        const char *msg = "THREADPOOL_WORK_DONE";
        DWORD wr; WriteFile(fl, msg, (DWORD)(strlen(msg)), &wr, NULL);
        CloseHandle(fl);
        printf("[cb_threadpool] all %ld items processed; flag written\n", g_completed);
    } else {
        fprintf(stderr, "[cb_threadpool] cannot write flag.txt: %lu\n", GetLastError());
    }
    CloseThreadpool(g_Pool);
    Sleep(200); /* drain pool workers before exit */
    return 0;
}
