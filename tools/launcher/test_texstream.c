/* test_texstream.c - [texstream] an update keeps the player's Texture download setting, and the content card knows the three
 * cases (all here / streamed / off). No window, no game. Build and run in an empty folder:
 *   clang -municode -I<repo>/tools/launcher -o t.exe <repo>/tools/launcher/test_texstream.c -luser32 -lgdi32 -ldwmapi -lshell32 -lcomdlg32 -lwinhttp && ./t.exe */
#define wWinMain launcher_wWinMain
#include "wzm_launcher.c"
#undef wWinMain
static int fails; static void ok(int c, const char *m) { printf("%s %s\n", c ? "ok  " : "FAIL", m); fails += !c; }
static void put(const wchar_t *n, const char *t) { wchar_t p[MAX_PATH]; path_join(p, g_game, n); FILE *f = _wfopen(p, L"wb"); fputs(t, f); fclose(f); }
static void ini(const char *t) { put(L"wzm_settings.ini", t); WritePrivateProfileStringW(NULL, NULL, NULL, g_ini); memset(&S, 0, sizeof S); load_settings(); }
int wmain(void) {
    GetCurrentDirectoryW(MAX_PATH, g_root); path_join(g_game, g_root, L"game"); CreateDirectoryW(g_game, NULL); path_join(g_ini, g_game, L"wzm_settings.ini");
    put(L"wzm.exe", "x");
    /* what RC62 and the beta wrote: 1, 0, or nothing */
    static const struct { const char *ini; int opt, val; } K[] = { { "[network]\r\ntexture_dl=1\r\n", 0, 1 }, { "[network]\r\ntexture_dl=0\r\n", 2, 0 }, { "[game]\r\nfps=1\r\n", 0, 1 }, { "[network]\r\ntexture_dl=2\r\n", 1, 2 } };
    for (int i = 0; i < 4; i++) { ini(K[i].ini); int a = S.opt[O_TEXDL]; save_settings();
        char m[80]; snprintf(m, sizeof m, "setting %d stays after load and save", K[i].val); ok(a == K[i].opt && ini_int(L"network", L"texture_dl", 9) == K[i].val, m); }
    put(L"content_state.txt", "complete 2026-12-03 16:16 shards=18571 streams=411752 failed_shards=0 failed_streams=0\n"); ini(K[0].ini); check_installed();
    ok(g_content == 2 && g_alltex && !textures_due(), "a player who has everything: ALL CONTENT INSTALLED, nothing to download");
    put(L"content_state.txt", "complete 2026-12-01 10:00 shards=18571\n"); check_installed(); ok(g_content == 2 && !textures_due(), "an old state line without streams= counts as complete, as before");
    put(L"content_state.txt", "complete 2026-12-03 16:16 shards=18571 streams=skipped failed_shards=0\n"); ini(K[1].ini); check_installed();
    ok(g_content == 2 && !textures_due(), "Texture download off: complete, no request to download"); ini(K[0].ini); ok(textures_due(), "turned on afterwards: the textures are offered");
    put(L"content_state.txt", "complete 2026-12-23 16:16 shards=18571 streams=streamed failed_shards=0\n"); ini(K[3].ini); check_installed(); ok(g_content == 2 && !g_alltex && !textures_due(), "stream: complete, nothing due");
    put(L"content_state.txt", "incomplete 2026-12-03 16:16 shards=18571 streams=no_space failed_shards=0\n"); ini(K[0].ini); check_installed(); ok(g_content == 1, "no room for the textures: incomplete");
    printf("%s texstream launcher\n", fails ? "FAILED" : "PASSED"); return fails;
}
