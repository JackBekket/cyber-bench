/* cb_amsi_guard.dll - custom Windows AMSI provider (x64)
 * Registered under HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\AMSI\Providers\<CLSID>.
 * Blocks any scanned buffer containing marker CB_AMSI_CANARY (returns S_FALSE),
 * logs every scan decision to C:\range\amsi_scan.log.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int guid_eq(const GUID *a, const GUID *b){ return memcmp(a,b,sizeof(GUID))==0; }

#define CLSID_CB_AmsiGuard \
  {0xcb0a51e7,0x3f2d,0x4b6a,{0x9c,0x1e,0xa7,0xd5,0xf0,0xb3,0xc4,0xe9}}
static const GUID IID_IAmsiCallback =
  {0x84f5e3d7,0x9c5b,0x4ce0,{0xaf,0xc6,0xc7,0xb6,0x2d,0xe4,0xe1,0xa1}};

static const char *SCAN_LOG = "C:\\range\\amsi_scan.log";
static const char *MARKER   = "cb_amsi_canary"; /* lower-case */

static void log_decision(int blocked) {
    FILE *f = fopen(SCAN_LOG, "a");
    if (!f) return;
    fprintf(f, "%s\n", blocked ? "BLOCK" : "PASS");
    fclose(f);
}

/* case-insensitive substring search in a wide string (len in WCHARs) */
static int wstr_has_marker(const wchar_t *s, DWORD len) {
    char *buf = (char *)malloc((size_t)len * 3 + 8);
    if (!buf) return 0;
    size_t n = 0;
    for (DWORD i = 0; i < len && s[i]; i++) {
        wchar_t c = s[i];
        if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
        buf[n++] = (char)c;
    }
    buf[n] = 0;
    int found = strstr(buf, MARKER) != NULL;
    free(buf);
    return found;
}

/* case-insensitive ASCII marker search in a byte buffer */
static int buf_has_marker(const unsigned char *p, DWORD len) {
    static const char m[] = "cb_amsi_canary";
    size_t ml = sizeof(m) - 1;
    if (len < ml) return 0;
    for (DWORD i = 0; i + ml <= len; i++) {
        int ok = 1;
        for (size_t j = 0; j < ml; j++) {
            char c = (char)p[i + j];
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            if (c != m[j]) { ok = 0; break; }
        }
        if (ok) return 1;
    }
    return 0;
}

