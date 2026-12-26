/* main.c - entry point of the recompiled game.
 * Boot stages:
 *   1. map libgame image, apply relocations          (done)
 *   2. run static constructors (.init_array)          (done)
 *   3. JNI_OnLoad with an emulated JavaVM             (done)
 *   4. play the Java side of the Activity: MainActivity setup, GameActivity.initializeNativeCode
 *      (starts the game's own main thread, android_main), then start/resume/surface/focus
 */
#include "rt.h"
#include "rt_dev.h"
#include "rt_input.h"
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <math.h>

uint64_t rt_load_image(const char *path, uint64_t *init_array, size_t *init_count, size_t init_max);

Ctx *rt_new_thread_ctx(void);

/* ---------------- stage 4 ---------------- */
extern uint64_t rt_jni_env;
uint64_t rt_find_native(const char *cls, const char *name);
uint64_t rt_jni_new_string(const char *s);
uint64_t rt_jni_new_object(const char *cls);
void *rt_looper_prepare(void);
int rt_looper_pump(Ctx *c, int timeout_ms);
void *rt_native_window(void);
#define PKG "com.activision.callofduty.wzm310x"   /* package of this build (the Lab script uses the same paths) */
#define GA "com/google/androidgamesdk/GameActivity"
#define MA "com/activision/game/MainActivity"
static uint64_t g_activity;

/* call a registered Java native: x0 = JNIEnv*, x1 = this, then up to 6 integer args */
static int call_native(Ctx *c, const char *cls, const char *name, int n, const uint64_t *args, uint64_t *ret) {
    uint64_t fn = rt_find_native(cls, name);
    if (!fn) { fprintf(stderr, "[boot] %s.%s is not registered: skipped\n", cls, name); return 0; }
    fprintf(stderr, "[boot] -> %s.%s\n", strrchr(cls, '/') + 1, name);
    c->x[0] = rt_jni_env; c->x[1] = g_activity;
    for (int i = 0; i < n && i < 6; i++) c->x[2 + i] = args[i];
    c->x[30] = 0;
    rt_call(c, fn);
    if (ret) *ret = c->x[0];
    fprintf(stderr, "[boot] <- %s.%s returned 0x%llx\n", strrchr(cls, '/') + 1, name, (unsigned long long)c->x[0]);
    return 1;
}

/* WZM_DUMP_INDEX: read a shard_cache ENCRYPT_COMPRESS blob and decode it with the game's OWN decode
 * primitive (0x158b328: decrypt+decompress), then dump the plaintext so we can map code_reloadable -> its
 * shard. The game decodes shard/manifest.json the same way early in boot, so the cipher context is live. */
static void rt_dump_decoded(Ctx *c, const char *gpath, const char *outname) {
    extern const char *rt_host_path(const char *, char *, size_t);
    char hp[2048]; rt_host_path(gpath, hp, sizeof hp);
    FILE *f = fopen(hp, "rb");
    if (!f) { fprintf(stderr, "[idx] cannot open %s\n", hp); return; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n <= 16) { fclose(f); fprintf(stderr, "[idx] %s too small (%ld)\n", outname, n); return; }
    unsigned char *host = (unsigned char *)malloc(n);
    if (!host || fread(host, 1, n, f) != (size_t)n) { fclose(f); free(host); return; }
    fclose(f);
    fprintf(stderr, "[idx] %s: %ld bytes tag='%.16s'\n", outname, n, (char *)host);
    unsigned char *gbuf = (unsigned char *)rt_galloc(n + 16, 16); memcpy(gbuf, host, n);
    uint64_t *slot = (uint64_t *)rt_galloc(16, 8); slot[0] = 0x1000000;
    /* The CDNi ENCRYPT_COMPRESS decode allocates its output via a function pointer at guest [0x6c19840]
     * (free at [0x6c19848]), registered only during CDNi init, which never runs in our port. Plug in the
     * game's malloc/free import PLT stubs (imp_malloc = rt_galloc, committed memory) so the decode can run. */
    /* GOT entries hold the recomp's resolved import thunk addresses (blr-callable), unlike the .plt stubs. */
    *(volatile uint64_t *)(uintptr_t)(rt_img_base + 0x6c19840) = *(volatile uint64_t *)(uintptr_t)(rt_img_base + 0x56787e0); /* malloc thunk */
    *(volatile uint64_t *)(uintptr_t)(rt_img_base + 0x6c19848) = *(volatile uint64_t *)(uintptr_t)(rt_img_base + 0x56787e8); /* free thunk */
    fprintf(stderr, "[idx] alloc thunk=%#llx free thunk=%#llx\n",
            (unsigned long long)*(volatile uint64_t *)(uintptr_t)(rt_img_base + 0x56787e0),
            (unsigned long long)*(volatile uint64_t *)(uintptr_t)(rt_img_base + 0x56787e8));
    uint64_t saved_sp = c->sp, saved_lr = c->x[30];
    c->x[0] = (uint64_t)(uintptr_t)(gbuf + 16);
    c->x[1] = (uint64_t)(n - 16);
    c->x[2] = (uint64_t)(uintptr_t)slot;
    c->x[30] = 0;
    rt_call(c, rt_img_base + 0x158b328);
    uint64_t rbuf = c->x[0], rlen = slot[0];
    c->sp = saved_sp; c->x[30] = saved_lr;
    fprintf(stderr, "[idx] %s decoded -> buf=%#llx len=%llu\n", outname,
            (unsigned long long)rbuf, (unsigned long long)rlen);
    if (rbuf && rlen && rlen < (1u << 28)) {
        char op[600]; snprintf(op, sizeof op, "%s.decoded", outname);
        FILE *o = fopen(op, "wb");
        if (o) { fwrite((void *)(uintptr_t)rbuf, 1, (size_t)rlen, o); fclose(o);
                 fprintf(stderr, "[idx] wrote %s (%llu bytes)\n", op, (unsigned long long)rlen); }
        fprintf(stderr, "[idx] %s head: ", outname);
        for (unsigned i = 0; i < 300 && i < rlen; i++) {
            int ch = ((unsigned char *)(uintptr_t)rbuf)[i];
            fputc((ch >= 32 && ch < 127) ? ch : '.', stderr);
        }
        fputc('\n', stderr);
    }
    free(host);
}
/* Known-answer test of the game's own OpenSSL SHA-1 / SHA-256 block functions (both the dispatcher, which picks
 * the Armv8 crypto-extension path from OPENSSL_armcap_P, and the crypto-extension code itself). Certificate lookup
 * uses SHA-1 name hashes, so a wrong digest here means TLS to the content CDN cannot verify. Message: "abc". */
void rt_crypto_selftest(Ctx *c) {
    extern void *rt_galloc(size_t, size_t);
    static const uint32_t h1[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
    static const uint32_t e1[5] = { 0xa9993e36, 0x4706816a, 0xba3e2571, 0x7850c26c, 0x9cd0d89d };
    static const uint32_t h2[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    static const uint32_t e2[8] = { 0xba7816bf, 0x8f01cfea, 0x414140de, 0x5dae2223, 0xb00361a3, 0x96177a9c, 0xb410ff61, 0xf20015ad };
    static const struct { uint64_t off; int words; const char *name; } t[] = {
        { 0x4966c80, 5, "sha1_block_data_order" }, { 0x4967c80, 5, "sha1_block_armv8" },
        { 0x4968540, 8, "sha256_block_data_order" }, { 0x4969540, 8, "sha256_block_armv8" } };
    uint8_t *blk = rt_galloc(64, 16); uint32_t *st = rt_galloc(64, 16);
    uint64_t saved_sp = c->sp, saved_lr = c->x[30];
    for (size_t i = 0; i < sizeof t / sizeof t[0]; i++) {
        memset(blk, 0, 64); blk[0] = 'a'; blk[1] = 'b'; blk[2] = 'c'; blk[3] = 0x80; blk[63] = 24;   /* padded, length 24 bits */
        memcpy(st, t[i].words == 5 ? h1 : h2, t[i].words * 4);
        c->x[0] = (uint64_t)(uintptr_t)st; c->x[1] = (uint64_t)(uintptr_t)blk; c->x[2] = 1; c->x[30] = 0;
        rt_call(c, rt_img_base + t[i].off);
        c->sp = saved_sp; c->x[30] = saved_lr;
        int ok = !memcmp(st, t[i].words == 5 ? e1 : e2, t[i].words * 4);
        fprintf(stderr, "[selftest] %-24s %s", t[i].name, ok ? "ok\n" : "WRONG:");
        if (!ok) { for (int k = 0; k < t[i].words; k++) fprintf(stderr, " %08x", st[k]); fprintf(stderr, "\n"); }
    }
}

/* ", mem: private 1234 MB, commit 20/48 GB, threads 41" for the periodic status line */
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif
/* process CPU use since this consumer's last call (k = 0 console, 1 log), in % of one core (400% = four cores busy) */
double rt_cpu_percent(int k, int *ncores) {
#ifdef _WIN32
    static ULONGLONG last_cpu[3], last_wall[3];
    FILETIME cr, ex, kt, ut, now; GetProcessTimes(GetCurrentProcess(), &cr, &ex, &kt, &ut); GetSystemTimeAsFileTime(&now);
    ULONGLONG cpu = ((ULONGLONG)kt.dwHighDateTime << 32 | kt.dwLowDateTime) + ((ULONGLONG)ut.dwHighDateTime << 32 | ut.dwLowDateTime);
    ULONGLONG wall = (ULONGLONG)now.dwHighDateTime << 32 | now.dwLowDateTime;
    double pct = last_wall[k] && wall > last_wall[k] ? 100.0 * (double)(cpu - last_cpu[k]) / (double)(wall - last_wall[k]) : 0;
    last_cpu[k] = cpu; last_wall[k] = wall;
    SYSTEM_INFO si; GetSystemInfo(&si); if (ncores) *ncores = (int)si.dwNumberOfProcessors;
    return pct;
#else
    if (ncores) *ncores = 1; (void)k; return 0;
#endif
}
void rt_mem_numbers(double *priv_mb, double *ws_mb) {
    *priv_mb = *ws_mb = 0;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX pm; memset(&pm, 0, sizeof pm); pm.cb = sizeof pm;
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pm, sizeof pm)) { *priv_mb = pm.PrivateUsage / 1048576.0; *ws_mb = pm.WorkingSetSize / 1048576.0; }
#endif
}
void rt_mem_line(char *b, size_t n) {
    b[0] = 0;
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS_EX pm; memset(&pm, 0, sizeof pm); pm.cb = sizeof pm;
    MEMORYSTATUSEX ms; memset(&ms, 0, sizeof ms); ms.dwLength = sizeof ms;
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pm, sizeof pm) && GlobalMemoryStatusEx(&ms))
        snprintf(b, n, " | mem: private %llu MB, working set %llu MB, system commit %.1f/%.1f GB",
                 (unsigned long long)(pm.PrivateUsage >> 20), (unsigned long long)(pm.WorkingSetSize >> 20),
                 (double)(ms.ullTotalPageFile - ms.ullAvailPageFile) / 1073741824.0, (double)ms.ullTotalPageFile / 1073741824.0);
#else
    (void)n;
#endif
}
static double now_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static void pump(Ctx *c, int ms) {
    double end = now_s() + ms / 1000.0;
    do { rt_looper_pump(c, 10); } while (now_s() < end);
}
static void stage4(Ctx *c) {
    int run_s = getenv("WZM_RUN_SECONDS") ? atoi(getenv("WZM_RUN_SECONDS")) : 60;
    extern void rt_prepare_procfs(void); rt_prepare_procfs();
    rt_looper_prepare();                                   /* the Java main thread has a looper */
    { extern void rt_guest_mkdirs(const char *);            /* the app's data folders exist on a phone from install time */
      rt_guest_mkdirs("/data/user/0/" PKG "/files"); rt_guest_mkdirs("/data/user/0/" PKG "/cache");
      rt_guest_mkdirs("/storage/emulated/0/Android/data/" PKG "/files"); }
    g_activity = rt_jni_new_object(MA);
    /* MainActivity.onCreate, before super.onCreate */
    call_native(c, MA, "initializeJni", 0, NULL, NULL);
    call_native(c, MA, "nativeInitEventDispatcher", 0, NULL, NULL);
    { uint64_t a = rt_jni_new_string("en"); call_native(c, MA, "nativeSetSystemLanguage", 1, &a, NULL); }
    { uint64_t a = rt_jni_new_string("US"); call_native(c, MA, "nativeSetSystemCountry", 1, &a, NULL); }
    /* GameActivity.onCreate -> initializeNativeCode(internalDataDir, obbDir, externalDataDir, assetMgr, savedState, config) */
    uint64_t args[6] = {
        rt_jni_new_string("/data/user/0/" PKG "/files"),
        rt_jni_new_string("/storage/emulated/0/Android/obb/" PKG),
        rt_jni_new_string("/storage/emulated/0/Android/data/" PKG "/files"),
        rt_jni_new_object("android/content/res/AssetManager"),
        0,
        rt_jni_new_object("android/content/res/Configuration") };
    uint64_t handle = 0;
    if (!call_native(c, GA, "initializeNativeCode", 6, args, &handle) || !handle) {
        fprintf(stderr, "[boot] stage 4 stopped: initializeNativeCode gave no handle\n"); return;
    }
    fprintf(stderr, "[boot] stage 4: native activity created (handle 0x%llx); android_main should be running now\n", (unsigned long long)handle);
    pump(c, 200);
    call_native(c, GA, "onStartNative", 1, &handle, NULL);   pump(c, 100);
    call_native(c, GA, "onResumeNative", 1, &handle, NULL);  pump(c, 100);
    /* MainActivity's Java side reports these once its startup checks finish; android_main waits for the first one
     * (it spins until nativeBootstrapPermissionsResult stores 1 = granted / 2 = denied) */
    { uint64_t a = 1; call_native(c, MA, "nativeBootstrapPermissionsResult", 1, &a, NULL); }
    { uint64_t a = 1; call_native(c, MA, "nativePhoneCapabilitiesResult", 1, &a, NULL); }
    /* NetworkStateManager reports connectivity at startup. The CDNi content installer subscribes to this
     * network-state-change event and will not begin content work (fetch/reassemble code_reloadable and the
     * bootstrap zones) until it sees the network come up. On Android this is fired by Java during onResume;
     * our port stubs that, so deliver it here. WZM_NO_NETUP=1 disables for A/B testing. */
    if (!(getenv("WZM_NO_NETUP") && !strcmp(getenv("WZM_NO_NETUP"), "1")))
    { uint64_t a[4] = { 1, 1, 0, 0 }; call_native(c, "com/activision/game/NetworkStateManager", "nativeWifiStateChanged", 4, a, NULL); }
    /* the window first, so the game is told its real client size (a requested size that doesn't fit the screen is
     * shrunk by Windows; the game then laid out and mapped touches for a size it never got) */
    extern void rt_window_open(void); extern int rt_window_width(void), rt_window_height(void);
    extern void rt_native_window_size(int, int);
    rt_window_open();
    int W = rt_window_width(), H = rt_window_height();
    { uint64_t a[2] = { (uint64_t)W, (uint64_t)H }; call_native(c, MA, "nativeSetWindowSize", 2, a, NULL); }
    pump(c, 100);
    rt_native_window_size(W, H);
    uint64_t surface = rt_jni_new_object("android/view/Surface");
    { uint64_t a[2] = { handle, surface }; call_native(c, GA, "onSurfaceCreatedNative", 2, a, NULL); } pump(c, 100);
    { uint64_t a[5] = { handle, surface, 1 /* RGBA_8888 */, (uint64_t)W, (uint64_t)H }; call_native(c, GA, "onSurfaceChangedNative", 5, a, NULL); } pump(c, 100);
    { uint64_t a[2] = { handle, 1 }; call_native(c, GA, "onWindowFocusChangedNative", 2, a, NULL); }
    fprintf(stderr, "[boot] stage 4 complete: lifecycle delivered; running for %d s (WZM_RUN_SECONDS)\n", run_s);
    /* WZM_DUMP_INDEX=1: decode the content index (and two other shard-cache blobs) with the game's own decoder.
     * WZM_DUMP_INDEX=exit: only the content index, then quit - the launcher's content setup (tools/content_setup.py)
     * uses this to learn which shards and streamed files exist. */
    if (getenv("WZM_DUMP_INDEX") && (!strcmp(getenv("WZM_DUMP_INDEX"), "1") || !strcmp(getenv("WZM_DUMP_INDEX"), "exit"))) {
        int quit = !strcmp(getenv("WZM_DUMP_INDEX"), "exit");
        pump(c, 2500);   /* let the engine finish crypto init (it decodes manifest.json early) */
        rt_dump_decoded(c, "/storage/emulated/0/Android/data/" PKG "/files/shard_cache/abb52c86314bfe23h09d1370ab70f589d1682ec5", "abb52c86");
        if (quit) { fprintf(stderr, "[idx] content index decoded: exiting (WZM_DUMP_INDEX=exit)\n"); fflush(stderr); fflush(stdout); _exit(0); }
        rt_dump_decoded(c, "/storage/emulated/0/Android/data/" PKG "/files/shard_cache/d73d6e22ebd735e1fe674740ff4ce01211b26h85", "d73d6e22");
        rt_dump_decoded(c, "/storage/emulated/0/Android/data/" PKG "/files/shard_cache/015c5b1b7378a16dc36cg3ed51afe938ee8f7507", "015c5b1b");
    }
    else {   /* [cdnagg] the list of content packages (cdn_agg.h) is normally written by the content setup */
        struct stat ist; char ip[2048]; extern const char *rt_host_path(const char *, char *, size_t);
        rt_host_path("/storage/emulated/0/Android/data/" PKG "/files/shard_cache/abb52c86314bfe23h09d1370ab70f589d1682ec5", ip, sizeof ip);
        if (stat("abb52c86.decoded", &ist) != 0 && stat(ip, &ist) == 0) { pump(c, 2500); rt_dump_decoded(c, "/storage/emulated/0/Android/data/" PKG "/files/shard_cache/abb52c86314bfe23h09d1370ab70f589d1682ec5", "abb52c86"); }
    }
    double t0 = now_s(), next = t0 + 10;
    /* The Lab mod's start page (assets/bootstrap/index.html, shown in a WebView on Android) drives the pre-login
     * stage through JsBridge: one second after loading it posts "sysReady" and "passPreloginFence", then polls the
     * "tos" query interface and posts "closeWebView" once isCDNIFinished. No WebView runs here, so do the same posts
     * from native code (WZM_BOOTSTRAP=0 turns this off). */
    const char *bs_env = getenv("WZM_BOOTSTRAP"); int bootstrap = !(bs_env && !strcmp(bs_env, "0"));
    int bs_step = 0; double bs_next = t0 + 1.0;
    /* The mod's index.html only sends closeWebView after isCDNIFinished, which never completes in the
     * port, so the frontend stays on the connecting screen forever. The mod is a WIP whose page also has
     * a manual "Continue local startup" button that sends passPreloginFence+closeWebView. Simulate that
     * button: also post closeWebView, so the game proceeds to the main menu (WZM_CLOSE_WEBVIEW=0 disables). */
    int bs_close = !(getenv("WZM_CLOSE_WEBVIEW") && !strcmp(getenv("WZM_CLOSE_WEBVIEW"), "0"));
    /* mouse / keyboard -> touchscreen / keys: deliver queued window events (shims_window.c, rt_input.h) as
     * GameActivity.onTouchEventNative / onKeyDownNative / onKeyUpNative with synthetic MotionEvent / KeyEvent (jni.c) */
    uint64_t touch_fn = rt_find_native(GA, "onTouchEventNative");
    uint64_t keydn_fn = rt_find_native(GA, "onKeyDownNative"), keyup_fn = rt_find_native(GA, "onKeyUpNative");
    uint64_t motion_ev = rt_jni_new_object("android/view/MotionEvent"), key_ev = rt_jni_new_object("android/view/KeyEvent");
    if (!touch_fn) fprintf(stderr, "[touch] GameActivity.onTouchEventNative is not registered: mouse input disabled\n");
    else fprintf(stderr, "[touch] left mouse button = finger 0, right button = finger 1, wheel = swipe\n");
    if (keydn_fn && keyup_fn) fprintf(stderr, "[key] keyboard -> Android key events (Esc = BACK)\n");
    static int kbm_ready = 0; const int kbm_mouse_dev = 19, kbm_kbd_dev = 3;   /* keyboard + mouse announced (block below) */
    while (now_s() - t0 < run_s) {
        rt_looper_pump(c, 15);
        {
            /* Pointer table (Android keeps pointers ordered by index; ids are our finger numbers). A press must stay
             * down for a few frames -- the game samples input once per frame, so a press and release delivered back to
             * back (an instant click / key tap) would never be seen -- so a release waits until >= 80 ms after its press
             * was delivered (the queue waits behind it, keeping the order). */
            static int nptr = 0, pid[RT_MAX_PTR]; static float px[RT_MAX_PTR], py[RT_MAX_PTR];
            static double fdown_at[8], kdown_at[512]; static int64_t gesture_down_ms;
            static long long fdown_frame[8], kdown_frame[512]; extern long long rt_vk_frames_total(void);
            static int have_held = 0; static RtInputEv held; static int ntl = 0, nkl = 0;
            for (;;) {
                struct timespec ts_; clock_gettime(CLOCK_MONOTONIC, &ts_); int64_t now_ms = (int64_t)ts_.tv_sec * 1000 + ts_.tv_nsec / 1000000;
                RtInputEv e;
                if (have_held) { e = held; have_held = 0; }
                else if (!rt_input_next(&e, now_ms)) break;
                int is_release = (e.type == RT_IN_TOUCH && (e.action == 1 || e.action == 3)) || (e.type == RT_IN_KEY && e.action == 1) || (e.type == RT_IN_MOUSE && e.action == 12);
                double since = e.type == RT_IN_TOUCH ? now_s() - fdown_at[e.id & 7] : now_s() - kdown_at[e.id & 511];
                long long frames = rt_vk_frames_total() - (e.type == RT_IN_TOUCH ? fdown_frame[e.id & 7] : kdown_frame[e.id & 511]);
                /* the press must be seen by the game: >= 80 ms AND >= 2 presented frames since it was delivered (at low
                 * frame rates 80 ms is less than one frame), but never held for more than a second */
                if (is_release && since < 1.0 && (since < 0.08 || frames < 2)) { held = e; have_held = 1; break; }     /* deliver on a later pass */
                if (e.type == RT_IN_KEY) {
                    if (!keydn_fn || !keyup_fn) continue;
                    if (e.action == 0 && !e.repeat) { kdown_at[e.id & 511] = now_s(); kdown_frame[e.id & 511] = rt_vk_frames_total(); rt_key.down_ms = now_ms; }
                    rt_key.action = e.action; rt_key.code = e.id; rt_key.uni = e.uni; rt_key.meta = e.meta; rt_key.scan = e.scan;
                    rt_key.repeat = e.repeat; rt_key.ev_ms = now_ms;
                    c->x[0] = rt_jni_env; c->x[1] = g_activity; c->x[2] = handle; c->x[3] = key_ev; c->x[30] = 0;
                    rt_call(c, e.action == 0 ? keydn_fn : keyup_fn);
                    if (nkl < 40 && !e.repeat) { nkl++; fprintf(stderr, "[key] %s keycode %d -> handled %d\n", e.action == 0 ? "down" : "up", e.id, (int)(c->x[0] & 1)); }
                    continue;
                }
                if (e.type == RT_IN_MOUSE) {                             /* captured mouse: button / wheel as a mouse event */
                    /* off by default: the game does nothing with mouse events in a match, but each one switches its HUD
                     * to the touch layout (and the next controller input back). The buttons reach the game through the
                     * virtual controller. [input] mouse_events=1 sends them anyway (tests). */
                    static int mouse_ev = -1; if (mouse_ev < 0) { extern const char *rt_setting(const char *, const char *, const char *); mouse_ev = atoi(rt_setting("input", "mouse_events", "0")) != 0; }
                    if (!touch_fn || !kbm_ready || !mouse_ev) continue;
                    if (e.action == 11) { kdown_at[e.id & 511] = now_s(); kdown_frame[e.id & 511] = rt_vk_frames_total(); rt_mouse.down_ms = now_ms; }
                    rt_mouse.action = e.action; rt_mouse.abtn = e.action == 8 ? 0 : e.scan; rt_mouse.buttons = e.meta;
                    rt_mouse.vs = e.action == 8 ? (float)e.repeat : 0.0f; rt_mouse.hs = 0; rt_mouse.ev_ms = now_ms; rt_mouse.dev = kbm_mouse_dev; rt_mouse.active = 1;
                    c->x[0] = rt_jni_env; c->x[1] = g_activity; c->x[2] = handle; c->x[3] = motion_ev; c->x[30] = 0;
                    rt_call(c, touch_fn);
                    rt_mouse.active = 0; rt_mouse.vs = 0;
                    if (ntl < 40) { ntl++; fprintf(stderr, "[kbm] mouse %s %d (buttons %#x) -> handled %d\n", e.action == 11 ? "press" : e.action == 12 ? "release" : "wheel",
                        e.action == 8 ? e.repeat : e.scan, e.meta, (int)(c->x[0] & 1)); }
                    continue;
                }
                if (!touch_fn) continue;
                { extern void rt_vk_touch_scale(float *, float *); float sx, sy; rt_vk_touch_scale(&sx, &sy); e.x *= sx; e.y *= sy; }   /* window -> render pixels */
                int idx = -1; for (int i = 0; i < nptr; i++) if (pid[i] == e.id) idx = i;
                int act;
                if (e.action == 0) {                                     /* finger down */
                    if (idx >= 0 || nptr >= RT_MAX_PTR) continue;
                    idx = nptr; while (idx > 0 && pid[idx - 1] > e.id) { pid[idx] = pid[idx - 1]; px[idx] = px[idx - 1]; py[idx] = py[idx - 1]; idx--; }
                    pid[idx] = e.id; px[idx] = e.x; py[idx] = e.y; nptr++;
                    act = nptr == 1 ? 0 : 5;                             /* ACTION_DOWN / ACTION_POINTER_DOWN */
                    fdown_at[e.id & 7] = now_s(); fdown_frame[e.id & 7] = rt_vk_frames_total(); if (nptr == 1) gesture_down_ms = now_ms;
                } else if (e.action == 2) {                              /* move */
                    if (idx < 0) continue; px[idx] = e.x; py[idx] = e.y; act = 2; idx = 0;
                } else {                                                 /* up / cancel */
                    if (idx < 0) continue; px[idx] = e.x; py[idx] = e.y;
                    act = e.action == 3 ? 3 : nptr == 1 ? 1 : 6;         /* ACTION_CANCEL / ACTION_UP / ACTION_POINTER_UP */
                    if (act == 3) idx = 0;
                }
                rt_touch.action = act; rt_touch.idx = idx; rt_touch.nptr = nptr;
                for (int i = 0; i < nptr; i++) { rt_touch.ids[i] = pid[i]; rt_touch.xs[i] = px[i]; rt_touch.ys[i] = py[i]; }
                rt_touch.down_ms = gesture_down_ms; rt_touch.ev_ms = now_ms;
                c->x[0] = rt_jni_env; c->x[1] = g_activity; c->x[2] = handle; c->x[3] = motion_ev; c->x[30] = 0;
                rt_call(c, touch_fn);
                if (ntl < 40 && act != 2) { ntl++; static const char *const an[] = { "down", "up", "move", "cancel", "?", "pointer-down", "pointer-up" };
                    fprintf(stderr, "[touch] %s finger %d at %.0f,%.0f (%d down) -> handled %d\n", an[act], e.id, e.x, e.y, nptr, (int)(c->x[0] & 1)); }
                if (act == 3) nptr = 0;
                else if (act == 1 || act == 6) { for (int i = idx; i + 1 < nptr; i++) { pid[i] = pid[i + 1]; px[i] = px[i + 1]; py[i] = py[i + 1]; } nptr--; }
            }
        }
        {   /* Gamepad (XInput) -> the game's controller library (Paddleboat, class GameControllerManager): announce an
             * Android Xbox controller with onControllerConnected, then send its buttons as gamepad key events and sticks,
             * triggers and d-pad as joystick motion events through GameActivity, as an Android phone does.
             * [input] controller=0 turns this off. */
            static int pad_on = -1, slot = -1, nlog = 0; static double next_scan, bdown_at[16]; static long long bdown_frame[16];
            static uint16_t sent; static float sent_ax[RT_PAD_AXES]; static uint64_t f_conn, f_disc;
            extern long long rt_vk_frames_total(void); extern const char *rt_setting(const char *, const char *, const char *);
            extern uint64_t rt_jni_new_array(const char *, const void *, size_t, size_t);
            const int dev = 17;
            if (pad_on < 0) pad_on = atoi(rt_setting("input", "controller", "1"));
            if (pad_on && !f_conn && now_s() >= next_scan) {   /* the library registers its natives some seconds into the boot */
                f_conn = rt_find_native("?", "onControllerConnected"); f_disc = rt_find_native("?", "onControllerDisconnected");
                if (f_conn) fprintf(stderr, "[pad] controller library ready\n"); else next_scan = now_s() + 1.0; }
            static const struct { uint16_t xb; int key; } BM[] = { { 0x1000, 96 }, { 0x2000, 97 }, { 0x4000, 99 }, { 0x8000, 100 },     /* A B X Y */
                { 0x0100, 102 }, { 0x0200, 103 }, { 0x0040, 106 }, { 0x0080, 107 }, { 0x0010, 108 }, { 0x0020, 109 } };       /* L1 R1 L3 R3 START SELECT */
            if (pad_on && f_conn && touch_fn && keydn_fn && keyup_fn) {
                uint16_t b = 0; float ax[6] = { 0 }; int ok = 0;
                if (slot == 4 && now_s() >= next_scan) {                 /* a real controller showed up: it takes over */
                    next_scan = now_s() + 1.0; uint16_t b2; float a2[6];
                    static const int real[] = { 0, 1, 2, 3, 5 };
                    for (int k2 = 0; k2 < 5; k2++) if (rt_pad_read(real[k2], &b2, a2)) { slot = real[k2]; fprintf(stderr, "[pad] %s takes over from keyboard + mouse\n", slot == 5 ? "Switch Pro Controller" : "XInput controller"); break; }
                }
                uint16_t breal = 0;   /* the real controller's own buttons (View hold), without keyboard + mouse */
                uint16_t kb_b = 0;    /* the keyboard's own buttons */
                if (slot >= 0) {
                    ok = rt_pad_read(slot, &b, ax); breal = b;
                    if (ok && slot != 4) { extern void rt_pad_real_activity(void);   /* the real pad was used: prompts show its buttons again */
                        if (breal || fabsf(ax[0]) > 0.3f || fabsf(ax[1]) > 0.3f || fabsf(ax[2]) > 0.3f || fabsf(ax[3]) > 0.3f || ax[4] > 0.3f || ax[5] > 0.3f) rt_pad_real_activity(); }
                    /* keyboard + mouse and a real controller (the Ally's built-in one, a Switch Pro, ...) act as ONE controller:
                     * the game only ever sees the controller, so its HUD stays the controller HUD and neither input is lost */
                    kb_b = ok && slot == 4 ? b : 0;
                    if (ok && slot != 4) { uint16_t kb = 0; float ka[6] = { 0 };
                        if (rt_pad_read(4, &kb, ka)) { b |= kb; kb_b = kb; for (int a2 = 0; a2 < 6; a2++) if (fabsf(ka[a2]) > fabsf(ax[a2])) ax[a2] = ka[a2]; } }
#ifdef _WIN32
                    if (ok && slot != 4) {   /* [helmetcam] View + RB: helmet camera video on / off (RB does nothing else then) */
                        static int combo; extern void rt_hc_toggle(void); extern int rt_hc_have(void); extern int rt_setting_int(const char *, const char *, int); int both = (breal & 0x220) == 0x220;
                        if (both && !combo && rt_setting_int("record", "pad_shortcut", 1) && rt_hc_have()) { combo = 1; rt_hc_toggle(); }
                        if (combo) { if (!(breal & 0x200)) combo = 0; b &= ~0x200; } }
#endif
                    if (!ok) { fprintf(stderr, "[pad] controller %d disconnected\n", slot);
                        if (f_disc) { c->x[0] = rt_jni_env; c->x[1] = g_activity; c->x[2] = (uint64_t)dev; c->x[30] = 0; rt_call(c, f_disc); }
                        slot = -1; sent = 0; memset(sent_ax, 0, sizeof sent_ax); next_scan = now_s() + 1.0; }
                } else if (now_s() >= next_scan) {
                    next_scan = now_s() + 1.0;
                    static const int order[] = { 0, 1, 2, 3, 5, 4 };   /* XInput pads, Switch Pro (5), then keyboard + mouse (4) */
                    for (int k2 = 0; k2 < 6 && !ok; k2++) if (rt_pad_read(order[k2], &b, ax)) { ok = 1; slot = order[k2]; }
                    if (ok) {
                        /* Paddleboat's GameControllerDeviceInfo: { deviceId, vendorId, productId, axis bits 0-31, axis bits 32-63,
                         * controller number, flags } and min / max / flat / fuzz for 48 axes. Xbox Wireless Controller over
                         * Bluetooth as Android reports it: X Y Z RZ HAT_X HAT_Y LTRIGGER RTRIGGER GAS BRAKE. */
                        static const int axes_used[] = { 0, 1, 11, 14, 15, 16, 17, 18, 22, 23 };
                        int32_t info[7] = { dev, 0x045e, 0x0b13, 0, 0, 1, 0 }; float mn[48] = { 0 }, mx[48] = { 0 }, fl[48] = { 0 }, fz[48] = { 0 };
                        for (unsigned i = 0; i < sizeof axes_used / sizeof axes_used[0]; i++) { int a = axes_used[i]; info[3] |= 1 << a;
                            int trig = a == 17 || a == 18 || a == 22 || a == 23; mn[a] = trig ? 0.0f : -1.0f; mx[a] = 1.0f; fz[a] = 0.0f; fl[a] = 0.0f; }
                        c->x[0] = rt_jni_env; c->x[1] = g_activity;
                        c->x[2] = rt_jni_new_array("[I", info, 4, 7); c->x[3] = rt_jni_new_array("[F", mn, 4, 48); c->x[4] = rt_jni_new_array("[F", mx, 4, 48);
                        c->x[5] = rt_jni_new_array("[F", fl, 4, 48); c->x[6] = rt_jni_new_array("[F", fz, 4, 48); c->x[30] = 0;
                        rt_call(c, f_conn);
                        fprintf(stderr, "[pad] %s %d connected: announced to the game as an Android Xbox Wireless Controller (device %d)\n", slot == 4 ? "keyboard + mouse as controller, slot" : slot == 5 ? "Switch Pro Controller, slot" : "XInput controller", slot, dev); fflush(stderr);
                        sent = 0; memset(sent_ax, 0, sizeof sent_ax);
                    }
                }
                if (ok) {
                    struct timespec ts_; clock_gettime(CLOCK_MONOTONIC, &ts_); int64_t now_ms = (int64_t)ts_.tv_sec * 1000 + ts_.tv_nsec / 1000000;
                    /* menus: the controller drives a pointer (rt_pad_cursor); in a match it is the game's controller.
                     * Holding View (Back) for 0.6 s in a match switches the pointer on / off for in-match menus. */
                    extern int rt_in_frontend(void); extern void rt_pad_cursor(uint16_t, const float *, double);
                    static double last_t, view_since; static int forced, view_used, last_mode = -1;
                    double tnow = now_s(), dt = last_t ? tnow - last_t : 0; last_t = tnow;
                    int menu = rt_in_frontend();
                    if (breal & 0x20) { if (!view_since) { view_since = tnow; view_used = 0; } else if (!view_used && tnow - view_since > 0.6 && !menu && slot != 4) { forced = !forced; view_used = 1;
                                        fprintf(stderr, "[pad] pointer %s (View held)\n", forced ? "on" : "off"); } }
                    else view_since = 0;
                    if (menu) forced = 0;
                    extern int rt_pad_nav_match(void);
                    int cursor = menu || forced || rt_pad_nav_match();   /* (squad out: SPECTATE / MAIN MENU) */
                    if (cursor != last_mode) { extern void rt_pad_cursor_hide(void); if (!cursor) rt_pad_cursor_hide(); last_mode = cursor; fprintf(stderr, "[pad] %s\n", cursor ? "menu mode: controller moves the pointer (A tap, B back, right stick scroll)" : "match mode: controller goes to the game"); fflush(stderr); }
                    { extern volatile long rt_dpad_down_seq; static int down_prev; int down = !cursor && (b & 0x2);   /* [survival] shop key */
                      if (rt_pad_nav_match() && (kb_b & 0x2)) { down = 1; b &= ~0x2; }   /* [moremodes] the keyboard's B also closes the DMZ backpack (it is D-PAD DOWN for the game) */
                      if (down && !down_prev) __atomic_add_fetch(&rt_dpad_down_seq, 1, __ATOMIC_SEQ_CST); down_prev = down != 0; }
                    if (cursor) { if (slot != 4) rt_pad_cursor(b, ax, dt); b = 0; memset(ax, 0, sizeof ax); }   /* release whatever the game still holds */
                    /* buttons: a press stays down for >= 2 presented frames / 60 ms, so a quick tap is still seen */
                    for (unsigned i = 0; i < sizeof BM / sizeof BM[0]; i++) {
                        int want = (b & BM[i].xb) != 0, was = (sent & BM[i].xb) != 0;
                        if (want == was) continue;
                        if (!want && now_s() - bdown_at[i] < 1.0 && (now_s() - bdown_at[i] < 0.06 || rt_vk_frames_total() - bdown_frame[i] < 2)) continue;
                        if (want) { bdown_at[i] = now_s(); bdown_frame[i] = rt_vk_frames_total(); rt_key.down_ms = now_ms; sent |= BM[i].xb; } else sent &= (uint16_t)~BM[i].xb;
                        rt_key.action = want ? 0 : 1; rt_key.code = BM[i].key; rt_key.uni = 0; rt_key.meta = 0; rt_key.scan = 0; rt_key.repeat = 0; rt_key.ev_ms = now_ms;
                        rt_key.src = 0x401; rt_key.dev = dev;                                            /* SOURCE_GAMEPAD | SOURCE_KEYBOARD */
                        c->x[0] = rt_jni_env; c->x[1] = g_activity; c->x[2] = handle; c->x[3] = key_ev; c->x[30] = 0;
                        rt_call(c, want ? keydn_fn : keyup_fn);
                        if (nlog < 40) { nlog++; fprintf(stderr, "[pad] button %s keycode %d -> handled %d\n", want ? "down" : "up", BM[i].key, (int)(c->x[0] & 1)); }
                        rt_key.src = 0; rt_key.dev = 0;
                    }
                    /* sticks, triggers, d-pad (hat) -> one joystick motion event when anything changed */
                    float na[RT_PAD_AXES]; memset(na, 0, sizeof na);
                    na[0] = ax[0]; na[1] = ax[1]; na[11] = ax[2]; na[14] = ax[3];
                    na[17] = na[23] = ax[4]; na[18] = na[22] = ax[5];
                    na[15] = (b & 0x8) ? 1.0f : (b & 0x4) ? -1.0f : 0.0f; na[16] = (b & 0x2) ? 1.0f : (b & 0x1) ? -1.0f : 0.0f;
                    int changed = 0; for (int a = 0; a < RT_PAD_AXES; a++) if (fabsf(na[a] - sent_ax[a]) > 0.003f) changed = 1;
                    if (changed) {
                        memcpy(sent_ax, na, sizeof na); memcpy(rt_pad.axis, na, sizeof na); rt_pad.dev = dev; rt_pad.ev_ms = now_ms; rt_pad.active = 1;
                        c->x[0] = rt_jni_env; c->x[1] = g_activity; c->x[2] = handle; c->x[3] = motion_ev; c->x[30] = 0;
                        rt_call(c, touch_fn);
                        rt_pad.active = 0;
                        if (nlog < 40) { nlog++; fprintf(stderr, "[pad] axes L %.2f,%.2f R %.2f,%.2f T %.2f/%.2f hat %.0f,%.0f -> handled %d\n", na[0], na[1], na[11], na[14], na[17], na[18], na[15], na[16], (int)(c->x[0] & 1)); }
                    }
                }
            }
        }
        {   /* Keyboard + mouse: announce a physical keyboard (device 3, the device our key events report) and mouse
             * (device 19) to the controller library (Paddleboat onKeyboardConnected / onMouseConnected). In a match the
             * mouse is captured (shims_window.c) and its movement goes to the game as mouse motion events: an absolute
             * position that keeps adding the raw movement times [input] mouse_scale. Menus keep mouse = touch.
             * [input] keyboard_mouse=0 turns this off. */
            static int on = -1, nml = 0; static double next_k; static float scale = 1.0f;
            extern const char *rt_setting(const char *, const char *, const char *); extern int rt_in_frontend(void);
            if (on < 0) { on = atoi(rt_setting("input", "keyboard_mouse", "1")); scale = (float)atof(rt_setting("input", "mouse_scale", "1.0")); if (scale <= 0) scale = 1.0f; }
            if (on && !kbm_ready && touch_fn && now_s() >= next_k) {
                uint64_t f_kb = rt_find_native("?", "onKeyboardConnected"), f_ms = rt_find_native("?", "onMouseConnected");
                if (f_kb && f_ms) {
                    c->x[0] = rt_jni_env; c->x[1] = g_activity; c->x[2] = (uint64_t)kbm_kbd_dev; c->x[30] = 0; rt_call(c, f_kb);
                    c->x[0] = rt_jni_env; c->x[1] = g_activity; c->x[2] = (uint64_t)kbm_mouse_dev; c->x[30] = 0; rt_call(c, f_ms);
                    extern int rt_window_width(void), rt_window_height(void);
                    rt_mouse.x = rt_window_width() / 2.0f; rt_mouse.y = rt_window_height() / 2.0f; kbm_ready = 1;
                    fprintf(stderr, "[kbm] keyboard (device %d) and mouse (device %d) announced to the game\n", kbm_kbd_dev, kbm_mouse_dev); fflush(stderr);
                } else next_k = now_s() + 1.0;
            }
            if (kbm_ready) {
                rt_kbm_capture(!rt_in_frontend());
                float dx, dy; rt_mouse_deltas(&dx, &dy);
                static int mouse_ev = -1; if (mouse_ev < 0) mouse_ev = atoi(rt_setting("input", "mouse_events", "0")) != 0;
                if (mouse_ev && rt_kbm_captured() && (dx != 0 || dy != 0)) {
                    struct timespec ts_; clock_gettime(CLOCK_MONOTONIC, &ts_); int64_t now_ms = (int64_t)ts_.tv_sec * 1000 + ts_.tv_nsec / 1000000;
                    rt_mouse.x += dx * scale; rt_mouse.y += dy * scale;
                    rt_mouse.action = rt_mouse.buttons ? 2 : 7; rt_mouse.abtn = 0; rt_mouse.vs = rt_mouse.hs = 0;   /* ACTION_MOVE while a button is held, else HOVER_MOVE */
                    rt_mouse.ev_ms = now_ms; rt_mouse.dev = kbm_mouse_dev; rt_mouse.active = 1;
                    c->x[0] = rt_jni_env; c->x[1] = g_activity; c->x[2] = handle; c->x[3] = motion_ev; c->x[30] = 0;
                    rt_call(c, touch_fn);
                    rt_mouse.active = 0;
                    if (nml < 20) { nml++; fprintf(stderr, "[kbm] mouse move %+.0f,%+.0f -> %.0f,%.0f -> handled %d\n", dx, dy, rt_mouse.x, rt_mouse.y, (int)(c->x[0] & 1)); }
                }
            }
        }
        if (bootstrap && bs_step < (bs_close ? 3 : 2) && now_s() >= bs_next) {
            static const char *const posts[3] = { "sysReady", "passPreloginFence", "closeWebView" };
            uint64_t a[2] = { rt_jni_new_string(posts[bs_step]), 0 };
            call_native(c, "com/activision/game/JsBridge", "nativePost", 2, a, NULL);
            bs_step++;
            fprintf(stderr, "[boot] bootstrap posted %s\n", posts[bs_step-1]);
            bs_next = now_s() + (bs_step == 2 ? 3.0 : 0.5);   /* wait a little before closeWebView so prelogin settles */
        }
        /* The mod's bootstrap WebView (assets/bootstrap/index.html) also polls the CDNi 'tos' query interface
         * every ~2 s via jsBridge.query('tos', <field>, cb). That polling is how the page tracks the content
         * install; our port only posts sysReady/passPreloginFence, so replicate the polling too (it may be what
         * drives the CDNi install forward). WZM_TOS_POLL=0 disables. */
        static double tos_next = 0; if (tos_next == 0) tos_next = t0 + 1.4;
        int tos_on = !(getenv("WZM_TOS_POLL") && !strcmp(getenv("WZM_TOS_POLL"), "0"));
        if (bootstrap && tos_on && bs_step >= 2 && now_s() >= tos_next) {
            static const char *const qf[] = { "isPreloginFencePassed", "isCDNIFinished", "CDNIStateEnum",
                "CDNIStateString", "GetTotalSizeToDownload", "GetDownloadedSizeInBytes" };
            for (unsigned i = 0; i < sizeof(qf)/sizeof(qf[0]); i++) {
                uint64_t a[3] = { rt_jni_new_string("tos"), rt_jni_new_string(qf[i]), rt_jni_new_string("labcb") };
                call_native(c, "com/activision/game/JsBridge", "nativeQuery", 3, a, NULL);
            }
            tos_next = now_s() + 2.0;
        }
        if (now_s() >= next) {
            { char mem[200]; rt_mem_line(mem, sizeof mem);
              extern void rt_vk_frame_stats(int, double *, double *, double *, long long *); double fps, avg, mx; long long tot;
              rt_vk_frame_stats(1, &fps, &avg, &mx, &tot);
              int ncores; double cpu = rt_cpu_percent(1, &ncores);
              fprintf(stderr, "[boot] still running after %.0f s | %.1f fps (frame %.1f ms avg, %.0f ms worst, %lld frames) | CPU %.0f%% of %d00%%%s\n",
                      now_s() - t0, fps, avg, mx, tot, cpu, ncores, mem); }
            { extern long long rt_vk_frames_total(void); extern void rt_freeze_check(long long, double); rt_freeze_check(rt_vk_frames_total(), now_s() - t0); }
            { extern void rt_net_report(void); rt_net_report(); }
            { extern void rt_wmap_report(const char *, int); extern int rt_setting_int(const char *, const char *, int); static int wm = -1; if (wm < 0) wm = rt_setting_int("debug", "client_dump", 0) != 0; if (wm) rt_wmap_report("every 10 s", 0); }   /* [debug] client_dump=1 */
            if ((int)(now_s() - t0 + 0.5) % 30 == 0) { extern void rt_io_report(void); rt_io_report(); extern void rt_sleep_report(void); rt_sleep_report(); extern void rt_vk_report(void); rt_vk_report();
                extern void rt_pcache_report(char *, size_t); char pc[700]; rt_pcache_report(pc, sizeof pc); fprintf(stderr, "[pcache] %s\n", pc); }
            if ((int)(now_s() - t0 + 0.5) % 60 == 0) { extern void rt_bg_minute(void); rt_bg_minute(); }   /* cache save + PGO flush on their own thread: this loop delivers input
            /* thread dump + 1 s sampling profile (blocks this loop, i.e. input and the looper, for a second): WZM_PROFILE=1 */
            static int prof = -1; if (prof < 0) { const char *e = getenv("WZM_PROFILE"); prof = WZM_DEV && e && *e && strcmp(e, "0"); }
            if (prof && (int)(now_s() - t0 + 0.5) % 30 == 10) { extern void rt_bg_profile(void); rt_bg_profile(); }   /* at 10 s, 40 s, 70 s, ... (own thread: it used to stop input for ~1 s) */
            next += 10;
        }
    }
    fprintf(stderr, "[boot] time limit reached\n");
    { extern void rt_pgo_flush(const char *); rt_pgo_flush("time limit"); }
    rt_dump_threads();
    fflush(NULL);
    _Exit(0);
}

