/* [wintermaps] Snowy Rebirth Island and Verdansk (Luka, 2026-12-22). Included by lab_offline.c.
 *
 * The maps' own files stay as they are. In the folder winter next to wzm.exe (builder.py, from runtime/winter) lie files of ours (tools/wintermaps/, only pictures we drew, no
 * game data): ww_<map>.xpak + -00000.xsub, a texture pack the game opens by itself with the map, and ww_<map>.wsn.
 * With the mood SNOW the map's zones are changed in memory while they stream in (Load_Stream, rt.c case 0xfd7938):
 *   - a streamed picture has one 24-byte entry per level, first u64 = the level's key; a key that our pack has under
 *     key ^ WM_SALT is swapped, so the ground and roof pictures come from our pack (same size and format: no more memory)
 *   - a few blocks named in the .wsn get other values: gfx_map's surfaces (open-sky surfaces whose own material is also on
 *     walls or indoors take one that turns white) and the dust-motes effect of the exfil helicopter, which becomes falling
 *     snow (tools/wintermaps/snowfx.py). The game draws surfaces in groups and expects them sorted by material and part
 *     zone, so a surface with another material also moves to its new place in the four tables that are in that order.
 * Any other mood, or the files missing: nothing is touched. The game asks for ww_<map>.xpak / .xsub with every load of a map, so
 * it is shown ours only when the map is wanted with snow (rt_winter_path); with another mood it finds what it always found.
 * .wsn: "WSN2", u32 blocks, u32 bytes that follow, u32 0, then per block { u32 size, i32 before, u32 edits, u32 bytes of the
 * edits, u64 FNV-1a of the untouched block } + edits { u32 offset, u16 length, bytes }. A block is one read of the loader,
 * known by its size and hash; "before" >= 0: a common one, only right after that other block of the list.
 * An edit of length 0xffff is an order: "offset" = bytes per row (0 = the block is a list of row numbers), then u32 parts and
 * per part u32 first row, u32 rows; the parts name every old row once, in their new order. */
#define WM_SALT 0x57494e5445523130ull
typedef struct { const char *zone, *map, *fall; int tried; uint32_t nk; uint64_t *key; uint32_t nb; struct WmBlk { uint32_t size; int32_t before; uint32_t ne; const uint8_t *e; uint64_t hash; uint32_t at; } *blk;
                 volatile int loaded;    /* the map zone was read as: -1 not yet, 0 normal, 1 snow */
                 uint32_t reads, swapped, done; } WmMap;
/* fall: the map's own dust effect that the .wsn turns into flakes (tools/wintermaps/snowfx.py) */
#define WM_VFALL "vfx/iw9/level/mp_delta/vfx_delta_dust_motes_corridor.vfx"
static WmMap wm_maps[] = { { "mp_mgl_escape4", "mp_mgl_escape4", "vfx/iw9_br/exfil/vfx_br_exfil_heli_motes.vfx", 0, 0, NULL, 0, NULL, -1 }, { "mp_mgl_verdansk_base", "mp_mgl_verdansk", WM_VFALL, 0, 0, NULL, 0, NULL, -1 },
                           { "mp_mgl_verdansk", "mp_mgl_verdansk", WM_VFALL, 0, 0, NULL, 0, NULL, -1 } };   /* the longer name first */
static WmMap *volatile wm_last;          /* the last map zone read is this one's (NULL = another map) */
static WmMap *volatile wm_now;           /* the zone being read belongs to this map and takes the snow */

