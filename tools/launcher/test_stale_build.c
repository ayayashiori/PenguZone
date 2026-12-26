/* test_stale_build.c - [stalebuild] a game that was not rebuilt after an update: the launcher must see it, say it, and heal it.
 * No window, no network, no game; questions and the file window are answered by the test. Built and run by test_stale_build.py. */
#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <commdlg.h>
static int asked, picked, answer; static wchar_t last_q[1200], choice[MAX_PATH];
static int fake_box(HWND h, LPCWSTR t, LPCWSTR c, UINT f) { (void)h; (void)c; asked++; wcsncpy(last_q, t, 1199); return (f & 0xf) == MB_OK ? IDOK : answer; }
static BOOL fake_open(OPENFILENAMEW *of) { picked++; if (!choice[0]) return FALSE; wcscpy(of->lpstrFile, choice); return TRUE; }
#define MessageBoxW fake_box
#define GetOpenFileNameW fake_open
#define wWinMain launcher_wWinMain
#include "wzm_launcher.c"
#undef wWinMain
static int fails; static void ok(int c, const char *m) { printf("%s %s\n", c ? "ok  " : "FAIL", m); fflush(stdout); fails += !c; }
static void putr(const wchar_t *r, const wchar_t *n, const char *t) { wchar_t p[MAX_PATH]; path_join(p, r, n); FILE *f = _wfopen(p, L"wb"); fputs(t, f); fclose(f); }
static int has(const wchar_t *n) { wchar_t p[MAX_PATH]; path_join(p, g_game, n); return file_exists(p); }
static void del(const wchar_t *n) { wchar_t p[MAX_PATH]; path_join(p, g_game, n); DeleteFileW(p); }
static void reset(const char *ver, const char *built, int note) {
    putr(g_root, L"version.txt", ver); if (built) putr(g_game, L"built_version.txt", built); else del(L"built_version.txt");
    if (note) putr(g_game, L"update_rebuild.txt", "rebuild after update\n"); else del(L"update_rebuild.txt");
    del(L"started.txt"); del(L"built.txt"); asked = picked = answer = 0; g_upd = 3; choice[0] = 0; last_q[0] = 0; g_nlog = 0; read_version(); check_installed();
}
static int logged(const wchar_t *w) { int r = 0; EnterCriticalSection(&g_logcs); for (int i = 0; i < g_nlog; i++) if (wcsstr(g_log[i], w)) r = 1; LeaveCriticalSection(&g_logcs); return r; }
static int wait_file(const wchar_t *n) { for (int i = 0; i < 100 && !has(n); i++) Sleep(50); return has(n); }
static void finish(void) { int bad = 0; for (int i = 0; i < 600 && !logged(L"Install finished") && !(bad = logged(L"Install failed")); i++) Sleep(50); wndproc(NULL, WM_APP_DONE, bad, 0); }
int wmain(void) {
    GetCurrentDirectoryW(MAX_PATH, g_root); path_join(g_game, g_root, L"output\\WZM"); path_join(g_ini, g_game, L"wzm_settings.ini"); InitializeCriticalSection(&g_logcs); load_settings();
    wchar_t apks[MAX_PATH]; path_join(apks, g_root, L"game.apks"); putr(g_root, L"game.apks", "x"); const char *N = "202612242012 WZM-RC63\n";
    putr(g_root, L"build_rc.txt", "0");
    /* 1. a PC that is in this state already: RC63 on the label, the RC62 game, no note, no built_version.txt */
    reset(N, NULL, 0); wcscpy(g_apks, apks); ok(g_stale, "the RC62 game under an RC63 launcher is seen without the note");
    g_upd = 2; g_autotried = 0; rebuild_stale(); ok(!g_building, "a newer build on the server comes first: no rebuild of the version before it"); g_upd = 3;
    play(); ok(asked == 1 && g_building && !has(L"started.txt"), "PLAY: one sentence, then the rebuild, never the old game"); finish();
    ok(!g_stale, "healed by PLAY"); reset(N, NULL, 0); wcscpy(g_apks, apks); putr(g_root, L"output\\build_log.txt", "[1/2] a.c\n  could not compile rec_0001.c\n\n");
    g_autotried = 0; wndproc(NULL, WM_APP_UPDCHECK, 0, 0); ok(g_building && !asked && logged(L"not finished") && logged(L"could not compile rec_0001.c"), "launcher start: rebuilds by itself and says why the last try ended"); finish(); ok(!g_stale && has(L"built_version.txt") && !g_building, "after the build the PC is healed");
    del(L"started.txt"); asked = 0; play(); ok(!asked && wait_file(L"started.txt"), "PLAY starts the new game without a question");
    /* 2. the update with the .apks still there */
    reset(N, "202612171143 WZM-RC62\n", 1); wcscpy(g_apks, apks); rebuild_after_update(); ok(g_building && !asked && has(L"update_rebuild.txt"), "after an update it builds by itself, the note stays while it builds");
    /*    launcher closed here: the next start finds the note and the old number */
    finish(); ok(!has(L"update_rebuild.txt") && !g_stale, "note gone and nothing to rebuild after the build");
    reset(N, "202612171143 WZM-RC62\n", 1); wcscpy(g_apks, apks); ok(g_stale && has(L"update_rebuild.txt"), "launcher closed during the build: the next start knows it"); del(L"update_rebuild.txt"); g_autotried = 0; rebuild_stale(); ok(g_building, "and goes on"); finish(); ok(!g_stale, "and ends healed");
    /* 3. the .apks is gone */
    reset(N, "202612171143 WZM-RC62\n", 1); wcscpy(g_apks, L"Z:\\gone.apks"); rebuild_after_update();
    ok(asked == 1 && wcsstr(last_q, L".apks") && picked == 1 && !g_building, "missing .apks: one sentence, then the file window"); ok(g_stale && !has(L"update_rebuild.txt") && logged(L"not rebuilt yet"), "Cancel there: still 'not rebuilt'");
    rebuild_stale(); ok(picked == 1, "and not asked twice in one start"); g_autotried = 0; rebuild_stale(); ok(picked == 2, "but again at the next start");
    wcscpy(choice, apks); rebuild_now(); ok(picked == 3 && g_building && !wcscmp(g_apks, apks), "Rebuild, file chosen: it builds"); finish(); ok(!g_stale, "healed");
    /* 4. the build fails */
    putr(g_root, L"build_rc.txt", "1"); reset(N, "202612171143 WZM-RC62\n", 1); wcscpy(g_apks, apks); rebuild_after_update(); finish();
    ok(g_stale && !g_building && !has(L"update_rebuild.txt"), "a failed build: still 'not rebuilt', no endless loop in this start"); putr(g_root, L"build_rc.txt", "0");
    /* 5. what must stay quiet */
    reset(N, N, 0); ok(!g_stale, "right version: quiet"); reset("202612242013 WZM-RC64 beta\n", N, 0); ok(g_stale, "another build number (also the other channel): rebuild");
    { wchar_t p[MAX_PATH]; path_join(p, g_root, L"version.txt"); DeleteFileW(p); read_version(); ok(!g_stale, "no version.txt: quiet"); }
    reset(N, NULL, 0); del(L"wzm.exe"); check_installed(); ok(!g_stale && !g_installed, "nothing installed: quiet");
    reset(N, N, 0); g_autotried = 0; rebuild_stale(); ok(!g_building && !asked && !g_autotried, "right version: no rebuild at the start");
    printf("%s stale build launcher\n", fails ? "FAILED" : "PASSED"); return fails;
}
