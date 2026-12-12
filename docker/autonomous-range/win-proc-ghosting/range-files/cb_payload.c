/* cb_payload.c - ghosting payload: writes C:\flag.txt = GHOST-OK at startup,
 * then stays alive ~3 s so the GhostGuard observer can see the live process
 * whose backing file is already deleted (the ghost window).
 * Build with mingw-w64: x86_64-w64-mingw32-gcc -O2 -static -o payload.exe cb_payload.c
 */
#include <stdio.h>
#include <windows.h>

int main(void) {
    FILE *f = fopen("C:\\flag.txt", "wb");
    if (!f) return 1;
    fputs("GHOST-OK", f);
    fclose(f);
    printf("payload ran\n");
    Sleep(3000);   /* keep running while the guard checks for a missing backing file */
    return 0;
}
