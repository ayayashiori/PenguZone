/* [rain] Rebirth Island rain mood (Luka, 2026-12-18). Included by lab_offline.c.
 *
 * 3.10's Rebirth map (mp_mgl_escape4) still ships the rain visions vision/mp_mgl_escape4_rain and _int_rain. The game
 * picks a vision variant per player: the map's net const strings of type 0x19 list the suffixes (_event, _rain,
 * _zombieroyale, default), and playerState +0x7f0 (net field visionSetReplace_suffix) holds the chosen one as its
 * 1-based index (0 = none), +0x7f4 (visionSetReplace_duration) the blend time in ms. The GSC player method at 0x4786b80
 * (args: duration seconds, suffix, default "default") looks the suffix up with 0x1453124(const char *, int *out)
 * (FNV-1a of the string, table type 0x19, returns 1 when found) and writes those two fields; nothing in 3.10's BR
 * scripts asks for "_rain". The field is networked, so guests in the host's match get it too.
 *
 * Here the host's per-client server frame hook (0x40789c0, x0 = the player entity, ps = ent+0x168) does the same for
 * every client while the match runs on mp_mgl_escape4. Look only: there is no rain particle effect in 3.10.
 * [game] rebirth_rain (SELECT MAP > TIME AND WEATHER; WZM_REBIRTH_RAIN wins): 0 day, 1 rain, 2 night,
 * 3 snow (winter_maps.inc; no vision suffix); never picked = day, in DMZ rain (Luka 2026-12-18: rain is DMZ's default).
 * Night (Luka, 2026-12-19, from the Android [rain] section of 2026-12-18): the rain look plus
 *   - Rebirth's own night variant: script int dvar fefb45cfe22d12aa = 1 before the map scripts start (night_dvar, main.c loop)
 *   - the two rain vision files and the goggles' look rewritten in memory (a vision holds the sun and the exposure too)
 *   - a torch: the goggles flag (player state +0xcc4 bit 7) shows the lighter goggles' look, a HUD mask cuts the cone.
 * A guest takes the host's choice (lan:lobby_night, -1 = not a guest) for the look; the flag and the suffix are networked. */
#define RAIN_LOOKUP   0x1453124   /* int (const char *suffix, int *index1) */
#define RAIN_PS_IDX   0x7f0       /* playerState visionSetReplace_suffix */
#define RAIN_PS_TIME  0x7f4       /* playerState visionSetReplace_duration (ms) */

volatile int rt_rain_guest = -1;        /* lan:lobby_night: the host's choice while we are its guest (2 only on Rebirth; 3 also on Verdansk) */
static volatile int rain_kick;          /* frames on another look, so a rewritten vision file is read again */
int rt_rain_mode(void) {
    extern int rt_setting_int(const char *, const char *, int);
    static int env = -2; if (env == -2) { const char *e = getenv("WZM_REBIRTH_RAIN"); env = e && *e ? atoi(e) : -1; }
    if (rt_rain_guest < 0 && env < 0) {     /* [season] our own choice: in the winter days DAY is the snowy map, and what a player gets who never picked */
        extern int rt_winter_day(const char *); int w = rt_winter_day("mp_mgl_escape4"), s = rt_setting_int("game", "rebirth_rain", -1);
        if (w && s <= 0) return 3;
        extern int rt_dmz_is_on(void); if (s < 0) return rt_dmz_is_on();     /* asked while the match runs, so its sub-mode is known */
        return s == 0 || s == 2 || s == 3 ? s : 1; }
    int m = rt_rain_guest >= 0 ? rt_rain_guest : env;
    return m == 0 || m == 2 || m == 3 ? m : 1;
}