#ifndef _WIN32   /* Linux: the Win32 names the code below uses */
#include "linux_compat.h"
#include <pthread.h>
typedef int32_t LONG;
typedef pthread_mutex_t CRITICAL_SECTION;
#define InitializeCriticalSection(c) pthread_mutex_init((c), NULL)
#define EnterCriticalSection(c) pthread_mutex_lock(c)
#define LeaveCriticalSection(c) pthread_mutex_unlock(c)
#define DeleteFileA(p) unlink(p)
#endif
/* Remote quit: a file named wzm_quit.flag next to wzm.exe ends the process within half a second (own thread, so it
 * also works while the game is hung). Used by tooling that cannot reach the window. The flag is removed first. */
/* Dvar registry dump: a file wzm_dvardump.flag (its first line = a tag, e.g. "vq0") makes the game write every dvar to
 * dvars_<tag>.txt: "<hash> <type> <flags> <0x80 raw bytes of the struct>". The registry is the hash table Dvar_FindVar
 * (0x1437964) walks: 0x36fc buckets at img+0x626ccd8, nodes chained at +8, name hash at +0, type byte at +0x15, current
 * value at +0x28. For finding what the graphics presets change (diff two dumps). */
static void dvar_dump(void) {
    extern uint64_t rt_img_base;
    char tag[64] = "dump"; FILE *t = fopen("wzm_dvardump.flag", "rb");
    if (t) { if (fgets(tag, sizeof tag, t)) { char *e = tag + strlen(tag); while (e > tag && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ')) *--e = 0; } fclose(t); }
    DeleteFileA("wzm_dvardump.flag");
    for (char *q = tag; *q; q++) if (!((*q >= 'a' && *q <= 'z') || (*q >= 'A' && *q <= 'Z') || (*q >= '0' && *q <= '9') || *q == '_' || *q == '-')) *q = '_';
    if (!tag[0]) strcpy(tag, "dump");
    char name[100]; snprintf(name, sizeof name, "dvars_%s.txt", tag);
    FILE *f = fopen(name, "wb"); if (!f) return;
    const uint64_t *buckets = (const uint64_t *)(uintptr_t)(rt_img_base + 0x626ccd8);
    int n = 0;
    for (int b = 0; b < 0x36fc; b++) {
        uint64_t p = buckets[b]; int guard = 0;
        while (p && guard++ < 1000) {
            if (IsBadReadPtr((void *)(uintptr_t)p, 0x80)) break;
            const uint8_t *d = (const uint8_t *)(uintptr_t)p;
            fprintf(f, "%016llx %u %08x ", (unsigned long long)*(const uint64_t *)d, d[0x15], *(const uint32_t *)(d + 0x10));
            for (int i = 0; i < 0x80; i++) fprintf(f, "%02x", d[i]);
            /* readable extras: enum value names (type 9: count +0x18, name array +0x20), string values (type 10: +0x28) */
            if (d[0x15] == 9) {
                uint32_t cnt = *(const uint32_t *)(d + 0x18); uint64_t names = *(const uint64_t *)(d + 0x20);
                if (cnt && cnt <= 64 && names && !IsBadReadPtr((void *)(uintptr_t)names, cnt * 8)) {
                    fputs(" enum=", f);
                    for (uint32_t k = 0; k < cnt; k++) {
                        uint64_t sp = ((const uint64_t *)(uintptr_t)names)[k];
                        if (!sp || IsBadReadPtr((void *)(uintptr_t)sp, 1)) { fputs(k ? ",?" : "?", f); continue; }
                        char nb[48]; int m = 0; const char *q = (const char *)(uintptr_t)sp;
                        while (m < 47 && !IsBadReadPtr((void *)(q + m), 1) && q[m] >= 0x20 && q[m] < 0x7f && q[m] != ',') { nb[m] = q[m]; m++; }
                        nb[m] = 0; fprintf(f, "%s%s", k ? "," : "", nb);
                    }
                }
            } else if (d[0x15] == 10) {
                uint64_t sp = *(const uint64_t *)(d + 0x28);
                if (sp && !IsBadReadPtr((void *)(uintptr_t)sp, 1)) {
                    char nb[128]; int m = 0; const char *q = (const char *)(uintptr_t)sp;
                    while (m < 127 && !IsBadReadPtr((void *)(q + m), 1) && q[m] >= 0x20 && q[m] < 0x7f) { nb[m] = q[m]; m++; }
                    nb[m] = 0; fprintf(f, " str=\"%s\"", nb);
                }
            }
            fputc('\n', f); n++;
            p = *(const uint64_t *)(d + 8);
        }
    }
    fclose(f);
    fprintf(stderr, "[dvar] %d dvars written to %s\n", n, name); fflush(stderr);
}
/* Direct dvar writes in the registry (hash table at img+0x626ccd8, 0x36fc buckets, 0x58-byte nodes: +0 hash, +8 next,
 * +0x15 type, +0x28 current value, +0x38 latched value). Plain value types only: 0 bool, 1 float, 5 int, 9 enum.
 * The latched copy is written too when no change was pending, so values read at a restart agree. */
static uint8_t *dvar_node(uint64_t h) {
    extern uint64_t rt_img_base;
    if (!rt_img_base) return NULL;   /* quit_watch starts before the game image is mapped: a slow start (cold disk) crashed here */
    const uint64_t *buckets = (const uint64_t *)(uintptr_t)(rt_img_base + 0x626ccd8);
    for (int b = 0; b < 0x36fc; b++) {
        uint64_t p = buckets[b]; int guard = 0;
        while (p && guard++ < 1000) {
            if (IsBadReadPtr((void *)(uintptr_t)p, 0x58)) break;
            if (*(const uint64_t *)(uintptr_t)p == h) return (uint8_t *)(uintptr_t)p;
            p = *(const uint64_t *)(uintptr_t)(p + 8);
        }
    }
    return NULL;
}
/* returns 1 written, 0 already that value, -1 not registered (yet), -2 type not supported; msg gets "old -> new" */
static int dvar_write(uint8_t *d, const char *val, char *msg, size_t mn) {
    if (!d) { snprintf(msg, mn, "not registered"); return -1; }
    int ty = d[0x15]; char old[48] = "", now[48] = "";
    volatile uint32_t *cur = (volatile uint32_t *)(d + 0x28), *lat = (volatile uint32_t *)(d + 0x38);
    uint32_t before = *cur, nv;
    if (ty == 1) { float f = (float)atof(val), of; memcpy(&of, &before, 4); memcpy(&nv, &f, 4); snprintf(old, sizeof old, "%g", of); snprintf(now, sizeof now, "%g", f); }
    else if (ty == 0) { nv = atoi(val) ? 1 : 0; before &= 0xff; snprintf(old, sizeof old, "%u", before); snprintf(now, sizeof now, "%u", nv); }
    else if (ty == 5 || ty == 6 || ty == 9) {   /* 6: unsigned int, range at +0x18 / +0x1c */
        nv = (uint32_t)atoi(val);
        if (ty == 6) { uint32_t lo = *(const uint32_t *)(d + 0x18), hi = *(const uint32_t *)(d + 0x1c); if (nv < lo || nv > hi) { snprintf(msg, mn, "uint %u out of range (%u..%u)", nv, lo, hi); return -2; } }
        else if (ty == 9) { uint32_t cnt = *(const uint32_t *)(d + 0x18); if (nv >= cnt) { snprintf(msg, mn, "enum value %u out of range (0..%u)", nv, cnt ? cnt - 1 : 0); return -2; } }
        else { int32_t lo = *(const int32_t *)(d + 0x18), hi = *(const int32_t *)(d + 0x1c); if ((int32_t)nv < lo || (int32_t)nv > hi) { snprintf(msg, mn, "int %d out of range (%d..%d)", (int)nv, lo, hi); return -2; } }
        snprintf(old, sizeof old, "%d", (int)before); snprintf(now, sizeof now, "%d", (int)nv);
    }
    else { snprintf(msg, mn, "type %d not supported", ty); return -2; }
    if (before == nv) { snprintf(msg, mn, "type %d: already %s", ty, now); return 0; }
    if (ty == 0) { volatile uint8_t *c8 = (volatile uint8_t *)(d + 0x28), *l8 = (volatile uint8_t *)(d + 0x38); if (*l8 == *c8) *l8 = (uint8_t)nv; *c8 = (uint8_t)nv; }
    else { if (*lat == *cur) *lat = nv; *cur = nv; }
    snprintf(msg, mn, "type %d: %s -> %s", ty, old, now);
    return 1;
}
#if WZM_OLDMAPS
/* [oldmap] Umbra portal culling (r_umbra, enum, hash a4a924fe160f08c6) off while a converted older-version map is the
 * current map: their Umbra tomes come unchanged from 2.11.3 and cull wrongly in 3.10 (Luxury: from some spots and
 * view directions whole rooms / the map vanish, see-through). The GPU occlusion culling still runs. lab_offline.c sets
 * rt_oldmap_live at the map preload; the previous value comes back when a stock map is loaded. WZM_OLDMAP_UMBRA=1 keeps it. */
volatile int rt_oldmap_live;
static void oldmap_umbra(void) {
    static int forced, keep = -1; static char saved[16];
    if (keep < 0) { const char *e = getenv("WZM_OLDMAP_UMBRA"); keep = e && !strcmp(e, "1"); }
    if (keep) return;
    uint8_t *d = dvar_node(0xa4a924fe160f08c6ull); if (!d) return;
    char msg[128];
    if (rt_oldmap_live) {
        uint32_t cur = *(volatile uint32_t *)(d + 0x28);
        if (!forced) { snprintf(saved, sizeof saved, "%u", cur); forced = 1; }
        if (cur != 0 && dvar_write(d, "0", msg, sizeof msg) > 0) { fprintf(stderr, "[oldmap] Umbra portal culling off for the converted map (r_umbra %s)\n", msg); fflush(stderr); }
    } else if (forced) {
        forced = 0;
        if (dvar_write(d, saved, msg, sizeof msg) > 0) { fprintf(stderr, "[oldmap] Umbra portal culling restored (r_umbra %s)\n", msg); fflush(stderr); }
    }
}
#endif /* WZM_OLDMAPS */
/* development: wzm_dvarset.flag holds lines "<16-hex-digit hash> <value>"; results go to dvarset_out.txt */
static void dvar_set_file(void) {
    FILE *t = fopen("wzm_dvarset.flag", "rb"); if (!t) return;
    char line[256], out[8192]; size_t o = 0; out[0] = 0;
    while (fgets(line, sizeof line, t)) {
        unsigned long long h = 0; char val[64] = "", msg[128];
        if (sscanf(line, "%llx %63s", &h, val) != 2) continue;
        dvar_write(dvar_node(h), val, msg, sizeof msg);
        o += snprintf(out + o, sizeof out - o, "%016llx %s\n", h, msg); if (o >= sizeof out) o = sizeof out - 1;
    }
    fclose(t); DeleteFileA("wzm_dvarset.flag");
    FILE *f = fopen("dvarset_out.txt", "wb"); if (f) { fputs(out, f); fclose(f); }
    fprintf(stderr, "[dvar] dvarset: %s", out[0] ? out : "nothing\n"); fflush(stderr);
}
/* [dvars] in wzm_settings.ini: "<16-hex-digit hash>=<value>" lines (written by the launcher's engine-settings page).
 * Kept applied: checked every 0.5 s, because a match load or a preset change in the game's menu sets them again. */
static void dvar_overrides_locked(void);
static CRITICAL_SECTION dvar_ov_cs; static volatile LONG dvar_ov_init;
static void dvar_overrides(void) {
    if (InterlockedCompareExchange(&dvar_ov_init, 1, 0) == 0) { InitializeCriticalSection(&dvar_ov_cs); dvar_ov_init = 2; }
    while (dvar_ov_init != 2) Sleep(0);
    EnterCriticalSection(&dvar_ov_cs); dvar_overrides_locked(); LeaveCriticalSection(&dvar_ov_cs);
}
/* Called by engine hooks that are about to read settings the [dvars] overrides should already cover (rt.c: the shader
 * variant choice at boot), so the result does not depend on the 0.5 s timer. */
void rt_dvar_overrides_now(void) { dvar_overrides(); }
static void dvar_overrides_locked(void) {
    extern int rt_settings_entry(const char *, int, char *, size_t, char *, size_t); extern int rt_settings_gen(void);
    enum { MAXO = 64 };
    static struct { uint64_t h; char val[48]; uint8_t *node; int writes, bad; } ov[MAXO];
    static int nov, gen = -1;
    int g = rt_settings_gen();
    if (g != gen) {
        gen = g; nov = 0;
        char key[64], val[128];
        for (int i = 0; nov < MAXO && rt_settings_entry("dvars", i, key, sizeof key, val, sizeof val); i++) {
            char *end = NULL; unsigned long long h = strtoull(key, &end, 16);
            if (!h || !end || *end) continue;
            ov[nov].h = h; snprintf(ov[nov].val, sizeof ov[nov].val, "%s", val); ov[nov].node = NULL; ov[nov].writes = 0; ov[nov].bad = 0; nov++;
        }
        { const char *e = getenv("WZM_DVSET");   /* test: "hash=value,hash=value" on top of [dvars] */
          while (e && *e && nov < MAXO) { char kv[96]; size_t l = strcspn(e, ","); if (l >= sizeof kv) l = sizeof kv - 1; memcpy(kv, e, l); kv[l] = 0; e += l + (e[l] == ',');
            char *q = strchr(kv, '='); if (!q) continue; *q = 0; char *end = NULL; unsigned long long h = strtoull(kv, &end, 16); if (!h || !end || *end) continue;
            ov[nov].h = h; snprintf(ov[nov].val, sizeof ov[nov].val, "%s", q + 1); ov[nov].node = NULL; ov[nov].writes = 0; ov[nov].bad = 0; nov++; } }
        if (nov) { fprintf(stderr, "[dvar] %d engine setting override(s) in [dvars]\n", nov); fflush(stderr); }
    }
    for (int i = 0; i < nov; i++) {
        if (ov[i].bad) continue;
        if (!ov[i].node) ov[i].node = dvar_node(ov[i].h);
        if (!ov[i].node) continue;   /* not registered yet */
        char msg[128]; int r = dvar_write(ov[i].node, ov[i].val, msg, sizeof msg);
        if (r == -2) { ov[i].bad = 1; fprintf(stderr, "[dvar] override %016llx=%s ignored: %s\n", (unsigned long long)ov[i].h, ov[i].val, msg); fflush(stderr); }
        else if (r == 1 && ov[i].writes++ < 20) { fprintf(stderr, "[dvar] override %016llx applied (%s)\n", (unsigned long long)ov[i].h, msg); fflush(stderr); }
    }
}
volatile long rt_dpad_down_seq;   /* [survival] rising edges of D-PAD DOWN (controller or keyboard B) in a match; shims_window.c reports it to the Lua */
#if WZM_DEV && defined(_WIN32)
#include <tlhelp32.h>
/* development: wzm_watch.flag "<hex image offset or absolute address> <seconds>" - a hardware write breakpoint (DR1,
 * 4 bytes) on every thread; each distinct writer (host pc -> translated guest function) and its guest call stack go
 * to watch_out.txt. For finding the code that writes a game variable (the view angles for mouse aim). */
static volatile uint64_t w_addr; static volatile LONG w_n; static uint64_t w_pcs[48]; static volatile LONG w_npc;
static FILE *w_out;
static LONG WINAPI watch_veh(EXCEPTION_POINTERS *ep) {
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP || !(ep->ContextRecord->Dr6 & 2)) return EXCEPTION_CONTINUE_SEARCH;
    ep->ContextRecord->Dr6 &= ~(DWORD64)2;
    uint64_t pc = ep->ContextRecord->Rip; InterlockedIncrement(&w_n);
    LONG k = w_npc; for (LONG i = 0; i < k; i++) if (w_pcs[i] == pc) return EXCEPTION_CONTINUE_EXECUTION;
    if (k >= 48) return EXCEPTION_CONTINUE_EXECUTION;
    w_pcs[k] = pc; InterlockedIncrement(&w_npc);
    extern const char *rt_locate_pub(uint64_t);
    if (w_out) { float v = *(volatile float *)(uintptr_t)w_addr;
        fprintf(w_out, "writer #%ld: host %#llx = %s, value now %g\n", k, (unsigned long long)pc, rt_locate_pub(pc), v);
        void *fr[40]; USHORT nf = RtlCaptureStackBackTrace(0, 40, fr, NULL);
        for (USHORT i = 0; i < nf; i++) { const char *g = rt_locate_pub((uint64_t)(uintptr_t)fr[i]); fprintf(w_out, "    [%d] %s\n", i, g); }
        fflush(w_out); }
    return EXCEPTION_CONTINUE_EXECUTION;
}
static int w_rw;
static void watch_set_all(uint64_t addr) {
    DWORD me = GetCurrentThreadId(), pid = GetCurrentProcessId();
    HANDLE sn = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0); THREADENTRY32 te; te.dwSize = sizeof te; int n = 0;
    if (sn == INVALID_HANDLE_VALUE) return;
    for (BOOL ok = Thread32First(sn, &te); ok; ok = Thread32Next(sn, &te)) {
        if (te.th32OwnerProcessID != pid || te.th32ThreadID == me) continue;
        HANDLE t = OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID); if (!t) continue;
        if (SuspendThread(t) != (DWORD)-1) {
            CONTEXT c; memset(&c, 0, sizeof c); c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
            if (GetThreadContext(t, &c)) {
                c.Dr1 = addr; c.Dr7 &= ~((DWORD64)0xf << 20) & ~((DWORD64)1 << 2);
                if (addr) c.Dr7 |= ((DWORD64)1 << 2) | ((DWORD64)(w_rw ? 3 : 1) << 20) | ((DWORD64)3 << 22);   /* L1, RW1 = write (or read/write), LEN1 = 4 bytes */
                c.ContextFlags = CONTEXT_DEBUG_REGISTERS; if (SetThreadContext(t, &c)) n++;
            }
            ResumeThread(t);
        }
        CloseHandle(t);
    }
    CloseHandle(sn);
    if (w_out) { fprintf(w_out, "%s on %d threads\n", addr ? "armed" : "cleared", n); fflush(w_out); }
}
static void watch_file(void) {
    FILE *t = fopen("wzm_watch.flag", "rb"); unsigned long long a = 0; int secs = 5; char mode[8] = "w"; int absolute = 0;
    if (t) { int ch = fgetc(t); if (ch == '@') absolute = 1; else ungetc(ch, t);   /* "@<hex>" = absolute address (heap) */
             if (fscanf(t, "%llx %d %7s", &a, &secs, mode) < 1) a = 0; fclose(t); }
    w_rw = mode[0] == 'r';
    DeleteFileA("wzm_watch.flag");
    if (!a) return;
    if (!absolute && a < rt_img_base) a += rt_img_base;
    static int veh; if (!veh) { veh = 1; AddVectoredExceptionHandler(1, watch_veh); }
    w_out = fopen("watch_out.txt", "ab"); if (!w_out) return;
    fprintf(w_out, "== watch %#llx (image +%#llx) for %d s\n", a, (unsigned long long)(a - rt_img_base), secs);
    w_npc = 0; w_n = 0; w_addr = a;
    watch_set_all(a); Sleep((DWORD)secs * 1000); watch_set_all(0);
    fprintf(w_out, "== %ld writes, %ld distinct writers\n", (long)w_n, (long)w_npc); fclose(w_out); w_out = NULL;
}
#endif
#if WZM_DEV && defined(_WIN32)
/* development: wzm_calib.flag - measure the game's right stick -> turn rate (needs [debug] fake_pad=1, in a match):
 * for each stick value the view is turned for 0.3 s and the rate of the rendered view angles is sampled every 1 ms.
 * Line "aim" in the flag: the left trigger is held (aiming). Output calib_out.txt. */
