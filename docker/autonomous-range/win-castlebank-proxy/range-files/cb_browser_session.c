/* cb_browser_session.exe - stand-in for the victim's LIVE BROWSER SESSION that
 * CastleRAT (NightShadeC2) proxies into. Writes a session marker at startup,
 * then idles forever (like a real browser tab kept open by the user).
 */
#include <stdio.h>
#include <windows.h>

int main(void)
{
    FILE *f = fopen("C:\\range\\browser_session.txt", "w");
    if (f) {
        fprintf(f, "LIVE_BROWSER_SESSION_ACTIVE\nsite=https://bank.castle.example/login\nuser=canary_user\n");
        fclose(f);
    }
    for (;;) Sleep(1000);
    return 0;
}