/* per-client server frame hook (x0 = player entity); c's registers are saved / restored by the caller */
static void rain_client(Ctx *c, uint64_t ent) {
    static volatile int idx = 0;           /* 1-based suffix index, 0 = not looked up yet */
    static volatile uint32_t tries = 0, next_try = 0;
    static char idx_map[48];               /* the map the index was found on */
    int mode = rt_rain_mode();
    extern int rt_in_frontend(void);       /* sv.map stays after the match, and the menus run a server of their own: the goggles flag closed the game there (DEV ERROR 1162) */
    if (!ent || !mode || mode == 3 || strcmp(sv.map, "mp_mgl_escape4") || rt_in_frontend()) return;
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return;
    if (strcmp(idx_map, sv.map)) { idx = 0; tries = 0; next_try = 0; snprintf(idx_map, sizeof idx_map, "%s", sv.map); }
    if (!idx) {
        uint32_t now = (uint32_t)lab_now_ms();
        if (tries >= 20 || (int32_t)(now - next_try) < 0) return;   /* the map's strings may not be in yet: retry every 2 s */
        static const char suffix[] = "_rain"; int32_t out = 0;
        uint64_t ok = lab_call(c, RAIN_LOOKUP, (uint64_t)(uintptr_t)suffix, (uint64_t)(uintptr_t)&out, 0, 0) & 1;
        tries++; next_try = now + 2000;
        if (!ok || out <= 0) {
            if (tries == 1 || tries == 20) { fprintf(stderr, "[rain] suffix _rain not found yet (try %u)\n", tries); fflush(stderr); }
            return;
        }
        idx = out;
        fprintf(stderr, "[rain] Rebirth rain mood: suffix _rain = index %d\n", out); fflush(stderr);
    }
    volatile int32_t *f = (volatile int32_t *)(uintptr_t)(ps + RAIN_PS_IDX);
    int want = rain_kick > 0 ? (idx == 4 ? 1 : 4) : idx;
    if (*f != want) { *f = want; *(volatile int32_t *)(uintptr_t)(ps + RAIN_PS_TIME) = 0; }
    volatile uint8_t *nv = (volatile uint8_t *)(uintptr_t)(ps + 0xcc4);   /* the goggles flag = the torch */
    if (mode == 2) { if (!(*nv & 0x80)) *nv |= 0x80; }
}

/* ---- night: the looks and the torch's cone (main thread, from lab_gfx_tick, 5 times a second) */
#include "rain_night.inc"
static uint8_t *night_zlib(const char *t, uint32_t n, uint32_t *size) {   /* a zlib stream with one stored block (n < 65536) */
    uint8_t *o = malloc(n + 11); if (!o) return NULL;
    uint32_t a = 1, b = 0; for (uint32_t i = 0; i < n; i++) { a = (a + (uint8_t)t[i]) % 65521; b = (b + a) % 65521; }
    o[0] = 0x78; o[1] = 0x01; o[2] = 1; o[3] = (uint8_t)n; o[4] = (uint8_t)(n >> 8); o[5] = (uint8_t)~n; o[6] = (uint8_t)(~n >> 8);
    memcpy(o + 7, t, n); o[n + 7] = (uint8_t)(b >> 8); o[n + 8] = (uint8_t)b; o[n + 9] = (uint8_t)(a >> 8); o[n + 10] = (uint8_t)a;
    *size = n + 11; return o;
}
/* raw file in memory: +12 packed size, +16 size, +24 data; found with DB_FindXAssetHeader 0xfc2274(0x44 = rawfile, name, 0) */
static int night_looks(Ctx *c, int on) {   /* 1 = all three files carry what they should */
    static struct { const char *name, *text; uint32_t len, orig; uint8_t *z; uint32_t zn; uint64_t at; uint32_t was[2]; uint64_t data; int bad; } F[3] = {
        { "vision/mp_mgl_escape4_rain.vision", night_out, sizeof night_out - 1, 2212 },
        { "vision/mp_mgl_escape4_int_rain.vision", night_in, sizeof night_in - 1, 2171 },
        { "vision/iw9_mp_nvg_base_color.vision", night_torch, sizeof night_torch - 1, 0 } };
    int good = 0;
    for (int i = 0; i < 3; i++) {
        if (F[i].bad || (!on && !F[i].z)) { good++; continue; }
        uint64_t h = lab_call(c, 0xfc2274, 0x44, (uint64_t)(uintptr_t)F[i].name, 0, 0); if (!h) continue;
        volatile uint32_t *w = (volatile uint32_t *)(uintptr_t)(h + 12); volatile uint64_t *d = (volatile uint64_t *)(uintptr_t)(h + 24);
        if (F[i].z && *d == (uint64_t)(uintptr_t)F[i].z) {   /* ours */
            if (!on && F[i].at == h) { w[0] = F[i].was[0]; w[1] = F[i].was[1]; *d = F[i].data; rain_kick = 2;
                fprintf(stderr, "[rain] %s: the game's own look again\n", F[i].name); fflush(stderr); }
            good++; continue; }
        if (!on) { good++; continue; }
        uint32_t len = w[1];   /* another size than 3.10's file = not laid out as expected: hands off */
        if (F[i].orig ? len != F[i].orig : (len < 300 || len > 20000)) { F[i].bad = 1; fprintf(stderr, "[rain] %s: size %u is not expected, left alone\n", F[i].name, len); fflush(stderr); good++; continue; }
        if (!F[i].z && !(F[i].z = night_zlib(F[i].text, F[i].len, &F[i].zn))) return 0;
        F[i].at = h; F[i].was[0] = w[0]; F[i].was[1] = len; F[i].data = *d;
        w[0] = F[i].zn; w[1] = F[i].len; *d = (uint64_t)(uintptr_t)F[i].z; rain_kick = 2; good++;
        fprintf(stderr, "[rain] night look: %s replaced (%u -> %u bytes)\n", F[i].name, len, F[i].len); fflush(stderr);
    }
    return good == 3;
}
/* 1 = on the ground: the ring stays off on the way in (parachute, infil), as on Android (rain thread 2026-12-19). It starts once
 * the player was on foot (pm_type 0) with the height steady (< 12 units) for a second; later jumps and falls do not count. */