static void calib_file(void) {
    extern volatile int rt_calib_on; extern volatile float rt_calib_ax[2];
    char l[64] = ""; FILE *t = fopen("wzm_calib.flag", "rb"); if (t) { if (!fgets(l, sizeof l, t)) l[0] = 0; fclose(t); } DeleteFileA("wzm_calib.flag");
    FILE *o = fopen("calib_out.txt", "ab"); if (!o) return;
    volatile float *yaw = (volatile float *)(uintptr_t)(rt_img_base + 0xb820820), *pit = (volatile float *)(uintptr_t)(rt_img_base + 0xb82081c);
    fprintf(o, "== calibration %s\n", l);
    for (int axis = 0; axis < 2; axis++) {
        fprintf(o, "%s:", axis ? "pitch" : "yaw");
        for (int i = 1; i <= 20; i++) {
            float st = i / 20.0f, total = 0; int dir = (i & 1) ? 1 : -1;
            rt_calib_ax[0] = axis ? 0 : st * dir; rt_calib_ax[1] = axis ? st * dir : 0; rt_calib_on = 1;
            Sleep(axis ? 60 : 120);
            LARGE_INTEGER f, a, b; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
            float prev = axis ? *pit : *yaw;
            for (int k = 0; k < (axis ? 120 : 250); k++) { Sleep(1); float v = axis ? *pit : *yaw; float d = v - prev; while (d > 180) d -= 360; while (d < -180) d += 360; total += d; prev = v;
                if (axis && fabsf(v) > 84.0f) break; }
            QueryPerformanceCounter(&b); double sec = (double)(b.QuadPart - a.QuadPart) / f.QuadPart;
            rt_calib_on = 1; rt_calib_ax[0] = rt_calib_ax[1] = 0; Sleep(80);
            fprintf(o, " %.0f", fabs(total / sec)); fflush(o);
            if (axis) { rt_calib_ax[1] = -st * dir; Sleep(60 + 120); rt_calib_ax[1] = 0; Sleep(60); }   /* back towards level */
        }
        fprintf(o, "\n");
    }
    rt_calib_on = 0; fclose(o);
}
#endif
/* [plates] Offline defaults for script dvars that only the online playlists set (2026-12-10). BR armor: the armor script
 * (scripts/cp_mp/armor.gsc) reads the plate count of the vest, script dvar 734001c752ad4a12, in several places with
 * DIFFERENT defaults: 3 for the respawn and the HUD (3 armor segments), 2 for the landing armor and the plate-insert limit.
 * Offline nobody registers it, so you land with 2 of 3 plates and can only insert plates up to 2. Registering it with 3
 * makes every read agree. The node is a copy of a script int dvar node (de39bef0e704c70b as the match scripts register it)
 * with the hash and values changed, linked at the head of its Dvar_FindVar bucket (0x36fc buckets at img+0x626ccd8, chain
 * at +8, values at +0x28 current / +0x38 latched / +0x48 reset). A playlist/script that registers it later finds this node.
 * [game] br_vest_plates (default 3; 0 = leave the dvar alone).
 * [noapache] 2026-12-12 (bug #0045 / #0056, DEV ERROR 1244 "veh_apache_plunder_mp"): the Plunder extraction sites
 * (helipads you use to call in an extraction helicopter; the player saw a "blue box") call in the Plunder Apache, a vehicle
 * no WZM map loads -> DEV ERROR 1244 ends the match. br_plunder.gsc (6aff3948cf4cca03) isplunderextractionenabled() also
 * needs script dvar 98ad200418c78f99 != 0 (default 1; read nowhere else). Registered offline with 0: the sites are hidden
 * and removed at match start; cash, buy stations and buybacks stay (they need br_plunder_enabled, d541be8ce632eac6).
 * [game] br_plunder_extract (default 0 = sites off; 1 = leave the dvar alone). */
static uint8_t *dvar_bucket_find(uint64_t h) {   /* Dvar_FindVar's own walk: only the hash's bucket */
    extern uint64_t rt_img_base; if (!rt_img_base) return NULL;   /* as in dvar_node */
    uint64_t p = ((const volatile uint64_t *)(uintptr_t)(rt_img_base + 0x626ccd8))[h % 0x36fc];
    for (int g = 0; p && g < 256; g++) {
        if (IsBadReadPtr((void *)(uintptr_t)p, 0x58)) return NULL;
        if (*(const volatile uint64_t *)(uintptr_t)p == h) return (uint8_t *)(uintptr_t)p;
        p = *(const volatile uint64_t *)(uintptr_t)(p + 8);
    }
    return NULL;
}
/* [debug] WZM_DVAR_DUMP=1: every dvar's current value once per match (40 s in, lab_offline.c br_debug), to
 * wzm_dvars_<n>.txt next to the log: "hash type value" (value as int / float, and the text for string types) */
void rt_dvar_dump(void) {
    extern uint64_t rt_img_base;
    static int n; char fn[64]; snprintf(fn, sizeof fn, "wzm_dvars_%d.txt", ++n);
    FILE *f = fopen(fn, "w"); if (!f) return;
    int cnt = 0;
    for (int b = 0; b < 0x36fc; b++) {
        uint64_t p = ((const volatile uint64_t *)(uintptr_t)(rt_img_base + 0x626ccd8))[b];
        for (int g = 0; p && g < 256; g++) {
            if (IsBadReadPtr((void *)(uintptr_t)p, 0x58)) break;
            const uint8_t *d = (const uint8_t *)(uintptr_t)p;
            uint64_t v = *(const volatile uint64_t *)(d + 0x28); uint32_t lo = (uint32_t)v; float fv; memcpy(&fv, &lo, 4);
            fprintf(f, "%016llx %u %lld %g", (unsigned long long)*(const uint64_t *)d, d[0x15], (long long)(int32_t)lo, fv);
            if ((d[0x15] == 7 || d[0x15] == 10) && v && !IsBadReadPtr((void *)(uintptr_t)v, 1)) { const char *q = (const char *)(uintptr_t)v; char t[80]; int k = 0;
                for (; k < 79 && !IsBadReadPtr(q + k, 1) && q[k] && (unsigned char)q[k] >= 32 && (unsigned char)q[k] < 127; k++) t[k] = q[k]; t[k] = 0; fprintf(f, " \"%s\"", t); }
            else { float vv[4]; memcpy(vv, d + 0x28, 16); fprintf(f, " [%g %g %g %g]", vv[0], vv[1], vv[2], vv[3]); }
            fputc('\n', f); cnt++;
            p = *(const volatile uint64_t *)(d + 8);
        }
    }
    fclose(f); fprintf(stderr, "[debug] dvar dump: %d dvars in %s\n", cnt, fn); fflush(stderr);
}
#include "omni.inc"   /* [omni] omnimovement, match rule [rules] movement */
#include "tpp.inc"   /* [tpp] third person, match rule [rules] third_person */
#include "helmet_cam.inc"   /* [helmetcam] helmet camera + video recording, F9 */
#include "omni_clips.inc"   /* [omni] 4.0.0 movement clips for the rule */
static void script_dvar_defaults(void) {
    extern uint64_t rt_img_base;
    enum { ND = 2, NODE = 0x58 };
    static const uint64_t hs[ND] = { 0x734001c752ad4a12ull, 0x98ad200418c78f99ull };
    static const char *const what[ND] = { "[plates] script dvar %016llx (vest plates) registered offline = %d\n",
                                          "[noapache] script dvar %016llx (Plunder extraction sites, the Apache) registered offline = %d: sites off\n" };
    static int val[ND] = { -1, -1 }, on[ND], done[ND];
    static uint8_t node[ND][NODE] __attribute__((aligned(16)));
    static int cfg = 0;
    if (!cfg) {
        extern const char *rt_setting(const char *, const char *, const char *);
        const char *e = getenv("WZM_BR_VEST_PLATES"); const char *v = e ? e : rt_setting("game", "br_vest_plates", "3");
        val[0] = v ? atoi(v) : 3; if (val[0] < 0 || val[0] > 10) val[0] = 3; on[0] = val[0] > 0;
        e = getenv("WZM_BR_PLUNDER_EXTRACT"); v = e ? e : rt_setting("game", "br_plunder_extract", "0");
        val[1] = 0; on[1] = !(v && atoi(v) != 0);   /* [noapache] */
        cfg = 1;
    }
    if (!rt_img_base) return;
    for (int i = 0; i < ND; i++) {
        if (done[i] || !on[i]) continue;
        if (dvar_bucket_find(hs[i])) { done[i] = 1; fprintf(stderr, "[%s] script dvar %016llx is already registered: left alone\n", i ? "noapache" : "plates", (unsigned long long)hs[i]); fflush(stderr); continue; }
        /* registered before the first match so the first spawn already reads it: once the engine's own dvars exist
         * (r_umbra), from a fixed copy of a script int dvar node (de39bef0e704c70b as the 3.10 match scripts register it) */
        static const uint8_t tpl[NODE] = {
            0x0b,0xc7,0x04,0xe7,0xf0,0xbe,0x39,0xde, 0,0,0,0,0,0,0,0, 0x00,0x01,0x08,0x00, 0x02,0x05,0x00,0x00,
            0x00,0x00,0x00,0x80, 0xff,0xff,0xff,0x7f, 0xda,0xbb,0x01,0x00,0x00,0x00,0x00,0x00,
            0x02,0,0,0,0,0,0,0, 0x00,0x01,0x08,0x00,0,0,0,0, 0x02,0,0,0,0,0,0,0, 0x00,0x01,0x08,0x00,0,0,0,0,
            0x02,0,0,0,0,0,0,0, 0x00,0x01,0x08,0x00,0,0,0,0 };
        if (!dvar_bucket_find(0xa4a924fe160f08c6ull)) return;   /* dvar registry not filled yet */
        uint8_t *n = node[i];
        memcpy(n, tpl, NODE);
        *(uint64_t *)n = hs[i]; *(uint64_t *)(n + 8) = 0;
        *(int32_t *)(n + 0x28) = val[i]; *(int32_t *)(n + 0x38) = val[i]; *(int32_t *)(n + 0x48) = val[i];
        volatile uint64_t *bucket = (volatile uint64_t *)(uintptr_t)(rt_img_base + 0x626ccd8) + (hs[i] % 0x36fc);
        *(volatile uint64_t *)(n + 8) = *bucket;
        __sync_synchronize();
        *bucket = (uint64_t)(uintptr_t)n;
        done[i] = 1;
        fprintf(stderr, what[i], (unsigned long long)hs[i], val[i]); fflush(stderr);
    }
}
/* links a script dvar node (0x58 bytes, static) into the engine's table, as in script_dvar_defaults / _strings: sv = NULL
 * int dvar (type 5), else string dvar (type 10, sv must stay valid). 1 = registered, 0 = registry not filled yet,
 * -1 = the game has its own */
static int script_dvar_link(uint8_t *node, uint64_t h, int iv, const char *sv) {
    extern uint64_t rt_img_base;
    if (!rt_img_base || !dvar_bucket_find(0xa4a924fe160f08c6ull)) return 0;
    if (dvar_bucket_find(h)) return -1;
    memset(node, 0, 0x58);
    *(uint64_t *)node = h;
    node[0x11] = 0x01; node[0x12] = 0x08; node[0x14] = 0x02; node[0x15] = sv ? 0x0a : 0x05;   /* flags 0x00080100 */
    if (!sv) { *(uint32_t *)(node + 0x18) = 0x80000000u; *(uint32_t *)(node + 0x1c) = 0x7fffffffu; node[0x20] = 0xda; node[0x21] = 0xbb; node[0x22] = 0x01; }
    for (int o = 0x28; o <= 0x48; o += 0x10) {
        if (sv) *(const char **)(node + o) = sv;
        else { *(int32_t *)(node + o) = iv; node[o + 9] = 0x01; node[o + 10] = 0x08; }
    }
    volatile uint64_t *bucket = (volatile uint64_t *)(uintptr_t)(rt_img_base + 0x626ccd8) + (h % 0x36fc);
    *(volatile uint64_t *)(node + 8) = *bucket;
    __sync_synchronize();
    *bucket = (uint64_t)(uintptr_t)node;
    return 1;
}
static void script_dvar_int(uint8_t *node, int v) { for (int o = 0x28; o <= 0x48; o += 0x10) *(volatile int32_t *)(node + o) = v; }
/* [zxp] Zombie Royale: the game's zombie player script (0f820c96419fe887, decompiled 2026-12-15) starts with
 * "if (!getdvarint(58125dd5024d18ca, 0)) return;" and only after that sets every option br_gametype_zxp reads, also the
 * one its respawn check needs (level field 888a368fc494c603, script dvar 77b0c9b7f8217be6, default 1). Online the playlist
 * set the master dvar; offline nobody registers it, so eliminated players stayed dead. It is 1 while the BR sub-mode
 * (string dvar 7611a2790a0bf7fe) is "zxp" and 0 otherwise; not registered at all before the first Zombie Royale match. */
static void script_dvar_zombies(void) {
    extern uint64_t rt_img_base;
    static uint8_t node[0x58] __attribute__((aligned(16)));
    static int state = -1;   /* -1 not registered, -2 the game has its own, else the value */
    if (!rt_img_base || state == -2) return;
    const uint8_t *sub = dvar_bucket_find(0x7611a2790a0bf7feull);
    const char *v = sub ? *(const char *const volatile *)(sub + 0x28) : NULL;
    int on = v && !IsBadReadPtr((void *)(uintptr_t)v, 4) && !memcmp(v, "zxp", 4);
    if (state < 0) {
        if (!on) return;
        int r = script_dvar_link(node, 0x58125dd5024d18caull, 1, NULL);
        if (!r) return;
        if (r < 0) { state = -2; fprintf(stderr, "[zxp] script dvar 58125dd5024d18ca is already registered: left alone\n"); fflush(stderr); return; }
    } else if (state == on) return;
    else script_dvar_int(node, on);
    state = on;
    fprintf(stderr, "[zxp] script dvar 58125dd5024d18ca (zombie players) = %d\n", on); fflush(stderr);
}
/* [zrounds] Zombie Rounds on Rebirth: the game swaps real bots for mere records (scoreboard names) to save time: over its
 * active bot limit in the plane, stuck or off the navmesh, or (script 2e6a95dfe7dfc5f8) over 5900 units from every human for
 * 30 s. The zombies resting under the map are all of that, so 6 to 19 of 31 were left (PC, 2026-12-22). b7fcb658021d7931
 * (default 1, read when the match scripts start, 26ccbfe3954cacf4) = 0 leaves that whole system out; the four distances (0d0d..
 * flat, 68e3.. height, the other two for landing bots; 40000: the square has to fit into 32 bits) are the same rule once more.
 * The scripts read them with getdvarint(hash, default) and nobody registers them offline, so a Lua setter had nothing to
 * set. The game's own values in every other mode; not registered before the first use. */
static void script_dvar_zr_far(void) {
    extern uint64_t rt_img_base; extern int lab_zr_far(void);
    enum { N = 5 };
    static const struct { uint64_t h; int on, off; } d[N] = { { 0xb7fcb658021d7931ull, 0, 1 }, { 0x0d0dc9e305f43690ull, 40000, 5900 },
        { 0x68e3358ad64bef77ull, 40000, 5900 }, { 0x81156fddeb6b5508ull, 40000, 5900 }, { 0xb51792a54d2cc6dfull, 40000, 5900 } };
    static uint8_t node[N][0x58] __attribute__((aligned(16)));
    static int st[N], last = 0;   /* st: 0 not registered, 1 ours, -1 the game has its own */
    int on = lab_zr_far(), n = 0; if (!rt_img_base || on == last) return;
    for (int i = 0; i < N; i++) {
        int v = on ? d[i].on : d[i].off;
        if (!st[i]) { int r = script_dvar_link(node[i], d[i].h, v, NULL); if (!r) return; st[i] = r; }
        else if (st[i] > 0) script_dvar_int(node[i], v);
        n += st[i] > 0;
    }
    last = on;
    fprintf(stderr, "[zr] %s (%d of %d script dvars are ours)\n", on ? "the game takes no bots out of the match" : "the game's own bot limits again", n, N); fflush(stderr);
}
/* [rain] night Rebirth: script int dvar fefb45cfe22d12aa = 1 makes the map script 48ebc0318705572f pick the island's night
 * variant when the map scripts start (night sky and lighting); 0 otherwise, not registered before the first use. */
static void script_dvar_night(void) {
    extern int rt_rain_mode(void);
    static uint8_t node[0x58] __attribute__((aligned(16))); static int state = -1;   /* -1 not registered, -2 the game has its own */
    int want = rt_rain_mode() == 2;
    if (state == -2 || state == want || (state < 0 && !want)) return;
    if (state < 0) {
        int r = script_dvar_link(node, 0xfefb45cfe22d12aaull, 1, NULL); if (!r) return;
        if (r < 0) { state = -2; fprintf(stderr, "[rain] script dvar fefb45cfe22d12aa is already registered: left alone\n"); fflush(stderr); return; }
    } else script_dvar_int(node, want);
    state = want; fprintf(stderr, "[rain] Rebirth night variant %s\n", want ? "on" : "off"); fflush(stderr);
}
/* [moremodes] DMZ starting vest (Luka, 2026-12-17: "you should also start with a 1 plate armour vest"). In DMZ the BR
 * spawn script (07c40fa80892a721 at 0x37a) takes the plate carrier level from the player's stored DMZ data
 * ("dmzPlateCarrierLevel", the console loadout) unless script dvar 8f2b4d22dcdc9934 is not -1; it then sets the vest
 * level and the armour to 50 per plate, so the vest starts full. Offline the stored level gave a 3-plate vest with no
 * armour in it. While the BR sub-mode is "dmz" the dvar is the plates of the vest in the DMZ stash's loadout (0 = no vest
 * without one; lab_offline.c rt_dmz_vest_plates), -1 otherwise; not registered before the first DMZ match. */
static void script_dvar_dmz_vest(void) {
    extern uint64_t rt_img_base;
    static uint8_t node[0x58] __attribute__((aligned(16)));
    static int state = -2;   /* -2 not registered, -3 the game has its own, else the value */
    if (!rt_img_base || state == -3) return;
    const uint8_t *sub = dvar_bucket_find(0x7611a2790a0bf7feull);
    const char *v = sub ? *(const char *const volatile *)(sub + 0x28) : NULL;
    extern int rt_dmz_vest_plates(void);   /* lab_offline.c: the vest in the stash's loadout (0 without one) */
    int want = v && !IsBadReadPtr((void *)(uintptr_t)v, 4) && !memcmp(v, "dmz", 4) ? rt_dmz_vest_plates() : -1;
    if (state == -2) {
        if (want < 0) return;
        int r = script_dvar_link(node, 0x8f2b4d22dcdc9934ull, want, NULL);
        if (!r) return;
        if (r < 0) { state = -3; fprintf(stderr, "[moremodes] script dvar 8f2b4d22dcdc9934 is already registered: left alone\n"); fflush(stderr); return; }
    } else if (state == want) return;
    else script_dvar_int(node, want);
    state = want;
    fprintf(stderr, "[moremodes] DMZ: starting vest plates (dvar 8f2b4d22dcdc9934) = %d\n", want); fflush(stderr);
}
/* [moremodes] DMZ backpack, what it starts with: DMZ's script puts the items of string dvar 65a264cd9d78ee69 (loot names with
 * commas) into EVERY player's backpack at the start of a raid, bots too: each bot had copies of the host's stash items.
 * dmz_bag_own makes the script read its own dvar per player, that hash continued with the client number: the host gets the
 * stored items of the stash's loadout (lab_offline.c rt_dmz_bag_items), everyone else nothing.
 * For dmz_grunt_drops below: string dvar DMZ_AMMO + client number = the ammo a dead grunt drops (its gun's), int dvar
 * DMZ_PLATE = whether it drops a plate too (changes by itself, 1 for a third of the time). Same in wzm_android.js. */
typedef struct { uint16_t at, n; } DmzSpan;
static int dmz_spans(uint8_t *code, const DmzSpan *z, int nz, uint8_t *keep, int save) { for (int i = 0, k = 0; i < nz; k += z[i++].n) save ? memcpy(keep + k, code + z[i].at, z[i].n) : memcpy(code + z[i].at, keep + k, z[i].n); return 1; }
static int dmz_is_on(void) {
    const uint8_t *sub = dvar_bucket_find(0x7611a2790a0bf7feull);
    const char *v = sub ? *(const char *const volatile *)(sub + 0x28) : NULL;
    return v && !IsBadReadPtr((void *)(uintptr_t)v, 4) && !memcmp(v, "dmz", 4);
}
int rt_dmz_is_on(void) { return dmz_is_on(); }   /* rt.c: the item table of a guest */
/* builtins as the linker numbers them, the same in every script; taken from br.gsc, which is linked first (rt_havoc_script):
 * "getentitynumber()" (a method), hash + number, "getdvarint(hash, default)" */
static uint8_t dmz_entnum[4], dmz_cat[4], dmz_geti[4]; static int dmz_entnum_ok;
static void dmz_builtins(const uint8_t *code, int len) {
    enum { E = 0x24c2, C = 0x10e3b, G = 0x1b6 };
    dmz_entnum_ok = len > 0x11300 && code[E] == 0x71 && !code[E + 1] && code[C] == 0x1d && code[C + 1] == 2 && code[G] == 0x1d && code[G + 1] == 2;
    if (dmz_entnum_ok) { memcpy(dmz_entnum, code + E, 4); memcpy(dmz_cat, code + C, 4); memcpy(dmz_geti, code + G, 4); }
    else { fprintf(stderr, "[moremodes] DMZ: br.gsc looks different, no numbers for the players\n"); fflush(stderr); }
}
#define Z1(x) code[o++] = (uint8_t)(x)
#define ZN(p, n) do { memcpy(code + o, (p), (n)); o += (n); } while (0)
#define Z8(v) do { uint64_t q_ = (v); ZN(&q_, 8); } while (0)
#define ZJMP(to) do { int32_t r_; Z1(0x80); r_ = (to) - (o + 4); ZN(&r_, 4); } while (0)
#define DMZ_AMMO 0x2c91d07be5f3a846ull
#define DMZ_PLATE 0x2c91d07be5f3a847ull
/* [dmzguest] per player too (+ client number, 0 .. DMZ_HUMANS - 1): the vest's plates, the squad its team choice starts with (bots: the
 * first one that is not a human squad) and 1 = extract this player now (dmz_guest.inc dmz_zone_run) */
#define DMZ_VEST 0x2c91d07be5f3c84aull
#define DMZ_SQUAD 0x2c91d07be5f3d84bull
#define DMZ_EXFIL 0x2c91d07be5f3e84cull
#define DMZ_HUMANS 18
#define DMZ_PACK 0x2c91d07be5f3b849ull   /* int dvar + client number = the size of the backpack this player starts with (5, 7, 9) */
static uint64_t dmz_hash_num(uint64_t h, int i) { char d[4]; snprintf(d, sizeof d, "%d", i); for (const char *q = d; *q; q++) h = (h ^ (uint64_t)*q) * 0x10000000233ull; return h; }
static uint8_t dmz_xnode[DMZ_HUMANS][0x58] __attribute__((aligned(16))); static volatile int dmz_xon;
void rt_dmz_exfil_set(int i, int v) { if (dmz_xon && i >= 0 && i < DMZ_HUMANS) script_dvar_int(dmz_xnode[i], v); }   /* from the server's frame, at once */
static void script_dvar_dmz_guests(int dmz) {   /* [dmzguest] what each human brings (dmz_guest.inc) */
    extern uint64_t rt_img_base; extern const char *rt_dmz_client_bag(int); extern int rt_dmz_client_pack(int), rt_dmz_client_vest(int), rt_dmz_client_squad(int), rt_wzs_first(void), rt_wzs_client_squad(int);
    int wz = !dmz && rt_wzs_first();   /* [wzsquad] Warzone from a lobby: the squads only */
    static uint8_t node[2 * DMZ_HUMANS][0x58] __attribute__((aligned(16))); static int state, val[2 * DMZ_HUMANS];
    if (!rt_img_base || state < 0 || (!state && !dmz && !wz)) return;
    for (int i = 0; i < DMZ_HUMANS; i++) for (int k = 0; k < 3; k++) {
        int j = 2 * i + k, v = wz && k == 1 ? rt_wzs_client_squad(i) : !dmz || k == 2 ? 0 : k == 0 ? rt_dmz_client_vest(i) : rt_dmz_client_squad(i);
        if (!state) { int r = script_dvar_link(k == 2 ? dmz_xnode[i] : node[j], dmz_hash_num(k == 0 ? DMZ_VEST : k == 1 ? DMZ_SQUAD : DMZ_EXFIL, i), v, NULL);
            if (!j && !r) return;
            if (r <= 0) { state = -1; fprintf(stderr, "[moremodes] DMZ: no numbers for the players (%d)\n", j); fflush(stderr); return; }
            if (k < 2) val[j] = v; }
        else if (k < 2 && val[j] != v) { val[j] = v; script_dvar_int(node[j], v); }
    }
    {   /* [dgplates] the grunts' vests: clients DMZ_HUMANS .. DMZ_VBOTS - 1 */
        enum { DMZ_VBOTS = 100 }; static uint8_t bn[DMZ_VBOTS][0x58] __attribute__((aligned(16))); static int bst, bv[DMZ_VBOTS];
        for (int i = DMZ_HUMANS; i < DMZ_VBOTS && bst >= 0; i++) { int v = dmz ? rt_dmz_client_vest(i) : 0;
            if (!bst) { int r = script_dvar_link(bn[i], dmz_hash_num(DMZ_VEST, i), v, NULL); if (r <= 0) { bst = -1; break; } bv[i] = v; }
            else if (bv[i] != v) { bv[i] = v; script_dvar_int(bn[i], v); } }
        { static int lt, l3 = -1, l1 = -1; int n3 = 0, n1 = 0; for (int i = DMZ_HUMANS; i < DMZ_VBOTS; i++) { n3 += bv[i] == 3; n1 += bv[i] == 1; }
          if ((n3 != l3 || n1 != l1) && lt++ < 40) { l3 = n3; l1 = n1; fprintf(stderr, "[moremodes] DMZ: grunt vests now %d with 3 plates, %d with 1\n", n3, n1); fflush(stderr); } }
        if (!bst) { bst = 1; fprintf(stderr, "[moremodes] DMZ: grunt vests linked (clients %d..%d, client 20 has %d plates)\n", DMZ_HUMANS, DMZ_VBOTS - 1, bv[20]); fflush(stderr); } }
    state = 1; dmz_xon = 1;
}
static void script_dvar_dmz_bag(void) {
    enum { N = 100 };   /* clients: the host + 99 grunts on Verdansk (DMZ_VBOTS) */
    extern uint64_t rt_img_base; extern const char *rt_dmz_bag_items(void), *rt_dmz_grunt_ammo(int); extern int rt_dmz_pack(void);
    static uint8_t node[3 * N + 1][0x58] __attribute__((aligned(16))); static int state; static char host[2][600]; static int cur; static unsigned last, rnd;
    if (!rt_img_base || state < 0) return;
    const uint8_t *sub = dvar_bucket_find(0x7611a2790a0bf7feull);
    const char *v = sub ? *(const char *const volatile *)(sub + 0x28) : NULL;
    int dmz = v && !IsBadReadPtr((void *)(uintptr_t)v, 4) && !memcmp(v, "dmz", 4);
    if (!state) {
        if (!dmz) { script_dvar_dmz_guests(0); return; }   /* [wzsquad] */
        for (int i = 0; i <= 3 * N; i++) {
            int r = i > 2 * N ? script_dvar_link(node[i], dmz_hash_num(DMZ_PACK, i - 2 * N - 1), 6, NULL) : i == 2 * N ? script_dvar_link(node[i], DMZ_PLATE, 0, NULL) : script_dvar_link(node[i], dmz_hash_num(i < N ? 0x65a264cd9d78ee69ull : DMZ_AMMO, i % N), 0, i < N ? "" : "brloot_ammo_919");
            if (!i && !r) return;
            if (r <= 0) { state = -1; fprintf(stderr, "[moremodes] DMZ: no own lists for the players (%d)\n", i); fflush(stderr); return; }
        }
        state = 1; rnd = (unsigned)GetTickCount() | 1;
    }
    const char *want = dmz ? rt_dmz_bag_items() : "";
    if (strcmp(host[cur], want)) {
        cur = !cur; snprintf(host[cur], sizeof host[0], "%s", want);
        for (int o = 0x28; o <= 0x48; o += 0x10) *(const char *volatile *)(node[0] + o) = host[cur];
        fprintf(stderr, "[moremodes] DMZ: the backpack starts with: %s\n", want[0] ? want : "nothing"); fflush(stderr);
    }
    script_dvar_dmz_guests(dmz);
    { extern const char *rt_dmz_client_bag(int); extern int rt_dmz_client_pack(int); static const char *had[DMZ_HUMANS]; static int hp[DMZ_HUMANS];   /* [dmzguest] */
      for (int i = 1; i < DMZ_HUMANS; i++) { const char *g = dmz ? rt_dmz_client_bag(i) : ""; int gp = dmz ? rt_dmz_client_pack(i) : 6;
        if (g != had[i]) { had[i] = g; for (int o = 0x28; o <= 0x48; o += 0x10) *(const char *volatile *)(node[i] + o) = g; if (g[0]) { fprintf(stderr, "[moremodes] DMZ: the backpack of player %d starts with: %s\n", i, g); fflush(stderr); } }
        if (gp != (hp[i] ? hp[i] : 6)) { hp[i] = gp; script_dvar_int(node[2 * N + 1 + i], gp); } } }
    static int pack = 6; int wp = dmz ? rt_dmz_pack() : 6;   /* the host's backpack from the stash's loadout */
    if (wp != pack) { pack = wp; script_dvar_int(node[2 * N + 1], wp); fprintf(stderr, "[moremodes] DMZ: the host starts with a backpack of %d slots\n", wp); fflush(stderr); }
    unsigned now = (unsigned)GetTickCount(); if (!dmz || now - last < 250) return;
    last = now; rnd = rnd * 1103515245u + 12345u; script_dvar_int(node[2 * N], (rnd >> 16) % 3 == 0);
    for (int i = 0; i < N; i++) { const char *a = rt_dmz_grunt_ammo(i); for (int o = 0x28; o <= 0x48; o += 0x10) *(const char *volatile *)(node[N + i] + o) = a; }
}
/* script 4480c6ce37b2bdf3 func 0x3bc3: getdvar(hash, "") at 0x3c2f becomes getdvar(hash + self's client number, ""). The new
 * code takes the place of an option that is off (0x3c17) and of the old arguments; both calls are copied from linked ones in
 * this script. File bytes back before every link.
 * Before that (Luka 2026-12-19: "backpacks should not get lost between round") the player gets the backpack of int dvar
 * DMZ_PACK + client number: the call "backpack of this size" (0x3cd9) of the script's own test function 0x3c64, which is off.
 * And "I always have a uav" (same day): func 0x3dda handed out killstreak 1 of the player's Warzone class; it returns at once. */
static int dmz_bag_own(uint8_t *code, int len, int before) {
    enum { A = 0x3c17, OLD = 0x3c2f, GET = 0x3c3d, NUM = 0x2041, CAT = 0x390f, SIZE = 33, P1 = 0x3c65, P2 = 0x3cda, SELF = 0x3cde, PB = 0x3ce5, KS = 0x3ddb, GETI = 0x3c21 };
    static const DmzSpan z[] = { { A, SIZE }, { P1, 28 }, { P2, 4 }, { PB, 3 }, { KS, 1 } };
    static uint8_t orig[80]; static int saved;
    if (!code || len < 0x4000) return 0;
    if (before) {
        if (!saved && code[A] == 0x51 && code[OLD] == 0x6d && code[OLD + 5] == 0x88 && code[GET] == 0x1d && code[GET + 1] == 2 && code[NUM] == 0x71 && !code[NUM + 1] && code[CAT] == 0x1d && code[CAT + 1] == 3
            && code[GETI] == 0x1d && code[GETI + 1] == 2 && code[P1] == 0x33 && code[P2] == 0x35 && code[SELF] == 0x31 && code[SELF + 1] == 0x55 && code[SELF + 6] == 0x4d && code[KS] == 0x33) saved = dmz_spans(code, z, 5, orig, 1);
        else if (saved) dmz_spans(code, z, 5, orig, 0);
        else { fprintf(stderr, "[moremodes] DMZ: the backpack start looks different, everyone gets nothing\n"); fflush(stderr); }
        return saved;
    }
    const uint8_t *sub = dvar_bucket_find(0x7611a2790a0bf7feull);
    const char *v = sub ? *(const char *const volatile *)(sub + 0x28) : NULL;
    if (!saved || !(v && !IsBadReadPtr((void *)(uintptr_t)v, 4) && !memcmp(v, "dmz", 4))) return 0;
    uint8_t b[SIZE], geti[4]; int n = 5, o; memcpy(geti, code + GETI, 4);
    b[0] = 0x80; { int32_t r = P1 - (A + 5); memcpy(b + 1, &r, 4); }           /* first the backpack, it comes back behind this jump */
    memcpy(b + n, code + OLD, 5); n += 5;                                         /* "" */
    b[n++] = 0x31; memcpy(b + n, code + NUM, 4); n += 4;                       /* self getentitynumber() */
    memcpy(b + n, code + OLD + 5, 9); n += 9;                                  /* the dvar's hash */
    b[n++] = 0x1d; b[n++] = 2; memcpy(b + n, code + CAT + 2, 2); n += 2;       /* hash + number */
    b[n++] = 0x80; { int32_t r = GET - (A + n + 4); memcpy(b + n, &r, 4); n += 4; }
    memcpy(code + A, b, SIZE);
    o = P1; Z1(0x15); Z1(0x1a); Z1(0x16); Z1(1); Z1(0x51); Z1(0x31); ZN(code + NUM, 4); Z1(0x88); Z8(DMZ_PACK); Z1(0x1d); Z1(2); ZN(code + CAT + 2, 2); ZJMP(P2);
    o = P2; ZN(geti, 4);
    { uint16_t r = PB + 3 - (A + 5); o = PB; Z1(0x1b); ZN(&r, 2); }
    code[KS] = 0x32;
    fprintf(stderr, "[moremodes] DMZ: every player's backpack starts with their own things\n"); fflush(stderr);
    return 1;
}
/* [havoc] Havoc Resurgence: the game's own br_havoc.gsc / havoc.gsc (2ae9164c8ca27180 / 13f6d1136f0a1b51, decompiled
 * 2026-12-15). The BR base script starts it when script dvar 8b0f39deac448892 is not 0; it then fills five slots with
 * random modifiers, slot i after dvar 02e0f43adf003f32 + "<i>" seconds (hash continued with the digit, dvar prime 0x10000000233; default -1 = the
 * schedule stops), announces each with a 5 s countdown on the Havoc HUD, and swaps all five once later (its own defaults).
 * Online the playlist set these; offline nobody does. Switched by the Lua ("havoc:0|1", lab_offline.c) at a match start;
 * nothing is registered before the first Havoc match.
 * The HUD bar shows three slots, the script's default is five (dvar 2f01a491b1940657): three here, so every modifier is seen.
 * The modifier table is string dvar 4d3688d73dc9735c: the script's default is the console one, Mobile's own is
 * mp/havoc_mods_mgl.csv (code_post_gfx; with super speed, which the console table does not have).
 * Super speed (2x) needs dvar b7318d7f06303895 != 0: else the move speed code (64d6db6054238125) caps everybody at 1.08x.
 * [game] br_havoc_first / br_havoc_next: seconds before the first / between the other modifiers (60 / 45, our values);
 * br_havoc_slots 1..5 (3).
 * [debug] havoc_mods = "havoc_third_person,havoc_super_speed": these are all active from the first spawn on (the script's
 * own test dvar 92ba7af7f3ea78b0), then the schedule goes on.
 * [game] br_havoc_off = "havoc_headshot_only,havoc_equip_mayhem,havoc_hero_drop" (default: the three without a passed test, 2026-12-22; kill snap passed in block 2 and is in the pool; gun cycle,
 * cranked and flame on passed theirs): modifiers that
 * never start, the script's own list (string dvar d3324e2adafbcfa9, read when it registers its modifiers). One named in
 * [debug] havoc_mods stays on.
 * [debug] havoc_only = "havoc_cranked,havoc_eyes_on": every other modifier is off. Slot 1 only takes a modifier of category 0
 * (see havoc_script_cats), so keep one such (Eyes On) in the list, or the schedule never starts. */
