/* test_beta_maps.c - the launcher's CLASSIC MAPS page on the beta channel, without a beta account: the real launcher code
 * against a local server (test_beta_maps.py) that wants the token of this test. Run through test_beta_maps.py.
 *   test_beta_maps.exe <install root> <result file> <token> <want: ok|denied|update> [ref ...]
 * update: like ok, but omni_clips must be offered as an update first (an older file is installed); every other map must stay as it is.
 * ok: the list loads, every given map (none given = all) installs and is complete. denied: a wrong token gives an error. */
#define BETA_FILES_URL L"http://127.0.0.1:8377/beta/files/windows/"
#define wWinMain launcher_wWinMain
#include "wzm_launcher.c"
#undef wWinMain
#define WM_TESTCALL (WM_APP + 77)
static WNDPROC g_orig; static FILE *g_out; static int g_fails, g_argc; static wchar_t **g_argv;
static void ok(int c, const char *m) { fprintf(g_out, "%s %s\n", c ? "ok  " : "FAIL", m); fflush(g_out); if (!c) g_fails++; }
static LRESULT CALLBACK test_proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_TESTCALL) { ((void (*)(void *))w)((void *)l); return 0; } return CallWindowProcW(g_orig, h, m, w, l); }
/* the launcher's texts have dashes and dots outside ASCII: a plain %ls would fail on them */
static const char *u8(const wchar_t *w) { static char b[600]; b[0] = 0; WideCharToMultiByte(CP_UTF8, 0, w, -1, b, 600, NULL, NULL); return b; }
static void gui(void (*f)(void *), void *a) { SendMessageW(g_wnd, WM_TESTCALL, (WPARAM)f, (LPARAM)a); }
static void q_maps(void *p) { (void)p; set_page(PG_MAPS); InvalidateRect(g_wnd, NULL, FALSE); UpdateWindow(g_wnd); }
static void q_shot(void *p) { set_page(PG_MAPS); g_sscroll[PG_MAPS] = 1 << 20; /* the end of the list */ HDC dc = GetDC(g_wnd); paint(dc); ReleaseDC(g_wnd, dc); save_bmp(p); }
static int q_bar(int kind, int k) { for (int i = 0; i < nhots; i++) if (hots[i].kind == kind && hots[i].arg == k) return 1; return 0; }
static void q_inst(void *p) { om_install((int)(INT_PTR)p); }
static DWORD WINAPI test_thread(LPVOID arg) {
    (void)arg; char m[800];
    for (int i = 0; i < 100 && !g_wnd; i++) Sleep(50);
    while (!IsWindowVisible(g_wnd)) Sleep(50);
    g_orig = (WNDPROC)SetWindowLongPtrW(g_wnd, GWLP_WNDPROC, (LONG_PTR)test_proc); Sleep(1500);
    ok(g_beta, "launcher is on the beta channel"); ok(g_installed, "game installed");
    gui(q_maps, NULL); for (int i = 0; i < 300 && g_om_state < 2; i++) Sleep(100);
    snprintf(m, sizeof m, "state %ld, %d maps, \"%s\"", g_om_state, g_nom, u8(g_om_err));
    if (!wcscmp(g_argv[4], L"denied")) ok(g_om_state == 3 && g_nom == 0 && wcsstr(g_om_err, L"sign in again"), m);
    else {
        ok(g_om_state == 2 && g_nom > 0 && !g_om_local, m);
        int upd = !wcscmp(g_argv[4], L"update"), was_all[OM_MAX]; memcpy(was_all, g_om_inst, sizeof was_all);
        for (int k = 0; upd && k < g_nom; k++) if (!strcmp(g_om[k].ref, "omni_clips")) {
            gui(q_shot, L"maps_before.bmp"); snprintf(m, sizeof m, "omni_clips: state %d before, button Update %d, Remove %d", g_om_inst[k], q_bar(H_OM_INSTALL, k), q_bar(H_OM_REMOVE, k));
            ok(g_om_inst[k] == 2 && q_bar(H_OM_INSTALL, k) && q_bar(H_OM_REMOVE, k), m); }
        for (int k = 0; k < g_nom; k++) {
            int want = g_argc < 6; for (int a = 5; a < g_argc; a++) { char r[64]; WideCharToMultiByte(CP_UTF8, 0, g_argv[a], -1, r, 64, NULL, NULL); want |= !strcmp(r, g_om[k].ref); }
            if (!want) continue;
            DWORD t = GetTickCount(); int was = g_om_inst[k]; gui(q_inst, (void *)(INT_PTR)k); while (g_om_busy >= 0) Sleep(200);
            snprintf(m, sizeof m, "%s: was installed %d, now %d, %d files, %lu s, error %d, \"%s\"", g_om[k].ref, was, g_om_inst[k], g_om[k].nfiles, (GetTickCount() - t) / 1000, g_om_err_k[k], u8(g_om_msg[k]));
            ok(g_om_inst[k] == 1 && !g_om_err_k[k], m);
            if (upd) { gui(q_shot, L"maps_after.bmp"); ok(!q_bar(H_OM_INSTALL, k) && q_bar(H_OM_REMOVE, k), "afterwards: button Remove");
                int same = 1, ni = 0; for (int i = 0; i < g_nom; i++) { ni += g_om_inst[i] == 1; if (i != k) same &= g_om_inst[i] == was_all[i] && g_om_inst[i] != 2; } snprintf(m, sizeof m, "the other maps are as before (%d of %d installed)", ni, g_nom); ok(same, m); }
        }
    }
    fprintf(g_out, "%s\n", g_fails ? "FAILED" : "PASSED"); fclose(g_out); ExitProcess(g_fails ? 1 : 0);
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, PWSTR cmdline, int show) {
    (void)show; g_argv = CommandLineToArgvW(GetCommandLineW(), &g_argc); if (g_argc < 5) return 2;
    g_out = _wfopen(g_argv[2], L"w"); CreateThread(NULL, 0, test_thread, NULL, 0, NULL);
    return launcher_wWinMain(inst, prev, cmdline, SW_SHOWNOACTIVATE);
}
