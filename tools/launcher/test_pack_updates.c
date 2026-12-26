/* test_pack_updates.c - [packupd] the launcher's real CLASSIC MAPS code without a window, the network or the game: updates of installed
 * packs, sets with hundreds of files, room on the drive, Remove. Run through test_pack_updates.py (wzm.exe there is a stand-in that writes
 * the files named in build.txt).   test_pack_updates.exe <install root> */
#define wWinMain launcher_wWinMain
#include "wzm_launcher.c"
#undef wWinMain
static int fails;
static void ok(int c, const char *m) { printf("%s %s\n", c ? "ok  " : "FAIL", m); if (!c) fails++; }
static void at(wchar_t *o, const char *rel) { swprintf(o, MAX_PATH, L"%ls\\%hs", g_game, rel); for (wchar_t *q = o; *q; q++) if (*q == '/') *q = '\\'; }
static void put(const char *rel, const char *text, int n) { wchar_t p[MAX_PATH]; at(p, rel); FILE *f = _wfopen(p, L"wb"); if (!f) { printf("cannot write %s\n", rel); exit(3); } if (text) fputs(text, f); else for (int i = 0; i < n; i++) fputc('x', f); fclose(f); }
static int there(const char *rel) { wchar_t p[MAX_PATH]; at(p, rel); return file_exists(p); }
static void del(const char *rel) { wchar_t p[MAX_PATH]; at(p, rel); DeleteFileW(p); }
static void load(void) { InterlockedExchange(&g_om_state, 1); om_index_thread(NULL); }
static int at_ref(const char *r) { for (int k = 0; k < g_nom; k++) if (!strcmp(g_om[k].ref, r)) return k; return -1; }
static int st(const char *r) { om_refresh(); return g_om_inst[at_ref(r)]; }
static const wchar_t *run(const char *r) { int k = at_ref(r); g_om_msg[k][0] = 0; g_om_err_k[k] = 0; g_om_stop = 0; g_om_busy = k; om_install_thread((LPVOID)(INT_PTR)k); return g_om_msg[k]; }
static int bad(const char *r) { return g_om_err_k[at_ref(r)]; }
int wmain(int argc, wchar_t **argv) {
    if (argc < 2) return 2;
    wcscpy(g_root, argv[1]); path_join(g_game, g_root, L"output\\WZM"); path_join(g_ini, g_game, L"wzm_settings.ini");
    load(); ok(g_om_state == 2 && g_nom == 4 && g_om_local, "the list is read, \"maps\" and \"maps2\"");
    if (g_nom != 4) return 1;
    int big = at_ref("bo6guns"); ok(g_om[big].nfiles == 534, "all 534 files of the weapons are read, not 40"); ok(!strcmp(g_om[big].files[533], "f533.bin"), "the last name too");
    ok(st("m") == 0, "nothing there: not installed");
    put("zone/shared.xpak", NULL, 10); ok(st("m") == 0, "only a file that is not the map: not installed");
    put("zone/m.ff", NULL, 20); ok(st("m") == 1, "an install without a note, right size: installed");
    put("zone/m.ff", NULL, 19); ok(st("m") == 2, "an install without a note, other size: update");
    del("zone/shared.xpak"); ok(st("m") == 2, "the new pack has one file more: update");
    put("zone/shared.xpak", NULL, 10); put("zone/m.ff", NULL, 20); put("zone/gone.txt", NULL, 1); put("evil.txt", NULL, 1);
    put("oldmap/installed_m.txt", "0000000000000000000000000000000000000000\nm.ff\nshared.xpak\ngone.txt\n../evil.txt\n", 0); ok(st("m") == 2, "same files, other pack: update");
    put("build.txt", "2 1 1 0 0|\n20 zone/m.ff\n10 zone/shared.xpak\n", 0); const wchar_t *m = run("m");
    ok(!bad("m") && wcsstr(m, L"map list") && st("m") == 1, "after the update: installed");
    ok(!there("zone/gone.txt") && there("zone/m.ff") && there("evil.txt"), "the file the new pack does not have is gone, nothing outside the folder is touched");
    ok(!there("oldmap/a.ops") && !there("oldmap/plan.txt"), "the recipe's own files are gone");
    /* room */
    long long need = g_om[at_ref("m")].need; put("oldmap/installed_m.txt", "0\nm.ff\n", 0); put("oldmap/work/half", NULL, 5); put("ran.txt", "", 0); del("ran.txt");
    g_om[at_ref("m")].need = 1LL << 60; m = run("m"); ok(bad("m") && wcsstr(m, L"Not enough disk space") && wcsstr(m, L"GB more needed") && !there("ran.txt") && there("zone/m.ff") && om_work(0) == 5 && st("m") == 2, "not enough room: says so, nothing is started or removed");
    g_om[at_ref("m")].need = need;
    put("build.txt", "3 1 1 0 0|write failed: x\n", 0); m = run("m"); ok(bad("m") && wcsstr(m, L"The disk is full") && om_work(0) == 0 && there("zone/m.ff") && st("m") == 2, "drive full while it builds: the half-finished files are removed, the old map stays");
    put("oldmap/work/half", NULL, 5); put("build.txt", "3 1 1 0 0|download failed: x\n", 0); m = run("m"); ok(bad("m") && wcsstr(m, L"Build failed") && om_work(0) == 5, "another error: the downloads stay for the next try");
    /* a file the game has open */
    { wchar_t p[MAX_PATH]; at(p, "zone/m.ff"); HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); del("ran.txt"); m = run("m");
      ok(bad("m") && wcsstr(m, L"in use") && !there("ran.txt"), "the game has a file open: says so before anything is downloaded"); CloseHandle(h); }
    /* the weapons: every file counts, and Remove takes all of them */
    { static char b[40000]; int n = sprintf(b, "2 1 1 0 0|\n"); for (int i = 0; i < 534; i++) n += sprintf(b + n, "2 zone/f%d.bin\n", i); put("build.txt", b, 0); m = run("bo6guns");
      ok(!bad("bo6guns") && !wcsstr(m, L"map list") && wcsstr(m, L"next start") && st("bo6guns") == 1, "weapons installed, not announced as a map");
      del("zone/f500.bin"); ok(st("bo6guns") == 2, "file 501 is missing: update"); g_om_busy = -1; om_remove(big);
      int left = 0; for (int i = 0; i < 534; i++) { char r[40]; sprintf(r, "zone/f%d.bin", i); left += there(r); } ok(!left && st("bo6guns") == 0 && !there("oldmap/installed_bo6guns.txt"), "Remove takes all 534 files and the note"); }
    ok(st("omni_clips") == 0, "animations: not installed"); put("zone/omni_clips.bin", NULL, 7); ok(st("omni_clips") == 2, "animations: an older set is an update as before"); put("zone/omni_clips.bin", NULL, 8); ok(st("omni_clips") == 1, "animations: installed");
    int k = at_ref("m"); strcpy(g_om[k].ref, "../m"); wchar_t p[MAX_PATH]; ok(!om_marker(p, &g_om[k]), "an odd name gets no note"); strcpy(g_om[k].ref, "m");
    puts(fails ? "PACK UPDATES FAILED" : "PACK UPDATES OK"); return fails != 0;
}