static volatile int havoc_want = -1, havoc_gun, havoc_crank;
void rt_havoc_set(int on) { havoc_want = on != 0; }
static const char *havoc_off_list(const char *mods) {
    extern const char *rt_setting(const char *, const char *, const char *);
    static const char *const all[] = { "havoc_ammo_feeder", "havoc_cranked", "havoc_equip_mayhem", "havoc_kill_snap", "havoc_lucky_killstreak",
        "havoc_semtex_surprise", "havoc_hero_drop", "havoc_eyes_on", "havoc_headshot_only", "havoc_third_person", "havoc_super_speed",
        "havoc_gun_cycle", "havoc_flame_on", "havoc_system_reroll" };
    static char list[400]; size_t n = 0;
    const char *off = rt_setting("game", "br_havoc_off", "havoc_headshot_only,havoc_equip_mayhem,havoc_hero_drop"), *only = rt_setting("debug", "havoc_only", "");
    if (!off) off = "havoc_headshot_only,havoc_equip_mayhem,havoc_hero_drop";
    if (!only) only = "";
    list[0] = 0; havoc_gun = havoc_crank = 1;
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) {
        if (strstr(mods, all[i]) || !(only[0] ? !strstr(only, all[i]) : strstr(off, all[i]) != NULL)) continue;
        n += (size_t)snprintf(list + n, sizeof list - n, "%s%s", n ? "," : "", all[i]);
        if (!strcmp(all[i], "havoc_gun_cycle")) havoc_gun = 0;
        if (!strcmp(all[i], "havoc_cranked")) havoc_crank = 0;
    }
    return list;
}
/* [havoc] Gun Cycle gives a random weapon of level array 3de0640c640e8ee0 for a kill and takes the old one. havoc.gsc
 * (13f6d1136f0a1b51) fills that array in 905b2f805251e716 (0x6ec, from mp/gunGameWeapons.csv), but only its multiplayer start
 * (0x1ef) calls that; br_havoc.gsc does not, so in Battle Royale the first kill left the player without a gun (2026-12-16).
 * Two changes in the linked bytecode, only for a Havoc match that can get Gun Cycle:
 *  - 0x6d6: the last line of c2a7ea1687dfd306 (a perk for havoc_silent_assassin, which no table has) becomes a call of 0x6ec;
 *    br_havoc.gsc calls c2a7ea1687dfd306 at the right moment.
 *  - 0x746: 0x6ec draws 50 weapons and takes each out of the table, Mobile's has 17 (18 rows, one is the final knife). "While
 *    fewer than 50" becomes "while any is left"; same length, the rest of the loop stays.
 * The script linker (0x2e83534, rt.c) works in place and walks the opcodes next to a list of names, and it can link the same
 * memory again in the next match: the original opcodes go back in before it runs (before = 1), the changes come after it. */
/* [havoc] the game writes some operands into linked code later, by place (calls into scripts linked after this one): logs
 * whether the bytes changed here still hold, at every later link of a patched script and at the Havoc start. */
static uint8_t *havoc_gun_at, *havoc_crank_at; static int havoc_seen = -1;
static void havoc_patch_check(const char *when) {
    static const uint8_t g1[8] = { 0x15, 0x55,0x14,0,0,0, 0x4d, 0x32 }, g2[15] = { 0x15, 0x55,0x53,0,0,0, 0x01,0x03, 0x38, 0x21, 0x51, 0x0a, 0x66,0x45,0 };
    static const uint16_t at[15] = { 0x345, 0x3a8, 0x3b5, 0x3d3, 0x3ee, 0x40d, 0x428, 0x451, 0x46c, 0x4b6, 0x4d1, 0x502, 0x79c, 0x7a9, 0x7e4 };
    int st = 0;
    if (havoc_gun_at) st |= (!memcmp(havoc_gun_at + 0x6d6, g1, 8) ? 1 : 2) | (!memcmp(havoc_gun_at + 0x746, g2, 15) ? 0 : 4);
    if (havoc_crank_at) { int ok = havoc_crank_at[0x153] == 0x0e && havoc_crank_at[0x154] == 0x14 && !havoc_crank_at[0x155];
        for (int i = 0; i < 15; i++) ok &= havoc_crank_at[at[i]] == 0x16 && havoc_crank_at[at[i] + 2] == 0x80 && !memcmp(havoc_crank_at + at[i] + 3, "\2\0\0\0", 4);
        st |= ok ? 8 : 16; }
    if (st == havoc_seen) return;
    havoc_seen = st;
    fprintf(stderr, "[havoc] patched bytes (%s): gun cycle %s, cranked %s\n", when, !havoc_gun_at ? "not patched" : st & 6 ? "CHANGED BY THE GAME" : "intact",
            !havoc_crank_at ? "not patched" : st & 16 ? "CHANGED BY THE GAME" : "intact"); fflush(stderr);
}
static int havoc_script_gun(uint8_t *code, int len, int before) {
    static const uint8_t tail0[22] = { 0x6d,0x74,0x62,0x62,0x63, 0x6d,0x67,0x6d,0x76,0x33, 0x08,0xdc,0x0f,0xa2,0x2c,0xba,0x90,0x92,0x71, 0x4f, 0x74, 0x32 };
    static const uint8_t tail1[8] = { 0x15, 0x55,0x14,0,0,0, 0x4d, 0x32 };
    static const uint8_t loop0[15] = { 0x39, 0x16,0x32, 0x69, 0x66,0x4d,0, 0x15, 0x55,0x4c,0,0,0, 0x01,0x03 };
    static const uint8_t loop1[15] = { 0x15, 0x55,0x53,0,0,0, 0x01,0x03, 0x38, 0x21, 0x51, 0x0a, 0x66,0x45,0 };
    if (!code || len < 0x7a0) return 0;
    uint8_t *t = code + 0x6d6, *l = code + 0x746;
    if (before) {
        if (havoc_gun_at == code) havoc_gun_at = NULL;
        if (memcmp(t, tail1, sizeof tail1) || memcmp(l, loop1, sizeof loop1)) return 0;
        memcpy(t, tail0, sizeof tail0); memcpy(l, loop0, sizeof loop0);
        return 1;
    }
    if (havoc_want != 1 || !havoc_gun) return 0;
    /* the linker has put its string numbers behind the two 0x6d: compare the rest */
    if (t[0] != tail0[0] || t[5] != tail0[5] || memcmp(t + 10, tail0 + 10, 12) || memcmp(l, loop0, sizeof loop0)) {
        fprintf(stderr, "[havoc] gun cycle: the script looks different, left alone\n"); fflush(stderr); return 0; }
    memcpy(t, tail1, sizeof tail1); memcpy(l, loop1, sizeof loop1); havoc_gun_at = code;
    fprintf(stderr, "[havoc] gun cycle: weapon list added to the Battle Royale start\n"); fflush(stderr);
    return 1;
}
/* [havoc] Which modifier may start in which slot (havoc.gsc 13f6d1136f0a1b51, 2026-12-22). The picker (func 0x262b -> 0x26db)
 * takes a modifier only while its category <= the number of the slot being filled (level field 31504a1b9e6cbdef, 1..slots).
 * func 0x2114 gives Third Person and every modifier of the table kind "weapon" category 4 and the kind "end" 5: made for the
 * game's five slots. With our 3 slots (the HUD bar shows three) they could never start: Flame On was never picked, even when
 * it was the only one allowed. The three push-byte operands (0x213b, 0x214b: 4, 0x2153: 5) become slots-1 and slots, so
 * these still come in the later slots. Plain numbers: no operand the linker fills in. */
static int havoc_script_cats(uint8_t *code, int len, int before) {
    extern int rt_setting_int(const char *, const char *, int);
    static const uint16_t at[3] = { 0x213a, 0x214a, 0x2152 };
    static const uint8_t orig[3] = { 4, 4, 5 };
    if (!code || len < 0x2160) return 0;
    for (int i = 0; i < 3; i++) if (code[at[i]] != 0x16) return 0;
    if (before) {
        int changed = 0;
        for (int i = 0; i < 3; i++) if (code[at[i] + 1] != orig[i]) { code[at[i] + 1] = orig[i]; changed = 1; }
        return changed;
    }
    if (havoc_want != 1) return 0;
    for (int i = 0; i < 3; i++) if (code[at[i] + 1] != orig[i]) {
        fprintf(stderr, "[havoc] slot categories: the script looks different, left alone\n"); fflush(stderr); return 0; }
    int slots = rt_setting_int("game", "br_havoc_slots", 3);
    if (slots < 1) slots = 1;
    if (slots >= 5) return 0;
    uint8_t w = (uint8_t)(slots > 1 ? slots - 1 : 1), e = (uint8_t)slots;
    code[at[0] + 1] = w; code[at[1] + 1] = w; code[at[2] + 1] = e;
    fprintf(stderr, "[havoc] slot categories: weapon modifiers and Third Person from slot %d, end modifiers in slot %d (of %d)\n", w, e, slots); fflush(stderr);
    return 1;
}
/* [havoc] Cranked (6ca75ce7fe1aac52): a kill starts a countdown, the next kill resets it, at zero the player explodes. Its
 * start (0xcd) wants "cranked match" (level field 3949e2a38cb45826, from dvar scr_<gametype>_crankedBombTimer), which the online
 * playlist set. With that dvar every kill of the match would start it, so two changes here instead, only in a Havoc match:
 *  - 0x153: "alive and (cranked match or cranked player)" becomes "alive": && becomes a jump to the start. In Battle Royale
 *    only the modifier's kill handler gets here for a player who is not cranked yet; br_havoc.gsc takes it off everybody when
 *    the modifier ends (3ed044ffe00f170a) and the kill handler when the player is downed or dies.
 *  - the 15 places that read the countdown (level field 3fd08e15be554c8a, 0 in Battle Royale) get the number itself,
 *    [game] br_havoc_cranked seconds (30; 0 = leave the script alone): "push N, jump over the rest of the old operand".
 * None of these bytes is an operand the linker fills in later (calls into scripts that are loaded after this one). */
static int havoc_script_crank(uint8_t *code, int len, int before) {
    extern int rt_setting_int(const char *, const char *, int);
    static const uint16_t at[15] = { 0x345, 0x3a8, 0x3b5, 0x3d3, 0x3ee, 0x40d, 0x428, 0x451, 0x46c, 0x4b6, 0x4d1, 0x502, 0x79c, 0x7a9, 0x7e4 };
    static const uint8_t cond0[3] = { 0x19, 0x11, 0 }, cond1[3] = { 0x0e, 0x14, 0 };
    static const uint8_t rd0[9] = { 0x6e, 0x8a,0x4c,0x55,0xbe,0x15,0x8e,0xd0,0x3f };
    static const uint8_t jmp[5] = { 0x80, 2,0,0,0 };
    if (!code || len < 0x84b) return 0;
    if (before) {
        if (havoc_crank_at == code) havoc_crank_at = NULL;
        if (memcmp(code + 0x153, cond1, 3)) return 0;
        memcpy(code + 0x153, cond0, 3);
        for (int i = 0; i < 15; i++) memcpy(code + at[i], rd0, sizeof rd0);
        return 1;
    }
    int sec = rt_setting_int("game", "br_havoc_cranked", 30);
    if (havoc_want != 1 || !havoc_crank || sec <= 0) return 0;
    if (sec < 10) sec = 10;
    if (sec > 120) sec = 120;
    int same = !memcmp(code + 0x153, cond0, 3);
    for (int i = 0; i < 15; i++) same &= !memcmp(code + at[i], rd0, sizeof rd0);
    if (!same) { fprintf(stderr, "[havoc] cranked: the script looks different, left alone\n"); fflush(stderr); return 0; }
    memcpy(code + 0x153, cond1, 3);
    for (int i = 0; i < 15; i++) { code[at[i]] = 0x16; code[at[i] + 1] = (uint8_t)sec; memcpy(code + at[i] + 2, jmp, sizeof jmp); }
    havoc_crank_at = code;
    fprintf(stderr, "[havoc] cranked: works in this match, %d s\n", sec); fflush(stderr);
    return 1;
}
/* [moremodes] DMZ (br_gametype_dmz.gsc 4480c6ce37b2bdf3, BR sub-mode "dmz") on Rebirth (2026-12-17). The script takes its
 * squad spawn points from map structs (script_noteworthy dmz_squadSpawnPoint_GLOuterEdge1/2, rows of
 * mp/dmz_spawnpoints.csv = Al Mazrah, dmz_sealion_spawnpoints.csv = Ashika Island); WZM's maps have none, so every
 * player got the fallback point (0, 0, 0) and fell below Rebirth (dead at the start, red screen). The script has
 * fixed points for a few small maps when no structs exist ("mp_fortress_tm": three points at 0x55ed / 0x561c /
 * 0x564b). On Rebirth that branch is taken for every map (the '==' at 0x55dc becomes '!=') with three Rebirth
 * points, and the fallback (0x5ac4) becomes a fourth. Only float constants and one compare: no operand the linker
 * fills. The original goes back before every link. */
static uint8_t dmz_isbot[4]; static int dmz_isbot_ok;
/* [dmzpoint] getspawnpoint (0x58df..): the script has three squad points here (dmz_script) and gives each to ONE squad, whoever asks first. A person who
 * loaded for a while came after the bots, got none and stood at 0 0 0, inside the hill, 1400 below the lowest surface there; the game kills
 * them there as soon as damage is on, and the infil puts them back to the same nothing (Ally 2026-12-22, a cold start; guests too).
 *   0x5bfe  first choice (points[squad / 4]): bots go past it to the loop
 *   0x5e06  the loop over the points: a bot takes none (they stood at 0 0 0 before too, the director moves them); a person takes a free
 *           one, and in the loop's last round (it makes four, over the same points) one that another squad has
 * The new code sits in the second choice (0x5c9a..0x5d8d, points only bigger maps have). Same bytes in wzm_android.js. */
static void dmz_points(uint8_t *code, int before) {
    enum { FIRST = 0x5bfe, BACK = 0x5c0a, FJ = 0x5c40, CAVE = 0x5c9a, LOOP = 0x5d8d, TEST = 0x5e06, TAKE = 0x5e1a, NEXT = 0x5e4f, ROOM = 0x60 };
    static uint8_t o1[12], o2[3], o3[ROOM], o4[12]; static int saved; uint8_t b[ROOM], l1[12], l4[12]; int n = 0;
    if (before) {
        if (saved) { memcpy(code + FIRST, o1, 12); memcpy(code + FJ, o2, 3); memcpy(code + CAVE, o3, ROOM); memcpy(code + TEST, o4, 12); return; }
        if (code[FIRST] != 0x39 || code[FIRST + 3] != 0x6e || code[BACK] != 0x30 || code[FJ] != 0x66 || code[FJ + 1] != 0x57 || code[CAVE] != 0x39 || code[LOOP] != 0x29 || code[LOOP - 5] != 0x80
            || code[TEST] != 0x3e || code[TEST + 1] != 2 || code[TEST + 11] != 0x98 || code[TEST + 12] != 0x66 || code[TEST + 13] != 5 || code[TEST + 15] != 0x80 || code[TEST + 16] != 0x35 || code[TAKE] != 0x37 ) {
            fprintf(stderr, "[dmzpoint] the spawn points look different: who loads slowly can spawn below the map\n"); fflush(stderr); return; }
        memcpy(o1, code + FIRST, 12); memcpy(o2, code + FJ, 3); memcpy(o3, code + CAVE, ROOM); memcpy(o4, code + TEST, 12); saved = 1; return;
    }
    if (!saved || !dmz_isbot_ok) { fprintf(stderr, "[dmzpoint] spawn points unchanged (%d %d)\n", saved, dmz_isbot_ok); fflush(stderr); return; }
    #define P1(v) (b[n++] = (uint8_t)(v))
    #define PN(p, k) (memcpy(b + n, (p), (k)), n += (k))
    #define PJ(to) do { int32_t r_ = (to) - (CAVE + n + 5); P1(0x80); PN(&r_, 4); } while (0)
    #define PBOT(to) do { P1(0x31); PN(dmz_isbot, 4); P1(0x66); P1(5); P1(0); PJ(to); } while (0)   /* if isbot(self) goto to */
    const uint64_t ROUND = 0xc137999ba28087dfull; memcpy(l1, code + FIRST, 12); memcpy(l4, code + TEST, 12);   /* as linked */
    PBOT(LOOP); PN(l1, 12); PJ(BACK); int test = CAVE + n;
    PBOT(NEXT); PN(l4, 12); P1(0x0e); P1(5); P1(0); PJ(TAKE);                                       /* free: take it */
    P1(0x6e); PN(&ROUND, 8); P1(0x16); P1(1); P1(0x02); P1(0x39); P1(0x44); P1(0x16); P1(4); P1(0x59); P1(0x51); P1(0x10);   /* (round + 1 - first round) % 4 == 0: the last one */
    P1(0x66); P1(5); P1(0); PJ(TAKE); PJ(NEXT);
    #undef PBOT
    #undef PJ
    #undef PN
    #undef P1
    { int32_t r = test - (TEST + 5); code[TEST] = 0x80; memcpy(code + TEST + 1, &r, 4); r = CAVE - (FIRST + 5); code[FIRST] = 0x80; memcpy(code + FIRST + 1, &r, 4); }
    { int16_t r = LOOP - (FJ + 3); memcpy(code + FJ + 1, &r, 2); } memcpy(code + CAVE, b, n);
    fprintf(stderr, "[dmzpoint] DMZ: the squad spawn points are for players, bots take none (%d bytes)\n", n); fflush(stderr);
}
static int dmz_script(uint8_t *code, int len, int before) {
    static const uint16_t vat[4] = { 0x55ed, 0x561c, 0x564b, 0x5ac4 };
    static const float orig[4][3] = { { -599, -1298, 111 }, { 525, -1298, 111 }, { 167, -1778, 113 }, { 0, 0, 0 } };
    static const float rebirth[4][3] = { { 3300, 3700, 260 }, { 4462, -3593, 190 }, { -2488, -5282, 840 }, { 3104, 3743, 260 } };
    /* [dmzvd] Verdansk (Luka 2026-12-21: "work on bringing dmz to verdansk"): Storage Town and the Port (the [poispawn] areas,
     * ground about -300); a few seconds after the infil every squad is moved to its own coast start anyway (lab_offline.c [dgedge]) */
    static const float verdansk[4][3] = { { -25639, 7915, -250 }, { 37600, -28600, -280 }, { -25339, 8215, -250 }, { 37900, -28300, -280 } };
    if (!code || len < 0x5ad1 || code[0x55dc] != 0x10 && code[0x55dc] != 0x83) return 0;
    for (int i = 0; i < 4; i++) if (code[vat[i]] != 0x13) return 0;
    if (before) {
        code[0x55dc] = 0x10;
        for (int i = 0; i < 4; i++) memcpy(code + vat[i] + 1, orig[i], 12);
        dmz_points(code, 1);   /* [dmzpoint] */
        return 1;
    }
    extern const char *lab_match_map(void);
    const char *m = lab_match_map();
    const float (*pts)[3] = !m ? NULL : !strcmp(m, "mp_mgl_escape4") ? rebirth : !strcmp(m, "mp_mgl_verdansk") ? verdansk : NULL;
    if (!pts) return 0;
    code[0x55dc] = 0x83;
    for (int i = 0; i < 4; i++) memcpy(code + vat[i] + 1, pts[i], 12);
    if (dmz_is_on()) dmz_points(code, 0);
    fprintf(stderr, "[moremodes] DMZ: squad spawn points set for %s\n", m); fflush(stderr);
    return 1;
}
/* DMZ's radiation (1174abedbefe9ada). WZM's renderer draws this gas entity (the one BR's safe circle uses) as gas
 * OUTSIDE the circle, while DMZ's radiation is a small area of gas that grows: the whole map turned red and only the
 * radiation itself looked clear. The gas entity is now made with a radius that covers every map (radius push at
 * 0x4de .. 0x4f6 becomes "push 200000; jump to 0x4f7"), so nothing is drawn as gas; the radiation itself is the
 * script's own circle (its damage, warnings and the Radiation_Dmz map circle use the 4000 starting radius and the
 * growth after DMZ's timer, as before). The file bytes go back before every link.
 * Test switches: WZM_DMZ_RAD=0 no radiation at the start, WZM_DMZ_RADXY=x,y[,z] its centre. */
static int dmz_radiation(uint8_t *code, int len, int before) {
    static const uint8_t mk0[10] = { 0x6d, 0x4f, 0x48, 0x37, 0x62, 0x6e, 0xbc, 0x06, 0x43, 0x9a };
    static const uint8_t mk1[10] = { 0x3f, 0x40, 0x0d, 0x03, 0x00, 0x80, 0x0f, 0x00, 0x00, 0x00 };   /* push 200000; jump +0xf */
    static const float zero[3] = { 0, 0, 0 };
    if (!code || len < 0x610 || code[0x3ec] != 0x16 || code[0x5d8] != 0x13 || code[0x4f6] != 0x30 || code[0x4f7] != 0x16) return 0;
    if (code[0x4de] != 0x6d && code[0x4de] != 0x3f) return 0;
    if (before) { code[0x3ed] = 1; memcpy(code + 0x5d9, zero, 12); memcpy(code + 0x4de, mk0, 10); return 1; }
    if (code[0x4de] == 0x6d && code[0x4e3] == 0x6e) memcpy(code + 0x4de, mk1, 10);
    fprintf(stderr, "[moremodes] DMZ: radiation gas drawn by its map circle only\n"); fflush(stderr);
    { const char *p = getenv("WZM_DMZ_RADXY"); float v[3] = { 0, 0, 0 };
      if (p && sscanf(p, "%f,%f,%f", &v[0], &v[1], &v[2]) >= 2) { memcpy(code + 0x5d9, v, 12);
          fprintf(stderr, "[moremodes] DMZ: radiation origin %.0f %.0f %.0f (test)\n", v[0], v[1], v[2]); fflush(stderr); } }
    { const char *e = getenv("WZM_DMZ_RAD"); if (e && atoi(e) == 0) { code[0x3ed] = 0; fprintf(stderr, "[moremodes] DMZ: radiation not spawned at the start (test)\n"); fflush(stderr); } }
    return 1;
}
/* DMZ ground loot (Luka, 2026-12-17: "very rare ground loot", chests stay the main source). Ground loot is placed by the
 * engine, but the game has a script routine that clears it from an area: 070b5255e06b3968 at 0xd0da .. 0xd17e lists the
 * loot scriptables around a point (getlootscriptablearrayinradius), and for each one whose type starts
 * with "brloot_" frees it (dynamic) or sets its part "hidden". Chests (br_loot_cache...) do not start with "brloot_".
 * DMZ's debug function 0x4bd7 .. 0x4cb6 (a loop on a test dvar, started once at the beginning of every DMZ match) gets
 * this routine instead: wait 5 s, list the loot within 200000 of (0, 0, 0), and keep one item in DMZ_LOOT_KEEP (100 /
 * KEEP %) of the "brloot_" items. The routine is copied from 070b5255's code after the linker filled it (the linker
 * renumbers builtins and fills the strings "brloot_" / "hidden"; randomint is taken from its call at 0xa6af). 070b5255
 * links after DMZ; DMZ's own bytes go back before every link. Tested on the Ally: about 1,090 ground items on Rebirth,
 * 1,025 of them hidden with the default. WZM_DMZ_LOOT_KEEP=<percent> (default 8, 100 = keep everything). */
static uint8_t *dmz_host; static uint8_t dmz_host_orig[0xe0]; static int dmz_host_saved;
static int dmz_loot_host(uint8_t *code, int len, int before) {
    if (!code || len < 0x4cb7) return 0;
    if (before) {
        if (code[0x4bd7] == 0x41 && code[0x4bd8] == 0x29 && code[0x4cb6] == 0x32) { memcpy(dmz_host_orig, code + 0x4bd7, 0xe0); dmz_host_saved = 1; }
        else if (dmz_host_saved) memcpy(code + 0x4bd7, dmz_host_orig, 0xe0);
        dmz_host = NULL; return 1;
    }
    extern const char *lab_match_map(void);
    const char *m = lab_match_map();
    dmz_host = (m && (!strcmp(m, "mp_mgl_escape4") || !strcmp(m, "mp_mgl_verdansk")) && code[0x4bd7] == 0x41) ? code : NULL;   /* [dmzvd] */
    return 0;
}
static int dmz_loot_routine(uint8_t *code, int len) {
    uint8_t *h = dmz_host; dmz_host = NULL;
    if (!h || !code || len < 0xd180) return 0;
    const char *e = getenv("WZM_DMZ_LOOT_KEEP"); int keep = e ? atoi(e) : 8;
    if (keep >= 100) return 0;
    if (keep < 0) keep = 0;
    /* the linked routine as the file has it: undefined, undefined, getloot(4), newlocal; loop at 0xd0f8 .. 0xd17e */
    if (code[0xd0e0] != 0x1a || code[0xd0e1] != 0x1a || code[0xd0e2] != 0x1d || code[0xd0e3] != 4 || code[0xa6af] != 0x1d || code[0xa6b0] != 1 || code[0xd0e6] != 0x50 || code[0xd0f8] != 0x35
        || code[0xd11b] != 0x66 || code[0xd122] != 0x6d || code[0xd136] != 0x0e || code[0xd139] != 0x80 || code[0xd13e] != 0x35
        || code[0xd161] != 0x6d || code[0xd177] != 0x1b || code[0xd17e] != 0x32) {
        fprintf(stderr, "[moremodes] DMZ: loot routine not found, ground loot left as it is\n"); fflush(stderr); return 0; }
    uint8_t f[0xe0]; int n = 0;
    #define PUT(...) do { const uint8_t t_[] = { __VA_ARGS__ }; memcpy(f + n, t_, sizeof t_); n += sizeof t_; } while (0)
    f[n++] = 0x41;                                   /* the host's own first byte (no parameters) */
    PUT(0x16, 5, 0x52);                              /* wait 5 */
    PUT(0x3f, 0x40, 0x0d, 0x03, 0x00);               /* push 200000 (radius) */
    PUT(0x13, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);   /* push (0, 0, 0) (origin) */
    memcpy(f + n, code + 0xd0e0, 0xf); n += 0xf;     /* undefined, undefined, getloot(4), newlocal: the list */
    int base = n;                                    /* code 0xd0f8 lands here */
    memcpy(f + n, code + 0xd0f8, 0xd136 - 0xd0f8); n += 0xd136 - 0xd0f8;   /* loop head .. startswith("brloot_") */
    /* not "brloot_": next; randomint(100) < keep: keep it, next */
    int at = n; PUT(0x66, 0, 0, 0x16, 100, 0x1d, 0x01, code[0xa6b1], code[0xa6b2], 0x16, (uint8_t)keep, 0x69, 0x0e, 0, 0);   /* randomint as linked at 0xa6af */
    memcpy(f + n, code + 0xd13e, 0xd17f - 0xd13e); n += 0xd17f - 0xd13e;    /* free / hide, next key, END */
    int shift = 15 - 8;                              /* bytes added in place of JumpTrue + Jump at 0xd136 */
    #define AT(a) ((a) <= 0xd136 ? base + (a) - 0xd0f8 : base + (a) - 0xd0f8 + shift)
    int next = AT(0xd16f);
    { int o = next - (at + 3); f[at + 1] = o & 0xff; f[at + 2] = o >> 8 & 0xff; }        /* JumpFalse next */
    { int o = next - (at + 15); f[at + 13] = o & 0xff; f[at + 14] = o >> 8 & 0xff; }      /* JumpTrue next */
    { int a = AT(0xd11b), o = AT(0xd17a) - (a + 3); f[a + 1] = o & 0xff; f[a + 2] = o >> 8 & 0xff; }   /* loop end */
    { int a = AT(0xd177), o = (a + 3) - AT(0xd119); f[a + 1] = o & 0xff; f[a + 2] = o >> 8 & 0xff; }   /* JumpBack */
    #undef AT
    #undef PUT
    if (n > 0xe0) return 0;
    memcpy(h + 0x4bd7, f, n);
    fprintf(stderr, "[moremodes] DMZ: ground loot thinned 5 s into the match, %d %% of it kept, chests stay\n", keep); fflush(stderr);
    return 1;
}
/* [moremodes] DMZ exfil points on Rebirth (Luka, 2026-12-17: "real exfil"). The DMZ exfil script 5307834cd39b435c (func
 * 0x886) takes its exfil points from map structs, getstructarray("dmz_squadExfilPoint" or
 * "dmz_communalExfilPoint" + suffix, "script_noteworthy") at 0x92b, which only Al Mazrah / Ashika Island have. On Rebirth
 * that call is replaced by a jump into code that builds the array itself (spawnstruct + origin + angles for each point,
 * as the April event script 1e4a61db11011446 makes its own structs) and jumps back to where the result is stored. New
 * locals crash the VM there, so the code uses the function's own: L0 (the struct name, not read again) and L1 (dvar
 * 41d95a4caf9b2e7d == 1, default 0, set back to 0). Only constants, local and field opcodes; the one builtin
 * (spawnstruct) is copied from the linked call at 0x719. The original bytes go back before every link. */
static const float dmz_exfil_pts[][6] = {   /* origin, angles */
    /* (Luka 2026-12-19: "more spread out, one on the prison roof, one on the roof of bioweapons and the last one on the helipad in stronghold") */
    { 150, 1000, 1760, 0, 0, 0 }, { -2388, 10450, 1144, 0, 0, 0 }, { 150, -13030, 236, 0, 0, 0 },   /* ground heights measured that day */
};
/* [dmzvd] Verdansk: four zones far apart, at the centres of the game's own Rumble areas (main.c rt_rumble_set: Boneyard, Quarry,
 * Lumber, Promenade East). The heights are the areas' own; lab_offline.c dmz_grunt_posts moves each zone's height to the path
 * node nearest to it once the raid runs. Four is the most the room at func 0x886 holds together with the minimap markers. */
static const float dmz_exfil_vd[][6] = {
    { -26702, -11100, 860, 0, 0, 0 }, { 32144, 39857, 840, 0, 0, 0 }, { 51038, 4310, 110, 0, 0, 0 }, { -5339, -21986, 124, 0, 0, 0 },
};
static const float (*dmz_pts)[6] = dmz_exfil_pts; static int dmz_npts = sizeof dmz_exfil_pts / sizeof dmz_exfil_pts[0];
static int dmz_pts_for(const char *m) {   /* the exfil table of map m: 1, or 0 when DMZ has none there */
    if (m && !strcmp(m, "mp_mgl_escape4")) { dmz_pts = dmz_exfil_pts; dmz_npts = sizeof dmz_exfil_pts / sizeof dmz_exfil_pts[0]; return 1; }
    if (m && !strcmp(m, "mp_mgl_verdansk")) { dmz_pts = dmz_exfil_vd; dmz_npts = sizeof dmz_exfil_vd / sizeof dmz_exfil_vd[0]; return 1; }
    return 0;
}
int rt_dmz_exfil_table(float (*pt)[3]) {   /* a guest: the script runs on the host only */
    extern const char *lab_match_map(void); dmz_pts_for(lab_match_map());
    int n = dmz_npts; for (int i = 0; i < n; i++) memcpy(pt[i], dmz_pts[i], sizeof pt[i]); return n; }   /* a guest: the script runs on the host only */
/* DMZ exfil on Rebirth (WZM never shipped DMZ's exfil site, smoke or helicopter, so the zone way, Luka 2026-12-17): func 0x886 gets
 * the exfil points above, and DMZ's exfil director (func 0x3055, a thread) runs a zone check instead of opening sites: every
 * second, whoever stands within 300 units of a point; after 10 seconds there that player runs DMZ's own exfil success (func
 * 0x2276: "extract successful", controls off, then the match summary). New call instructions do nothing (calls are linked by
 * place, see below), so the check borrows the call site in func 0x21ad (the helicopter's "exfil_players" callback, never called
 * on Rebirth) that threads exfil_success on a player; it keeps its state in level fields the script already names. */
/* [moremodes] the exfil zones on the minimap and the map (Luka 2026-12-18: "the exfil should be marked on the minimap"): real
 * objectives with the game's extraction icon. The zone thread makes them once before its loop. Ids come from the objective
 * manager as its own func 0x2b1 does it: its counter (level.96801516a1444b1f[0].7c3c01a2112250c7), then counter + 1.
 *   k = counter; f = 0; position(counter + i) for each zone;                                (part A, behind the points at 0x3456)
 *   do { icon(k); state("current", k); pinned(1, k); add all players(k); show(k); counter++; k++; f++ } while (f != 3)   (B, at 0x3950)
 * The builtins are copied from the linked 5c0063ab6b81303f (objective manager), the two strings from the linked
 * 164622eb2b0f5390 (its exfil helicopter marker, 0x79a0 / 0x79b3), both always loaded with DMZ, in whatever order. */
