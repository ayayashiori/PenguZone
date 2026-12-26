/* test_pack_real.c - [packupd] self test of the launcher's CLASSIC MAPS code with real packs, the real builder and real downloads. The launcher
 * starts as always, in a hidden window, and instead of waiting for input it reads the list, notes which buttons the page offers, calls the
 * functions behind them (om_install, om_remove) and reports. No mouse or key input is made up. Run through test_pack_real.py.
 *   WZM_ST = first | restarted     WZM_ST_REF = the map     WZM_ST_OLD / WZM_ST_NEW = folders with oldmaps.json + the pack     WZM_ST_PIC = folder */
#define WZM_SELFTEST 1
#define OM_GAME_EXE L"mapbuild.exe"   /* not wzm.exe: other work on this PC waits while a wzm.exe runs */
#include "wzm_launcher.c"
static int st_bad, st_k; static char st_ref[64]; static wchar_t st_pic[MAX_PATH]; static HDC st_dc; static FILE *st_f;
static void say(const char *f, ...) { va_list a; va_start(a, f); vfprintf(st_f, f, a); va_end(a); fputc('\n', st_f); fflush(st_f); }
static void ok(int c, const char *m) { say("%s %s", c ? "ok  " : "FAIL", m); if (!c) st_bad++; }
static void pump(void) { MSG m; while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) DispatchMessageW(&m); }
static void page(const wchar_t *name) { set_page(PG_MAPS); paint(st_dc); if (name) { wchar_t p[MAX_PATH]; swprintf(p, MAX_PATH, L"%ls\\%ls.bmp", st_pic, name); save_bmp(p); } }
static int offered(int kind) { for (int i = 0; i < nhots; i++) if (hots[i].kind == kind && hots[i].arg == st_k) return 1; return 0; }
static void buttons(const char *when, int install, int remove, int stop) {
    int a = offered(H_OM_INSTALL), b = offered(H_OM_REMOVE), c = offered(H_OM_STOP); char t[200];
    snprintf(t, sizeof t, "%s: the row offers%s%s%s", when, a ? (g_om_inst[st_k] ? " UPDATE" : " INSTALL") : "", b ? " REMOVE" : "", c ? " STOP" : ""); ok(a == install && b == remove && c == stop, t);
}
static void row(void) { char m[400] = ""; WideCharToMultiByte(CP_UTF8, 0, g_om_msg[st_k], -1, m, sizeof m, NULL, NULL); say("     state %d, message \"%s\"", g_om_inst[st_k], m); }
static void list_from(const char *env) {   /* the list and the map's pack into oldmap\local, then "Try again" reads them */
    wchar_t d[MAX_PATH], a[MAX_PATH], b[MAX_PATH]; d[0] = 0;
    if (env) { MultiByteToWideChar(CP_UTF8, 0, getenv(env), -1, d, MAX_PATH); const wchar_t *N[2]; wchar_t pk[100]; swprintf(pk, 100, L"oldmap_%hs.bin", st_ref); N[0] = L"oldmaps.json"; N[1] = pk;
        for (int i = 0; i < 2; i++) { swprintf(a, MAX_PATH, L"%ls\\%ls", d, N[i]); swprintf(b, MAX_PATH, L"%ls\\oldmap\\local\\%ls", g_game, N[i]); if (!CopyFileW(a, b, FALSE)) ok(0, "copy the list and the pack"); } }
    InterlockedExchange(&g_om_state, 0); om_open(); for (int i = 0; i < 100 && g_om_state == 1; i++) { Sleep(50); pump(); }
    st_k = 0; while (st_k < g_nom - 1 && strcmp(g_om[st_k].ref, st_ref)) st_k++;
    ok(g_om_state == 2 && g_om_local && g_nom && !strcmp(g_om[st_k].ref, st_ref), "the list is read and has the map");
}
static void install(int stop_at) {   /* as the button does it; stop_at: per mille at which it is stopped, 0 = let it finish */
    DWORD t0 = GetTickCount(); LONG pm = 0; int shot = 0, back = 0; om_install(st_k); ok(g_om_busy == st_k, "it starts");
    while (g_om_busy >= 0 && GetTickCount() - t0 < 3600000) { pump(); Sleep(100); LONG p = g_om_pm; if (p < pm - 1 && g_om_phase == 2) back++; if (p > pm) pm = p;
        if (!shot && p > 100) { shot = 1; page(L"busy"); buttons("while it runs", 0, 0, 1); } if (stop_at && p >= stop_at) InterlockedExchange(&g_om_stop, 1); }
    pump(); ok(g_om_busy < 0, "it ends"); say("     %lu s, progress reached %.1f %%, went back %d times", (unsigned long)((GetTickCount() - t0) / 1000), pm / 10.0, back); row();
}
static int note_is(void) { char *t = om_marker_read(&g_om[st_k]); int r = t && !strncmp(t, g_om[st_k].sha, 40); free(t); return r; }
static int selftest(void) {
    KillTimer(g_wnd, 2); st_dc = GetDC(g_wnd); snprintf(st_ref, sizeof st_ref, "%s", getenv("WZM_ST_REF")); MultiByteToWideChar(CP_UTF8, 0, getenv("WZM_ST_PIC"), -1, st_pic, MAX_PATH);
    { wchar_t p[MAX_PATH]; path_join(p, g_root, L"selftest.txt"); st_f = _wfopen(p, L"ab"); if (!st_f) return 3; }
    if (!strcmp(getenv("WZM_ST"), "first")) {
        say("-- the old pack, installed by the launcher"); list_from("WZM_ST_OLD"); page(NULL); buttons("nothing installed", 1, 0, 0);
        install(0); ok(g_om_inst[st_k] == 1 && !g_om_err_k[st_k] && note_is(), "the old map is installed, with a note"); page(NULL); buttons("installed", 0, 1, 0);
        say("-- as an older launcher left it: without the note"); { wchar_t p[MAX_PATH]; om_marker(p, &g_om[st_k]); DeleteFileW(p); }
        list_from(NULL); ok(g_om_inst[st_k] == 1, "with the old list: Installed, judged by its files");
        say("-- the list has the new pack"); list_from("WZM_ST_NEW"); ok(g_om_inst[st_k] == 2, "the old map is offered as an update"); page(L"update"); buttons("update", 1, 1, 0);
        for (int i = 0; i < g_nom; i++) if (i != st_k) ok(g_om_inst[i] == 0, "another map of the list, not installed, is not called an update");
        say("-- the update, stopped on the way"); install(300); ok(g_om_inst[st_k] == 2 && !wcscmp(g_om_msg[st_k], L"Stopped: what is downloaded is kept for the next try") && om_work(0) > 0, "stopped: still an update, the downloads stay"); page(NULL); buttons("stopped", 1, 1, 0);
        say("-- the update again, to the end"); say("     %lld MB of downloads are there already", om_work(0) / 1000000); install(0);
        ok(g_om_inst[st_k] == 1 && !g_om_err_k[st_k] && note_is() && !om_work(0), "the new map is installed, with the note of its pack, nothing left in oldmap\\work"); page(L"updated"); buttons("updated", 0, 1, 0);
    } else {
        say("-- the launcher started again"); list_from(NULL); ok(g_om_inst[st_k] == 1, "still Installed"); page(NULL); buttons("after the restart", 0, 1, 0);
        om_remove(st_k); row(); int left = 0; for (int i = 0; i < g_om[st_k].nfiles; i++) { wchar_t p[MAX_PATH]; om_file_path(p, g_om[st_k].files[i]); left += file_exists(p); }
        wchar_t p[MAX_PATH]; ok(!left && !g_om_inst[st_k] && om_marker(p, &g_om[st_k]) && !file_exists(p), "removed: all files of the pack and the note are gone"); page(L"removed"); buttons("removed", 1, 0, 0);
    }
    say(st_bad ? "PART FAILED" : "PART OK"); fclose(st_f); return st_bad != 0;
}