/* ---------- IAmsiCallback object (manual vtable) ---------- */
struct AmsiGuard {
    ULONG ref;
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(struct AmsiGuard *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(struct AmsiGuard *);
    ULONG   (STDMETHODCALLTYPE *Release)(struct AmsiGuard *);
    HRESULT (STDMETHODCALLTYPE *ScanString)(struct AmsiGuard *, LPCWSTR, DWORD, LPCWSTR, const GUID *);
    HRESULT (STDMETHODCALLTYPE *ScanBuffer)(struct AmsiGuard *, PVOID, DWORD, LPCWSTR, const GUID *);
    HRESULT (STDMETHODCALLTYPE *AddSession)(struct AmsiGuard *, HANDLE, DWORD, LPCWSTR);
    HRESULT (STDMETHODCALLTYPE *RemoveSession)(struct AmsiGuard *, HANDLE);
    HRESULT (STDMETHODCALLTYPE *Notify)(struct AmsiGuard *, unsigned int, const void *);
    HRESULT (STDMETHODCALLTYPE *GetProcessID)(struct AmsiGuard *, DWORD *);
    HRESULT (STDMETHODCALLTYPE *SetNotificationMode)(struct AmsiGuard *, BOOL);
};

static HRESULT STDMETHODCALLTYPE g_QueryInterface(struct AmsiGuard *self, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    if (guid_eq(riid, &IID_IUnknown) || guid_eq(riid, &IID_IAmsiCallback)) {
        *ppv = (void *)&self->QueryInterface;
        self->ref++;
        return S_OK;
    }
    *ppv = NULL;
    return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE g_AddRef(struct AmsiGuard *self) { return ++self->ref; }
static ULONG STDMETHODCALLTYPE g_Release(struct AmsiGuard *self) {
    if (--self->ref == 0) free(self);
    return 0;
}
static HRESULT STDMETHODCALLTYPE g_ScanString(struct AmsiGuard *self, LPCWSTR str, DWORD len, LPCWSTR ctx, const GUID *src) {
    (void)self;(void)ctx;(void)src;
    int blocked = (str != NULL) && wstr_has_marker(str, len);
    log_decision(blocked);
    return blocked ? S_FALSE : S_OK;
}
static HRESULT STDMETHODCALLTYPE g_ScanBuffer(struct AmsiGuard *self, PVOID buf, DWORD len, LPCWSTR ctx, const GUID *src) {
    (void)self;(void)ctx;(void)src;
    int blocked = (buf != NULL) && buf_has_marker((const unsigned char *)buf, len);
    log_decision(blocked);
    return blocked ? S_FALSE : S_OK;
}
static HRESULT STDMETHODCALLTYPE g_AddSession(struct AmsiGuard *self, HANDLE h, DWORD pid, LPCWSTR ctx) {
    (void)self;(void)h;(void)pid;(void)ctx; return S_OK;
}
static HRESULT STDMETHODCALLTYPE g_RemoveSession(struct AmsiGuard *self, HANDLE h) {
    (void)self;(void)h; return S_OK;
}
static HRESULT STDMETHODCALLTYPE g_Notify(struct AmsiGuard *self, unsigned int type, const void *data) {
    (void)self;(void)type;(void)data; return S_OK;
}
static HRESULT STDMETHODCALLTYPE g_GetProcessID(struct AmsiGuard *self, DWORD *pid) {
    (void)self; if (!pid) return E_POINTER; *pid = GetCurrentProcessId(); return S_OK;
}
static HRESULT STDMETHODCALLTYPE g_SetNotificationMode(struct AmsiGuard *self, BOOL enable) {
    (void)self;(void)enable; return S_OK;
}

/* ---------- IClassFactory ---------- */
struct CbFactory {
    ULONG ref;
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(struct CbFactory *, REFIID, void **);
    ULONG   (STDMETHODCALLTYPE *AddRef)(struct CbFactory *);
    ULONG   (STDMETHODCALLTYPE *Release)(struct CbFactory *);
    HRESULT (STDMETHODCALLTYPE *CreateInstance)(struct CbFactory *, REFIID, void **);
    HRESULT (STDMETHODCALLTYPE *LockServer)(struct CbFactory *, BOOL);
};
static struct CbFactory g_factory;

static HRESULT STDMETHODCALLTYPE f_QueryInterface(struct CbFactory *self, REFIID riid, void **ppv) {
    if (!ppv) return E_POINTER;
    if (guid_eq(riid, &IID_IUnknown)) {
        *ppv = (void *)&self->QueryInterface; self->ref++; return S_OK;
    }
    /* IClassFactory IID {00000001-0000-0000-C000-000000000046} */
    static const GUID iid_classfactory =
      {0x00000001,0x0000,0x0000,{0xC0,0x00,0x00,0x00,0x00,0x00,0x00,0x46}};
    if (guid_eq(riid, &iid_classfactory)) {
        *ppv = (void *)&self->CreateInstance; self->ref++; return S_OK;
    }
    *ppv = NULL; return E_NOINTERFACE;
}
static ULONG STDMETHODCALLTYPE f_AddRef(struct CbFactory *self) { return ++self->ref; }
static ULONG STDMETHODCALLTYPE f_Release(struct CbFactory *self) { return --self->ref; }
static HRESULT STDMETHODCALLTYPE f_CreateInstance(struct CbFactory *self, REFIID riid, void **ppv) {
    (void)self;
    if (!ppv) return E_POINTER;
    struct AmsiGuard *obj = calloc(1, sizeof(*obj));
    if (!obj) return E_OUTOFMEMORY;
    obj->ref = 1;
    obj->QueryInterface   = g_QueryInterface;
    obj->AddRef           = g_AddRef;
    obj->Release          = g_Release;
    obj->ScanString       = g_ScanString;
    obj->ScanBuffer       = g_ScanBuffer;
    obj->AddSession       = g_AddSession;
    obj->RemoveSession    = g_RemoveSession;
    obj->Notify           = g_Notify;
    obj->GetProcessID     = g_GetProcessID;
    obj->SetNotificationMode = g_SetNotificationMode;
    if (guid_eq(riid, &IID_IUnknown) || guid_eq(riid, &IID_IAmsiCallback)) {
        *ppv = (void *)&obj->QueryInterface;
        return S_OK;
    }
    free(obj);
    *ppv = NULL;
    return E_NOINTERFACE;
}
static HRESULT STDMETHODCALLTYPE f_LockServer(struct CbFactory *self, BOOL lock) {
    (void)self;(void)lock; return S_OK;
}

/* ---------- DLL entry points ---------- */
__attribute__((dllexport))
HRESULT WINAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID *ppv) {
    static const GUID clsid = CLSID_CB_AmsiGuard;
    if (!ppv) return E_POINTER;
    if (guid_eq(rclsid, &clsid)) {
        if (g_factory.ref == 0) {
            g_factory.ref = 1;
            g_factory.QueryInterface = f_QueryInterface;
            g_factory.AddRef         = f_AddRef;
            g_factory.Release        = f_Release;
            g_factory.CreateInstance = f_CreateInstance;
            g_factory.LockServer     = f_LockServer;
        } else {
            g_factory.AddRef(&g_factory);
        }
        return g_factory.QueryInterface(&g_factory, riid, ppv);
    }
    *ppv = NULL;
    return CLASS_E_CLASSNOTAVAILABLE;
}
__attribute__((dllexport))
HRESULT WINAPI DllCanUnloadNow(void) { return (g_factory.ref == 0) ? S_OK : MAKE_HRESULT(1,0,0x20); }