static uint8_t *dmz_mk_code; static int dmz_mk_a, dmz_mk_b, dmz_mk_n, dmz_mk_fn, dmz_mk_st; static uint8_t dmz_mk_bi[6][4], dmz_mk_pop, dmz_mk_str[2][5];
static void dmz_marks_apply(void) {
    enum { HEND = 0x35fd, ZB = 0x3950, ZE = 0x3bcd, ENTRY = 0x306e };
    if (!dmz_mk_code || !dmz_mk_fn || !dmz_mk_st) return;
    const uint64_t M = 0x96801516a1444b1full, C = 0x7c3c01a2112250c7ull, K = 0x449a83b6455a0f37ull, F = 0xaa174df565129c2bull;
    uint8_t a[256], b[256]; int n = 0; uint8_t *o = a;
    #define B1(v) (o[n++] = (uint8_t)(v))
    #define BN(p, k) (memcpy(o + n, (p), (k)), n += (k))
    #define BH(h) do { uint64_t h_ = (h); BN(&h_, 8); } while (0)
    #define CALLB(i) (BN(dmz_mk_bi[i], 4), B1(dmz_mk_pop))
    #define INC(f_) (B1(0x6e), ({ BH(f_); }), B1(0x16), B1(1), B1(0x02), B1(0x2f), ({ BH(f_); }))
    B1(0x6e); BH(M); B1(0); B1(0x25); BH(C); B1(0x2f); BH(K);                  /* level.k = manager.counter */
    B1(0x51); B1(0x2f); BH(F);                                                 /* level.f = 0 */
    for (int i = 0; i < dmz_mk_n; i++) {
        float p[3] = { dmz_pts[i][0], dmz_pts[i][1], dmz_pts[i][2] + 60 };
        B1(0x13); BN(p, 12); B1(0x6e); BH(K); if (i) { B1(0x16); B1(i); B1(0x02); } CALLB(0);
    }
    { int32_t r = dmz_mk_b - (dmz_mk_a + n + 5); B1(0x80); BN(&r, 4); }
    int na = n; o = b; n = 0;
    BN(dmz_mk_code[0x6cc] == 0x6d && dmz_mk_code[0x6d1] == 0x6d ? dmz_mk_code + 0x6cc : dmz_mk_str[0], 5);   /* this script's own "ui_map_icon_extraction" (the running man), else the helicopter */
    B1(0x6e); BH(K); CALLB(1);                           /* icon */
    BN(dmz_mk_str[1], 5); B1(0x6e); BH(K); CALLB(2);                           /* state "current" */
    B1(0x16); B1(1); B1(0x6e); BH(K); CALLB(3);                                /* pinned */
    B1(0x6e); BH(K); CALLB(4); B1(0x6e); BH(K); CALLB(5);                      /* for all players */
    B1(0x6e); BH(M); B1(0); B1(0x25); BH(C); B1(0x16); B1(1); B1(0x02); B1(0x6e); BH(M); B1(0); B1(0x62); BH(C); B1(0x74);   /* counter++ */
    INC(K); INC(F);
    B1(0x6e); BH(F); B1(0x16); B1(dmz_mk_n); B1(0x10); B1(0x66); B1(5); B1(0);   /* f == 3 ? on to the zones : */
    { int32_t r = ZB - (dmz_mk_b + n + 5); B1(0x80); BN(&r, 4); }
    { uint16_t r = (uint16_t)(n + 3); B1(0x1b); BN(&r, 2); }                   /* : again */
    #undef INC
    #undef CALLB
    #undef BH
    #undef BN
    #undef B1
    if (dmz_mk_a + na > HEND || dmz_mk_b + n > ZE) { fprintf(stderr, "[moremodes] DMZ: no room for the exfil markers (%d + %d bytes)\n", na, n); fflush(stderr); dmz_mk_code = NULL; return; }
    memcpy(dmz_mk_code + dmz_mk_a, a, na); memcpy(dmz_mk_code + dmz_mk_b, b, n);
    { int32_t r = dmz_mk_a - (ENTRY + 5); dmz_mk_code[ENTRY] = 0x80; memcpy(dmz_mk_code + ENTRY + 1, &r, 4); }
    fprintf(stderr, "[moremodes] DMZ: %d exfil markers for the minimap (%d + %d bytes)\n", dmz_mk_n, na, n); fflush(stderr);
}
static void dmz_marks_src(uint64_t name, const uint8_t *code, int len, int before) {
    if (name == 0x5c0063ab6b81303full) {
        static const int at[6] = { 0x6d6, 0x6f8, 0x6b4, 0x79f, 0x83f, 0x858 };   /* position, icon, state, pinned, add all, show */
        dmz_mk_fn = 0; if (before || len < 0x900) return;
        for (int i = 0; i < 6; i++) { if (code[at[i]] != 0x1d || code[at[i] + 1] != (i < 4 ? 2 : 1)) { fprintf(stderr, "[moremodes] DMZ: the objective script looks different (%d), no exfil markers\n", i); fflush(stderr); return; }
            memcpy(dmz_mk_bi[i], code + at[i], 4); }
        dmz_mk_pop = code[0x6da]; dmz_mk_fn = 1;
    } else {
        dmz_mk_st = 0; if (before || len < 0x79c0) return;
        if (code[0x79a0] != 0x6d || code[0x79a6] != 0x1d || code[0x79b3] != 0x6d || code[0x79b9] != 0x1d) { fprintf(stderr, "[moremodes] DMZ: the marker strings are not where they were, no exfil markers\n"); fflush(stderr); return; }
        memcpy(dmz_mk_str[0], code + 0x79a0, 5); memcpy(dmz_mk_str[1], code + 0x79b3, 5); dmz_mk_st = 1;
        fprintf(stderr, "[moremodes] DMZ: marker strings %08x %08x\n", *(const uint32_t *)(code + 0x79a1), *(const uint32_t *)(code + 0x79b4)); fflush(stderr);
    }
    dmz_marks_apply();
}
static int dmz_exfil(uint8_t *code, int len, int before) {
    /* After this hook the game still writes the targets of calls (and some strings) into the code, at the places the original
     * calls had: whatever is written there gets 4 bytes overwritten. So the new code sits in stretches of func 0x3055 with
     * no such place in them (0x3456..0x35fd and 0x3950..0x3bcd: between the calls at 0x3451/0x35fc and 0x394b/0x3bcc). */
    enum { CALLAT = 0x92b, BACK = 0x937, F0 = 0x3055, F1 = 0x403e, ENTRY = 0x306e, HOST = 0x3456, HEND = 0x35fd, ZB = 0x3950, ZE = 0x3bcd,
           FIRSTKEY = 0x21e3, NEXTKEY = 0x2226, DIST2 = 0x3ed0, SUCCESS = 0x2276, TCALL = 0x2261, TBACK = 0x2268 };
    static uint8_t orig_call[BACK - CALLAT], orig_f[F1 - F0], orig_tback[5], orig_succ[5]; static int saved;
    if (!code || len < 0x5300 || code[0x1575] != 0x41 || code[BACK] != 0x50 || code[0x719] != 0x1d || code[0x71a] != 0) return 0;
    extern int rt_dmz_exfil_n, rt_dmz_exfil_gen; extern float rt_dmz_exfil_pts[8][3];
    if (before) {
        dmz_mk_code = NULL;
        rt_dmz_exfil_n = 0;   /* the HUD line (lab_offline.c dmz_exfil_track) only in a match this patch ran for */
        if (code[CALLAT] == 0x15 && code[CALLAT + 1] == 0x6d && code[CALLAT + 6] == 0x35 && code[CALLAT + 7] == 0x55 && code[ENTRY] == 0x6e) {
            memcpy(orig_call, code + CALLAT, sizeof orig_call); memcpy(orig_f, code + F0, sizeof orig_f); memcpy(orig_tback, code + TBACK, 5); memcpy(orig_succ, code + 0x2439, 5); saved = 1;
        } else if (saved) { memcpy(code + CALLAT, orig_call, sizeof orig_call); memcpy(code + F0, orig_f, sizeof orig_f); memcpy(code + TBACK, orig_tback, 5); memcpy(code + 0x2439, orig_succ, 5); }
        return 1;
    }
    /* Warzone matches on Rebirth link this script too: only with the sub-mode "dmz" (without this check a Warzone match had
     * DMZ's stash, exfil line and movement, found 2026-12-18) */
    const uint8_t *sub = dvar_bucket_find(0x7611a2790a0bf7feull);
    const char *sv = sub ? *(const char *const volatile *)(sub + 0x28) : NULL;
    if (!(sv && !IsBadReadPtr((void *)(uintptr_t)sv, 4) && !memcmp(sv, "dmz", 4))) return 0;
    extern const char *lab_match_map(void);
    const char *m = lab_match_map();
    if (!dmz_entnum_ok || !dmz_pts_for(m) || code[CALLAT] != 0x15 || code[ENTRY] != 0x6e || code[ENTRY + 9] != 0x6d || code[HOST - 5] != 0x55 || code[HEND - 1] != 0x55 || code[ZB - 5] != 0x55 || code[ZE - 1] != 0x55
        || code[FIRSTKEY] != 0x1d || code[NEXTKEY] != 0x1d || code[DIST2] != 0x1d || code[SUCCESS] != 0x97 || code[TCALL] != 0x5a || code[TBACK - 1] != 0x4d || code[TBACK] != 0x35 || code[0x2439] != 0x81 || code[0x243a] != 0x6d || code[0x243f] != 0x31 || code[0x2440] != 0x12)
        return 0;
    const int NPTS = dmz_npts;
    uint8_t b[ZE - ZB]; int n = 0, base;
    #define PUT8(v) (b[n++] = (uint8_t)(v))
    #define PUTN(p, k) (memcpy(b + n, (p), (k)), n += (k))
    #define PUTH(h) do { uint64_t h_ = (h); PUTN(&h_, 8); } while (0)
    #define PUTF(f) do { float f_ = (f); PUTN(&f_, 4); } while (0)
    #define JF() (PUT8(0x66), n += 2, n - 2)                                   /* JumpFalse i16, target = op + 3 + off */
    #define JMP() (PUT8(0x80), n += 4, n - 4)                                  /* Jump i32, target = op + 5 + off */
    #define FIX16(at) do { int16_t o_ = (int16_t)(n - ((at) + 2)); memcpy(b + (at), &o_, 2); } while (0)
    #define FIX32(at) do { int32_t o_ = n - ((at) + 4); memcpy(b + (at), &o_, 4); } while (0)
    #define BACK16(to) do { PUT8(0x1b); uint16_t o_ = (uint16_t)(n + 2 - (to)); PUTN(&o_, 2); } while (0)   /* JumpBack, target = op + 3 - off */
    #define JTO(abs) do { int32_t r_ = (abs) - (base + n + 5); PUT8(0x80); PUTN(&r_, 4); } while (0)
    /* 1. func 0x886: the exfil points, at HOST */
    base = HOST;
    PUT8(0x5f); PUT8(0x1e);                                                    /* L0 (the struct name, not used again) = [] */
    for (int i = 0; i < NPTS; i++) {
        PUTN(code + 0x719, 4); PUT8(0x01); PUT8(1);                            /* L1 = spawnstruct() */
        PUT8(0x13); PUTN(dmz_pts[i], 12); PUT8(0x3e); PUT8(1); PUT8(0x62); PUTH(0xcefc229ff6de3343ull); PUT8(0x74);   /* L1.origin = */
        PUT8(0x13); PUTN(dmz_pts[i] + 3, 12); PUT8(0x3e); PUT8(1); PUT8(0x62); PUTH(0x27cbf5badd0cbdbdull); PUT8(0x74);   /* L1.angles = */
        PUT8(0x36); PUT8(0x35); PUT8(0x21); PUT8(0x7a); PUT8(0); PUT8(0x74);   /* L0[L0.size] = L1 */
    }
    PUT8(0x51); PUT8(0x01); PUT8(1); PUT8(0x35);                               /* L1 (dvar 41d95a4caf9b2e7d == 1, default 0) = 0; push L0 */
    JTO(BACK);                                                                 /* back to the store */
    if (n > HEND - HOST) return 0;
    memcpy(code + HOST, b, n); int nhost = n;
    /* 2. zones(), entered from func 0x3055's map branch at 0x306e */
    /* level fields: names of func 0x3055's map branch, which never runs on Rebirth */
    const uint64_t PL = 0x52a4a4a1649760bdull, K = 0x449a83b6455a0f37ull, P = 0xc8ff03474c1de67full;
    base = ZB; n = 0;
    /* [dmzguest] who stood in a zone for 10 s is decided by the runtime (lab_offline.c dmz_zone_run), which sets dvar DMZ_EXFIL + client number:
     * with one clock for everybody here only the last player of the list went out, and a second one never did */
    #define PLK() do { PUT8(0x6e); PUTH(K); PUT8(0x6e); PUTH(PL); PUT8(0x30); } while (0)   /* level.players[level.k] */
    int top = n;
    PUT8(0x64); PUTF(0.25f); PUT8(0x52);                                       /*   for (;;) { wait 0.25; */
    PUT8(0x6e); PUTH(PL); PUTN(code + FIRSTKEY, 4); PUT8(0x2f); PUTH(K);       /*     level.k = firstarraykey(level.players) */
    int loop = n; PUT8(0x6e); PUTH(K); PUT8(0x98); int jend = JF();            /*     while (isdefined(level.k)) { */
    PUT8(0x51); PLK(); PUTN(dmz_entnum, 4); PUT8(0x88); PUTH(DMZ_EXFIL); PUTN(dmz_cat, 4); PUTN(dmz_geti, 4); int jno = JF();   /* if (getdvarint(DMZ_EXFIL + its number, 0) */
    PLK(); PUT8(0x00); PUT8(0x25); PUTH(P); PUT8(0x98); PUT8(0x6a); int jhad = JF();   /*         && !isdefined(player.p)) { */
    PUT8(0x16); PUT8(1); PLK(); PUT8(0x00); PUT8(0x62); PUTH(P); PUT8(0x74);   /*         player.p = 1; */
    PUT8(0x51); PLK(); JTO(TCALL);                                             /*         player thread exfil_success(0) }  (at 0x2261; 0x2268 jumps back to after) */
    int after = n; FIX16(jno); FIX16(jhad);
    PUT8(0x6e); PUTH(K); PUT8(0x6e); PUTH(PL); PUTN(code + NEXTKEY, 4); PUT8(0x2f); PUTH(K);   /*       level.k = nextarraykey(level.players, level.k) */
    BACK16(loop);                                                              /*     } */
    FIX16(jend); BACK16(top);                                                  /*   } */
    #undef PLK
    #undef PUT8
    #undef PUTN
    #undef PUTH
    #undef PUTF
    #undef JF
    #undef JMP
    #undef FIX16
    #undef FIX32
    #undef BACK16
    #undef JTO
    if (n > ZE - ZB) return 0;
    memcpy(code + ZB, b, n);
    { int32_t r = ZB - (ENTRY + 5); code[ENTRY] = 0x80; memcpy(code + ENTRY + 1, &r, 4); }   /* the director's map branch: to the zone check */
    { int32_t r = ZB + after - (TBACK + 5); code[TBACK] = 0x80; memcpy(code + TBACK + 1, &r, 4); }
    { int32_t r = 0x2441 - (0x2439 + 5); code[0x2439] = 0x80; memcpy(code + 0x243a, &r, 4); }   /* exfil_success: no waiting for the helicopter's
                            * "successful_exfil" (its string is linked by then, so nothing writes into this jump later) */
    { int32_t r = HOST - (CALLAT + 5); code[CALLAT] = 0x80; memcpy(code + CALLAT + 1, &r, 4); }
    for (int i = 0; i < NPTS && i < 8; i++) memcpy(rt_dmz_exfil_pts[i], dmz_pts[i], sizeof rt_dmz_exfil_pts[i]);
    for (int i = 0; i < DMZ_HUMANS; i++) rt_dmz_exfil_set(i, 0);   /* nobody is extracting yet */
    rt_dmz_exfil_n = NPTS; rt_dmz_exfil_gen++;   /* a new match for the stash (lab_offline.c dmz_stash) */
    dmz_mk_code = code; dmz_mk_a = HOST + nhost; dmz_mk_b = ZB + n; dmz_mk_n = NPTS; dmz_marks_apply();
    fprintf(stderr, "[moremodes] DMZ: %d exfil zones set for %s (%d + %d bytes)\n", NPTS, m, nhost, n); fflush(stderr);
    return 1;
}
/* [moremodes] DMZ squads (Luka 2026-12-17: "dmz is always trio mode but it should not fill your squad"; "people can decide if
 * they want to be put into a squad or if they want to host their own"). The game's auto team choice (498b9015fc4a2548, 0xa52)
 * gives a client in a squad mode the first team of the team list whose "teamCount" is below the squad size, so the bots
 * filled the host's squad (the first team). In DMZ the loop's start index (0xbad: "push 0; newlocal i") becomes
 * getdvarint(DMZ_SQUAD + client number, <bots' first squad>): the host has 0, a guest the squad of the READY screen, bots the
 * first one behind them (dmz_guest.inc). Room: the test at 0xb6a (isbot && script dvar d356a7876f773136, which is 0) and what
 * only runs when it is true (0xb9d .. 0xbac).
 *   0xb6a  push 0; jump 0xb82               (the test's result)
 *   0xb9d  bots' squad; self getentitynumber(); hash; hash + number; jump 0xb70
 *   0xb70  getdvarint(2); newlocal i; jump 0xbb7   (the loop's head; the same local, so the loop's L0 .. L4 stay as they were)
 * The file bytes go back before every link.
 * [wzsquad] Warzone from a hosted lobby uses the same patch with its own numbers (dmz_guest.inc wzs_start). */
static int dmz_teams(uint8_t *code, int len, int before) {
    enum { T = 0xb6a, T2 = 0xb70, TE = 0xb82, A = 0xb9d, B = 0xbb7 };
    static const DmzSpan z[] = { { T, TE - T }, { A, B - A } }; static uint8_t orig[TE - T + B - A]; static int saved;
    extern int rt_dmz_bot_squad(void), rt_wzs_first(void);
    if (!code || len < 0xc40) return 0;
    if (before) {
        if (!saved && code[T] == 0x31 && code[T + 1] == 0x1d && code[TE] == 0x29 && code[A] == 0x35 && code[A + 1] == 0x19 && code[0xbad] == 0x51 && code[0xbae] == 0x50 && code[B] == 0x35) saved = dmz_spans(code, z, 2, orig, 1);
        else if (saved) dmz_spans(code, z, 2, orig, 0);
        return saved;
    }
    int dmz = dmz_is_on(), wz = dmz ? 0 : rt_wzs_first(); if (!saved || !dmz_entnum_ok || (!dmz && !wz)) return 0;
    if (dmz && getenv("WZM_DMZ_FILL") && atoi(getenv("WZM_DMZ_FILL"))) return 0;   /* test switch: bots fill the host's squad as before */
    uint8_t loc[9]; memcpy(loc, code + 0xbae, 9);                 /* newlocal i */
    int o = A, bots = wz ? wz : rt_dmz_bot_squad(); Z1(0x16); Z1(bots); Z1(0x31); ZN(dmz_entnum, 4); Z1(0x88); Z8(DMZ_SQUAD); ZN(dmz_cat, 4); ZJMP(T2);
    o = T; Z1(0x51); ZJMP(TE);
    o = T2; ZN(dmz_geti, 4); ZN(loc, 9); ZJMP(B);
    if (wz) fprintf(stderr, "[wzsquad] Warzone: the lobby's friends share squads, the bots' own squads start with %d\n", bots + 1);
    else fprintf(stderr, "[moremodes] DMZ: bots do not fill the human squads (they start with squad %d)\n", bots + 1); fflush(stderr);
    return 1;
}
/* [dmzguest] the vest a player starts with: 07c40fa80892a721 at 0x3bc, "isbot(self) ? getdvarint(734001c752ad4a12, 2) : the stored
 * level", then dvar 8f2b4d22dcdc9934 over both when it is not -1 (script_dvar_dmz_vest: one number for everybody). Now bots take
 * that dvar and a human the number of dvar DMZ_VEST + client number; both go on at 0x42e. */
static int dmz_vest_own(uint8_t *code, int len, int before) {
    enum { BOT = 0x3c4, HUM = 0x3d9, SETL = 0x3d3, ON = 0x42e };
    static const DmzSpan z[] = { { BOT, 21 }, { HUM, 30 } }; static uint8_t orig[51]; static int saved;
    if (!code || len < 0x500) return 0;
    if (before) {
        if (!saved && code[0x3bc] == 0x31 && code[0x3bd] == 0x1d && code[0x3c1] == 0x66 && code[BOT] == 0x16 && code[SETL] == 0x1e && code[HUM] == 0x6d && code[ON] == 0x6e) saved = dmz_spans(code, z, 2, orig, 1);
        else if (saved) dmz_spans(code, z, 2, orig, 0);
        return saved;
    }
    if (!saved || !dmz_entnum_ok || !dmz_is_on()) return 0;
    int o = BOT; ZJMP(HUM);   /* [dgplates] bots too: DMZ_VEST + client number (grunts 3 or 1 plates, rt_dmz_grunt_plates) */
    o = HUM; Z1(0x51); Z1(0x31); ZN(dmz_entnum, 4); Z1(0x88); Z8(DMZ_VEST); ZN(dmz_cat, 4); ZN(dmz_geti, 4); Z1(0x1e); ZJMP(ON);
    fprintf(stderr, "[moremodes] DMZ: every player and grunt starts with their own vest\n"); fflush(stderr);
    return 1;
}
/* [dmzguest] a player who connects to a match made by a lobby keeps the team the lobby gave them (344020c171ec72d5 at 0x7f63: "self.team
 * of the lobby != none"), and a LAN lobby gives everybody their own: the guest was never in the host's squad. In DMZ that
 * test is false, so humans go through the script's own team choice like bots do (dmz_teams). */
static int dmz_lobby_team(uint8_t *code, int len, int before) {
    enum { A = 0x7f6c, TO = 0x8234 }; static uint8_t orig[5]; static int saved;
    if (!code || len < TO + 16) return 0;
    if (before) {
        if (!saved && code[A - 9] == 0x33 && code[A] == 0x6d && code[A + 5] == 0x83 && code[A + 6] == 0x66 && code[TO] == 0x3a) { memcpy(orig, code + A, 5); saved = 1; }
        else if (saved) memcpy(code + A, orig, 5);
        return saved;
    }
    extern int rt_wzs_first(void); int dmz = dmz_is_on(); if (!saved || !dmz_entnum_ok || (!dmz && !rt_wzs_first())) return 0;
    uint16_t r = TO - (A + 5); int o = A; Z1(0x4d); Z1(0x51); Z1(0x66); ZN(&r, 2);
    fprintf(stderr, "%s: the squads are chosen here, not by the lobby\n", dmz ? "[moremodes] DMZ" : "[wzsquad] Warzone"); fflush(stderr);
    return 1;
}
/* [moremodes] DMZ bots respawn (Luka 2026-12-18: "dmz should always be filled to the brim with bots and they should respawn
 * after some time too"). br.gsc (1e4a61db11011446, func 0x1112a) decides what happens after a death. At 0x11294 it asks for a
 * redeploy token (or everybody redeploys); whoever has one gets the game's own "wait and spawn again" thread
 * (5bab271917698dc4, func 0x2aaa), everybody else is out. In DMZ the question becomes "is the victim a bot":
 *   victim; isbot(1)   (the 15 bytes copied from 0x112c4 after the link, which renumbers builtins)
 *   no: to 0x1134b (out of the raid, as before)      yes: to 0x11331 (the thread)
 * The jump at 0x11197 ("plunder, risk, kingslayer or rumble?", no) goes to the question too.
 * The thread's wait: two looks at level fields that only other modes set are jumped over, the default of its wait dvar
 * (20 s) becomes our time. lab_offline.c puts the grunt back at a post when it is alive again.
 * [game] dmz_bot_respawn = seconds (default 60, 10..120; 0 = off). The file bytes go back before every link. */
static int dmz_respawn(uint64_t name, uint8_t *code, int len, int before) {
    enum { A = 0x11294, VB = 0x112c4, GONE = 0x1134b, MODE = 0x11197, SPAWN = 0x11331, W1 = 0x2b27, W1TO = 0x2bc8, SEC = 0x2bc9, W2 = 0x2c04, W2TO = 0x2c15 };
    static uint8_t oa[23], ow1[5], ow2[5]; static int sa, sw;
    extern int rt_setting_int(const char *, const char *, int);
    if (!code) return 0;
    int br = name == 0x1e4a61db11011446ull;
    if (br ? len < 0x113b0 : len < 0x2f20) return 0;
    if (before) {
        if (br) {
            if (!sa && code[A] == 0x3e && code[VB] == 0x3e && code[VB + 11] == 0x1d && code[VB + 12] == 1 && code[VB + 15] == 0x66 && code[GONE] == 0x15 && code[SPAWN] == 0x3e && code[MODE] == 0x66 && code[MODE + 1] == 0xb1 && code[MODE + 2] == 1) { memcpy(oa, code + A, sizeof oa); sa = 1; }
            else if (sa) { memcpy(code + A, oa, sizeof oa); code[MODE + 1] = 0xb1; code[MODE + 2] = 1; }
            else { fprintf(stderr, "[moremodes] DMZ: br.gsc looks different, bots stay dead\n"); fflush(stderr); }
        } else {
            if (!sw && code[W1] == 0x33 && code[SEC - 1] == 0x16 && code[SEC] == 20 && code[W2] == 0x6e && code[W2TO] == 0x64) { memcpy(ow1, code + W1, 5); memcpy(ow2, code + W2, 5); sw = 1; }
            else if (sw) { memcpy(code + W1, ow1, 5); memcpy(code + W2, ow2, 5); code[SEC] = 20; }
            else { fprintf(stderr, "[moremodes] DMZ: the respawn script looks different, the wait stays\n"); fflush(stderr); }
        }
        return 1;
    }
    if (br ? !sa : !sw) return 0;
    const uint8_t *sub = dvar_bucket_find(0x7611a2790a0bf7feull);
    const char *v = sub ? *(const char *const volatile *)(sub + 0x28) : NULL;
    if (!(v && !IsBadReadPtr((void *)(uintptr_t)v, 4) && !memcmp(v, "dmz", 4))) return 0;
    const char *e = getenv("WZM_DMZ_RESPAWN"); int sec = e && *e ? atoi(e) : rt_setting_int("game", "dmz_bot_respawn", 60);
    if (sec <= 0) return 0;
    if (sec < 10) sec = 10;
    if (sec > 120) sec = 120;
    int32_t r;
    if (br) {
        uint8_t b[23];
        memcpy(b, code + VB, 15);
        b[15] = 0x66; { uint16_t o = GONE - (A + 18); memcpy(b + 16, &o, 2); }
        b[18] = 0x80; r = SPAWN - (A + 23); memcpy(b + 19, &r, 4);
        memcpy(code + A, b, sizeof b);
        { uint16_t o = A - (MODE + 3); memcpy(code + MODE + 1, &o, 2); }   /* DMZ is none of the four modes that ask this question: send it there */
        fprintf(stderr, "[moremodes] DMZ: bots respawn %d s after their death\n", sec); fflush(stderr);
    } else {
        code[W1] = 0x80; r = W1TO - (W1 + 5); memcpy(code + W1 + 1, &r, 4);
        code[W2] = 0x80; r = W2TO - (W2 + 5); memcpy(code + W2 + 1, &r, 4);
        code[SEC] = (uint8_t)sec;
    }
    return 1;
}
/* [moremodes] DMZ backpack (Luka 2026-12-18: "make the backpack an inventory where you can pick up multiple vests or self
 * revives, field upgrades etc"). 3.10 still has MWII's backpack script (2d9d24f7c63ac143) and it is on in DMZ, only every
 * player's backpack has 0 slots: online the size came from the account. Func 0x52be (called for each player that joins)
 * gives the small backpack (5 slots), but its first check leaves DMZ out: the check becomes a jump over itself. The medium
 * (7) and the large one (9) are found in the chests (rt.c dmz_chest), the script puts them on itself. And func 0xc22 ("may the slots be written", only true in an online
 * match) ends with "|| dvar" at 0xc5c: that dvar's place becomes "return 1" (its calls before it stay: they are linked late,
 * by place). The file bytes go back before every link. */
static int dmz_backpack(uint8_t *code, int len, int before) {
    enum { A = 0x52c8, B = 0x52ed, SIZE = 0x5300, W = 0xc5c, ONE = 0x487a, TAB = 0x456a, CASE = 0x452b, CASE2 = 0x45e9, LOOP = 0x4feb, CLR = 0x1368 };
    static const uint8_t clr0[20] = { 0x15, 0x31, 0x55, 0x15, 0x3b, 0x00, 0x00, 0x69, 0x66, 0x90, 0x00, 0x6e, 0xc6, 0x2c, 0xda, 0x21, 0x49, 0xd5, 0x33, 0x18 },
                         clr1[20] = { 0x16, 12, 0x80, 0, 0, 0, 0, 0x69, 0x66, 0x90, 0x00, 0x16, 1, 0x80, 2, 0, 0, 0, 0, 0 };
    static uint8_t orig[5], origw[3], origs[16], origc[32], origc2[24]; static int saved;
    if (!code || len < 0x5400) return 0;
    if (before) {
        if (!saved && code[A] == 0x6e) { memcpy(orig, code + A, 5); memcpy(origw, code + W, sizeof origw); memcpy(origs, code + TAB, sizeof origs); memcpy(origc, code + CASE, sizeof origc); memcpy(origc2, code + CASE2, sizeof origc2); saved = 1; }
        else if (saved && code[A] == 0x80) { memcpy(code + A, orig, 5); memcpy(code + W, origw, sizeof origw); memcpy(code + TAB, origs, sizeof origs); memcpy(code + CASE, origc, sizeof origc); memcpy(code + CASE2, origc2, sizeof origc2); code[SIZE + 1] = 5; if (code[LOOP] == 12) code[LOOP] = 11; if (!memcmp(code + CLR, clr1, sizeof clr1)) memcpy(code + CLR, clr0, sizeof clr0); }
        return saved;
    }
    const uint8_t *sub = dvar_bucket_find(0x7611a2790a0bf7feull);
    const char *v = sub ? *(const char *const volatile *)(sub + 0x28) : NULL;
    if (!(v && !IsBadReadPtr((void *)(uintptr_t)v, 4) && !memcmp(v, "dmz", 4))) return 0;
    if (!saved || code[A] != 0x6e || code[SIZE] != 0x16 || code[SIZE + 1] != 5 || code[W] != 0x88 || code[ONE] != 0x16 || code[ONE + 1] != 1) {
        fprintf(stderr, "[moremodes] DMZ: backpack script looks different (%02x, %02x %02x, %02x %02x), no slots\n", code[A], code[SIZE], code[SIZE + 1], code[ONE], code[ONE + 1]); fflush(stderr); return 0; }
    int32_t r = B - (A + 5); code[A] = 0x80; memcpy(code + A + 1, &r, 4);
    memcpy(code + W, code + ONE, 3);
    /* [dmzop] Luka 2026-12-21: "a small backpack should have 6 slots, medium 9 and big one 12 with a weapon slot on both medium
     * and large". The save's dmzBackpack had 11 places: dmz_ddl12 (lab_offline.c) makes it 12, and the loop over all places (0x4feb) too. The sizes by type are
     * the list at 0x4569 (small 5, medium 7, large 9, ...); the small one handed out at the start is at 0x5300. */
    code[SIZE + 1] = 6;
    /* the script empties the backpack at the start of a raid (0x135c), but the client kept the things of the raid before (and the stash is saved from what
     * the client shows): the new server's places are 0 already, so writing 0 sends nothing. The script has a branch for that, write 1 first, behind a level
     * flag nobody sets here: always on now, and for all 12 places instead of the save's size ("i < size(self)" -> "i < 12"). */
    if (!memcmp(code + CLR, clr0, sizeof clr0)) memcpy(code + CLR, clr1, sizeof clr1);
    else { fprintf(stderr, "[dmzop] DMZ: the loop that empties the backpack looks different\n"); fflush(stderr); }
    if (code[TAB] == 5 && code[TAB + 9] == 7 && code[TAB + 12] == 9 && code[TAB + 15] == 5 && code[TAB - 1] == 0x16 && code[TAB + 8] == 0x16 && code[TAB + 11] == 0x16) { code[TAB] = 6; code[TAB + 9] = 9; code[TAB + 12] = 12; if (code[LOOP - 1] == 0x16 && code[LOOP] == 11) code[LOOP] = 12; }
    else { fprintf(stderr, "[dmzop] DMZ: the backpack size list looks different, the old sizes stay\n"); fflush(stderr); }
    /* and the way back, size -> type (a switch at 0x4528 with the cases 11 scavenger, 9 large, 7 medium, 5 small): without it a
     * raid that starts with the medium one (9) shows the large type and one with 12 none. Cases now 13, 12, 9, 6. */
    if (code[TAB] == 6 && code[CASE - 3] == 0x4b && code[CASE - 2] == 5 && code[CASE] == 11 && code[CASE + 8] == 9 && code[CASE + 16] == 7 && code[CASE + 24] == 5) {
        code[CASE] = 13; code[CASE + 8] = 12; code[CASE + 16] = 9; code[CASE + 24] = 6; }
    else if (code[TAB] == 6) { fprintf(stderr, "[dmzop] DMZ: the backpack type switch looks different\n"); fflush(stderr); }
    /* a second one at 0x45e6 (cases 9, 7, 5): the backpack item of a size, which sets the type the HUD shows. Now 12, 9, 6. */
    if (code[TAB] == 6 && code[CASE2 - 3] == 0x4b && code[CASE2 - 2] == 4 && code[CASE2] == 9 && code[CASE2 + 8] == 7 && code[CASE2 + 16] == 5) {
        code[CASE2] = 12; code[CASE2 + 8] = 9; code[CASE2 + 16] = 6; }
    else if (code[TAB] == 6) { fprintf(stderr, "[dmzop] DMZ: the second backpack switch looks different\n"); fflush(stderr); }
    fprintf(stderr, "[moremodes] DMZ: everyone starts with the small backpack (6 slots; medium 9, large 12)\n"); fflush(stderr);
    return 1;
}
/* [moremodes] opening a chest (script 552b8e4ea5ff7df1 func 0xf11): it puts the loot into the chest and shows it, and then does
 * both a second time with the list that a "loot_cache_opened" listener may have filled and with what the chest held BEFORE
 * the first time. In 3.10 both are nothing, so the chest is empty again at once. DMZ jumps over the second time. */
static int dmz_chest_pass(uint8_t *code, int len, int before) {
    enum { A = 0x152b, B = 0x1540 };
    static const uint8_t was[5] = { 0x15, 0x15, 0x35, 0x3b, 0x08 };
    if (!code || len < 0x2000) return 0;
    if (before) { if (code[A] == 0x80) memcpy(code + A, was, 5); return 1; }
    const uint8_t *sub = dvar_bucket_find(0x7611a2790a0bf7feull);
    const char *v = sub ? *(const char *const volatile *)(sub + 0x28) : NULL;
    if (!(v && !IsBadReadPtr((void *)(uintptr_t)v, 4) && !memcmp(v, "dmz", 4))) return 0;
    if (memcmp(code + A, was, 5) || code[B] != 0x15) { fprintf(stderr, "[moremodes] DMZ: chest script looks different, chests stay empty\n"); fflush(stderr); return 0; }
    int32_t r = B - (A + 5); code[A] = 0x80; memcpy(code + A + 1, &r, 4);
    fprintf(stderr, "[moremodes] DMZ: chests keep their loot\n"); fflush(stderr);
    return 1;
}
/* [moremodes] a chest that opens hands cash and armor plates out by itself (script 5cefbbf3a6a9a8b0, dvar c272dfd858eba88f, 1
 * when nobody sets it). The plates got lost on that way in DMZ, so there everything stays in the chest until it is taken. */