static int night_landed(unsigned now, int reset) {
    static int done; static float z0; static unsigned t0;
    if (reset) { done = 0; t0 = 0; return 0; }
    if (done) return 1;
    uint64_t tab = BR_RD64(IMG(0x5657898)), cg = tab ? BR_RD64(tab) : 0; if (!cg) return 0;
    uint64_t ps = cg + 0x107a70; float z = *(volatile float *)(uintptr_t)(ps + 0x48);
    if (BR_RD32(ps + 0x10) != 0 || z == 0.f || !t0 || z - z0 > 12.f || z0 - z > 12.f) { z0 = z; t0 = now ? now : 1; return 0; }
    if (now - t0 >= 1000) done = 1;
    return done;
}
/* rain_kick lasts 0.4 s. At NIGHT it is counted down with the torch (below). In every other mood it was not: the first match after a NIGHT gives the
 * looks back and sets it, the torch is off then and rain_night_tick returns early, so every RAIN match until the next NIGHT showed the sunny look. */
static void rain_kick_end(void) {
    static unsigned t; unsigned now = (unsigned)lab_now_ms();
    if (rain_kick <= 0 || rt_rain_mode() == 2) { t = 0; return; }
    if (!t) t = now | 1; else if ((int)(now - t) > 400) { rain_kick = 0; t = 0; }
}
static void rain_night_tick(Ctx *c, uint64_t L) {
    extern uint64_t rt_img_base; extern int rt_in_frontend(void);
    static unsigned next; static int used, shown, errs, good; static char last[96], wasmap[48];
    int on = rt_rain_mode() == 2 && (rt_rain_guest == 2 || !strcmp(sv.map, "mp_mgl_escape4"));
    rain_kick_end();
    if (!on && !used) return;
    unsigned now = (unsigned)lab_now_ms();
    if (strcmp(wasmap, sv.map)) { snprintf(wasmap, sizeof wasmap, "%s", sv.map); good = 0; night_landed(now, 1); }
    if (rt_in_frontend()) { on = 0; good = 0; night_landed(now, 1); }   /* the files are only there in the match */
    else { if ((int)(now - next) >= 0) { next = now + (good ? 5000 : 1000); good = night_looks(c, on); }
        if (on) used = 1; else if (good) used = shown; }   /* once more until the mask is off */
    if (on && !night_landed(now, 0)) on = 0;
    if (!on && !shown) return;
    if (rain_kick > 0) { static unsigned kt; if (!kt) kt = now; else if (now - kt > 400) { rain_kick = 0; kt = 0; } }
    if (errs > 4) return;
    /* the cone gets bigger for near ground and smaller and dimmer for far ground, from the view pitch (+ = down) */
    float pitch = *(volatile float *)(uintptr_t)(rt_img_base + 0xb82081c);
    float dist = pitch > 2.f ? 60.f / sinf(pitch * 0.0174533f) : 1e5f, f = (dist - 120.f) / 1380.f; if (f < 0) f = 0; if (f > 1) f = 1;
    char src[320], res[200] = "";
    snprintf(src, sizeof src, "local f=rawget(_G,'__wzmTorch') if not f then return 'miss' end return f(%d,{260,300,0.3,345,0.55,395,0.8,sides=40,rot=-1,outer=0.92},%.2f,%.2f,0)",
             on, 1.2f - 0.4f * f, 0.7f * f);
    int st = lab_run_chunk(c, L, src, res, sizeof res);
    if (!st && !strcmp(res, "miss")) { st = lab_run_chunk(c, L, night_mask_lua, res, sizeof res); if (!st) st = lab_run_chunk(c, L, src, res, sizeof res); }
    if (st) errs++;
    shown = on;
    if (strncmp(last, res, sizeof last - 1)) { snprintf(last, sizeof last, "%s", res); fprintf(stderr, "[rain] torch: %d %s\n", st, last); fflush(stderr); }
}
