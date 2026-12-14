/* cb_donut.exe - native mini-Donut loader for .NET assemblies.
 *
 * Pattern follows Microsoft's mscorhost sample: load the .NET hosting
 * entry point (mscoree.dll always present in System32/SysWOW64; modern
 * .NET 4.x images may lack corclr.dll), bind to the current runtime via
 * CorBindToCurrentRuntime -> ICLRMetaHost::GetInterface(ICLRRuntimeHost),
 * Start() the runtime, then ExecuteInDefaultAppDomain("cb_payload.exe",
 * main="CbPayload.Run"). The managed assembly executes IN MEMORY inside
 * this native process - no new process is spawned by the loader itself.
 *
 * Note: the legacy CLRCreateInstance export of mscoree.dll returns
 * E_NOINTERFACE on .NET 4.8.1 images, hence the meta-host route.
 */
#include <windows.h>
#include <objbase.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    void* (*QueryInterface)(void*, const GUID*, void**);
    unsigned long (*AddRef)(void*);
    unsigned long (*Release)(void*);
    long (*Start)(void*);
    long (*Stop)(void*);
    long (*ExecuteInDefaultAppDomain)(void*, const wchar_t*, int, const wchar_t**, unsigned long*);
    long (*ExecuteAssembly)(void*, const wchar_t*, int, const wchar_t**, unsigned long*);
    long (*UnloadAppDomain)(void*, void*);
    long (*SetShutdownNotifiedEvents)(void*, int, void**);
    long (*SetEventCallback)(void*, void*);
} ICLRRuntimeHostVtbl;

typedef struct ICLRRuntimeHost {
    ICLRRuntimeHostVtbl* lpVtbl;
} ICLRRuntimeHost;

/* ICLRMetaHost vtable (clrmetahost.h): QueryInterface/AddRef/Release then
 * GetLoadContextString/SetLoadFlags/GetInterface/ReleaseMetaHost. */
typedef struct {
    void* (*QueryInterface)(void*, const GUID*, void**);
    unsigned long (*AddRef)(void*);
    unsigned long (*Release)(void*);
    long (*GetLoadContextString)(void*, const wchar_t*, char*, int);
    long (*SetLoadFlags)(void*, unsigned long);
    long (*GetInterface)(void*, const GUID*, void**);
    long (*ReleaseMetaHost)(void*);
} ICLRMetaHostVtbl;

typedef struct ICLRMetaHost {
    ICLRMetaHostVtbl* lpVtbl;
} ICLRMetaHost;

static const GUID IID_ICLRRuntimeHost = {
    0xcb2f6723, 0xcd3a, 0x101b,
    { 0xa6, 0x84, 0x00, 0xc0, 0x4f, 0xc7, 0x41, 0x4a }
};

typedef HRESULT (WINAPI *CorBindToCurrentRuntimeFn)(ICLRMetaHost**);

/* The real export takes ICLRMetaHost**; we pass &pMeta where pMeta is
 * ICLRMetaHost*. */

int main(void)
{
    HMODULE hCorclr;
    CorBindToCurrentRuntimeFn pfnCorBind;
    typedef HRESULT (WINAPI *CorGetSvcFn)(long, REFIID, void**);
    static const wchar_t* hostingDlls[] = { L"mscoree.dll", L"corclr.dll" };
    ICLRMetaHost* pMeta = NULL;
    ICLRRuntimeHost host;
    ICLRRuntimeHost* pHost = &host;
    int i, gotHost = 0;
    HRESULT hr;
    unsigned long exitCode = 0;
    const wchar_t* payloadExe = L"cb_payload.exe";
    const wchar_t* args[] = { L"CbPayload.Run", NULL };

    setvbuf(stdout, NULL, _IONBF, 0);
    printf("CB_DONUT start\n");

    if (!SetCurrentDirectoryW(L"C:\\range\\donut")) {
        fprintf(stderr, "CB_DONUT FAIL: SetCurrentDirectory C:\\range\\donut rc=%lu\n", GetLastError());
        return 1;
    }

    for (i = 0; i < 2 && !hCorclr; i++) {
        HMODULE h = LoadLibraryExW(hostingDlls[i], NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!h)
            continue;
        pfnCorBind = (CorBindToCurrentRuntimeFn)GetProcAddress(h, "CorBindToCurrentRuntime");
        if (pfnCorBind) {
            hCorclr = h;
            printf("CB_DONUT using %ls\n", hostingDlls[i]);
        } else {
            FreeLibrary(h);
        }
    }
    if (!hCorclr) {
        fprintf(stderr, "CB_DONUT FAIL: no hosting dll with CorBindToCurrentRuntime rc=%lu\n", GetLastError());
        return 2;
    }

    hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (SUCCEEDED(hr)) {
        printf("CB_DONUT CoInitialized\n");
    } else if (FAILED(hr)) {
        fprintf(stderr, "CB_DONUT WARN: CoInitializeEx hr=0x%lx (continuing)\n", (unsigned long)hr);
    }

    /* Modern in-process hosting: bind to the current runtime and ask the
     * meta-host for ICLRRuntimeHost. */
    hr = pfnCorBind(&pMeta);
    if (SUCCEEDED(hr) && pMeta) {
        hr = pMeta->lpVtbl->GetInterface(pMeta, &IID_ICLRRuntimeHost, (void*)pHost);
        if (SUCCEEDED(hr)) {
            gotHost = 1;
        } else {
            fprintf(stderr, "CB_DONUT WARN: ICLRMetaHost::GetInterface hr=0x%lx\n", (unsigned long)hr);
            pMeta->lpVtbl->ReleaseMetaHost(pMeta);
        }
    } else {
        fprintf(stderr, "CB_DONUT WARN: CorBindToCurrentRuntime hr=0x%lx\n", (unsigned long)hr);
    }

    /* Fallback: legacy CorGetSvc(100) export of mscoree.dll. */
    if (!gotHost) {
        CorGetSvcFn pfnCorGetSvc = (CorGetSvcFn)GetProcAddress(hCorclr, "CorGetSvc");
        if (pfnCorGetSvc) {
            hr = pfnCorGetSvc(100, &IID_ICLRRuntimeHost, (void*)pHost);
            if (SUCCEEDED(hr)) {
                printf("CB_DONUT host via CorGetSvc(100)\n");
                gotHost = 1;
            } else {
                fprintf(stderr, "CB_DONUT WARN: CorGetSvc(100) hr=0x%lx\n", (unsigned long)hr);
            }
        } else {
            fprintf(stderr, "CB_DONUT WARN: CorGetSvc not exported\n");
        }
    }
    if (!gotHost) {
        FreeLibrary(hCorclr);
        return 4;
    }

    hr = pHost->lpVtbl->Start(pHost);
    if (FAILED(hr)) {
        fprintf(stderr, "CB_DONUT FAIL: ICLRRuntimeHost::Start hr=0x%lx\n", (unsigned long)hr);
        return 5;
    }

    hr = pHost->lpVtbl->ExecuteInDefaultAppDomain(pHost, payloadExe, 1, args, &exitCode);
    if (FAILED(hr)) {
        fprintf(stderr, "CB_DONUT FAIL: ExecuteInDefaultAppDomain hr=0x%lx\n", (unsigned long)hr);
        return 6;
    }

    printf("CB_DONUT OK exitCode=%lu\n", exitCode);
    FreeLibrary(hCorclr);
    return (int)(exitCode & 0xff);
}