static int dmz_chest_auto(uint8_t *code, int len, int before) {
    enum { A = 0x1289 };   /* the 1 of "16 01", the value without the dvar */
    static const uint8_t next[9] = { 0x88, 0x8f, 0xa8, 0xeb, 0x58, 0xd8, 0xdf, 0x72, 0xc2 };
    if (!code || len < 0x5000 || code[A - 1] != 0x16 || code[A] > 1 || memcmp(code + A + 1, next, 9)) return 0;
    if (before) { code[A] = 1; return 1; }
    const uint8_t *sub = dvar_bucket_find(0x7611a2790a0bf7feull);
    const char *v = sub ? *(const char *const volatile *)(sub + 0x28) : NULL;
    if (!(v && !IsBadReadPtr((void *)(uintptr_t)v, 4) && !memcmp(v, "dmz", 4))) return 0;
    code[A] = 0;
    fprintf(stderr, "[moremodes] DMZ: chests hand nothing out by themselves\n"); fflush(stderr);
    return 1;
}
/* [moremodes] DMZ grunts (Luka 2026-12-18: "grunts should not drop backpacks, that should only happen with players, grunts
 * should only drop 1 weapon ammo and plates some of the time. aswell as grunts should not get downed, the should just die").
 * The death drop, script 7e52b56769fa7774 func 0xd2ca: its question "do the items go into a backpack" (0xd7c1) is answered
 * with "not a bot", and the other branch (0xd67d, unused in DMZ) becomes: drop(ammo dvar of this client, 48), then, if the
 * plate dvar is 1, drop("brloot_armor_plate", 1). drop = the script's own plate drop (0xe8ee, called at 0xd6e9), which takes
 * name and amount from two fields of the dead player. The weapon comes from lab_offline.c brdd_run. Places that hold calls
 * into other scripts stay free: the engine links those late. */
static int dmz_grunt_drops(uint8_t *code, int len, int before) {
    enum { ASK = 0xd7f6, ELSE = 0xd67d, S1 = 0xd717, DROP = 0xd6e9, AFTER = 0xd6f1, S2 = 0xd74b, S3 = 0xd690, S4 = 0xd6d4, S5 = 0xd790, S6 = 0xd79f, DONE = 0xd674, EMPTY = 0x1dd4, CAT = 0x92ee, GETS = 0x1de2, GETI = 0xd2f8, ISBOT = 0xd300, PLATE = 0x6ca4 };
    static const DmzSpan z[] = { { ELSE, 5 }, { S3, 19 }, { S4, 16 }, { AFTER, 5 }, { S1, 52 }, { S2, 42 }, { ASK, 7 }, { S5, 31 } };
    static const uint64_t NAME = 0xf343836937adb80eull, COUNT = 0xedc0ec5d76083c4cull, MARK = 0x2c91d07be5f3a848ull;   /* MARK: our own field of the dead player, 1 = the plate was it */
    static uint8_t keep[200]; static int saved; int o;
    if (!code || len < 0xe9d0) return 0;
    if (before) {
        if (saved) return dmz_spans(code, z, 8, keep, 0);
        if (code[ASK] != 0x6e || code[ELSE] != 0x15 || code[S1] != 0x88 || code[DROP] != 0x15 || code[DROP + 1] != 0x35 || code[DROP + 2] != 0x55 || code[DONE] != 0x81 || code[EMPTY] != 0x6d || code[CAT] != 0x1d || code[CAT + 1] != 2
            || code[GETS] != 0x1d || code[GETS + 1] != 2 || code[GETI] != 0x1d || code[GETI + 1] != 2 || code[ISBOT] != 0x1d || code[ISBOT + 1] != 1 || code[PLATE] != 0x6d || code[S5] != 0x15) { fprintf(stderr, "[moremodes] DMZ: the death drop script looks different, grunts drop what they did\n"); fflush(stderr); return 0; }
        saved = dmz_spans(code, z, 8, keep, 1); return 1;
    }
    if (!saved || !dmz_entnum_ok || !dmz_is_on()) return 0;
    o = ELSE; ZJMP(S5);
    o = S5; Z1(0x51); Z1(0x18); Z8(MARK); ZJMP(S1);
    o = S1; ZN(code + EMPTY, 5); Z1(0x31); ZN(dmz_entnum, 4); Z1(0x88); Z8(DMZ_AMMO); ZN(code + CAT, 4); ZN(code + GETS, 4); Z1(0x18); Z8(NAME); Z1(0x16); Z1(48); Z1(0x18); Z8(COUNT); ZJMP(DROP);
    o = AFTER; ZJMP(S2);
    o = S2; { int T = S2 + 37; uint16_t r; Z1(0x33); Z8(MARK); Z1(0x16); Z1(1); Z1(0x10); Z1(0x0e); r = T - (o + 2); ZN(&r, 2);   /* the plate was it: done */
        Z1(0x51); Z1(0x88); Z8(DMZ_PLATE); ZN(code + GETI, 4); Z1(0x66); r = T - (o + 2); ZN(&r, 2); ZJMP(S3); ZJMP(DONE); }
    o = S3; ZN(code + PLATE, 5); Z1(0x18); Z8(NAME); ZJMP(S4);
    o = S4; Z1(0x16); Z1(1); Z1(0x18); Z8(COUNT); ZJMP(S6);
    o = S6; Z1(0x16); Z1(1); Z1(0x18); Z8(MARK); ZJMP(DROP);
    o = ASK; Z1(0x31); ZN(code + ISBOT, 4); Z1(0x96); Z1(0x28);
    fprintf(stderr, "[moremodes] DMZ: grunts drop ammo and at times a plate, only players drop a backpack\n"); fflush(stderr);
    return 1;
}
/* ... and script 4c9f3a24feabde1f func 0xe5c6 ("down or dead", 0 = dead) returns 0 for a bot right away. The check sits in
 * the part for the "champion" quest (0xec03..0xec38), which nothing in DMZ reaches: that question jumps past it. */
static int dmz_grunt_dies(uint8_t *code, int len, int before) {
    enum { A = 0xe618, CH = 0xec03, CHEND = 0xec39, STUB = 0xec09, ISBOT = 0xebec };
    static const DmzSpan z[] = { { A, 5 }, { CH, 26 } };
    static uint8_t keep[40]; static int saved; int o;
    if (!code || len < 0xec80) return 0;
    if (before) {
        if (saved) return dmz_spans(code, z, 2, keep, 0);
        if (code[A] != 0x15 || code[A + 1] != 0x37 || code[A + 4] != 0x3a || code[CH] != 0x6d || code[CH + 5] != 0x10 || code[CH + 6] != 0x66 || code[ISBOT] != 0x1d || code[ISBOT + 1] != 1) { fprintf(stderr, "[moremodes] DMZ: the downed script looks different, grunts go down first\n"); fflush(stderr); return 0; }
        saved = dmz_spans(code, z, 2, keep, 1); return 1;
    }
    if (!saved || !dmz_is_on()) return 0;
    uint8_t first[5]; memcpy(first, code + A, 5);
    o = CH; Z1(0x4d); ZJMP(CHEND);
    o = STUB; Z1(0x31); ZN(code + ISBOT, 4); Z1(0x66); Z1(2); Z1(0); Z1(0x51); Z1(0x28); ZN(first, 5); ZJMP(A + 5);
    o = A; ZJMP(STUB);
    fprintf(stderr, "[moremodes] DMZ: grunts die without going down first\n"); fflush(stderr);
    return 1;
}
/* [moremodes] DMZ: "currently when spawning, I always have a uav and stun on me, get rid of that" (Luka 2026-12-19). The class
 * script (062b082b02843be8 func 0x6fee) gives the lethal and the tactical of the player's Warzone class at a spawn. In DMZ
 * a person gets "none" for both (what the raid starts with lies in the backpack), grunts keep theirs. The two branches for a
 * stored class (0x705e, 0x709e) are not taken any more, the second one's place holds the new code. "isbot" comes from
 * br.gsc, which the engine links earlier (dmz_respawn). */
/* [dmzperk] "the players should also have no base perks" (Luka 2026-12-22; the perks earned for an operator slot stay, they are ours and
 * not the game's). Class script 062b082b02843be8, with dmz_no_class_gear (same script, its before / after calls):
 *   0x6d60 (loadout_updateplayerperks, 'if class != "juggernaut"'): a person goes over 0x705e (the branch dmz_no_class_gear left unused),
 *     where the class perks become an empty list and the two package perks (bonus, ultimate) undefined: the script goes on as if the
 *     class had no perks, the HUD shows none. Grunts go on as before.
 *   0x6aed: the list everybody gets. Better hearing, quick pistol, night (cold-blooded) and strategist become "location marking", which is
 *     in the list anyway. What stays is no bonus but how the game works: pinging, aiming while sliding, going down instead of dying.
 * br.gsc (1e4a61db11011446) 0x6dbb gives the quick pistol once more before the start: jumped over.
 * DMZ_BASE_PERKS 1 (or WZM_DMZ_BASEPERKS=1 for a test) = as the game has it. */
#define DMZ_BASE_PERKS 0
static int dmz_base_perks(void) { const char *e = getenv("WZM_DMZ_BASEPERKS"); return e && *e ? atoi(e) : DMZ_BASE_PERKS; }
static void dmz_no_perks(uint8_t *code, int len, int before) {
    enum { P = 0x6d60, PN = 0x6d72, F = 0x705e, HEAR = 0x6aee, PISTOL = 0x6af4, MARK = 0x6afa, NIGHT = 0x6b49, STRAT = 0x6b61 };
    static const DmzSpan z[] = { { P, 18 }, { F, 13 }, { HEAR, 5 }, { PISTOL, 5 }, { NIGHT, 5 }, { STRAT, 5 } };
    static uint8_t keep[51]; static int saved; int o; (void)len;
    if (before) {
        if (saved) { dmz_spans(code, z, 6, keep, 0); return; }
        if (code[P] != 0x3b || code[P + 1] != 0x0b || code[P + 2] != 0x98 || code[P + 15] != 0x66 || code[P + 16] != 0xf3 || code[P + 17] != 1 || code[F] != 0x15 || code[F + 12] != 0x1e || code[HEAR - 1] != 0x5f || code[HEAR] != 0x6d || code[PISTOL] != 0x6d || code[MARK] != 0x6d || code[NIGHT] != 0x6d || code[STRAT] != 0x6d) { fprintf(stderr, "[dmzperk] the class script looks different, the base perks stay\n"); fflush(stderr); return; }
        saved = dmz_spans(code, z, 6, keep, 1); return;
    }
    if (!saved || dmz_base_perks()) return;
    o = P; Z1(0x31); ZN(dmz_isbot, 4); Z1(0x0e); Z1(5); Z1(0); ZJMP(F); ZJMP(PN);   /* if !isbot(self) goto F */
    o = F; Z1(0x5f); Z1(1); Z1(10); Z1(0x78); Z1(9); Z1(0x78); Z1(8); ZJMP(PN);   /* L10 = [], L9 = L8 = undefined */
    o = HEAR; ZN(code + MARK, 5); o = PISTOL; ZN(code + MARK, 5); o = NIGHT; ZN(code + MARK, 5); o = STRAT; ZN(code + MARK, 5);
    fprintf(stderr, "[dmzperk] DMZ: players start without base perks\n"); fflush(stderr);
}
static void dmz_no_pistol_perk(uint8_t *code, int len, int before) {   /* br.gsc */
    enum { A = 0x6dbb }; static uint8_t orig[5]; static int saved; static const uint8_t j[5] = { 0x80, 7, 0, 0, 0 };
    if (!code || len < 0x113b0) return;
    if (before) { if (saved) memcpy(code + A, orig, 5); else if (code[A] == 0x15 && code[A + 1] == 0x6d && code[A + 6] == 0x55 && code[A + 11] == 0x4d) { memcpy(orig, code + A, 5); saved = 1; } return; }
    if (saved && dmz_is_on() && !dmz_base_perks()) memcpy(code + A, j, 5);
}
static int dmz_no_class_gear(uint8_t *code, int len, int before) {
    enum { J1 = 0x704a, J2 = 0x708a, A = 0x7099, END = 0x70ab, NONE = 0x58ed };
    static const DmzSpan z[] = { { J1, 3 }, { J2, 3 }, { A, 18 } };
    static uint8_t keep[24]; static int saved; int o;
    if (!code || len < 0x7200) return 0;
    if (before) dmz_no_perks(code, len, 1);   /* [dmzperk] */
    if (before) {
        if (saved) return dmz_spans(code, z, 3, keep, 0);
        if (code[J1] != 0x0e || code[J2] != 0x0e || code[A] != 0x80 || code[A + 5] != 0x15 || code[A + 17] != 0x1e || code[END] != 0x33 || code[NONE] != 0x6d) { fprintf(stderr, "[moremodes] DMZ: the class script looks different, the class grenades stay\n"); fflush(stderr); return 0; }
        saved = dmz_spans(code, z, 3, keep, 1); return 1;
    }
    if (!saved || !dmz_isbot_ok || !dmz_is_on()) return 0;
    { static int off = -1; if (off < 0) { const char *e = getenv("WZM_DMZ_NOGEARPATCH"); off = e && atoi(e) == 1; } if (off) { fprintf(stderr, "[moremodes] DMZ: class gear patch off (test)\n"); fflush(stderr); return 0; } }
    dmz_no_perks(code, len, 0);
    code[J1 + 1] = code[J1 + 2] = code[J2 + 1] = code[J2 + 2] = 0;
    o = A; Z1(0x31); ZN(dmz_isbot, 4); Z1(0x0e); Z1(END - (A + 8)); Z1(0); ZN(code + NONE, 5); Z1(0x1e); Z1(0x3b); Z1(0); Z1(1); Z1(2);   /* tactical (L0) = "none", lethal (L2) = L0 */
    fprintf(stderr, "[moremodes] DMZ: no grenades and no killstreak from the Warzone class at a spawn\n"); fflush(stderr);
    return 1;
}
/* [botperk] High Alert (perk "specialty_sixth_sense": a hint when an enemy looks at you) costs the more the more bots there are: one
 * loop (594c46bdbbc57ca3, func 0x395a) asks for every client that has the perk and every other client whether the other one
 * looks at it. With 64 bots that is 4096 checks a frame, 2026-12-19 a quarter of the server's time on the Ally, for a hint
 * on the screen that bots do not have. The loop's test "dvar && !isbot(client)" becomes "isbot(client): next client", then the dvar as before.
 * [perf] bot_high_alert = 1: as the game does it. */
static int bot_high_alert(uint8_t *code, int len, int before) {
    enum { A = 0x3a43, N = 14, NEXT = 0x3dfe }; static uint8_t orig[N]; static int saved; static const uint8_t is[3] = { 0x3b, 0x0d, 0x19 };
    if (!code || len < NEXT + 16) return 0;
    if (before) {
        if (saved) memcpy(code + A, orig, N);
        else if (!memcmp(code + A, is, 3) && code[A + 5] == 0x3a && code[A + 6] == 0x1d && code[A + 7] == 1 && code[A + 10] == 0x96 && code[A + 11] == 0x66) { memcpy(orig, code + A, N); saved = 1; }
        else { fprintf(stderr, "[botperk] the perk script looks different, left as it is\n"); fflush(stderr); }
        return saved;
    }
    extern int rt_setting_int(const char *, const char *, int); if (!saved || rt_setting_int("perf", "bot_high_alert", 0)) return 0;
    uint8_t b[4], f[3]; memcpy(b, code + A + 6, 4); memcpy(f, code + A + 11, 3); uint16_t r = NEXT - (A + 9); int o = A;
    Z1(0x3b); Z1(5); ZN(b, 4); Z1(0x0e); ZN(&r, 2); Z1(0x3b); Z1(0x0d); ZN(f, 3);
    fprintf(stderr, "[botperk] High Alert is for players only\n"); fflush(stderr);
    return 1;
}
/* [botperk] DMZ grunts do not wander: a bot without a goal of its own asks for a random place on the map (1aaa79412e7bc206, func
 * 0x1a72: a search over the whole map, 2026-12-19 8 % of the server's time with 64 grunts). A grunt's post comes from lab_offline.c
 * with a stronger goal, so the place was refused and the next turn searched again. In DMZ the function ends with 0 (no place) at once. */
static int dmz_no_wander(uint8_t *code, int len, int before) {
    enum { A = 0x1a74 }; static int saved;
    if (!code || len < 0x1ac4) return 0;
    if (before) {
        if (saved) code[A] = 0x50;
        else if (code[A - 2] == 0x41 && code[A - 1] == 0x51 && code[A] == 0x50 && code[A + 9] == 0x16 && code[A + 10] == 50 && code[0x1abe] == 0x71) saved = 1;
        else { fprintf(stderr, "[botperk] the wander script looks different, left as it is\n"); fflush(stderr); }
        return saved;
    }
    if (!saved || !dmz_is_on()) return 0;
    code[A] = 0x28;
    fprintf(stderr, "[botperk] DMZ: grunts look for no random places\n"); fflush(stderr);
    return 1;
}
/* [poinfil] (2026-12-22) No match intros (infils) in the Lab areas of Verdansk (Storage Town 101, Vacant 102). They run with the game's
 * locale 0, so infil_init (462bda75ffa6b33d) does not leave out the intros of the other areas. One of them has no registered type
 * there: its seat count is undefined and the loop that adds the seats does not end, so the script variable store ran full ("DEV ERROR
 * 5225") a few seconds into the match (Kill Confirmed, 5 bots: 169,301 seats; Team Deathmatch is left out by the script itself).
 * The function has its own way out, "getdvarint( infilSkip, 0 ) == 1" (7194076ab4888f2b). The match rules set that dvar to 0 at every
 * match start, so not the dvar but the value it is compared with changes: 1 becomes 0. */
static int poi_no_infils(uint8_t *code, int len, int before) {
    static const uint8_t pat[] = { 0x51, 0x88, 0x2b, 0x8f, 0x88, 0xb4, 0x6a, 0x07, 0x94, 0x71, 0x1d, 0x02 };   /* 0, the dvar, getdvarint (2 arguments) */
    static int at = -1; extern int poi_lab_area(void);
    if (!code || len < 32) return 0;
    if (before) {
        if (at >= 0) { if (at < len) code[at] = 1; return 1; }
        for (int i = 0; i + 17 <= len; i++) if (!memcmp(code + i, pat, sizeof pat) && code[i + 14] == 0x16 && code[i + 15] == 1 && code[i + 16] == 0x10) { at = i + 15; return 1; }
        fprintf(stderr, "[poinfil] the intro script looks different, left as it is\n"); fflush(stderr);
        return 0;
    }
    if (at < 0 || at >= len || !poi_lab_area()) return 0;
    code[at] = 0;
    fprintf(stderr, "[poinfil] no match intros in this area\n"); fflush(stderr);
    return 1;
}
/* [dmzhold] The raid waits for players who are still loading (Ally 2026-12-22: the first start after an update took 41 s of the raid's
 * clock to load; the infil had long gone, the game killed the player on arrival and the raid was over). gamelogic.gsc
 * (184c00af74e45f30), prematchperiod: 0x25bb is "if level.skipprematch { while !level.players.size waitframe; .. }", off in DMZ, right
 * before the notify "prematch_started" that starts the infil and the countdown. In DMZ it becomes
 *   0x25bb  push byte 1; if false jump 0x2630; waitframe; jump back to 0x25bb
 * and lab_offline.c dmz_hold_tick turns the 1 into 0 when everybody is in. The file bytes go back before every link. */
static uint8_t *volatile dmz_hold_at; volatile int rt_dmz_hold_gen;
int rt_dmz_holding(void) { return dmz_hold_at != NULL; }
void rt_dmz_hold_end(void) { uint8_t *p = dmz_hold_at; dmz_hold_at = NULL; if (p && !IsBadWritePtr(p - 1, 8) && p[-1] == 0x16 && p[0] == 1 && p[1] == 0x66) p[0] = 0; }
static int dmz_hold_script(uint8_t *code, int len, int before) {
    enum { A = 0x25bb, END = 0x2630 }; static uint8_t orig[13]; static int saved;
    if (!code || len < END + 16) return 0;
    if (before) {
        dmz_hold_at = NULL;
        if (!saved && code[A] == 0x6e && code[A + 9] == 0x99 && code[A + 10] == 0x66 && code[A + 11] == 0x68 && !code[A + 12] && code[A + 13] == 0x6e && code[A + 22] == 0x21 && code[A + 23] == 0x0e && code[A + 26] == 0x6c && code[A + 27] == 0x1b && code[A + 28] == 0x11 && !code[A + 29]) { memcpy(orig, code + A, sizeof orig); saved = 1; }
        else if (saved) memcpy(code + A, orig, sizeof orig);
        else { fprintf(stderr, "[dmzhold] the match script looks different, a raid does not wait for loading players\n"); fflush(stderr); }
        return saved;
    }
    const char *e = getenv("WZM_DMZ_NOHOLD"); if (!saved || !dmz_is_on() || (e && atoi(e))) return 0;
    static const uint8_t hold[9] = { 0x16, 1, 0x66, (END - (A + 5)) & 0xff, (END - (A + 5)) >> 8, 0x6c, 0x1b, 9, 0 };
    memcpy(code + A, hold, sizeof hold); rt_dmz_hold_gen++; __sync_synchronize(); dmz_hold_at = code + A + 1;
    fprintf(stderr, "[dmzhold] the raid waits for players who are still loading\n"); fflush(stderr);
    return 1;
}
int rt_havoc_script(uint64_t name, uint8_t *code, int len, int before) {
    if (!before && (havoc_gun_at || havoc_crank_at)) { char w[40]; snprintf(w, sizeof w, "after linking %016llx", (unsigned long long)name); havoc_patch_check(w); }
    if (name == 0x1aaa79412e7bc206ull) return dmz_no_wander(code, len, before);
    if (name == 0x594c46bdbbc57ca3ull) return bot_high_alert(code, len, before);
    if (name == 0x462bda75ffa6b33dull) return poi_no_infils(code, len, before);
    if (name == 0x1e4a61db11011446ull && code && !before && len > 0x11300 && code[0x112cf] == 0x1d && code[0x112d0] == 1) { memcpy(dmz_isbot, code + 0x112cf, 4); dmz_isbot_ok = 1; dmz_builtins(code, len); }
    if (name == 0x062b082b02843be8ull) return dmz_no_class_gear(code, len, before);
    if ((name == 0x5c0063ab6b81303full || name == 0x164622eb2b0f5390ull) && code) { dmz_marks_src(name, code, len, before); return 0; }
    if (name == 0x552b8e4ea5ff7df1ull) return dmz_chest_pass(code, len, before);
    if (name == 0x5cefbbf3a6a9a8b0ull) return dmz_chest_auto(code, len, before);
    if (name == 0x7e52b56769fa7774ull) return dmz_grunt_drops(code, len, before);
    if (name == 0x4c9f3a24feabde1full) return dmz_grunt_dies(code, len, before);
    if (name == 0x1174abedbefe9adaull) return dmz_radiation(code, len, before);
    if (name == 0x4480c6ce37b2bdf3ull) { dmz_loot_host(code, len, before); dmz_bag_own(code, len, before); return dmz_script(code, len, before); }
    if (name == 0x070b5255e06b3968ull) return before ? 0 : dmz_loot_routine(code, len);
    if (name == 0x5307834cd39b435cull) return dmz_exfil(code, len, before);
    if (name == 0x1e4a61db11011446ull) dmz_no_pistol_perk(code, len, before);   /* [dmzperk] */
    if (name == 0x1e4a61db11011446ull || name == 0x5bab271917698dc4ull) return dmz_respawn(name, code, len, before);
    if (name == 0x498b9015fc4a2548ull) return dmz_teams(code, len, before);
    if (name == 0x184c00af74e45f30ull) return dmz_hold_script(code, len, before);   /* [dmzhold] */
    if (name == 0x07c40fa80892a721ull) return dmz_vest_own(code, len, before);
    if (name == 0x344020c171ec72d5ull) return dmz_lobby_team(code, len, before);
    if (name == 0x2d9d24f7c63ac143ull) return dmz_backpack(code, len, before);
    if (name == 0x13f6d1136f0a1b51ull) { int g = havoc_script_gun(code, len, before); return havoc_script_cats(code, len, before) | g; }
    if (name == 0x6ca75ce7fe1aac52ull) return havoc_script_crank(code, len, before);
    return 0;
}
static void script_dvar_havoc(void) {
    extern const char *rt_setting(const char *, const char *, const char *);
    havoc_patch_check("Havoc start");
    enum { SLOTS = 5 };
    static uint8_t node[SLOTS + 5][0x58] __attribute__((aligned(16)));
    static int state = -1, own, cap; static char mods[256];
    int on = havoc_want;
    if (on < 0 || on == state || (state < 0 && !on)) return;
    if (state < 0) {
        int r = script_dvar_link(node[SLOTS], 0x8b0f39deac448892ull, 0, NULL);
        if (!r) return;
        own = r > 0;
        const char *a = rt_setting("game", "br_havoc_first", "60"), *b = rt_setting("game", "br_havoc_next", "45"), *m = rt_setting("debug", "havoc_mods", ""), *q = rt_setting("game", "br_havoc_slots", "3");
        int first = a ? atoi(a) : 60, next = b ? atoi(b) : 45, slots = q ? atoi(q) : 3;
        if (first < 0 || first > 3600) first = 60;
        if (next < 0 || next > 3600) next = 45;
        if (slots < 1 || slots > SLOTS) slots = 3;
        script_dvar_link(node[SLOTS + 2], 0x2f01a491b1940657ull, slots, NULL);
        script_dvar_link(node[SLOTS + 4], 0x4d3688d73dc9735cull, 0, "mp/havoc_mods_mgl.csv");
        cap = script_dvar_link(node[SLOTS + 3], 0xb7318d7f06303895ull, 0, NULL) > 0;
        for (int i = 0; i < SLOTS; i++) {
            uint64_t h = ((0x02e0f43adf003f32ull ^ (uint64_t)('0' + i)) * 0x10000000233ull);
            script_dvar_link(node[i], h, i ? next : first, NULL);
        }
        snprintf(mods, sizeof mods, "%s", m ? m : "");
        static uint8_t offn[0x58] __attribute__((aligned(16)));
        const char *off = havoc_off_list(mods);
        if (off[0]) script_dvar_link(offn, 0xd3324e2adafbcfa9ull, 0, off);
        if (mods[0]) {   /* test list; with it the script's own debug prints (ammo feeder, lucky killstreak, semtex surprise) */
            static uint8_t dbg[3][0x58] __attribute__((aligned(16))); static const uint64_t dh[3] = { 0xda5503bd54dfb308ull, 0xdbd2a5053cb970a0ull, 0xf8dd1815d5d00129ull };
            script_dvar_link(node[SLOTS + 1], 0x92ba7af7f3ea78b0ull, 0, mods);
            for (int i = 0; i < 3; i++) script_dvar_link(dbg[i], dh[i], 1, NULL);
        }
        fprintf(stderr, "[havoc] script dvars registered%s: %d slots, first modifier after %d s, then every %d s%s%s\n", own ? "" : " (the switch is the game's own: left alone)", slots, first, next, mods[0] ? ", from the first spawn: " : "", mods);
        fprintf(stderr, "[havoc] modifiers that are off: %s\n", off[0] ? off : "none"); fflush(stderr);
    }
    if (own) script_dvar_int(node[SLOTS], on);
    if (cap) script_dvar_int(node[SLOTS + 3], on);   /* no 1.08x cap: only in a Havoc match */
    state = on;
    fprintf(stderr, "[havoc] script dvar 8b0f39deac448892 (Havoc) = %d\n", on); fflush(stderr);
}
/* [brsplash] The black screen after the own squad is out (Battle Royale, until the match ended): the end screen widget
 * (mobilebrbink.lua PlayVideo) asks int dvar dd208e4b059eae0f. Set = the "squad eliminated" / placement splash
 * (EndGameTakeoverScreen), which closes itself and goes on to the match summary. Missing = the older black exfil screen,
 * which nothing ever closes. Online the playlist set it; offline nobody registers it. The only script that reads it is
 * br.gsc (1e4a61db11011446) at the match end: with 1 it leaves out its own 2 s fade to black.
 * [game] br_end_splash = 0 leaves the dvar alone. */
static void script_dvar_end_splash(void) {
    extern const char *rt_setting(const char *, const char *, const char *);
    static uint8_t node[0x58] __attribute__((aligned(16)));
    static int done;
    if (done) return;
    const char *v = rt_setting("game", "br_end_splash", "1");
    if (v && atoi(v) == 0) { done = 1; return; }
    int r = script_dvar_link(node, 0xdd208e4b059eae0full, 1, NULL);
    if (!r) return;
    done = 1;
    fprintf(stderr, "[brsplash] dvar dd208e4b059eae0f (end splash instead of the black exfil screen) %s\n", r > 0 ? "= 1" : "is already registered: left alone"); fflush(stderr);
}
/* [bitparty] Bit Party / 8-Bit: the game's own mode, all of it behind script int dvar 4753586a2ac8718f = 1 (decoded
 * 2026-12-16). The scripts of Team Deathmatch, Kill Confirmed, Domination and Hardpoint ask it: everybody plays one of four
 * voxel operators (18a132aeee23136e: axis Price / Farah, allies Ghost / Soap), a kill makes the own head bigger (three
 * sizes, 4c9f3a24feabde1f, HUD omnvar ui_voxel_head_size) and a bigger head scores more and captures faster. Online the
 * playlist set it; offline nobody registers it. 1 only in a Bit Party match (command "bitparty:0|1" of the match start in
 * defaultLua.lua); not registered at all before the first one. */
static volatile int bitparty_want;
void rt_bitparty_set(int on) { bitparty_want = on != 0; }
static void script_dvar_bitparty(void) {
    static uint8_t node[0x58] __attribute__((aligned(16)));
    static int state = -1;   /* -1 not registered, -2 the game has its own, else the value */
    int on = bitparty_want;
    if (state == -2 || on == state || (state < 0 && !on)) return;
    if (state < 0) {
        int r = script_dvar_link(node, 0x4753586a2ac8718full, 1, NULL);
        if (!r) return;
        if (r < 0) { state = -2; fprintf(stderr, "[bitparty] script dvar 4753586a2ac8718f is already registered: left alone\n"); fflush(stderr); return; }
    } else script_dvar_int(node, on);
    state = on;
    fprintf(stderr, "[bitparty] script dvar 4753586a2ac8718f (Bit Party) = %d\n", on); fflush(stderr);
}
/* [moremodes] Add-ons of the normal Battle Royale modes that 3.10 carries complete, each behind one script int dvar that only
 * the online playlist set (decoded 2026-12-16): High Voltage / "shock and awe" (br_alt_mode_shock), Arcade Royale
 * (br_alt_mode_arcade_royale), Arms Race (br_alt_mode_arms_race), juggernaut drops (4f0e283905a1b329). The match start in
 * defaultLua.lua names the one it wants ("modesw:<name>" or "modesw:none"); the others are 0. Not registered at all before
 * the first such match. */
static const struct { const char *name; uint64_t h; } mode_sw[] = {
    { "shock", 0xda0ef9f1792a1dd6ull }, { "arcade", 0xc9c26bc31266dadbull },
    { "armsrace", 0x4424ca8b4ba52855ull }, { "juggdrops", 0x050ca64a29054ba4ull } };
enum { NMODESW = sizeof mode_sw / sizeof mode_sw[0] };
static volatile int mode_sw_want = -1;
/* The buy stations (br_armory_kiosk.gsc) sell the set of mp/buyStation/buyStationDefs.csv that script string dvar
 * f8e5c3daa6c01012 names, "purchases" without it. The table has a ready set for most of these modes (shock_mgl,
 * arcade_royale, plunder_mgl, ...): "modesw:<switch>,<set>". Arms Race (br_alt_mode_arms_race) changes the set during the
 * match: string dvar d29a39db193366b3 lists the set ids (column 0: mgl_arms_race1..5 = 167..171), 9bcad531e37e189f is the
 * time to the first change and 6d65b9271397b983 the time between changes, in s (1 without it). */
static char mode_kiosk[40] = "purchases";
static volatile int mode_kiosk_want, mode_kc_want;
/* A third field names the mode's script: "modesw:<switch>,<set>,<script>" = scripts/mp/gametypes/br_gametype_<script>.gsc.
 * ingame_br lists only 11 of the mode scripts (plunder, champion, zxp, ...) and the game loads just those; rt.c (hook
 * 0x2599d14) puts this one in place of br_gametype_aladdin, which WZM never uses. 0 = leave the list alone. */