static int wm_u64cmp(const void *a, const void *b) { uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return x < y ? -1 : x > y; }
static uint8_t *wm_file(const char *zone, const char *ext, size_t *n) {
    char hp[256]; snprintf(hp, sizeof hp, "winter/ww_%s%s", zone, ext);
    FILE *f = fopen(hp, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long l = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = l > 0 && l < (64 << 20) ? malloc((size_t)l) : NULL;
    if (b && fread(b, 1, (size_t)l, f) != (size_t)l) { free(b); b = NULL; }
    fclose(f); *n = (size_t)l; return b;
}
/* length of the edit at e (n bytes left) when it fits a block of size bytes, 0 = broken */
static uint32_t wm_edit(const uint8_t *e, uint32_t n, uint32_t size) {
    uint32_t off, np, rows = 0; uint16_t l; if (n < 6) return 0;
    memcpy(&off, e, 4); memcpy(&l, e + 4, 2);
    if (l != 0xffff) return 6u + l <= n && (uint64_t)off + l <= size ? 6u + l : 0;
    if (n < 10 || off > 4096) return 0;
    memcpy(&np, e + 6, 4); if (np > (n - 10) / 8) return 0;
    uint32_t most = off ? size / off : 1u << 20;
    for (uint32_t i = 0; i < np; i++) { uint32_t p[2]; memcpy(p, e + 10 + 8 * i, 8); if (p[0] > most || p[1] > most || p[0] + p[1] > most || p[1] > most - rows) return 0; rows += p[1]; }
    if (off && ((uint64_t)rows * off != size)) return 0;
    for (uint32_t i = 0; i < np; i++) { uint32_t p; memcpy(&p, e + 10 + 8 * i, 4); if (p > rows) return 0; }
    return off || size % 4 == 0 ? 10 + 8 * np : 0;
}
static void wm_order(uint8_t *d, uint32_t size, const uint8_t *e) {
    uint32_t row, np, to = 0; memcpy(&row, e, 4); memcpy(&np, e + 6, 4); e += 10;
    if (row) {
        uint8_t *o = malloc(size); if (!o) return; memcpy(o, d, size);
        for (uint32_t i = 0; i < np; i++) { uint32_t p[2]; memcpy(p, e + 8 * i, 8); if ((uint64_t)(p[0] + p[1]) * row <= size && (uint64_t)(to + p[1]) * row <= size) memcpy(d + (size_t)to * row, o + (size_t)p[0] * row, (size_t)p[1] * row); to += p[1]; }
        free(o); return; }
    uint32_t rows = 0; for (uint32_t i = 0; i < np; i++) { uint32_t p; memcpy(&p, e + 8 * i + 4, 4); rows += p; }
    uint32_t *nw = malloc(((size_t)rows + 1) * 4), *v = (uint32_t *)d; if (!nw) return;
    for (uint32_t i = 0; i < rows; i++) nw[i] = i;
    for (uint32_t i = 0; i < np; i++) { uint32_t p[2]; memcpy(p, e + 8 * i, 8); for (uint32_t j = 0; j < p[1]; j++, to++) if (p[0] + j < rows) nw[p[0] + j] = to; }
    for (uint32_t i = 0; i < size / 4; i++) if (v[i] < rows) v[i] = nw[v[i]];
    free(nw);
}
static int wm_ready(WmMap *m) {          /* our pack's keys and the surface list; read once */
    if (m->tried) return m->nk != 0;
    m->tried = 1; size_t n = 0, w = 0; uint8_t *p = wm_file(m->zone, ".xpak", &n), *q = p ? wm_file(m->zone, ".wsn", &w) : NULL;
    if (p && q && n > 0x8000 && w >= 16 && !memcmp(q, "WSN2", 4)) {
        uint64_t cnt = *(uint64_t *)(p + 0x7a0), at = *(uint64_t *)(p + 0x7a8); uint32_t nb = *(uint32_t *)(q + 4), ok = 0; size_t o = 16;
        if (cnt && cnt < 100000 && at >= 0x8000 && at < n && cnt * 20 <= n - at && nb < 1000) {
            m->key = malloc((size_t)cnt * 8); m->blk = calloc(nb + 1, sizeof *m->blk);
            if (m->key && m->blk) {
                for (uint64_t i = 0; i < cnt; i++) memcpy(&m->key[i], p + at + i * 20, 8);
                qsort(m->key, (size_t)cnt, 8, wm_u64cmp);
                for (; ok < nb && o + 24 <= w; ok++) {      /* every edit must lie inside its block and the file */
                    struct WmBlk *k = &m->blk[ok]; uint32_t el; memcpy(&k->size, q + o, 4); memcpy(&k->before, q + o + 4, 4); memcpy(&k->ne, q + o + 8, 4); memcpy(&el, q + o + 12, 4); memcpy(&k->hash, q + o + 16, 8);
                    o += 24; if (el > w - o || k->before >= (int32_t)ok) break;
                    k->e = q + o; uint32_t x = 0, i = 0;
                    for (; i < k->ne; i++) { uint32_t l = wm_edit(k->e + x, el - x, k->size); if (!l) break; x += l; }
                    if (i != k->ne || x != el) break;
                    o += el; }
                if (ok == nb) { m->nb = nb; m->nk = (uint32_t)cnt; } } } }
    fprintf(stderr, "[wintermaps] %s: %s (%u picture levels, %u blocks)\n", m->zone, m->nk ? "snow files found" : "no snow files", m->nk, m->nb); fflush(stderr);
    free(p); if (!m->nk) free(q);      /* the blocks point into it */
    return m->nk != 0;
}
/* [season] (Luka 2026-12-23) from 24 December to 5 January the snowy maps are the normal DAY, with no SNOW of their own; the rest of
 * the year SNOW is a choice. By the device's own date, looked at once per start (a picked map must not change while the game runs).
 * Test: [debug] winter_date = 1224 (month and day) or WZM_WINTER_DATE. Guests take the host's mood, whatever their own date says. */
int rt_winter_season(void) {
    extern int rt_setting_int(const char *, const char *, int);
    static int on = -1; if (on >= 0) return on;
    const char *e = getenv("WZM_WINTER_DATE"); int d = e && *e ? atoi(e) : rt_setting_int("debug", "winter_date", 0), test = d > 0;
    if (!test) { time_t t = time(NULL); struct tm *l = localtime(&t); d = l ? (l->tm_mon + 1) * 100 + l->tm_mday : 0; }
    int r = d >= 1224 || (d >= 101 && d <= 105);
    fprintf(stderr, "[wintermaps] date %02d-%02d%s: DAY is %s\n", d / 100, d % 100, test ? " (test)" : "", r ? "the winter version" : "the normal day"); fflush(stderr);
    return on = r;
}
int rt_winter_has(const char *map);
int rt_winter_day(const char *map) { return rt_winter_season() && rt_winter_has(map); }      /* our own DAY on this map is snowy */
static int wm_want(const WmMap *m) {
    extern int rt_setting_int(const char *, const char *, int);
    if (m == &wm_maps[0]) return rt_rain_mode() == 3;
    return rt_rain_guest >= 0 ? rt_rain_guest == 3 : rt_setting_int("game", "verdansk_snow", 0) == 1 || rt_winter_season();
}
/* gfx_settings.c, for the menu: SNOW is offered only for a map whose files are there */
int rt_winter_has(const char *map) { for (size_t i = 0; i < sizeof wm_maps / sizeof *wm_maps; i++) if (!strcmp(map, wm_maps[i].map) && wm_ready(&wm_maps[i])) return 1; return 0; }
/* shims_io.c, rt_host_path: the texture pack of a map that is wanted (or being read) with snow is in our folder. 1 = `out` is set */
int rt_winter_path(const char *g, char *out, size_t n) {
    const char *f = strrchr(g, '/'); if (!f || strncmp(f, "/ww_mp_mgl_", 11)) return 0; f += 4;
    for (size_t i = 0; i < sizeof wm_maps / sizeof *wm_maps; i++) {
        WmMap *m = &wm_maps[i]; size_t l = strlen(m->zone); if (strncmp(f, m->zone, l) || (strcmp(f + l, ".xpak") && strcmp(f + l, "-00000.xsub"))) continue;
        if (!(m->loaded == 1 || wm_want(m)) || !wm_ready(m)) return 0;
        snprintf(out, n, "winter/ww_%s", f);
        static int said; if (said < 8) { said++; fprintf(stderr, "[wintermaps] the game opens %s\n", out); fflush(stderr); }
        return 1; }
    return 0;
}
/* rt.c, every zone open: x0 = the zone's name */
void rt_winter_zone(const char *zn) {
    WmMap *hit = NULL; int main_zone = 0;
    for (size_t i = 0; i < sizeof wm_maps / sizeof *wm_maps; i++) {
        size_t l = strlen(wm_maps[i].zone); if (strncmp(zn, wm_maps[i].zone, l) || (zn[l] && zn[l] != '_')) continue;
        hit = &wm_maps[i]; main_zone = !zn[l]; break; }
    if (hit && main_zone) { hit->loaded = wm_want(hit) && wm_ready(hit); hit->reads = 1000; hit->swapped = hit->done = 0; for (uint32_t i = 0; i < hit->nb; i++) hit->blk[i].at = 0; }
    size_t zl = strlen(zn); int part = zl > 3 && !strcmp(zn + zl - 3, "_tr");   /* mp_aw_..._tr, mp_bd_..._tr: guns and bodies, not another map */
    if (hit && main_zone) wm_last = hit; else if (!hit && !part && !strncmp(zn, "mp_", 3) && strncmp(zn, "mp_frontend", 11)) wm_last = NULL;
    wm_now = hit && hit->loaded == 1 ? hit : NULL;   /* the map's part zones follow the main zone, not the setting */
    if (hit && main_zone) { fprintf(stderr, "[wintermaps] %s loads %s\n", zn, hit->loaded ? "with snow" : "as it is"); fflush(stderr); }
}
/* rt.c, after every read of zone data */
void rt_winter_stream(uint8_t *dst, uint64_t sz) {
    WmMap *m = wm_now; if (!m || (uintptr_t)dst < 0x10000) return;
    uint32_t now = ++m->reads; uint64_t h = 0;
    for (uint32_t i = 0; i < m->nb; i++) {
        struct WmBlk *k = &m->blk[i]; if (k->size != sz || k->at) continue;
        if (k->before >= 0 && (!m->blk[k->before].at || now - m->blk[k->before].at > 32)) continue;
        if (!h) { h = 0xcbf29ce484222325ull; for (uint64_t j = 0; j < sz; j++) h = (h ^ dst[j]) * 0x100000001b3ull; }
        if (h != k->hash) continue;
        const uint8_t *e = k->e; for (uint32_t j = 0; j < k->ne; j++) { uint32_t off; uint16_t l; memcpy(&off, e, 4); memcpy(&l, e + 4, 2);
            if (l == 0xffff) { uint32_t np; memcpy(&np, e + 6, 4); wm_order(dst, k->size, e); e += 10 + 8 * (size_t)np; continue; }
            memcpy(dst + off, e + 6, l); e += 6 + l; }
        k->at = now; m->done++;
        if (m->done == 1 || m->done == m->nb) { fprintf(stderr, "[wintermaps] %s: block %u of %u changed\n", m->zone, m->done, m->nb); fflush(stderr); }
        return;
    }
    if (sz < 24 || sz > 16 * 24 || sz % 24) return;
    uint64_t nk[16]; int n = (int)(sz / 24);
    for (int i = 0; i < n; i++) { memcpy(&nk[i], dst + i * 24, 8); nk[i] ^= WM_SALT; if (!bsearch(&nk[i], m->key, m->nk, 8, wm_u64cmp)) return; }
    for (int i = 0; i < n; i++) memcpy(dst + i * 24, &nk[i], 8);
    if (++m->swapped == 1) { fprintf(stderr, "[wintermaps] %s: first picture swapped\n", m->zone); fflush(stderr); }
}
/* The game reads a map's zones as soon as the map is picked in the lobby (lobby map dvar 3ef237da69bb64ef6), so a change of
 * the mood after that needs a fresh load: the dvar is cleared and set again 0.8 s later (as lab_nk_tick does). */
static void winter_maps_tick(Ctx *c, uint64_t L) {
    extern int rt_in_frontend(void); static unsigned next, back; static char again[48]; char res[96], src[256];
    unsigned now = (unsigned)lab_now_ms(); if ((int)(now - next) < 0) return; next = now + 200;
    if (!rt_in_frontend()) { again[0] = 0; return; }
    static const char set[] = "for k,f in pairs(Dvar) do if tostring(k):find('e3cb005036e0c0f',1,true) then f('#x3ef237da69bb64ef6','%s') end end return 'ok'";
    if (again[0]) { if ((int)(now - back) < 0) return;
        snprintf(src, sizeof src, set, again); lab_run_chunk(c, L, src, res, sizeof res);
        fprintf(stderr, "[wintermaps] lobby map set again: %s\n", again); fflush(stderr); again[0] = 0; return; }
    int any = 0; for (size_t i = 0; i < sizeof wm_maps / sizeof *wm_maps; i++) if (wm_maps[i].loaded >= 0 && wm_maps[i].loaded != (wm_want(&wm_maps[i]) && wm_ready(&wm_maps[i]))) any = 1;
    if (!any) return;
    static const char q[] = "local h=rawget(_G,'ProjectWZMGfx') if type(h)=='table' and h.guestNow and h.guestNow() then return '-' end "   /* [guestmap] */
        "local l=rawget(_G,'ProjectWZMLocalCustomization') local m=rawget(_G,'ProjectWZMMatchStart') local r=rawget(_G,'ProjectWZMRealMap') "
        "if not l or type(l.selectedMap)~='string' or not m or m.phase~='idle' or not r then return '-' end return (r(l.selectedMap))";
    res[0] = 0; if (lab_run_chunk(c, L, q, res, sizeof res) || !res[0] || res[0] == '-') return;
    for (size_t i = 0; i < sizeof wm_maps / sizeof *wm_maps; i++) {
        WmMap *m = &wm_maps[i]; if (m->loaded < 0 || strcmp(res, m->map) || m->loaded == (wm_want(m) && wm_ready(m))) continue;
        snprintf(src, sizeof src, set, ""); if (lab_run_chunk(c, L, src, res, sizeof res)) return;
        m->loaded = -1; snprintf(again, sizeof again, "%s", m->map); back = now + 800;
        fprintf(stderr, "[wintermaps] %s: other mood picked, lobby map cleared for a fresh load\n", m->map); fflush(stderr); return; }
}
/* Falling snow: once a second the map's own effect (turned into flakes, see above) is placed around the local player
 * (0x2560248: client, &def, time, origin, axis 3x3) and ended after 8 s (0x12af178: effects system, handle). */
/* Winter fog. The map's looks (vision/<map>.vision: haze, exposure; not the sun) are unpacked, a few values changed and put
 * back in memory while the map is there with snow. Names are FNV-1a 64 of the lower-case field name (notes/progress/2026-12-22-winter-maps.md). */
#include "winter_fog.h"      /* the values, shared with Android */
static uint8_t *wm_look_text(const uint8_t *z, uint32_t zn, uint32_t n, int look, uint32_t *zout) {      /* the game's packed text -> ours, packed; NULL = not as expected */
    extern long long rt_inflate(const uint8_t *, size_t, uint8_t *, size_t);
    char *t = malloc((size_t)n + 1), *o = malloc((size_t)n + 2048); uint8_t *r = NULL; int hit = 0;
    if (t && o && zn > 6 && z[0] == 0x78 && rt_inflate(z + 2, zn - 2, (uint8_t *)t, n) == (long long)n) {
        t[n] = 0; memcpy(o, t, n + 1);
        for (unsigned i = 0; i < sizeof wf_val / sizeof *wf_val; i++) {
            const char *v = wf_val[i].val[look]; char *k = strstr(o, wf_val[i].key);
            if (!k) { size_t e = strlen(o); snprintf(o + e, (size_t)n + 2048 - e, "%s%s \"%s\"\n", e && o[e - 1] != '\n' ? "\n" : "", wf_val[i].key, v); continue; }
            char *a = strchr(k, '"'), *b = a ? strchr(a + 1, '"') : NULL; if (!b || a != k + strlen(wf_val[i].key) + 1) continue;
            size_t l = strlen(v); memmove(a + 1 + l, b, strlen(b) + 1); memcpy(a + 1, v, l); hit++; }
        if (hit) r = night_zlib(o, (uint32_t)strlen(o), zout);
    }
    free(t); free(o); return r;
}
static void winter_light_tick(Ctx *c) {
    extern int rt_in_frontend(void);
    enum { NF = sizeof wf_look / sizeof *wf_look }; static struct { uint8_t *z; uint32_t zn, n; uint64_t at, data; uint32_t was[2]; int bad; } F[NF];
    static uint32_t next; static int used; static int off = -1; if (off < 0) { const char *e = getenv("WZM_WINTER_FOG"); off = e && *e == '0'; }      /* tests only: no setting, it would be an advantage */
    WmMap *m = wm_last; int on = m && !rt_in_frontend() && !off && ((m->loaded == 1 && m->done) || (m->loaded == 0 && rt_rain_guest == 3));      /* a guest without the snow files gets the host's fog */
    int map = m && m != &wm_maps[0]; rt_fog_sight = on ? wf_sight[map] : 0; if (!on && !used) return;
    uint32_t now = (uint32_t)lab_now_ms(); if ((int32_t)(now - next) < 0) return; next = now + 1000;
    for (unsigned i = 0; i < NF; i++) {
        int want = on && wf_look[i].map == map && !F[i].bad; if (!want && !F[i].z) continue;
        uint64_t h = lab_call(c, 0xfc2274, 0x44, (uint64_t)(uintptr_t)wf_look[i].name, 0, 0); if (!h) continue;
        volatile uint32_t *w = (volatile uint32_t *)(uintptr_t)(h + 12); volatile uint64_t *d = (volatile uint64_t *)(uintptr_t)(h + 24);
        int ours = F[i].z && *d == (uint64_t)(uintptr_t)F[i].z;
        if (!want) { if (ours && F[i].at == h) { w[0] = F[i].was[0]; w[1] = F[i].was[1]; *d = F[i].data; } continue; }
        if (ours) continue;
        uint32_t zn = w[0], n = w[1]; if (!*d || zn < 8 || zn > 20000 || n < 300 || n > 20000) { F[i].bad = 1; continue; }
        if (!F[i].z) { F[i].z = wm_look_text((const uint8_t *)(uintptr_t)*d, zn, n, map + 2 * wf_look[i].air, &F[i].zn); if (!F[i].z) { F[i].bad = 1; fprintf(stderr, "[wintermaps] %s: not as expected, left alone\n", wf_look[i].name); fflush(stderr); continue; }
            F[i].n = F[i].zn - 11; }
        F[i].at = h; F[i].was[0] = zn; F[i].was[1] = n; F[i].data = *d;
        w[0] = F[i].zn; w[1] = F[i].n; *d = (uint64_t)(uintptr_t)F[i].z; used = 1;
        fprintf(stderr, "[wintermaps] winter fog: %s (%u -> %u bytes)\n", wf_look[i].name, n, F[i].n); fflush(stderr);
    }
    if (!on) used = 0;
}

static void winter_fall_tick(Ctx *c) {
    extern int rt_in_frontend(void);
    static struct { int h; uint32_t t; } ring[12]; static unsigned pos; static uint32_t next; static uint64_t def; static int last_time, said;
    WmMap *m = wm_last; if (!m || m->loaded != 1 || !m->done || rt_in_frontend()) { def = 0; memset(ring, 0, sizeof ring); last_time = 0; return; }   /* the effect goes with the map's zone */
    uint32_t now = (uint32_t)lab_now_ms(); if ((int32_t)(now - next) < 0) return; next = now + 1000;
    uint64_t cgs = BR_RD64(IMG(0x5657898)), cg = cgs ? BR_RD64(cgs) : 0; if (!cg) return;
    int time = (int)BR_RD32(cg + 0x1439d8); if (time <= 0) return;
    if (time < last_time) { def = 0; memset(ring, 0, sizeof ring); }      /* another match */
    last_time = time;
    uint64_t sys = BR_RD64(IMG(0x5658758)); if (sys) sys = BR_RD64(sys);
    if (!def) {
        const char *name = m->fall; static volatile uint64_t slot; slot = 0;
        lab_call(c, 0x255ee8c, (uint64_t)(uintptr_t)name, (uint64_t)(uintptr_t)&slot, 0, 0); def = slot;
        if (said < 3) { said++; fprintf(stderr, "[wintermaps] snow effect %s\n", def ? "loaded" : "NOT found"); fflush(stderr); }
        if (!def) { next = now + 10000; return; }
    }
    static float org[4], ax[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; static uint64_t dslot; dslot = def;
    for (int i = 0; i < 3; i++) org[i] = *(volatile float *)(uintptr_t)(cg + 0x107a70 + 0x40 + 4 * i);      /* the client's own player state: guests too */
    for (unsigned i = 0; i < 12; i++) if (ring[i].h && now - ring[i].t > 8000) { if (sys) lab_call(c, 0x12af178, sys, (uint32_t)ring[i].h, 0, 0); ring[i].h = 0; }
    int h = (int)lab_call6(c, 0x2560248, 0, (uint64_t)(uintptr_t)&dslot, (uint32_t)time, (uint64_t)(uintptr_t)org, (uint64_t)(uintptr_t)ax, 0);
    ring[pos].h = h; ring[pos].t = now; pos = (pos + 1) % 12;
    if (said < 6) { said++; fprintf(stderr, "[wintermaps] snow placed at %.0f %.0f %.0f, handle %d\n", org[0], org[1], org[2], h); fflush(stderr); }
}