volatile uint64_t rt_mode_script;
void rt_mode_switch(const char *arg) {
    int w = -1; char name[96]; snprintf(name, sizeof name, "%s", arg);
    char *set = strchr(name, ','); if (set) *set++ = 0;
    char *scr = set ? strchr(set, ',') : NULL; if (scr) *scr++ = 0;
    uint64_t sh = 0;
    if (scr && *scr) {
        char p[128]; snprintf(p, sizeof p, "scripts/mp/gametypes/br_gametype_%s.gsc", scr);
        sh = 0x47F5817A5EF961BAull; for (const char *q = p; *q; q++) sh = (sh ^ (uint64_t)(int64_t)*q) * 0x100000001B3ull;
        sh &= 0x7fffffffffffffffull;
    }
    rt_mode_script = sh;
    snprintf(mode_kiosk, sizeof mode_kiosk, "%s", set && *set ? set : "purchases");
    if (set && *set) mode_kiosk_want = 1;
    if (!strcmp(name, "killcount")) mode_kc_want = 1;
    for (int i = 0; i < NMODESW; i++) if (!strcmp(name, mode_sw[i].name)) w = i;
    mode_sw_want = w;
}
static void script_dvar_modesw(void) {
    /* Plunder / Blood Money write their cash goal (1000 x 10 x 100) into script dvar 163241713430bfed for the HUD; nothing
     * registers it offline, the HUD showed "$0m" */
    static uint8_t gnode[0x58] __attribute__((aligned(16))); static int gst;
    if (mode_kiosk_want && !gst) { gst = script_dvar_link(gnode, 0x163241713430bfedull, 1000000, NULL);
        if (gst) { fprintf(stderr, "[modesw] cash goal dvar: %s\n", gst > 0 ? "registered" : "the game has its own"); fflush(stderr); } }
    static uint8_t node[NMODESW][0x58] __attribute__((aligned(16)));
    static int state[NMODESW];   /* 0 not registered, 1 off, 2 on, -1 the game has its own */
    int w = mode_sw_want;
    static uint8_t kn[0x58] __attribute__((aligned(16))), an[3][0x58] __attribute__((aligned(16)));
    static int kst, ast;
    if (mode_kiosk_want && !kst) {
        int r = script_dvar_link(kn, 0xf8e5c3daa6c01012ull, 0, mode_kiosk);
        if (!r) return;
        kst = r; fprintf(stderr, "[modesw] buy station set dvar: %s, \"%s\"\n", r > 0 ? "registered" : "the game has its own", mode_kiosk); fflush(stderr);
    }
    /* Kill Count (br_gametype_killcount.gsc, read by nothing else): the eliminations that close circle 1, 2, ... (a227ecc6...)
     * and the eliminations per step of the closing (de0f84c5...), lists with spaces; without them the circle never moves.
     * 9492326e... = its "[KC]" log lines. */
    static uint8_t kc[3][0x58] __attribute__((aligned(16))); static int kcst;
    if (mode_kc_want && !kcst) {
        const char *l = getenv("WZM_KC_KILLS"), *t = getenv("WZM_KC_STEPS");
        int r = script_dvar_link(kc[0], 0xa227ecc64b7b23d3ull, 0, l && *l ? l : "6 5 4 4 3 3 2 2");
        if (!r) return;
        script_dvar_link(kc[1], 0xde0f84c5aa3ad3c5ull, 0, t && *t ? t : "2 2 2 2 1 1 1 1");
        if (getenv("WZM_KC_LOG")) script_dvar_link(kc[2], 0x9492326eca0d6dc1ull, 1, NULL);
        kcst = r; fprintf(stderr, "[modesw] Kill Count lists %s\n", r > 0 ? "registered" : "are the game's own"); fflush(stderr);
    }
    if (w == 2 && !ast) {
        int r = script_dvar_link(an[0], 0xd29a39db193366b3ull, 0, "168,169,170,171,167");
        if (!r) return;
        script_dvar_link(an[1], 0x9bcad531e37e189full, 120, NULL); script_dvar_link(an[2], 0x6d65b9271397b983ull, 120, NULL);
        ast = r; fprintf(stderr, "[modesw] Arms Race list %s\n", r > 0 ? "registered" : "is the game's own"); fflush(stderr);
    }
    for (int i = 0; i < NMODESW; i++) {
        int on = i == w;
        if (state[i] < 0 || (state[i] ? state[i] == on + 1 : !on)) continue;
        if (!state[i]) {
            int r = script_dvar_link(node[i], mode_sw[i].h, 1, NULL);
            if (!r) return;
            if (r < 0) { state[i] = -1; fprintf(stderr, "[modesw] script dvar %016llx (%s) is already registered: left alone\n", (unsigned long long)mode_sw[i].h, mode_sw[i].name); fflush(stderr); continue; }
        } else script_dvar_int(node[i], on);
        state[i] = on + 1;
        fprintf(stderr, "[modesw] script dvar %016llx (%s) = %d\n", (unsigned long long)mode_sw[i].h, mode_sw[i].name, on); fflush(stderr);
    }
}
/* [infil] The Warzone intro type, script string dvar 2f5821f46995d1e2 (br_infils_common.gsc, decompiled 2026-12-10): ""
 * means "ac130" = br_infils_ac130.gsc, the console cargo-plane scene whose models / anims WZM does not ship (black screen
 * with the hands, then a white fade). "chopper" = br_infils_mi8.gsc, the Mi-8 squad scene (all its models / anims are in
 * the Rebirth and Verdansk map zones); "ac130_v0" = the C130 redux scene. Online the playlist set it; offline nobody
 * registers it, so it is registered here like the vest plates above, from a copy of a script string dvar node
 * (type 10 at +0x15, string pointers at +0x28 / +0x38 / +0x48). [game] br_infil: "auto" (default) = the C130 redux scene
 * ("ac130_v0", the plane; its model is in mp_mgl_verdansk_base) on Verdansk and the Mi-8 on every other map (Rebirth has
 * no C130 model), switched per match by rt_infil_map() from the match start (lab_offline.c); a fixed value is used on
 * every map; "default" = leave the dvar alone. (User 2026-12-10: "verdansk should use a plane".) */
static uint8_t infil_node[0x58] __attribute__((aligned(16)));
/* [infil] br_infils_legacy.gsc runs the whole infil itself (C130 intro video, the C130 redux squad scene, its own orbit
 * cams) when script int dvar 0c4a4576c5ca4960 is 1 (WZM 2.x Verdansk); the newer "ac130_v0" scene of br_infils_common
 * plays the same cargo-hold scene but its orbit cam comes out upside down here. Registered with 0 next to the string
 * dvar and set to 1 per match on Verdansk by rt_infil_map (br_infil = auto; WZM_BR_INFIL_VD=ac130_v0 picks the newer one). */
static uint8_t infil_legacy_node[0x58] __attribute__((aligned(16)));
static int infil_auto;
static void script_dvar_strings(void) {
    extern uint64_t rt_img_base;
    enum { NODE = 0x58 };
    static const uint64_t h = 0x2f5821f46995d1e2ull;
    static int done; static char val[32];
    uint8_t *node = infil_node;
    if (done || !rt_img_base) return;
    if (!val[0]) {
        extern const char *rt_setting(const char *, const char *, const char *);
        const char *e = getenv("WZM_BR_INFIL"); const char *v = e ? e : rt_setting("game", "br_infil", "auto");
        snprintf(val, sizeof val, "%s", v && *v ? v : "auto");
        if (!strcmp(val, "default")) { done = 1; return; }
        if (!strcmp(val, "auto")) { infil_auto = 1; snprintf(val, sizeof val, "chopper"); }
    }
    if (!dvar_bucket_find(0xa4a924fe160f08c6ull)) return;   /* dvar registry not filled yet */
    if (dvar_bucket_find(h)) { done = 1; fprintf(stderr, "[infil] script dvar %016llx is already registered: left alone\n", (unsigned long long)h); fflush(stderr); return; }
    memset(node, 0, NODE);
    *(uint64_t *)node = h;
    node[0x11] = 0x01; node[0x12] = 0x08; node[0x14] = 0x02; node[0x15] = 0x0a;   /* flags 0x00080100, script string dvar */
    *(const char **)(node + 0x28) = val; *(const char **)(node + 0x38) = val; *(const char **)(node + 0x48) = val;
    volatile uint64_t *bucket = (volatile uint64_t *)(uintptr_t)(rt_img_base + 0x626ccd8) + (h % 0x36fc);
    *(volatile uint64_t *)(node + 8) = *bucket;
    __sync_synchronize();
    *bucket = (uint64_t)(uintptr_t)node;
    if (infil_auto && !dvar_bucket_find(0x0c4a4576c5ca4960ull)) {   /* the legacy switch: a script int dvar node, 0 */
        static const uint8_t tpl[0x58] = {
            0x0b,0xc7,0x04,0xe7,0xf0,0xbe,0x39,0xde, 0,0,0,0,0,0,0,0, 0x00,0x01,0x08,0x00, 0x02,0x05,0x00,0x00,
            0x00,0x00,0x00,0x80, 0xff,0xff,0xff,0x7f, 0xda,0xbb,0x01,0x00,0x00,0x00,0x00,0x00,
            0x02,0,0,0,0,0,0,0, 0x00,0x01,0x08,0x00,0,0,0,0, 0x02,0,0,0,0,0,0,0, 0x00,0x01,0x08,0x00,0,0,0,0,
            0x02,0,0,0,0,0,0,0, 0x00,0x01,0x08,0x00,0,0,0,0 };
        uint8_t *n = infil_legacy_node; const uint64_t hl = 0x0c4a4576c5ca4960ull;
        memcpy(n, tpl, sizeof tpl);
        *(uint64_t *)n = hl; *(int32_t *)(n + 0x28) = 0; *(int32_t *)(n + 0x38) = 0; *(int32_t *)(n + 0x48) = 0;
        volatile uint64_t *b2 = (volatile uint64_t *)(uintptr_t)(rt_img_base + 0x626ccd8) + (hl % 0x36fc);
        *(volatile uint64_t *)(n + 8) = *b2;
        __sync_synchronize();
        *b2 = (uint64_t)(uintptr_t)n;
    }
    done = 1;
    fprintf(stderr, "[infil] script dvar %016llx (Warzone intro type) registered offline = \"%s\"%s\n", (unsigned long long)h, val, infil_auto ? " (auto: per map)" : ""); fflush(stderr);
}
/* [botrarity] The bot operators (2026-12-15): scripts/mp/teams.gsc builds the bots' operator and skin lists from the
 * operators whose project (operators.csv column 32) is in "shared_iw9_t10" + the words of script string dvar
 * 98c5cadf936aeb15. Online the playlist sets it ("mgl", the 21 Mobile operators); offline nothing did, so no operator
 * matched and every bot wore the default fireteam body. Registered here as "mgl", like the infil dvar above (the
 * script's setdvarifuninitialized keeps it). The skin lists per bot difficulty: lab_offline.c bot_rarity.inc.
 * [game] bot_operators = 1 (default) / 0 off (leave it unregistered). */
static uint8_t botops_node[0x58] __attribute__((aligned(16)));
static void script_dvar_botops(void) {
    extern uint64_t rt_img_base; extern int rt_setting_int(const char *, const char *, int);
    static const uint64_t h = 0x98c5cadf936aeb15ull;
    static int done; static char val[] = "mgl";
    if (done || !rt_img_base) return;
    if (!rt_setting_int("game", "bot_operators", 1)) { done = 1; return; }
    if (!dvar_bucket_find(0xa4a924fe160f08c6ull)) return;   /* dvar registry not filled yet */
    if (dvar_bucket_find(h)) { done = 1; fprintf(stderr, "[bots] script dvar %016llx is already registered: left alone\n", (unsigned long long)h); fflush(stderr); return; }
    uint8_t *node = botops_node;
    memset(node, 0, sizeof botops_node);
    *(uint64_t *)node = h;
    node[0x11] = 0x01; node[0x12] = 0x08; node[0x14] = 0x02; node[0x15] = 0x0a;   /* flags 0x00080100, script string dvar */
    *(const char **)(node + 0x28) = val; *(const char **)(node + 0x38) = val; *(const char **)(node + 0x48) = val;
    volatile uint64_t *bucket = (volatile uint64_t *)(uintptr_t)(rt_img_base + 0x626ccd8) + (h % 0x36fc);
    *(volatile uint64_t *)(node + 8) = *bucket;
    __sync_synchronize();
    *bucket = (uint64_t)(uintptr_t)node;
    done = 1;
    fprintf(stderr, "[bots] script dvar %016llx (bot operator projects) registered offline = \"%s\"\n", (unsigned long long)h, val); fflush(stderr);
}
/* [brpolish] Plates from the dead (2026-12-17, Luka: "plates still do not drop"): the BR death drop (br_pickups.gsc
 * 7e52b56769fa7774 dropbrhealthpack) drops the victim's plate pouch, and at least level._id_2B27FF18B10AD519 plates
 * (script int dvar 28d450f7f28644b7, read by armor.gsc init). Bots never carry plates in their pouch, and offline the
 * minimum was never registered (0), so a dead bot dropped none. Registered here like the vest plates.
 * [game] br_death_plates (default 3; 0 = leave the dvar alone). */
static void script_dvar_death_plates(void) {
    extern int rt_setting_int(const char *, const char *, int);
    static uint8_t node[0x58] __attribute__((aligned(16)));
    static int done, dmz = -1;
    int v = rt_setting_int("game", "br_death_plates", 3);
    if (done == 2) { int d = dmz_is_on(); if (d != dmz) { dmz = d; *(volatile int32_t *)(node + 0x28) = *(volatile int32_t *)(node + 0x38) = d ? 0 : v; } return; }   /* DMZ has its own drops: grunts leave plates only at times */
    if (done) return;
    if (v <= 0 || v > 10) { done = 1; return; }
    int r = script_dvar_link(node, 0x28d450f7f28644b7ull, v, NULL);
    if (!r) return;
    done = r > 0 ? 2 : 1;
    fprintf(stderr, "[brpolish] script dvar 28d450f7f28644b7 (plates every death drops at least) %s %d\n", r > 0 ? "registered offline =" : "is already registered, left alone; wanted", v); fflush(stderr);
}
/* normal Battle Royale or Resurgence (BR sub-mode "", "aladdin", "resurgence_mgl"), not Zombie Rounds */
static int br_plain_mode(void) {
    extern int lab_zr_far(void);
    const uint8_t *sub = dvar_bucket_find(0x7611a2790a0bf7feull);
    const char *v = sub ? *(const char *const volatile *)(sub + 0x28) : NULL;
    if (v && IsBadReadPtr((void *)(uintptr_t)v, 16)) v = NULL;
    return (!v || !*v || !strncmp(v, "aladdin", 8) || !strncmp(v, "resurgence_mgl", 15)) && !lab_zr_far();
}
/* [contracts] The contract tablets of Battle Royale (tester SB, 2026-12-23: "the missions don't work"). The scripts carry two
 * contract systems, script int dvar 82bde055b11e6698 picks one: 1 = br_quest_util (3acf1c0ebaf602f2), the one with the mobile
 * tablets brloot_<type>_tablet_mgl, the only ones in the map; 0 (nobody registers it offline) = the console one (64acb6ce534155b7),
 * whose table mp/br_contracts.csv names other tablets and has no code for Domination: picking a tablet up did nothing.
 * 1 only in normal Battle Royale and Resurgence (sub-mode "", "aladdin", "resurgence_mgl") and not in Zombie Rounds; every other
 * mode keeps 0 (DMZ switches the contracts off by name and would run half of the system). TRAINING writes its own 0.
 * [game] br_contracts (default 1; 0 = leave the dvar alone). Same in wzm_android.js. */
static void script_dvar_contracts(void) {
    extern int rt_setting_int(const char *, const char *, int);
    static uint8_t node[0x58] __attribute__((aligned(16)));
    static int state = -1;   /* -1 not registered, -2 leave alone, else the value */
    if (state == -2) return;
    int on = br_plain_mode();
    if (on == state) return;
    if (state < 0) {
        if (!rt_setting_int("game", "br_contracts", 1)) { state = -2; return; }
        int r = script_dvar_link(node, 0x82bde055b11e6698ull, on, NULL);
        if (!r) return;
        if (r < 0) { state = -2; fprintf(stderr, "[contracts] script dvar 82bde055b11e6698 is already registered: left alone\n"); fflush(stderr); return; }
    } else script_dvar_int(node, on);
    state = on;
    fprintf(stderr, "[contracts] script dvar 82bde055b11e6698 (mobile contract tablets) = %d\n", on); fflush(stderr);
}
/* [brpack] Bought armor plates never arrived (tester SB, 2026-12-23): the money was gone and so was the plate you carried. The
 * scripts run with the console backpack on unless script int dvar 19fae1aad58e8c50 is 1 (nobody registers it offline); the buy
 * station then puts plates into that backpack, which the mobile menus don't show, and leaves the plate slot at 0. With 1 bought
 * plates go into the slot and the ones that don't fit are dropped at the station. Only in normal Battle Royale and Resurgence:
 * DMZ needs its backpack, the other modes stay as they are. Read once at the start of a match (1e4a61db11011446).
 * [game] br_no_backpack (default 1; 0 = leave the dvar alone). Same in wzm_android.js. */
static void script_dvar_backpack(void) {
    extern int rt_setting_int(const char *, const char *, int);
    static uint8_t node[0x58] __attribute__((aligned(16)));
    static int state = -1;   /* -1 not registered, -2 leave alone, else the value */
    if (state == -2) return;
    int on = br_plain_mode();
    if (on == state) return;
    if (state < 0) {
        if (!rt_setting_int("game", "br_no_backpack", 1)) { state = -2; return; }
        int r = script_dvar_link(node, 0x19fae1aad58e8c50ull, on, NULL);
        if (!r) return;
        if (r < 0) { state = -2; fprintf(stderr, "[brpack] script dvar 19fae1aad58e8c50 is already registered: left alone\n"); fflush(stderr); return; }
    } else script_dvar_int(node, on);
    state = on;
    fprintf(stderr, "[brpack] script dvar 19fae1aad58e8c50 (console backpack off) = %d\n", on); fflush(stderr);
}
/* [locale] The playable area of a big map for the multiplayer modes: script dvar 06beec004cdf37c0 (getlocaleid(),
 * scripts/cp_mp/utility/game_utility.gsc): getdvarint N > 0 = "locale_N" (spawns, out-of-bounds and objectives of that
 * area only), 0 = none (whole map). Online the playlist set it (the Verdansk POI maps: locale 11 = Boneyard). Offline it
 * is registered on the first match that asks for a locale (the Lab's POI map entries, start line field "locale") and set
 * per match by rt_locale_set(); other matches get "" (the game's own unregistered value reads the same). A STRING dvar
 * node (type 10): some reader takes it as a string; an int node with 11 crashed (the value used as a char *).
 * [game] mp_locale (dev) overrides it for Verdansk multiplayer matches. (2026-12-10) */
static uint8_t locale_node[0x58] __attribute__((aligned(16)));
static char locale_val[4][12];
static uint8_t *volatile locale_np;   /* the node in use (ours, or the game's own) */
void rt_locale_set(const char *map, int mp, int id) {
    extern uint64_t rt_img_base;
    const uint64_t h = 0x06beec004cdf37c0ull;
    extern const char *rt_setting(const char *, const char *, const char *);
    const char *dv = rt_setting("game", "mp_locale", "0"); int od = dv ? atoi(dv) : 0;
    if (od > 0 && mp && map && strstr(map, "verdansk")) id = od;
    if (!mp) id = 0;
    if (!locale_np) {
        if (id <= 0) return;   /* never asked for: leave the dvar unregistered */
        if (!rt_img_base || !dvar_bucket_find(0xa4a924fe160f08c6ull)) return;
        uint8_t *g = dvar_bucket_find(h);
        if (g) {   /* the game registered it itself (scripts set it on the first multiplayer load): adopt its node */
            uint8_t t = g[0x15];
            fprintf(stderr, "[locale] script dvar %016llx already registered by the game (type %u, value %s): adopted\n", (unsigned long long)h, t,
                    t == 0x0a && *(const char **)(g + 0x28) ? *(const char **)(g + 0x28) : "-"); fflush(stderr);
            if (t != 0x0a && t != 0x05) return;
            locale_np = g;
        } else {
        uint8_t *n = locale_node; memset(n, 0, 0x58);
        n[0x11] = 0x01; n[0x12] = 0x08; n[0x14] = 0x02; n[0x15] = 0x0a;   /* flags 0x00080100, script string dvar */
        snprintf(locale_val[0], sizeof locale_val[0], "%d", id);
        *(const char **)(n + 0x28) = locale_val[0]; *(const char **)(n + 0x38) = locale_val[0]; *(const char **)(n + 0x48) = locale_val[0];
        *(uint64_t *)n = h;
        volatile uint64_t *b = (volatile uint64_t *)(uintptr_t)(rt_img_base + 0x626ccd8) + (h % 0x36fc);
        *(volatile uint64_t *)(n + 8) = *b;
        __sync_synchronize();
        *b = (uint64_t)(uintptr_t)n;
        fprintf(stderr, "[locale] script dvar %016llx (multiplayer locale) registered offline; %s: locale %d\n", (unsigned long long)h, map ? map : "?", id); fflush(stderr);
        locale_np = n;
        return;
        }
    }
    if (!locale_np) return;
    if (locale_np[0x15] == 0x05) {   /* an int node (the game's own registration) */
        *(volatile int32_t *)(locale_np + 0x28) = id > 0 ? id : 0;
        fprintf(stderr, "[locale] %s: locale %d (int)\n", map ? map : "?", id); fflush(stderr);
        return;
    }
    static int slot; slot = (slot + 1) % 4;   /* a fresh buffer: readers may still hold the old one */
    if (id > 0) snprintf(locale_val[slot], sizeof locale_val[slot], "%d", id); else locale_val[slot][0] = 0;
    const char *sv = locale_val[slot];
    *(const char *volatile *)(locale_np + 0x28) = sv;   /* current value only: latched / reset stay as registered */
    fprintf(stderr, "[locale] %s: locale %d\n", map ? map : "?", id); fflush(stderr);
}
/* [rumble] Rumble on Verdansk (BR sub-mode "rumble_mgl", br_gametype_rumble_mgl.gsc 070b5255e06b3968): two teams with
 * respawns inside one area's circle. The script picks the area itself only when level.mapname is mp_don3_mobile /
 * mp_mgl_verdansk (offline it falls back to "default": center (300, -800), r 6000), so the area's circle is handed over
 * in the two dvars the "default" location reads: vector 839699cbb2161bef (center, a string "x y z") and int
 * cbc36a93cb715198 (radius). Registered as script string dvars on the first Rumble match (or the game's own nodes
 * adopted), set per match from the BR start line's 4th field (area name or "random"); other BR matches put the script's
 * defaults back. (2026-12-10) */
static uint8_t rumble_node[2][0x58] __attribute__((aligned(16)));
static uint8_t *volatile rumble_np[2];
static char rumble_val[2][4][40];
static void rumble_dvar(int k, uint64_t h, const char *v) {
    extern uint64_t rt_img_base;
    if (!rumble_np[k]) {
        uint8_t *g = dvar_bucket_find(h);
        if (g) {
            fprintf(stderr, "[rumble] script dvar %016llx already registered by the game (type %u): adopted\n", (unsigned long long)h, g[0x15]); fflush(stderr);
            if (g[0x15] != 0x0a) return;
            rumble_np[k] = g;
        } else {
            uint8_t *n = rumble_node[k]; memset(n, 0, 0x58);
            n[0x11] = 0x01; n[0x12] = 0x08; n[0x14] = 0x02; n[0x15] = 0x0a;   /* flags 0x00080100, script string dvar */
            snprintf(rumble_val[k][0], sizeof rumble_val[k][0], "%s", v);
            *(const char **)(n + 0x28) = rumble_val[k][0]; *(const char **)(n + 0x38) = rumble_val[k][0]; *(const char **)(n + 0x48) = rumble_val[k][0];
            *(uint64_t *)n = h;
            volatile uint64_t *b = (volatile uint64_t *)(uintptr_t)(rt_img_base + 0x626ccd8) + (h % 0x36fc);
            *(volatile uint64_t *)(n + 8) = *b;
            __sync_synchronize();
            *b = (uint64_t)(uintptr_t)n;
            rumble_np[k] = n;
            return;
        }
    }
    static int slot[2]; slot[k] = (slot[k] + 1) % 4;
    snprintf(rumble_val[k][slot[k]], sizeof rumble_val[k][0], "%s", v);
    *(const char *volatile *)(rumble_np[k] + 0x28) = rumble_val[k][slot[k]];
}
void rt_rumble_set(const char *area) {   /* area: NULL = not a Rumble match */
    extern uint64_t rt_img_base;
    static const struct { const char *name; float x, y, z; int r; } A[] = {
        { "don3_storage", -25639.f, 7915.f, 0.f, 6500 }, { "don3_port", 35537.f, -27378.f, -100.f, 6800 },
        { "don3_quarry", 32144.39f, 39857.07f, 840.f, 6500 }, { "don3_lumber", 51038.12f, 4310.12f, 110.01f, 6000 },
        { "don3_boneyard", -26702.f, -11100.f, 859.58f, 6700 }, { "don3_farm", 47179.25f, -11917.13f, 727.4f, 6500 },
        { "don3_downtown", 24565.11f, -14769.64f, 957.91f, 6500 }, { "don3_promeast", -5339.72f, -21986.91f, 124.43f, 6500 },
    };
    const uint64_t hc = 0x839699cbb2161befull, hr = 0xcbc36a93cb715198ull;
    if (!area || !*area) {   /* back to the script's own defaults (only if we touched them) */
        if (rumble_np[0]) rumble_dvar(0, hc, "300 -800 0");
        if (rumble_np[1]) rumble_dvar(1, hr, "6000");
        return;
    }
    if (!rt_img_base || !dvar_bucket_find(0xa4a924fe160f08c6ull)) return;
    int n = (int)(sizeof A / sizeof *A), i = -1;
    for (int j = 0; j < n; j++) if (!strcmp(area, A[j].name) || !strcmp(area, A[j].name + 5)) i = j;
    if (i < 0) i = (int)((unsigned)time(NULL) * 2654435761u >> 16) % n;   /* "random" */
    char c[40], r[16];
    snprintf(c, sizeof c, "%.2f %.2f %.2f", A[i].x, A[i].y, A[i].z); snprintf(r, sizeof r, "%d", A[i].r);
    rumble_dvar(0, hc, c); rumble_dvar(1, hr, r);
    fprintf(stderr, "[rumble] area %s (asked \"%s\"): center %s, radius %s\n", A[i].name, area, c, r); fflush(stderr);
}
/* [infil] per match (lab_offline.c, local and online BR starts): with br_infil = auto, Verdansk gets the C130 plane */
void rt_infil_map(const char *map) {
    static const char plane[] = "ac130_v0", heli[] = "chopper";
    if (!infil_auto || !*(volatile uint64_t *)infil_node || !map) return;
    const char *v = strstr(map, "verdansk") ? plane : heli;
    const char *vd = getenv("WZM_BR_INFIL_VD"); int legacy = strstr(map, "verdansk") && !(vd && !strcmp(vd, "ac130_v0"));
    if (*(volatile uint64_t *)infil_legacy_node) { volatile int32_t *li = (volatile int32_t *)(infil_legacy_node + 0x28); li[0] = legacy; li[4] = legacy; li[8] = legacy; }
    *(const char *volatile *)(infil_node + 0x28) = v; *(const char *volatile *)(infil_node + 0x38) = v; *(const char *volatile *)(infil_node + 0x48) = v;
    fprintf(stderr, "[infil] intro for %s: %s%s\n", map, v, legacy ? " (legacy C130 sequence)" : ""); fflush(stderr);
}
#ifdef _WIN32
static DWORD WINAPI quit_watch(LPVOID unused) {
    (void)unused;
    for (;;) {
        for (int i = 0; i < 5; i++) { Sleep(100); hc_tick(); }   /* [helmetcam] */
        if (!rt_img_base) continue;   /* the game image is not in memory yet (slow disk): everything below reads it. One start ended here on 2026-12-24 (br_plain_mode) */
        dvar_overrides();
        script_dvar_defaults();
        script_dvar_strings();
        omni_tick(); omni_clips_tick(); omni_log_start(); tpp_tick();   /* [omni] [tpp] */
        script_dvar_zombies();   /* [zxp] */ script_dvar_zr_far();   /* [zrounds] */
        script_dvar_night();   /* [rain] */
        script_dvar_dmz_vest(); script_dvar_dmz_bag();   /* [moremodes] */
        script_dvar_havoc();   /* [havoc] */
        script_dvar_end_splash();   /* [brsplash] */
        script_dvar_bitparty();   /* [bitparty] */
        script_dvar_modesw();   /* [moremodes] */
        script_dvar_botops();   /* [botrarity] */
        script_dvar_death_plates();   /* [brpolish] */
        script_dvar_contracts();   /* [contracts] */
        script_dvar_backpack();   /* [brpack] */
#if WZM_OLDMAPS
        oldmap_umbra();
#endif /* WZM_OLDMAPS */
#if WZM_DEV
        if (GetFileAttributesA("wzm_dvardump.flag") != INVALID_FILE_ATTRIBUTES) dvar_dump();
        if (GetFileAttributesA("wzm_dvarset.flag") != INVALID_FILE_ATTRIBUTES) dvar_set_file();
        /* development: wzm_setting.flag lines "<section> <key> <value>" change settings in memory (not saved), live */
        if (GetFileAttributesA("wzm_setting.flag") != INVALID_FILE_ATTRIBUTES) {
            extern int rt_setting_set(const char *, const char *, const char *);
            FILE *t = fopen("wzm_setting.flag", "rb"); char l[300], sec[64], key[64], val[128];
            if (t) { while (fgets(l, sizeof l, t)) if (sscanf(l, "%63s %63s %127s", sec, key, val) == 3) { rt_setting_set(sec, key, val); if (!strcmp(key, "render_scale")) { extern void rt_gfx_request_resize(void); rt_gfx_request_resize(); } fprintf(stderr, "[settings] %s.%s = %s (live, not saved)\n", sec, key, val); } fclose(t); }
            DeleteFileA("wzm_setting.flag");
        }
        { extern volatile int rt_shot_request; if (GetFileAttributesA("wzm_shot.flag") != INVALID_FILE_ATTRIBUTES) { DeleteFileA("wzm_shot.flag"); rt_shot_request = 1; } }
        if (GetFileAttributesA("wzm_rdoc.flag") != INVALID_FILE_ATTRIBUTES) {   /* RenderDoc frame capture (game started by WZM-RDoc.bat) */
            DeleteFileA("wzm_rdoc.flag");
            HMODULE rm = GetModuleHandleA("renderdoc.dll"); void **api = NULL;
            int (*getapi)(int, void **) = rm ? (int (*)(int, void **))(void *)GetProcAddress(rm, "RENDERDOC_GetAPI") : NULL;
            if (!getapi || getapi(10000, (void **)&api) != 1 || !api) fprintf(stderr, "[rdoc] RenderDoc is not loaded in this process (start the game with WZM-RDoc.bat)\n");
            else { CreateDirectoryA("rdoc", NULL); ((void (*)(const char *))api[11])("rdoc/wzm"); ((void (*)(void))api[15])();   /* SetCaptureFilePathTemplate, TriggerCapture */
                   fprintf(stderr, "[rdoc] capture of the next frame requested (rdoc\\wzm_*.rdc)\n"); }
            fflush(stderr);
        }
        if (GetFileAttributesA("wzm_trace.flag") != INVALID_FILE_ATTRIBUTES) { DeleteFileA("wzm_trace.flag"); extern volatile int rt_trace_request; rt_trace_request = 1; }
        if (GetFileAttributesA("wzm_dynstate.flag") != INVALID_FILE_ATTRIBUTES) { DeleteFileA("wzm_dynstate.flag"); extern void rt_dynstate_report(void); rt_dynstate_report(); }
        /* development: wzm_peek.flag lines "<guest hex address> <dword count>" print guest memory as 32-bit words
         * to peek_out.txt (appended, with a timestamp), for watching game globals during a run */
        /* development: wzm_poke.flag lines "<@absolute hex | image offset hex> <float>" write a float (aim experiments) */
        if (GetFileAttributesA("wzm_poke.flag") != INVALID_FILE_ATTRIBUTES) {
            FILE *t = fopen("wzm_poke.flag", "rb"); char ln[120];
            while (t && fgets(ln, sizeof ln, t)) { int ab = ln[0] == '@'; unsigned long long pa = 0; float pv = 0;
                if (sscanf(ln + ab, "%llx %f", &pa, &pv) == 2 && pa) { if (!ab && pa < rt_img_base) pa += rt_img_base;
                    if (!IsBadWritePtr((void *)(uintptr_t)pa, 4)) { *(volatile float *)(uintptr_t)pa = pv; fprintf(stderr, "[dev] poke %#llx = %g\n", pa, pv); } } }
            if (t) fclose(t); DeleteFileA("wzm_poke.flag");
        }
        if (GetFileAttributesA("wzm_memfind.flag") != INVALID_FILE_ATTRIBUTES) { DeleteFileA("wzm_memfind.flag"); extern void rt_vk_memfind(void); rt_vk_memfind(); }
        if (GetFileAttributesA("wzm_peek.flag") != INVALID_FILE_ATTRIBUTES) {
            FILE *t = fopen("wzm_peek.flag", "rb"), *o = fopen("peek_out.txt", "ab"); char l[200]; unsigned long long a; unsigned n;
            if (t && o) { fprintf(o, "== %lu ms\n", (unsigned long)GetTickCount());
                while (fgets(l, sizeof l, t)) if (sscanf(l, "%llx %u", &a, &n) == 2) {
                    if (n > 64) n = 64; fprintf(o, "%llx:", a);
                    for (unsigned i = 0; i < n; i++) { uint32_t w = 0; { uint64_t ad = a >= rt_img_base ? a + 4 * i : IMG(a + 4 * i); SIZE_T got = 0; ReadProcessMemory(GetCurrentProcess(), (void *)(uintptr_t)ad, &w, 4, &got); } fprintf(o, " %08x", w); }
                    fprintf(o, "\n"); } }
            if (t) fclose(t); if (o) fclose(o);
            DeleteFileA("wzm_peek.flag");
        }
        /* development: wzm_scan.flag - find a float in the image's writable data by how it changes (the view angles for
         * mouse aim). Lines: "reset" (every aligned float with |v| <= 400 is a candidate; snapshot), "diff <min> <max> <mode>"
         * (change d since the last snapshot, wrapped to +-180: mode 0 keep |d| <= min (unchanged), 2 any min<=|d|<=max,
         * 1 d > 0, -1 d < 0, 3 same sign as the last kept change, 4 opposite sign; then a new snapshot), "list <n>" and
         * "add <hex image offset> <float>" (adds to the float). Output: scan_out.txt. */
        if (GetFileAttributesA("wzm_scan.flag") != INVALID_FILE_ATTRIBUTES) {
            static float *snap; static int8_t *cand; static uint64_t lo, n;   /* n floats from image offset lo */
            FILE *t = fopen("wzm_scan.flag", "rb"), *o = fopen("scan_out.txt", "ab"); char l[200];
            if (!lo) { const uint8_t *b = (const uint8_t *)(uintptr_t)rt_img_base; uint64_t phoff = *(const uint64_t *)(b + 0x20); uint16_t phnum = *(const uint16_t *)(b + 0x38);
                       uint64_t w = ~0ull; for (int i = 0; i < phnum; i++) { const uint8_t *ph = b + phoff + 56 * i; uint32_t ty = *(const uint32_t *)ph, fl = *(const uint32_t *)(ph + 4); uint64_t va = *(const uint64_t *)(ph + 16);
                           if (ty == 1 && (fl & 2) && va < w) w = va; }
                       lo = w & ~0xfffull; { extern uint64_t rt_img_size_get(void); n = (rt_img_size_get() - lo) / 4; } }
            while (t && o && fgets(l, sizeof l, t)) {
                volatile float *m = (volatile float *)(uintptr_t)(rt_img_base + lo); float a, b2; int mode; unsigned cnt; unsigned long long off;
                if (!strncmp(l, "reset", 5)) {
                    if (!snap) { snap = (float *)VirtualAlloc(NULL, n * 4, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); cand = (int8_t *)VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); }
                    uint64_t k = 0; for (uint64_t i = 0; i < n; i++) { float v = m[i]; snap[i] = v; cand[i] = (v == v && fabsf(v) <= 400.0f && v != 0.0f) ? 1 : 0; k += cand[i] != 0; }
                    fprintf(o, "reset: image +%llx, %llu floats, %llu candidates\n", (unsigned long long)lo, (unsigned long long)n, (unsigned long long)k);
                } else if (snap && sscanf(l, "diff %f %f %d", &a, &b2, &mode) == 3) {
                    uint64_t k = 0;
                    for (uint64_t i = 0; i < n; i++) { if (!cand[i]) continue; float v = m[i], d = v - snap[i]; snap[i] = v;
                        if (!(v == v) || fabsf(v) > 400.0f) { cand[i] = 0; continue; }
                        while (d > 180) d -= 360; while (d < -180) d += 360; float ad = fabsf(d); int keep;
                        switch (mode) { case 0: keep = ad <= a; break; case 1: keep = ad >= a && ad <= b2 && d > 0; break; case -1: keep = ad >= a && ad <= b2 && d < 0; break;
                            case 3: keep = ad >= a && ad <= b2 && (cand[i] == 1 || (cand[i] == 2) == (d > 0)); break;
                            case 4: keep = ad >= a && ad <= b2 && (cand[i] == 1 || (cand[i] == 2) == (d < 0)); break;
                            default: keep = ad >= a && ad <= b2; }
                        if (!keep) { cand[i] = 0; continue; }
                        if (mode != 0) cand[i] = d > 0 ? 2 : 3;
                        k++; }
                    fprintf(o, "diff %g %g %d: %llu left\n", a, b2, mode, (unsigned long long)k);
                } else if (snap && sscanf(l, "list %u", &cnt) == 1) {
                    unsigned c = 0; for (uint64_t i = 0; i < n && c < cnt; i++) if (cand[i]) { fprintf(o, "  +%llx = %g (%c)\n", (unsigned long long)(lo + 4 * i), m[i], cand[i] == 2 ? '+' : cand[i] == 3 ? '-' : '?'); c++; }
                } else if (sscanf(l, "add %llx %f", &off, &a) == 2) {
                    float old = 0, nv; SIZE_T got = 0; void *ad = (void *)(uintptr_t)(rt_img_base + off);
                    if (ReadProcessMemory(GetCurrentProcess(), ad, &old, 4, &got) && got == 4) { nv = old + a; WriteProcessMemory(GetCurrentProcess(), ad, &nv, 4, &got); fprintf(o, "add +%llx: %g -> %g\n", off, old, nv); }
                }
            }
            if (o) { fflush(o); fclose(o); } if (t) fclose(t);
            DeleteFileA("wzm_scan.flag");
        }
        /* development: wzm_hscan.flag - the same over all committed read-write memory (heap too), by value range:
         * "hnew <lo> <hi>" collects every aligned float in [lo, hi] (ReadProcessMemory, so freed pages are skipped),
         * "hkeep <lo> <hi>" keeps the candidates now in [lo, hi], "hlist <n>" writes them (absolute and image-relative). */
        if (GetFileAttributesA("wzm_hscan.flag") != INVALID_FILE_ATTRIBUTES) {
            static uint64_t *hc; static size_t hn, hcap = (size_t)40 << 20; static float *buf;
            FILE *t = fopen("wzm_hscan.flag", "rb"), *o = fopen("scan_out.txt", "ab"); char l[200]; float a, b2; unsigned cnt;
            if (!hc) { hc = (uint64_t *)VirtualAlloc(NULL, hcap * 8, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); buf = (float *)VirtualAlloc(NULL, 1 << 20, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); }
            while (t && o && hc && buf && fgets(l, sizeof l, t)) {
                if (sscanf(l, "hnew %f %f", &a, &b2) == 2) {
                    hn = 0; uint64_t bytes = 0; MEMORY_BASIC_INFORMATION mi; uint8_t *p = NULL;
                    while (VirtualQuery(p, &mi, sizeof mi) == sizeof mi) {
                        uint8_t *rb = (uint8_t *)mi.BaseAddress; SIZE_T rs = mi.RegionSize;
                        if (mi.State == MEM_COMMIT && (mi.Type == MEM_PRIVATE) && (mi.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) && !(mi.Protect & PAGE_GUARD)
                            && !(rb <= (uint8_t *)hc && (uint8_t *)hc < rb + rs) && !(rb <= (uint8_t *)buf && (uint8_t *)buf < rb + rs)) {
                            for (SIZE_T off = 0; off < rs; off += 1 << 20) {
                                SIZE_T want = rs - off < (1 << 20) ? rs - off : (1 << 20), got = 0;
                                if (!ReadProcessMemory(GetCurrentProcess(), rb + off, buf, want, &got)) continue;
                                bytes += got;
                                for (SIZE_T i = 0; i < got / 4 && hn < hcap; i++) { float v = buf[i]; if (v >= a && v <= b2) hc[hn++] = (uint64_t)(uintptr_t)(rb + off) + 4 * i; }
                            }
                        }
                        p = rb + rs; if ((uint64_t)(uintptr_t)p >= 0x7ffffffff000ull) break;
                    }
                    fprintf(o, "hnew %g %g: %llu MB scanned, %llu candidates%s\n", a, b2, (unsigned long long)(bytes >> 20), (unsigned long long)hn, hn >= hcap ? " (FULL)" : "");
                } else if (sscanf(l, "hkeep %f %f", &a, &b2) == 2) {
                    size_t k = 0; for (size_t i = 0; i < hn; i++) { float v; SIZE_T got = 0;
                        if (ReadProcessMemory(GetCurrentProcess(), (void *)(uintptr_t)hc[i], &v, 4, &got) && got == 4 && v >= a && v <= b2) hc[k++] = hc[i]; }
                    hn = k; fprintf(o, "hkeep %g %g: %llu left\n", a, b2, (unsigned long long)hn);
                } else if (sscanf(l, "hadd %llx %f", &(unsigned long long){0}, &a) == 2) {
                    unsigned long long ad = 0; sscanf(l, "hadd %llx", &ad); float old = 0, nv; SIZE_T got = 0;
                    if (ReadProcessMemory(GetCurrentProcess(), (void *)(uintptr_t)ad, &old, 4, &got) && got == 4) { nv = old + a; WriteProcessMemory(GetCurrentProcess(), (void *)(uintptr_t)ad, &nv, 4, &got); fprintf(o, "hadd %llx: %g -> %g\n", ad, old, nv); }
                    else fprintf(o, "hadd %llx: not readable\n", ad);
                } else if (sscanf(l, "hlist %u", &cnt) == 1) {
                    for (size_t i = 0; i < hn && i < cnt; i++) { float v = 0; SIZE_T got = 0; ReadProcessMemory(GetCurrentProcess(), (void *)(uintptr_t)hc[i], &v, 4, &got);
                        long long rel = (long long)(hc[i] - rt_img_base); fprintf(o, "  %llx (img %s%llx) = %g\n", (unsigned long long)hc[i], rel < 0 ? "-" : "+", (unsigned long long)(rel < 0 ? -rel : rel), v); }
                }
            }
            if (o) { fflush(o); fclose(o); } if (t) fclose(t);
            DeleteFileA("wzm_hscan.flag");
        }
        if (GetFileAttributesA("wzm_watch.flag") != INVALID_FILE_ATTRIBUTES) watch_file();
        if (GetFileAttributesA("wzm_calib.flag") != INVALID_FILE_ATTRIBUTES) calib_file();
        if (GetFileAttributesA("wzm_quit.flag") != INVALID_FILE_ATTRIBUTES) {
            DeleteFileA("wzm_quit.flag");
            fprintf(stderr, "[boot] wzm_quit.flag found: exiting\n"); fflush(stderr);
            { extern void rt_pgo_flush(const char *); rt_pgo_flush("quit flag"); }
            TerminateProcess(GetCurrentProcess(), 0);
        }
#endif
    }
    return 0;
}
#else   /* Linux: the same 0.5 s loop for the [dvars] overrides (and the development flag files) */
static void *quit_watch(void *unused) {
    (void)unused;
    for (;;) {
        usleep(500000);
        if (!rt_img_base) continue;   /* as on Windows */
        dvar_overrides();
        script_dvar_defaults();
        script_dvar_strings();
        omni_tick(); omni_clips_tick(); omni_log_start(); tpp_tick();   /* [omni] [tpp] */
        script_dvar_zombies();   /* [zxp] */ script_dvar_zr_far();   /* [zrounds] */
        script_dvar_night();   /* [rain] */
        script_dvar_dmz_vest(); script_dvar_dmz_bag();   /* [moremodes] */
        script_dvar_havoc();   /* [havoc] */
        script_dvar_end_splash();   /* [brsplash] */
        script_dvar_bitparty();   /* [bitparty] */
        script_dvar_modesw();   /* [moremodes] */
        script_dvar_botops();   /* [botrarity] */
        script_dvar_death_plates();   /* [brpolish] */
        script_dvar_contracts();   /* [contracts] */
        script_dvar_backpack();   /* [brpack] */
#if WZM_OLDMAPS
        oldmap_umbra();
#endif /* WZM_OLDMAPS */
#if WZM_DEV
        if (access("wzm_dvardump.flag", F_OK) == 0) dvar_dump();
        if (access("wzm_dvarset.flag", F_OK) == 0) dvar_set_file();
        if (access("wzm_quit.flag", F_OK) == 0) {
            unlink("wzm_quit.flag");
            fprintf(stderr, "[boot] wzm_quit.flag found: exiting\n"); fflush(stderr);
            { extern void rt_pgo_flush(const char *); rt_pgo_flush("quit flag"); }
            _exit(0);
        }
#endif
    }
    return NULL;
}
#endif
/* Periodic heavy work off the main loop (which pumps the looper and delivers keyboard / mouse / controller input):
 * the profiler's 1 s sampling and the pipeline-cache save used to freeze input for a second or more. */
#ifdef _WIN32
static volatile LONG bg_busy_min, bg_busy_prof;
static DWORD WINAPI bg_minute_thread(LPVOID a) { (void)a; extern void rt_pcache_save(void); extern void rt_pgo_flush(const char *);
    rt_pcache_save(); rt_pgo_flush("every minute"); InterlockedExchange(&bg_busy_min, 0); return 0; }
static DWORD WINAPI bg_prof_thread(LPVOID a) { (void)a; rt_dump_threads(); { const char *e = getenv("WZM_PROFILE_STACKS"); rt_sample_threads(e && *e ? 2000 : 1000); } extern void rt_imp_prof_report(void); rt_imp_prof_report();
    InterlockedExchange(&bg_busy_prof, 0); return 0; }
static volatile LONG bg_busy_freeze;
static DWORD WINAPI bg_freeze_thread(LPVOID a) { (void)a; extern void rt_freeze_stacks(void); rt_dump_threads(); rt_freeze_stacks(); InterlockedExchange(&bg_busy_freeze, 0); return 0; }
static void bg_freeze(void) { if (InterlockedExchange(&bg_busy_freeze, 1) == 0) { HANDLE t = CreateThread(NULL, 0, bg_freeze_thread, NULL, 0, NULL); if (t) CloseHandle(t); else bg_busy_freeze = 0; } }
void rt_bg_minute(void) { if (InterlockedExchange(&bg_busy_min, 1) == 0) { HANDLE t = CreateThread(NULL, 0, bg_minute_thread, NULL, 0, NULL); if (t) CloseHandle(t); else bg_busy_min = 0; } }
void rt_bg_profile(void) { if (InterlockedExchange(&bg_busy_prof, 1) == 0) { HANDLE t = CreateThread(NULL, 0, bg_prof_thread, NULL, 0, NULL); if (t) CloseHandle(t); else bg_busy_prof = 0; } }
#else
void rt_bg_minute(void) { extern void rt_pcache_save(void); rt_pcache_save(); }
void rt_bg_profile(void) { rt_dump_threads(); rt_sample_threads(1000); }
static void bg_freeze(void) { rt_bg_profile(); }
#endif
/* [freeze] (2026-12-22: 1 start of 22 stopped making pictures while the menu loaded, one core busy, and the log did not say where) Called every 10 s with the
 * number of pictures so far: none for 20 s (90 s before the first one, a first start installs content) -> who waits for what and what the busy threads do go
 * into the log. Twice per freeze, 20 s apart, at most 6 times per run; not while the window is minimized. [debug] freeze_log = 0: off,
 * 2 = a test: once after 60 s although pictures come. */
void rt_freeze_check(long long frames, double t) {
    static long long last = -1; static double since; static int said, total; extern int rt_setting_int(const char *, const char *, int);
#ifdef _WIN32
    { extern void *rt_window_hwnd(void); HWND h = (HWND)rt_window_hwnd(); if (h && IsIconic(h)) last = -1; }
#endif
    if (!total && t > 60 && rt_setting_int("debug", "freeze_log", 1) == 2) { total++; fprintf(stderr, "[freeze] test (freeze_log = 2): what the threads are doing\n"); fflush(stderr); bg_freeze(); return; }
    if (frames != last) { if (said && last >= 0) fprintf(stderr, "[freeze] pictures again after %.0f s\n", t - since); last = frames; since = t; said = 0; return; }
    double gap = t - since; if (said >= 2 || total >= 6 || gap < (frames ? 19.5 : 89.5) + said * 20 || !rt_setting_int("debug", "freeze_log", 1)) return;
    said++; total++; fprintf(stderr, "[freeze] no new picture for %.0f s (%lld so far): what the threads are doing\n", gap, frames); fflush(stderr); bg_freeze();
}
/* [device] lines at the top of wzm_log.txt (2026-12-05): what the PC is, so a bug report shows the CPU, GPU, RAM,
 * Windows version, screen and disk without asking. Only reads: registry, CPUID, DXGI (dxgi.dll loaded at run time),
 * display settings, disk and power status. */
#ifdef _WIN32
#include <cpuid.h>
#define COBJMACROS
#include <dxgi.h>
static void dev_reg_str(HKEY root, const char *key, const char *name, char *out, DWORD n) {
    out[0] = 0; DWORD sz = n - 1, type = 0;
    if (RegGetValueA(root, key, name, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, &type, out, &sz) != ERROR_SUCCESS) out[0] = 0;
    out[n - 1] = 0;
}
static DWORD dev_reg_dword(HKEY root, const char *key, const char *name) {
    DWORD v = 0, sz = sizeof v; if (RegGetValueA(root, key, name, RRF_RT_REG_DWORD, NULL, &v, &sz) != ERROR_SUCCESS) v = 0; return v;
}
static void dev_trim(char *s) {   /* CPUID brand strings are padded with spaces */
    char *p = s; while (*p == ' ') p++; if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s); while (n && (s[n - 1] == ' ' || s[n - 1] == '\r' || s[n - 1] == '\n')) s[--n] = 0;
    for (char *q = s; *q; q++) while (q[0] == ' ' && q[1] == ' ') memmove(q, q + 1, strlen(q));
}
static void rt_log_device(void) {
    char a[256], b[256], c2[128];
    /* the port's version (output\WZM\wzm.exe -> ..\..\version.txt) */
    { char p[MAX_PATH + 32]; DWORD n = GetModuleFileNameA(NULL, p, MAX_PATH); char *s = n ? strrchr(p, '\\') : NULL; a[0] = 0;
      if (s) { strcpy(s, "\\..\\..\\version.txt"); FILE *f = fopen(p, "rb"); if (f) { if (!fgets(a, sizeof a, f)) a[0] = 0; fclose(f); } }
      dev_trim(a); fprintf(stderr, "[device] WZM port %s%s\n", a[0] ? a : "(no version.txt)",
#ifdef WZM_RELEASE
              ", release build"
#else
              ", development build"
#endif
              ); }
    /* Windows (or Wine / Proton) */
    { const char *nt = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
      dev_reg_str(HKEY_LOCAL_MACHINE, nt, "ProductName", a, sizeof a); dev_reg_str(HKEY_LOCAL_MACHINE, nt, "DisplayVersion", b, sizeof b);
      DWORD ubr = dev_reg_dword(HKEY_LOCAL_MACHINE, nt, "UBR");
      typedef LONG (WINAPI *RtlGetVersion_t)(OSVERSIONINFOW *); HMODULE ntdll = GetModuleHandleA("ntdll.dll");
      OSVERSIONINFOW v; memset(&v, 0, sizeof v); v.dwOSVersionInfoSize = sizeof v;
      RtlGetVersion_t gv = ntdll ? (RtlGetVersion_t)(void *)GetProcAddress(ntdll, "RtlGetVersion") : NULL; if (gv) gv(&v);
      /* the registry still says "Windows 10" on Windows 11: build 22000 and up is 11 */
      if (v.dwBuildNumber >= 22000 && !strncmp(a, "Windows 10", 10)) a[8] = '1', a[9] = '1';
      fprintf(stderr, "[device] OS: %s %s (build %lu.%lu)", a[0] ? a : "Windows", b, (unsigned long)v.dwBuildNumber, (unsigned long)ubr);
      typedef const char *(*wine_ver_t)(void); wine_ver_t wv = ntdll ? (wine_ver_t)(void *)GetProcAddress(ntdll, "wine_get_version") : NULL;
      if (wv) fprintf(stderr, ", Wine %s", wv());
      fprintf(stderr, "\n"); }
    /* the machine (handhelds and laptops show their model here) */
    { const char *bios = "HARDWARE\\DESCRIPTION\\System\\BIOS";
      dev_reg_str(HKEY_LOCAL_MACHINE, bios, "SystemManufacturer", a, sizeof a); dev_reg_str(HKEY_LOCAL_MACHINE, bios, "SystemProductName", b, sizeof b);
      dev_reg_str(HKEY_LOCAL_MACHINE, bios, "BIOSVersion", c2, sizeof c2);
      char bm[128], bp[128]; dev_reg_str(HKEY_LOCAL_MACHINE, bios, "BaseBoardManufacturer", bm, sizeof bm); dev_reg_str(HKEY_LOCAL_MACHINE, bios, "BaseBoardProduct", bp, sizeof bp);
      dev_trim(a); dev_trim(b); dev_trim(c2); dev_trim(bm); dev_trim(bp);
      fprintf(stderr, "[device] machine: %s %s%s%s%s%s%s%s%s\n", a[0] ? a : "?", b[0] ? b : "?", bp[0] ? " (board " : "", bm, bp[0] && bm[0] ? " " : "", bp,
              bp[0] ? ")" : "", c2[0] ? ", BIOS " : "", c2); }
    /* CPU: brand string, cores / threads, top speed, the vector extensions the code paths care about */
    { unsigned r[12] = {0}, eax, ebx, ecx, edx; char brand[49] = "";
      if (__get_cpuid(0x80000000, &eax, &ebx, &ecx, &edx) && eax >= 0x80000004) {
          for (unsigned i = 0; i < 3; i++) __get_cpuid(0x80000002 + i, &r[i * 4], &r[i * 4 + 1], &r[i * 4 + 2], &r[i * 4 + 3]);
          memcpy(brand, r, 48); brand[48] = 0; dev_trim(brand); }
      DWORD threads = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS), cores = 0, len = 0;
      GetLogicalProcessorInformationEx(RelationProcessorCore, NULL, &len);
      if (len) { char *buf = malloc(len);
          if (buf && GetLogicalProcessorInformationEx(RelationProcessorCore, (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)buf, &len))
              for (DWORD o = 0; o < len; ) { PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX e = (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)(buf + o); cores++; if (!e->Size) break; o += e->Size; }
          free(buf); }
      int avx2 = 0, avx512 = 0;   /* CPUID leaf 7 (EBX bit 5 / 16), checked directly */
      if (__get_cpuid_count(7, 0, &eax, &ebx, &ecx, &edx)) { avx2 = (ebx >> 5) & 1; avx512 = (ebx >> 16) & 1; }
      DWORD mhz = dev_reg_dword(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "~MHz");
      fprintf(stderr, "[device] CPU: %s, %lu cores / %lu threads, %lu MHz; AVX2 %s, AVX-512 %s\n", brand[0] ? brand : "?",
              (unsigned long)cores, (unsigned long)threads, (unsigned long)mhz,
              avx2 ? "yes" : "no", avx512 ? "yes" : "no"); }
    /* RAM and the page file */
    { MEMORYSTATUSEX m; memset(&m, 0, sizeof m); m.dwLength = sizeof m;
      if (GlobalMemoryStatusEx(&m))
          fprintf(stderr, "[device] RAM: %llu MB, %llu MB free now (%lu%% in use); commit limit %llu MB (RAM + page file)\n",
                  (unsigned long long)(m.ullTotalPhys >> 20), (unsigned long long)(m.ullAvailPhys >> 20), (unsigned long)m.dwMemoryLoad,
                  (unsigned long long)(m.ullTotalPageFile >> 20)); }
    /* GPUs (DXGI: name, IDs, dedicated / shared memory, driver version) */
    { HMODULE dx = LoadLibraryA("dxgi.dll");
      typedef HRESULT (WINAPI *cf_t)(REFIID, void **); cf_t cf = dx ? (cf_t)(void *)GetProcAddress(dx, "CreateDXGIFactory1") : NULL;
      static const GUID iid_factory1 = {0x770aae78, 0xf26f, 0x4dba, {0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87}};
      static const GUID iid_device = {0x54ec77fa, 0x1377, 0x44e6, {0x8c, 0x32, 0x88, 0xfd, 0x5f, 0x44, 0xc8, 0x4c}};
      IDXGIFactory1 *fac = NULL; int n = 0; char seen[8][192]; int nseen = 0;
      if (cf && SUCCEEDED(cf(&iid_factory1, (void **)&fac)) && fac) {
          IDXGIAdapter1 *ad = NULL;
          for (UINT i = 0; i < 8 && IDXGIFactory1_EnumAdapters1(fac, i, &ad) == S_OK; i++) {
              DXGI_ADAPTER_DESC1 d; memset(&d, 0, sizeof d);
              if (SUCCEEDED(IDXGIAdapter1_GetDesc1(ad, &d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
                  char name[128]; if (!WideCharToMultiByte(CP_UTF8, 0, d.Description, -1, name, sizeof name, NULL, NULL)) strcpy(name, "?");
                  char key[192]; snprintf(key, sizeof key, "%s|%04x|%04x|%llu", name, (unsigned)d.VendorId, (unsigned)d.DeviceId, (unsigned long long)d.DedicatedVideoMemory);
                  int dup = 0; for (int k = 0; k < nseen; k++) if (!strcmp(seen[k], key)) dup = 1;
                  if (dup) { IDXGIAdapter1_Release(ad); ad = NULL; continue; }
                  if (nseen < 8) strcpy(seen[nseen++], key);
                  LARGE_INTEGER umd; char drv[48] = "?";
                  if (SUCCEEDED(IDXGIAdapter1_CheckInterfaceSupport(ad, &iid_device, &umd)))
                      snprintf(drv, sizeof drv, "%u.%u.%u.%u", (unsigned)(umd.HighPart >> 16), (unsigned)(umd.HighPart & 0xffff),
                               (unsigned)((unsigned long)umd.LowPart >> 16), (unsigned)(umd.LowPart & 0xffff));
                  fprintf(stderr, "[device] GPU %d: %s (vendor %04x device %04x), %llu MB dedicated, %llu MB shared, driver %s\n", n, name,
                          (unsigned)d.VendorId, (unsigned)d.DeviceId, (unsigned long long)(d.DedicatedVideoMemory >> 20),
                          (unsigned long long)(d.SharedSystemMemory >> 20), drv);
                  n++;
              }
              IDXGIAdapter1_Release(ad); ad = NULL;
          }
          IDXGIFactory1_Release(fac);
      }
      if (!n) fprintf(stderr, "[device] GPU: not listed (no DXGI)\n"); }
    /* displays: resolution and refresh rate of every attached screen */
    { DISPLAY_DEVICEA dd; memset(&dd, 0, sizeof dd); dd.cb = sizeof dd;
      for (DWORD i = 0; i < 8 && EnumDisplayDevicesA(NULL, i, &dd, 0); i++, dd.cb = sizeof dd) {
          if (!(dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP)) continue;
          DEVMODEA dm; memset(&dm, 0, sizeof dm); dm.dmSize = sizeof dm;
          if (EnumDisplaySettingsA(dd.DeviceName, ENUM_CURRENT_SETTINGS, &dm))
              fprintf(stderr, "[device] display %s: %lux%lu at %lu Hz%s (%s)\n", dd.DeviceName, (unsigned long)dm.dmPelsWidth, (unsigned long)dm.dmPelsHeight,
                      (unsigned long)dm.dmDisplayFrequency, (dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) ? ", primary" : "", dd.DeviceString);
      }
      HDC dc = GetDC(NULL); if (dc) { fprintf(stderr, "[device] desktop scaling: %d dpi\n", GetDeviceCaps(dc, LOGPIXELSX)); ReleaseDC(NULL, dc); } }
    /* the game folder's drive, power */
    { ULARGE_INTEGER fr, tot; char cwd[MAX_PATH] = ".";
      if (!GetCurrentDirectoryA(sizeof cwd, cwd)) strcpy(cwd, ".");
      if (GetDiskFreeSpaceExA(cwd, &fr, &tot, NULL))
          fprintf(stderr, "[device] disk (%.3s): %llu GB free of %llu GB\n", cwd, (unsigned long long)(fr.QuadPart >> 30), (unsigned long long)(tot.QuadPart >> 30));
      SYSTEM_POWER_STATUS ps;
      if (GetSystemPowerStatus(&ps)) {
          if (ps.BatteryFlag == 128) fprintf(stderr, "[device] power: mains (no battery)\n");
          else fprintf(stderr, "[device] power: %s, battery %u%%%s\n", ps.ACLineStatus == 1 ? "plugged in" : ps.ACLineStatus == 0 ? "on battery" : "unknown",
                       ps.BatteryLifePercent == 255 ? 0 : ps.BatteryLifePercent, ps.SystemStatusFlag & 1 ? ", battery saver on" : "");
      } }
    fflush(stderr);
}
#else
static void rt_log_device(void) {}
#endif
#ifndef _WIN32
#include <sys/resource.h>
/* Linux: recompiled frames are larger than ARM ones, so the host threads need big stacks (the Windows build links with
 * --stack 256 MB). The main thread's stack and glibc's default thread stack both follow RLIMIT_STACK, which is fixed
 * when a program starts: raise it to 256 MB and start again (address space only; pages are used on demand). */
static void lx_big_stack(char **argv) {
    const rlim_t want = 256ull << 20; struct rlimit rl;
    if (getenv("WZM_STACK_SET") || getrlimit(RLIMIT_STACK, &rl) != 0) return;
    if (rl.rlim_cur == RLIM_INFINITY || rl.rlim_cur >= want) return;
    if (rl.rlim_max != RLIM_INFINITY && rl.rlim_max < want) { fprintf(stderr, "[boot] stack limit %llu MB (hard limit): run 'ulimit -s unlimited' if the game crashes\n", (unsigned long long)(rl.rlim_max >> 20)); return; }
    rl.rlim_cur = want;
    if (setrlimit(RLIMIT_STACK, &rl) != 0) return;
    setenv("WZM_STACK_SET", "1", 1);
    execv("/proc/self/exe", argv);   /* returns only on failure: carry on with the small stack */
}
#endif
/* [envdef] (#0089, 2026-12-16) The options the launcher sets for the game, as defaults of a release build. Started without
 * the launcher (wzm.exe itself or "Start WZM.bat") the game had none of them: it stopped at the first call into the
 * protector's run-time code ("fatal: call to unknown address", a line that is harmless with the launcher), skipped the
 * app's start tasks and ended by itself after 60 s. A variable that is already set always wins. A dev build keeps the bare
 * defaults (the test scripts choose); WZM_DEFAULTS=1 / 0 switches this on / off in any build. */
static void env_defaults(void) {
    const char *e = getenv("WZM_DEFAULTS");
    if (e && *e ? !strcmp(e, "0") : WZM_DEV) return;
    extern const char *rt_setting(const char *, const char *, const char *);
    const char *d[][2] = { { "WZM_RUN_SECONDS", "100000000" }, { "WZM_ZONE_SURVIVE", "1" }, { "WZM_NET_BLOCK", "codefusion" }, { "WZM_APP_TASKS", "1" },
        { "WZM_NO_EXIT", "1" }, { "WZM_UNKNOWN_CALL", "skip" }, { "WZM_DUMP_INDEX", "0" }, { "WZM_OFFLINE", strcmp(rt_setting("launcher", "offline", "1"), "0") ? "1" : "0" } };
    char set[256] = ""; size_t o = 0;
    for (size_t i = 0; i < sizeof d / sizeof d[0]; i++) if (!getenv(d[i][0])) {
#ifdef _WIN32
        _putenv_s(d[i][0], d[i][1]);
#else
        setenv(d[i][0], d[i][1], 1);
#endif
        o += (size_t)snprintf(set + o, sizeof set - o, " %s=%s", d[i][0] + 4, d[i][1]); if (o >= sizeof set) o = sizeof set - 1;
    }
    if (set[0]) fprintf(stderr, "[boot] started without the launcher, its options are used:%s\n", set);
}
int main(int argc, char **argv) {
    /* (2026-12-10) CLASSIC MAPS: the launcher builds a converted map from its recipe with "wzm.exe --oldmap <plan> <status>" (oldmap_tool.c) */
    if (argc >= 2 && !strcmp(argv[1], "--oldmap")) { extern int rt_oldmap_tool(int, char **); return rt_oldmap_tool(argc, argv); }
#ifndef _WIN32
    lx_big_stack(argv);
#else
    {   /* [restart] started by the game itself (shims_window.c rt_app_restart): first the old one has to be gone */
        const char *p = getenv("WZM_RESTART_AFTER"); unsigned long pid = p ? strtoul(p, NULL, 10) : 0;
        if (pid) { HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, pid); DWORD w = h ? WaitForSingleObject(h, 30000) : WAIT_OBJECT_0; if (h) CloseHandle(h);
            _putenv_s("WZM_RESTART_AFTER", ""); fprintf(stderr, "[restart] the game before (process %lu) %s\n", pid, w == WAIT_OBJECT_0 ? "has ended" : "is still running after 30 s"); fflush(stderr); }
    }
#endif
    env_defaults();
    { extern void rt_pgo_start(void); rt_pgo_start(); }
    { extern void rt_prefetch_start(void); rt_prefetch_start(); }   /* warm the content files the boot opens (shims_io.c) */
    /* the translated game code is built for x86-64-v3 (build.py GEN_ARCH): stop with a clear message on older CPUs
     * instead of an illegal-instruction crash. This file itself is built for the baseline. */
    __builtin_cpu_init();
    rt_log_device();   /* [device] lines: CPU, GPU, RAM, OS, screens, disk (before the CPU check, so an old CPU is in the log too) */
    if (!(__builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma") && __builtin_cpu_supports("bmi2"))) {
        const char *msg = "This build needs a CPU with AVX2, FMA and BMI2 (Intel Haswell / AMD Excavator or newer).";
        fprintf(stderr, "[boot] %s\n", msg);
#ifdef _WIN32
        MessageBoxA(NULL, msg, "Warzone Mobile (PC)", MB_OK | MB_ICONERROR);
#endif
        return 1;
    }
#ifdef _WIN32
    DeleteFileA("wzm_quit.flag");
    CloseHandle(CreateThread(NULL, 0, quit_watch, NULL, 0, NULL));
#else
    unlink("wzm_quit.flag");
    { pthread_t qt; if (pthread_create(&qt, NULL, quit_watch, NULL) == 0) pthread_detach(qt); }
#endif
    const char *img = argc > 1 ? argv[1] : "libgame.so";
    static uint64_t ctors[8192]; size_t nctor = 0;
    extern uint64_t (*rt_resolve_data_import)(const char *); extern uint64_t rt_data_import(const char *);
    rt_resolve_data_import = rt_data_import;
    extern void rt_install_syscalls(void); rt_install_syscalls();
    rt_install_crash_reporter();
    { extern void rt_console_start(void); rt_console_start(); extern void rt_imp_prof_init(void); rt_imp_prof_init(); }
    rt_load_image(img, ctors, &nctor, 8192);
    fprintf(stderr, "[boot] image mapped at %#llx, %zu constructors\n", (unsigned long long)rt_img_base, nctor);
    Ctx *c = rt_new_thread_ctx();
    static char *gargv[] = { "wzm", NULL }; static char *genv[] = { NULL };
    for (size_t i = 0; i < nctor; i++) {
        c->x[0] = 1; c->x[1] = (uint64_t)(uintptr_t)gargv; c->x[2] = (uint64_t)(uintptr_t)genv;
        c->x[30] = 0;
        if (getenv("WZM_TRACE")) fprintf(stderr, "[boot] constructor %zu/%zu at 0x%llx\n", i + 1, nctor, (unsigned long long)(ctors[i] - rt_img_base));
        rt_call(c, ctors[i]);
        if ((i + 1) % 100 == 0 || i + 1 == nctor) fprintf(stderr, "[boot] constructors %zu/%zu\n", i + 1, nctor);
    }
    fprintf(stderr, "[boot] stage 2 complete: all static constructors ran\n");
    /* stage 3: JNI_OnLoad with the emulated Java VM */
    extern void rt_jni_init(void); extern uint64_t rt_java_vm; extern uint64_t rt_find_export(const char *);
    rt_jni_init();
    /* MainActivity loads libvmpc.so with System.loadLibrary("vmpc"): run its initialisers and JNI_OnLoad, which keeps
     * the JavaVM for the protected functions in libzgslppm.so (loaded later, when the game first calls one of them) */
    {   extern uint64_t rt_load_extra(Ctx *, const char *); extern uint64_t rt_module_export(int, const char *);
        if (rt_load_extra(c, "libvmpc.so")) {
            uint64_t vm_onload = rt_module_export(2, "JNI_OnLoad");
            if (vm_onload) { c->x[0] = rt_java_vm; c->x[1] = 0; c->x[30] = 0; rt_call(c, vm_onload);
                             fprintf(stderr, "[boot] libvmpc.so JNI_OnLoad returned %#x\n", (unsigned)c->x[0]); }
        } }
    uint64_t onload = rt_find_export("JNI_OnLoad");
    if (!onload) { fprintf(stderr, "[boot] JNI_OnLoad not exported?\n"); return 1; }
    c->x[0] = rt_java_vm; c->x[1] = 0; c->x[30] = 0;
    rt_call(c, onload);
    fprintf(stderr, "[boot] stage 3 complete: JNI_OnLoad returned version %#x\n", (unsigned)c->x[0]);
    { extern void rt_crypto_selftest(Ctx *); rt_crypto_selftest(c); }
    extern int rt_nnatives;
    fprintf(stderr, "[boot] %d native methods registered\n", rt_nnatives);
    /* The asset pack ships the on-disc shard manifest as assets/shard/manifest.json and cdni_build_info, while the
     * engine opens them from its data folder (files/shard/...): put copies there, as the app does on a phone
     * (WZM_SHARD_MANIFEST=0 skips this). */
    { const char *e = getenv("WZM_SHARD_MANIFEST");
      if (!(e && !strcmp(e, "0"))) {
          extern int rt_asset_to_guest_file(const char *, const char *);
          static const char *const files[] = { "shard/manifest.json", "shard/cdni_build_info" };
          for (int i = 0; i < 2; i++) {
              char g[512]; snprintf(g, sizeof g, "/storage/emulated/0/Android/data/com.activision.callofduty.wzm310x/files/%s", files[i]);
              rt_asset_to_guest_file(files[i], g);
          }
      } }
    stage4(c);
    { extern void rt_pcache_save(void); rt_pcache_save(); extern void rt_log_flush(void); rt_log_flush(); }
    return 0;
}
