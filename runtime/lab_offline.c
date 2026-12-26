/* Lab mod offline port (task 11) — the Lua-injection bridge.
 *
 * The Lab mod's entire offline experience (boot -> MainMenuMobile -> local match) is a 34 KB Lua
 * state machine that the mod injects into the game's global lua_State once every ~1.5 s. On Android
 * it does this with a Frida onLeave hook on lua_pcall; here we port it as a native intercept in
 * rt_fn_hook (runtime/rt.c, case 0x47ded18). Each tick we run the engine's real pcall, then push
 * loadstring(defaultLua), run it, and dispatch the one-line status it returns.
 *
 * Lua C-API entry points (image offsets) and the global-state pointer come from the Lab script
 * (recomp_lab/lab_script.js) / recomp/lab_patch_map.csv. defaultLua is embedded verbatim.
 */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>   /* [survival] VirtualQuery (debug weapon names) */
#endif
#include "rt.h"
#ifndef _WIN32
#include "linux_compat.h"   /* Interlocked* etc. used outside the _WIN32 blocks (native Linux build) */
#endif
#include "rt_dev.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <ctype.h>   /* [moremodes] isalnum (DMZ stash names) */
#include <errno.h>   /* [stashsafe] */
#include "lab_default_lua.h"
#include "wzm_gfx_lua.h"
#include "wzm_surv_lua.h"   /* [survival] wzmSurvival.lua + wzmShop.lua */
#include "wzm_zr_lua.h"     /* [zrounds] wzmZombies.lua */

/* Diagnostic probe (WZM_LAB_PROBE=1): report which frontend UI globals exist, to see how far init got. */
static const char lab_probe_lua[] =
  "local r={} local function has(n) local v=rawget(_G,n) r[#r+1]=n..(v~=nil and '+' or '-') end "
  "for _,n in ipairs({'MenuBuilder','OPERATOR','LUI','FrontEndScene','PLAYER_DATA','CoD','Engine','Fences','DataSources','CDNI','Lobby','MatchRules','Dvar','Streaming','Prefetch','DownloadManager'}) do has(n) end "
  "local lui=rawget(_G,'LUI') r[#r+1]='primaryRoot'..((lui and lui.primaryRoot) and '+' or '-') "
  "return table.concat(r,' ')";   /* SAFE globals probe only — DataSource/LoadFile access crashes the VM (scene not built) */

#define LUA_GETTOP        0x47d9c6c   /* int   lua_gettop(L) */
#define LUA_SETTOP        0x47d9c7c   /* void  lua_settop(L, idx) */
#define LUA_GETFIELD      0x47dd3f4   /* void  lua_getfield(L, idx, const char *k) */
#define LUA_PUSHSTRING    0x47dcb60   /* void  lua_pushstring(L, const char *s) */
#define LUA_PCALL         0x47ded18   /* int   lua_pcall(L, nargs, nresults, errfunc) */
#define LUA_TOLSTRING     0x47dbd60   /* const char *lua_tolstring(L, idx, size_t *len) */
#define LUA_GLOBALSINDEX  (-10002)
#define LAB_GLOBAL_STATE  0xb7e0958   /* *(img+this) = the lua_State the engine's frontend uses */

/* Set while we are driving our own pcalls, so the hook lets those run the real function. */
static __thread int lab_in_bridge = 0;
static __thread uint64_t lab_bridge_since;   /* when lab_in_bridge was set (see lab_lua_bridge) */

/* Call guest function at image offset `off` with args in x0..x3; returns x0. Caller sets lab_in_bridge. */
static uint64_t lab_call(Ctx *c, uint64_t off, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3) {
    c->x[0] = a0; c->x[1] = a1; c->x[2] = a2; c->x[3] = a3; c->x[30] = 0;
    rt_call(c, IMG(off));
    return c->x[0];
}

static uint64_t lab_now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

/* six-argument guest call (x0..x5) */
static uint64_t lab_call6(Ctx *c, uint64_t off, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5) {
    c->x[0] = a0; c->x[1] = a1; c->x[2] = a2; c->x[3] = a3; c->x[4] = a4; c->x[5] = a5; c->x[30] = 0;
    rt_call(c, IMG(off));
    return c->x[0];
}

/* lab310CreateMatch (Lab script L763-779), the native half of the Lab's local Play button: the Lua returns
 * "local-create-match-lobby:<map>:<squad>" once per Play press (phase create -> start), then sets the match rules,
 * bot teams and calls MP_COMMON.StartPrivateMatch itself. Native steps: 0x20e5690(0); flags = 0x145c3ac();
 * maxPlayers = dvar at **(img+0x5658b98), value +0x28; party = 0x118ca08(); 0x119e908(party, 0, 1);
 * 0x145c9f0(party, 0, 0, flags, maxPlayers, 0) = create the local lobby. The BR-only parts of the Lab version
 * (fixed squad placement, BR bot weapons) are not needed for the Multiplayer modes. */
/* ---- Battle Royale: the Lab's fixed squad placement, BR bot starter weapons ----
 * Ported from the Lab script (lab_script.js: "Map-specific fixed-squad placement" L446-501, installBattleRoyaleBotWeapons
 * L566-761). Offline nobody flies the infil plane, so without the placement every squad
 * stays where the pre-match put it (Rebirth: in the water) and the bots never get a gun. Hooks (tools/hooks.txt, rt.c):
 *   0x40789c0 (per client, server): a client that enters the match (pm_type 1 -> 0) is put high above its squad's spot
 *             (Rebirth 2 x 8 grid at 2200 units, Verdansk 4 x 4 at 4000) and held over it until it lands;
 *   0x4070928 (per client id): 15 s after a bot has landed it gets a random starter gun (+ ammo, equipped);
 *   0x4070b64 (bot command): a bot command that asks for fists is given the bot's gun instead;
 *   0x40a4a90 (damage): DMZ grunts and raid XP. The Lab's downed protection (hits by clients 1..63 on a downed player were
 *             dropped) is gone in every mode (Luka 2026-12-22): it also kept guests from finishing a downed player.
 * Active on mp_mgl_escape4 / mp_mgl_verdansk (lab_br_reset from lab_create_match). WZM_BR_LAB=0 off. */
#define BR_MAXC 160   /* BR clients handled (2026-12-19: 150 players on Verdansk; was 128) */
static uint32_t br_cfg[2048];                 /* [0] on, [1] squads, [2] Verdansk, [16 + id*8 ..] per client, [600 + team] slots (Lab grid, <= 72 clients) */
static int br_teams_per_spot = 1;
static int br_host_too = 0;   /* [debug] br_place_host=1: the host is placed like the bots */
static uint8_t br_settled[BR_MAXC]; static int32_t br_grounded[BR_MAXC]; static int32_t br_last_clock = -1;
static uint8_t br_cmd[BR_MAXC][0x258];
static struct { uint16_t id; uint8_t desc[0x5e]; const char *ref; } br_guns[16]; static int br_nguns, br_guns_done; static uint16_t br_pistol;
static int br_enabled(void) { static int on = -1; if (on < 0) { const char *e = getenv("WZM_BR_LAB"); on = !(e && !strcmp(e, "0")); } return on; }
static void br_clear(void) { for (int i = 0; i < BR_MAXC; i++) { br_grounded[i] = -1; br_settled[i] = 0; } br_nguns = 0; br_guns_done = 0; br_pistol = 0; br_last_clock = -1; }
static void brd_reset(void);   /* BR bot director (below) */
static void wzs_start(int size, int max);   /* [wzsquad] dmz_guest.inc */
static void lab_br_reset(const char *map, int squad, int players) {
    wzs_start(0, 0);
    memset(br_cfg, 0, sizeof br_cfg); br_clear(); brd_reset();
    if (squad < 1 || squad > 4) squad = 2;   /* 1 = SOLOS (2026-12-07) */
    int squads = players / squad; if (squads < 2) squads = 2; if (squads > 60) squads = 60;
    br_cfg[1] = (uint32_t)squads; br_cfg[2] = !strcmp(map, "mp_mgl_verdansk");
    br_teams_per_spot = (squads + 15) / 16;
    { extern const char *rt_setting(const char *, const char *, const char *); const char *v = rt_setting("debug", "br_place_host", "0"); br_host_too = v && atoi(v) == 1; }
    br_cfg[0] = br_enabled() && (!strcmp(map, "mp_mgl_escape4") || !strcmp(map, "mp_mgl_verdansk"));
    fprintf(stderr, "[lab] br placement %s: %d squads of %d%s\n", br_cfg[0] ? "on" : "off", squads, squad, br_cfg[2] ? " (Verdansk)" : ""); fflush(stderr);
}
#define BR_RD32(a)  (*(volatile int32_t *)(uintptr_t)(a))
#define BR_RDU16(a) (*(volatile uint16_t *)(uintptr_t)(a))
#define BR_RD64(a)  (*(volatile uint64_t *)(uintptr_t)(a))
static int32_t br_now(void) { uint64_t lv = BR_RD64(IMG(0x5657e08)); return lv ? BR_RD32(lv + 0x74) : 0; }
typedef struct { uint64_t x[32]; V128 v[32]; uint32_t nzcv; } BrSave;
static void br_save(Ctx *c, BrSave *s) { memcpy(s->x, c->x, sizeof s->x); memcpy(s->v, c->v, sizeof s->v); s->nzcv = c->nzcv; }
static void br_load(Ctx *c, BrSave *s) { memcpy(c->x, s->x, sizeof s->x); memcpy(c->v, s->v, sizeof s->v); c->nzcv = s->nzcv; }
static void br_teleport(Ctx *c, uint64_t ent, float *p, float *ang) { lab_call(c, 0x407ff18, 0, ent, (uint64_t)(uintptr_t)p, (uint64_t)(uintptr_t)ang); }
/* ---- BR bot director (2026-12-06): the first drop, zone / hunt goals; the gulag and its redeploys are the game's ----
 * Offline nobody jumps: the plane ejects everyone at the end of its path at once (one spot, often over the sea), where
 * they all land together and kill each other. The Lab grid dropped squads from 2200 units onto fixed spots (roofs, apart
 * from their squad). After a death the game sends the client to the GULAG (the "staging area" in the sea, x -12600..
 * -14000, z -1500 on Rebirth: the respawns fight there); the winners are redeployed by the game (pm 1 for ~1.5 s, then
 * a skydive from ~9000 above the map). Taking respawns out of the gulag (an earlier version of this block) broke that.
 * The game's own bot logic only gives "hunt" goals (type 1) at random path nodes, also outside the gas.
 * This block:
 *   - path nodes: *(img+0x5657f30) = {+8 count, +0x10 nodes}, 0xc8 bytes per node, origin at +0x20 (the nodes the
 *     bots' hunt goals use, 312 on Rebirth);
 *   - first drop (the first pm 1 -> 0 of a client in a match): a bot is put on a path node (next to a squad mate who
 *     has landed, else a free node inside the next safe circle, spread from the other drops); a human is put high
 *     above such a node and skydives down (the normal infil). Nothing in the gulag; a later plane exit is the game's
 *     redeploy of a gulag winner and is left alone;
 *   - goals (bots): 0x2210f9c(bot, origin, radius s0, type, yaw*, s1, w4) = BotSetScriptGoal, 0x21e9e14(bot) = clear;
 *     bot = *(client + 0x6b0) for clients of type 2 (client + 0xb360). Type 5 "critical" towards a node inside the
 *     circle when the bot is outside it, type 4 "objective" to a node inside when the game's hunt goal lies outside,
 *     and now and then to the nearest enemy;
 *   - safe circle: read on the main thread (lab_gfx_tick) with the cgame's own 0x435a108 / 0x4359fd4(cg, 0, 0, out):
 *     out {A xy, B xy, current xy, rA, rB, rCurrent} (A = the closing circle, B = the next one).
 * [debug] br_director=0 switches it off (back to the Lab grid). */
static volatile float brc_c[9]; static volatile int brc_valid; static volatile uint32_t brc_seq;
typedef struct { int32_t dead, deployed, prev_pm, deploy_t, stage_t, next_t, mode, mode_until, last_move_t, upgraded, up_t, stg, stg_t, jumped, skill_t;
                 float last[3], goal[3]; } BrBot;
static volatile uint64_t brd_srv_ms;   /* last run of the per-client server hook (a match is on) */
static BrBot brb[BR_MAXC]; static float brd_spot[BR_MAXC][3];   /* where each client was dropped (its position follows once the teleport ran) */
static int brd_used[64]; static int brd_nused; static int brd_last_eject = -1;
/* [droppath] the aircraft's flight line (2026-12-10, user: "your drop off point ... corresponds to where the helicopter /
 * plane is, just like the normal game"): the first and the latest position of the clients riding it (pm 1, before their
 * first drop), so the bots of other squads drop near the line it flew */
static float brd_path[4]; static int brd_path_n;
/* the per-client hook runs on several server worker threads at once (every bot leaves the plane in the same frame), and
 * the CRT rand() state is per thread (each new thread starts at the same seed), so: one lock and an own generator */
static volatile long brd_lock_v; static volatile uint64_t brd_rng_s = 0x9e3779b97f4a7c15ull;
static void brd_lock(void) { while (__atomic_exchange_n(&brd_lock_v, 1, __ATOMIC_ACQUIRE)) { while (brd_lock_v) __builtin_ia32_pause(); } }
static void brd_unlock(void) { __atomic_store_n(&brd_lock_v, 0, __ATOMIC_RELEASE); }
static unsigned brd_rand(void) {
    uint64_t x = __atomic_add_fetch(&brd_rng_s, 0x9e3779b97f4a7c15ull, __ATOMIC_RELAXED);
    x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ull; x ^= x >> 27; x *= 0x94d049bb133111ebull; x ^= x >> 31; return (unsigned)(x >> 1);
}
static int brd_on(void) { static int on = -1; if (on < 0) { extern const char *rt_setting(const char *, const char *, const char *); const char *v = rt_setting("debug", "br_director", "1"); on = !(v && atoi(v) == 0); } return on; }
/* [humanbots] per-bot state of the human-like layer (hb_* below; port of tools/android/br_director.c, 2026-12-10) */
typedef struct { int t, fire_t, fire_start, sprint_t, next_jump, next_crouch, crouch_until, slide_t, flick, os_t, mskill_t;
                 float raw[2], acc[2], o[2], v[2], d[2], dv[2]; int run_t, tac_t, strafe_t, strafe_dir; } HbBot;   /* run_t..: [hbcombat] */
static HbBot hb_st[BR_MAXC]; static int hb_stat[8], hb_stat_t, hb_logs, hb_nstat, hb_cst[10];
static void brd_reset(void) { brd_path_n = 0; memset(brd_path, 0, sizeof brd_path); memset(hb_st, 0, sizeof hb_st); memset(hb_stat, 0, sizeof hb_stat); hb_stat_t = 0; memset(hb_cst, 0, sizeof hb_cst); memset(brb, 0, sizeof brb); for (int i = 0; i < BR_MAXC; i++) brb[i].prev_pm = -1; brd_nused = 0; brd_last_eject = -1; brc_valid = 0; }
static uint64_t brd_nodes(int *n) {
    uint64_t g = BR_RD64(IMG(0x5657f30)); if (!g) { *n = 0; return 0; }
    int k = BR_RD32(g + 8); uint64_t a = BR_RD64(g + 0x10);
    if (!a || k <= 0 || k > 20000) { *n = 0; return 0; }
    *n = k; return a;
}
static float *brd_node(uint64_t a, int i) { return (float *)(uintptr_t)(a + (uint64_t)i * 0xc8 + 0x20); }
static float brd_d2(const float *a, const float *b) { float dx = a[0] - b[0], dy = a[1] - b[1]; return dx * dx + dy * dy; }
static int brd_nearest(const float *p, float *d2out) {
    int n; uint64_t a = brd_nodes(&n); int best = -1; float bd = 3.4e38f;
    for (int i = 0; i < n; i++) { float d = brd_d2(brd_node(a, i), p); if (d < bd) { bd = d; best = i; } }
    if (d2out) *d2out = bd; return best;
}
static int brd_nearest2d(const float *p) {   /* the node under a point in the air (x / y only) */
    int n; uint64_t a = brd_nodes(&n); int best = -1; float bd = 3.4e38f;
    for (int i = 0; i < n; i++) { float *q = brd_node(a, i); if (q[0] == 0.f && q[1] == 0.f) continue;
        float dx = q[0] - p[0], dy = q[1] - p[1], d = dx * dx + dy * dy; if (d < bd) { bd = d; best = i; } }
    return best;
}
static int brd_offmap(const float *p) {   /* [droppath] over the sea / past the map edge: farther from the nearest path node
                                         * (x / y) than 1.5 x the nodes' mean spacing (Rebirth ~1450, Verdansk wider) */
    int n; uint64_t a = brd_nodes(&n); if (!a || n < 4) return 0;
    float b0[4] = { 3.4e38f, 3.4e38f, -3.4e38f, -3.4e38f }, bd = 3.4e38f; int m = 0;
    for (int i = 0; i < n; i++) { float *q = brd_node(a, i); if (q[0] == 0.f && q[1] == 0.f) continue; m++;
        if (q[0] < b0[0]) b0[0] = q[0]; if (q[1] < b0[1]) b0[1] = q[1]; if (q[0] > b0[2]) b0[2] = q[0]; if (q[1] > b0[3]) b0[3] = q[1];
        float dx = q[0] - p[0], dy = q[1] - p[1], d = dx * dx + dy * dy; if (d < bd) bd = d; }
    if (m < 4) return 0;
    float sp2 = (b0[2] - b0[0]) * (b0[3] - b0[1]) / (float)m;   /* mean spacing squared */
    return bd > 2.25f * sp2;
}
static float brd_path_d2(const float *q) {   /* squared x / y distance to the flight line (straight); 0 when not known */
    if (brd_path_n < 2) return 0.f;
    float ax = brd_path[0], ay = brd_path[1], bx = brd_path[2] - ax, by = brd_path[3] - ay, L = bx * bx + by * by;
    if (L < 1000.f * 1000.f) return 0.f;
    float t = ((q[0] - ax) * bx + (q[1] - ay) * by) / L;   /* the whole straight line: a human may have jumped early */
    float dx = q[0] - (ax + t * bx), dy = q[1] - (ay + t * by); return dx * dx + dy * dy;
}
/* the safe circle to steer by: the next one (B) when it is known, else the closing one (A) */
static int brd_circle(float *cx, float *cy, float *r) {
    if (!brc_valid) return 0;
    float rb = brc_c[7], ra = brc_c[6];
    if (rb > 100.f && rb < 200000.f) { *cx = brc_c[2]; *cy = brc_c[3]; *r = rb; return 1; }
    if (ra > 100.f && ra < 200000.f) { *cx = brc_c[0]; *cy = brc_c[1]; *r = ra; return 1; }
    return 0;
}
static int brd_inside(const float *p, float margin) {
    float cx, cy, r; if (!brd_circle(&cx, &cy, &r)) return 1;
    float dx = p[0] - cx, dy = p[1] - cy, rr = r * margin; return dx * dx + dy * dy <= rr * rr;
}
/* main thread (lab_gfx_tick): the cgame's safe-circle state */
static void br_circle_tick(Ctx *c) {
    if (!br_cfg[0] || !brd_on()) { brc_valid = 0; return; }
    /* only while a BR match runs: the per-client server hook ran in the last 2 s (the map-name dvar at img+0xb8d85b0
     * still says mp_frontend_mgl in a match, so it can't tell) */
    if (!brd_srv_ms || lab_now_ms() - brd_srv_ms > 2000) { brc_valid = 0; return; }
    static int ndiag, lastdiag;
    uint64_t tab = BR_RD64(IMG(0x56581f0)); uint64_t cg = tab ? BR_RD64(tab) : 0;
    if (!cg) { if (ndiag < 12 && (unsigned)(br_now() - lastdiag) > 10000u) { ndiag++; lastdiag = br_now(); fprintf(stderr, "[lab] br circle: no cgame (tab %#llx)\n", (unsigned long long)tab); fflush(stderr); } return; }
    BrSave s; br_save(c, &s);
    static float out[16]; memset(out, 0, sizeof out);
    uint64_t f = BR_RD64(IMG(0xebe03e8)); int alt = f && (*(volatile uint8_t *)(uintptr_t)(f + 0x28) & 1);
    uint64_t ok = lab_call(c, alt ? 0x4359fd4 : 0x435a108, cg, 0, 0, (uint64_t)(uintptr_t)out) & 1;
    br_load(c, &s);
    if (!ok) { brc_valid = 0;
        if (ndiag < 12 && (unsigned)(br_now() - lastdiag) > 10000u) { ndiag++; lastdiag = br_now();
            fprintf(stderr, "[lab] br circle: none yet (alt %d, out %.0f %.0f %.0f %.0f r %.0f %.0f %.0f, t %d)\n", alt, out[0], out[1], out[2], out[3], out[6], out[7], out[8], br_now()); fflush(stderr); }
        return; }
    for (int i = 0; i < 9; i++) brc_c[i] = out[i];
    brc_valid = 1; brc_seq++;
    static float lr[2] = { -1, -1 }; static int nlog;
    if ((out[6] != lr[0] || out[7] != lr[1]) && nlog++ < 40) {
        lr[0] = out[6]; lr[1] = out[7];
        fprintf(stderr, "[lab] br circle: A (%.0f %.0f) r %.0f, next B (%.0f %.0f) r %.0f, now (%.0f %.0f) r %.0f\n",
                out[0], out[1], out[6], out[2], out[3], out[7], out[4], out[5], out[8]); fflush(stderr);
    }
}
static int brd_maxc(void) {   /* the server's client slots (*(*(img+0x5657ea0)), as the bot natives check), at most BR_MAXC */
    uint64_t p = BR_RD64(IMG(0x5657ea0)); int n = p ? BR_RD32(p) : 64;
    return n < 1 ? 1 : n > BR_MAXC ? BR_MAXC : n;
}
/* BR bot difficulty from the match start (0..3 the game's, 4 ELITE = the game's VETERAN plus the skill below, more
 * hunting, the upgrade gun sooner). The skill: the game's own per-bot difficulty settings, set by name through
 * 0x21ef5d8(bot, name, value) (= botsetdifficultysetting; names in the table at img+0xbee2738, the values live at
 * bot + 0x6758 + id). VETERAN: inaccuracy 0.25..0.75, aim response 50..150 ms, reaction 100 ms, yaw 6 / pitch 5.5,
 * bursts 450..600 ms with 600..700 ms between, awareness 25 deg, weapon range x1.5. Re-applied every 20 s (the game
 * resets them when it changes a bot's difficulty). */
int brd_diff = 4;
static int brd_elite(void) { return brd_diff >= 4; }
static const char *const brd_skill[][2] = {
    { "minInaccuracy", "0.1" }, { "maxInaccuracy", "0.35" }, { "minAimResponse", "20" }, { "maxAimResponse", "60" },
    { "minNonAutoFireDelay", "80" }, { "maxNonAutoFireDelay", "180" }, { "adsDelayFireTime", "25" }, { "adsDelayFireTimeScoped", "150" },
    { "minBurstFireTime", "700" }, { "maxBurstFireTime", "1000" }, { "minTimeBetweenBursts", "250" }, { "maxTimeBetweenBursts", "400" },
    { "averageEnemySightTime", "100" }, { "sightTurnAroundPenalty", "0.2" }, { "reactionTime", "50" },
    { "yawSpeed", "9" }, { "yawSpeedAds", "8" }, { "pitchSpeed", "8" }, { "pitchSpeedAds", "7" }, { "awareViewAngle", "60" },
    { "slideChance", "0.8" }, { "chanceToSeekOutKiller", "1" }, { "grenadeThrowbackChance", "0.5" },
    { "absoluteMaxWeapRangeScale_Rifle", "2" }, { "absoluteMaxWeapRangeScale_SMG", "2" }, { "absoluteMaxWeapRangeScale_Sniper", "2" },
    { "absoluteMaxWeapRangeScale_MG", "2" }, { "absoluteMaxWeapRangeScale_Pistol", "2" }, { "absoluteMaxWeapRangeScale_Spread", "2" },
};
static void brd_apply_skill(Ctx *c, int id, uint64_t bs) {
    int ok = 0, n = (int)(sizeof brd_skill / sizeof *brd_skill);
    for (int i = 0; i < n; i++) ok += (int)(lab_call(c, 0x21ef5d8, bs, (uint64_t)(uintptr_t)brd_skill[i][0], (uint64_t)(uintptr_t)brd_skill[i][1], 0) & 1);
    static int nl; if (nl++ < 3) { fprintf(stderr, "[lab] br elite skill: client %d, %d of %d settings set\n", id, ok, n); fflush(stderr); }
}
static uint64_t brd_ent(int i) { uint64_t all = BR_RD64(BR_RD64(IMG(0x56579d0))); return all ? all + (uint64_t)i * 0x6d8 : 0; }
static uint64_t brd_bot(int i) {
    uint64_t cl = BR_RD64(IMG(0x5657e70)); if (!cl) return 0;
    uint64_t client = BR_RD64(cl + (uint64_t)i * 8); if (!client) return 0;
    if (*(volatile uint32_t *)(uintptr_t)(client + 0xb360) != 2) return 0;
    return BR_RD64(client + 0x6b0);
}
static int brd_is_bot(int i) { return brd_bot(i) != 0; }
static int brd_alive(int i, uint64_t *psout) {
    uint64_t e = brd_ent(i); if (!e) return 0; uint64_t ps = BR_RD64(e + 0x168); if (!ps) return 0;
    if (BR_RD32(e + 0x1d0) <= 0 || BR_RD32(ps + 0x10) != 0) return 0;
    if (psout) *psout = ps; return 1;
}
/* ---- [humanbots] human-like bots (2026-12-10; Android: tools/android/br_director.c hb_*): on the bot's per-frame user
 * command (0x21efd58(server client, usercmd), hook in rt.c; client+0x6b0 = bot, bot[0] = its entity). After the game
 * filled the command:
 *   - aim: a fast turn that stops (the bot snapped onto something) starts a damped spring in the turn's direction (the
 *     view runs past and settles back); long sprays drift (random walk + slow climb); a small tremor in fights. Written
 *     to the command's view angles (+0x2c pitch, +0x30 yaw: 20-bit sign+magnitude of degrees/180); the bot's own aim is
 *     untouched, so it keeps firing while the view swings past.
 *   - movement (command bits: attack 0x1, sprint 0x2, crouch 0x80, jump 0x100): sprint while travelling, slide going into
 *     a fight, jump shots and crouch drops in fights; the game's strafe / sprint / corner-jump / slide settings.
 *   - more aggressive shooting (hb_fire): faster reactions, longer bursts, more range, seek out the killer (not on
 *     ELITE BR bots, which have the sharper brd_skill set).
 * Battle Royale (br_cfg[0]) after the plane, and multiplayer. [game] humanbots=0 turns it off, humanbots_aggr=0 only
 * the aggressive shooting. */
static const char *const hb_skill[4][2] = { { "strafeChance", "0.6" }, { "intelligentSprintLevel", "1" }, { "cornerJumpChance", "0.3" }, { "slideChance", "0.5" } };
static const char *const hb_fire[][2] = {
    { "reactionTime", "80" }, { "averageEnemySightTime", "150" }, { "minAimResponse", "30" }, { "maxAimResponse", "90" },
    { "minInaccuracy", "0.15" }, { "maxInaccuracy", "0.45" }, { "sightTurnAroundPenalty", "0.3" }, { "awareViewAngle", "55" },
    { "minBurstFireTime", "600" }, { "maxBurstFireTime", "1000" }, { "minTimeBetweenBursts", "250" }, { "maxTimeBetweenBursts", "450" },
    { "minNonAutoFireDelay", "100" }, { "maxNonAutoFireDelay", "220" }, { "adsDelayFireTime", "40" }, { "chanceToSeekOutKiller", "1" },
    { "absoluteMaxWeapRangeScale_Rifle", "1.5" }, { "absoluteMaxWeapRangeScale_SMG", "1.5" }, { "absoluteMaxWeapRangeScale_MG", "1.5" },
    { "absoluteMaxWeapRangeScale_Pistol", "1.5" }, { "absoluteMaxWeapRangeScale_Spread", "1.5" },
};
/* [hbcombat] (2026-12-11, user: "bots should tackle sprint and aim down sights when shoot, ... quickly move left to right
 * and back when shooting and when shooting they should not stop until their target is dead"; Android: br_director.c).
 * [game] humanbots_combat bits (default 15): 1 tactical sprint, 2 ADS when shooting, 4 strafe left/right while
 * shooting, 8 keep firing (no pauses between bursts). */
static const char *const hb_ads[][2] = { { "adsAllowed", "1" }, { "fireFromHipDist", "0" } };
static const char *const hb_hold[][2] = {
    { "minBurstFireTime", "6000" }, { "maxBurstFireTime", "10000" }, { "minTimeBetweenBursts", "0" }, { "maxTimeBetweenBursts", "40" },
    { "minNonAutoFireDelay", "70" }, { "maxNonAutoFireDelay", "140" },
};
static int hb_cfg_v(int k) {   /* 0 on, 1 aggressive shooting, 2 combat bits */
    static int v[3] = { -1, -1, 15 };
    if (v[0] < 0) { extern const char *rt_setting(const char *, const char *, const char *);
        const char *a = rt_setting("game", "humanbots", "1"), *b = rt_setting("game", "humanbots_aggr", "1"), *cc = rt_setting("game", "humanbots_combat", "15");
        v[1] = !(b && atoi(b) == 0); v[0] = !(a && atoi(a) == 0); v[2] = cc ? atoi(cc) : 15;
        fprintf(stderr, "[lab] human-like bots %s%s\n", v[0] ? "on" : "off", v[0] ? (v[1] ? " (aggressive shooting on)" : " (aggressive shooting off)") : ""); fflush(stderr); }
    return v[k];
}
static void hb_skills(Ctx *c, uint64_t bs, int move, int fire) {   /* caller saves / restores the registers */
    if (move) for (int i = 0; i < 4; i++) lab_call(c, 0x21ef5d8, bs, (uint64_t)(uintptr_t)hb_skill[i][0], (uint64_t)(uintptr_t)hb_skill[i][1], 0);
    if (fire) for (int i = 0; i < (int)(sizeof hb_fire / sizeof hb_fire[0]); i++) lab_call(c, 0x21ef5d8, bs, (uint64_t)(uintptr_t)hb_fire[i][0], (uint64_t)(uintptr_t)hb_fire[i][1], 0);
    int cm = hb_cfg_v(2);   /* [hbcombat] last: wins over the sets above */
    if (cm & 2) for (int i = 0; i < 2; i++) lab_call(c, 0x21ef5d8, bs, (uint64_t)(uintptr_t)hb_ads[i][0], (uint64_t)(uintptr_t)hb_ads[i][1], 0);
    if (cm & 8) for (int i = 0; i < (int)(sizeof hb_hold / sizeof hb_hold[0]); i++) lab_call(c, 0x21ef5d8, bs, (uint64_t)(uintptr_t)hb_hold[i][0], (uint64_t)(uintptr_t)hb_hold[i][1], 0);
}
static float hb_dec(int v) { float m = (float)(v & 0x7ffff) * (180.f / 524287.f); return (v >> 19) & 1 ? -m : m; }
static int hb_enc(float a) {
    while (a > 180.f) a -= 360.f; while (a < -180.f) a += 360.f;
    int neg = a < 0.f; float m = neg ? -a : a; if (m > 180.f) m = 180.f;
    int q = (int)(m * (524287.f / 180.f) + 0.5f); if (q > 524287) q = 524287;
    return (neg << 19) | q;
}
static float hb_wrap(float a) { while (a > 180.f) a -= 360.f; while (a < -180.f) a += 360.f; return a; }
static float hb_u(void) { return (float)(brd_rand() & 0xffff) / 65535.f; }
static float hb_n(void) { return (hb_u() + hb_u() + hb_u() - 1.5f) * 1.41f; }
static float hb_abs(float x) { return x < 0.f ? -x : x; }
static float hb_clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
#define HB_FIRE 0
#define HB_SPRINT 1
#define HB_JUMP 8
#define HB_CROUCH 7
#define HB_ADS 9
#define HB_TAC 44
/* [realistic] Multiplayer: the layer runs only on the bots of a team whose difficulty is REALISTIC (5, BOTS page), from the
 * match start line ("local-create-match-lobby:<map>:<squad>:0:<team 1>:<team 2>", online "...:lan-lobby-start:<n>:mp:<t1>:<t2>",
 * defaultLua.lua; free-for-all: both the same). Battle Royale: always on (2026-12-10, user: "make the realistic bots their own
 * difficulty in multiplayer"). */
int hb_real[2];
static void hb_real_parse(const char *p) {   /* p: "<team 1>:<team 2>" or NULL */
    hb_real[0] = p ? atoi(p) != 0 : 0; const char *q = p ? strchr(p, ':') : NULL; hb_real[1] = q ? atoi(q + 1) != 0 : 0;
    fprintf(stderr, "[lab] realistic bots (multiplayer): team 1 %s, team 2 %s\n", hb_real[0] ? "on" : "off", hb_real[1] ? "on" : "off"); fflush(stderr);
}
static void hb_apply(Ctx *c, uint64_t client, uint8_t *cmd) {
    int mp = !br_cfg[0];
    if (!mp && brd_last_eject < 0) return;
    uint64_t bot = BR_RD64(client + 0x6b0); if (!bot) return;
    uint64_t ent = BR_RD64(bot); if (!ent) return;
    int id = *(int16_t *)(uintptr_t)ent; if (id < 0 || id >= BR_MAXC) return;
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return;
    if (mp && !hb_real[*(uint8_t *)(uintptr_t)(ps + 0x7bfc) == 2]) return;   /* [realistic] this team's difficulty is not REALISTIC */
    BrBot *b = &brb[id]; HbBot *h = &hb_st[id];
    int now = br_now();
    if (BR_RD32(ent + 0x1d0) <= 0 || BR_RD32(ps + 0x10) != 0 || *(volatile uint8_t *)(uintptr_t)(ps + 0x8824) || (!mp && (!b->deployed || b->dead || b->stg))) { h->t = 0; h->flick = 0; return; }
    if (!h->mskill_t || now - h->mskill_t > 20000 || now < h->mskill_t) {   /* the game's movement settings + aggressive shooting, every 20 s */
        uint64_t bs0 = brd_bot(id);
        if (bs0) { BrSave sv0; br_save(c, &sv0); hb_skills(c, bs0, 1, hb_cfg_v(1) && (mp || !brd_elite())); br_load(c, &sv0); }
        h->mskill_t = now ? now : 1;
    }
    int dtm = h->t ? now - h->t : 50; h->t = now;
    if (dtm <= 0) return;
    if (dtm > 200) { dtm = 50; h->o[0] = h->o[1] = h->v[0] = h->v[1] = h->d[0] = h->d[1] = h->dv[0] = h->dv[1] = 0.f; h->flick = 0; h->raw[0] = 999.f; }
    float dt = (float)dtm * 0.001f;
    uint64_t *btn = (uint64_t *)cmd; uint64_t cb = *btn;
    int32_t *ang = (int32_t *)(cmd + 0x2c);
    float *vel = (float *)(uintptr_t)(ps + 0x4c);
    float sp = vel[0] * vel[0] + vel[1] * vel[1];
    int firing = (int)((cb >> HB_FIRE) & 1ULL);
    if (firing) { if (!h->fire_t || now - h->fire_t > 300) h->fire_start = now; h->fire_t = now; }
    int fight = h->fire_t && now - h->fire_t < 2500;
    hb_stat[6]++; if (fight) hb_stat[5]++; if (firing) hb_stat[7]++;
    if (!hb_stat_t) hb_stat_t = now;
    else if (now - hb_stat_t >= 30000) {
        if (hb_nstat++ < 200) { fprintf(stderr, "[lab] hb last 30 s: overshoots %d, sprint frames %d, slides %d, jumps %d, crouches %d, fight frames %d of %d, firing %d (%s)\n",
            hb_stat[0], hb_stat[1], hb_stat[2], hb_stat[3], hb_stat[4], hb_stat[5], hb_stat[6], hb_stat[7], mp ? "multiplayer" : "BR"); fflush(stderr); }
        if (hb_cfg_v(2) && hb_nstat < 200) { int *q = hb_cst; fprintf(stderr, "[lab] hb combat last 30 s: tactical sprints %d, ads frames %d, strafe turns %d, speed sprint %d / tactical %d, while shooting %d\n",
            q[0], q[1], q[2], q[4] ? q[3] / q[4] : 0, q[6] ? q[5] / q[6] : 0, q[9] ? q[8] / q[9] : 0); fflush(stderr); }
        memset(hb_stat, 0, sizeof hb_stat); memset(hb_cst, 0, sizeof hb_cst); hb_stat_t = now;
    }
    /* movement */
    signed char fwd = (signed char)cmd[0xf4];
    if (!fight && fwd > 60 && !((cb >> HB_CROUCH) & 1ULL)) { cb |= 1ULL << HB_SPRINT; h->sprint_t = now; hb_stat[1]++; }
    if (fight) {
        if (h->sprint_t && now - h->sprint_t < 400 && sp > 180.f * 180.f && now - h->slide_t > 4000 && hb_u() < 0.6f) {
            cb |= (1ULL << HB_SPRINT) | (1ULL << HB_CROUCH); h->slide_t = now; h->crouch_until = now + 350; hb_stat[2]++; }
        if (!h->next_jump) h->next_jump = now + 1200 + (int)(hb_u() * 2500.f);
        else if (now >= h->next_jump) { if (hb_u() < 0.45f && sp > 40.f * 40.f) { cb |= 1ULL << HB_JUMP; hb_stat[3]++; } h->next_jump = now + 1800 + (int)(hb_u() * 3500.f); }
        if (!h->next_crouch) h->next_crouch = now + 1500 + (int)(hb_u() * 3000.f);
        else if (now >= h->next_crouch) { if (firing && hb_u() < 0.4f) { h->crouch_until = now + 350 + (int)(hb_u() * 600.f); hb_stat[4]++; } h->next_crouch = now + 2500 + (int)(hb_u() * 4000.f); }
    } else { h->next_jump = 0; h->next_crouch = 0; }
    if (now < h->crouch_until) cb |= 1ULL << HB_CROUCH;
    {   /* [hbcombat] */
        int cm = hb_cfg_v(2), shooting = firing || (h->fire_t && now - h->fire_t < 500);
        float spd = __builtin_sqrtf(sp);
        if ((cm & 1) && !fight && ((cb >> HB_SPRINT) & 1ULL) && !((cb >> HB_CROUCH) & 1ULL)) {
            /* tactical sprint = command bit 44, held (found 2026-12-11 on Android by probing bits while sprinting: speed
             * ~205 -> ~283; a second sprint press does nothing). After 0.3 s of running; the game ends / recharges it. */
            if (!h->run_t) h->run_t = now;
            if (now - h->run_t > 300 && fwd > 60) { cb |= 1ULL << HB_TAC; if (!h->tac_t || now - h->tac_t > 1500) hb_cst[0]++; h->tac_t = now; hb_cst[5] += (int)spd; hb_cst[6]++; }
            else { hb_cst[3] += (int)spd; hb_cst[4]++; }
        } else h->run_t = 0;
        if ((cm & 2) && shooting && now - h->slide_t > 450) { cb |= 1ULL << HB_ADS; cb &= ~(1ULL << HB_SPRINT); hb_cst[1]++; }
        if (shooting) { hb_cst[8] += (int)spd; hb_cst[9]++; }
        if ((cm & 4) && shooting) {   /* quick left / right steps while shooting */
            if (now >= h->strafe_t || now < h->strafe_t - 1000) { h->strafe_dir = h->strafe_dir > 0 ? -1 : 1; h->strafe_t = now + 200 + (int)(hb_u() * 350.f); hb_cst[2]++; }
            cmd[0xf5] = (uint8_t)(int8_t)(h->strafe_dir > 0 ? 127 : -127);
        }
    }
    *btn = cb;
    /* aim */
    float raw[2] = { hb_dec(ang[0]), hb_dec(ang[1]) };
    if (h->raw[0] > 900.f) { h->raw[0] = raw[0]; h->raw[1] = raw[1]; return; }
    float d0 = hb_wrap(raw[0] - h->raw[0]), d1 = hb_wrap(raw[1] - h->raw[1]);
    h->raw[0] = raw[0]; h->raw[1] = raw[1];
    float rate = (hb_abs(d0) + hb_abs(d1)) / dt;
    if (now - h->os_t < 600) { h->flick = 0; }
    else if (rate > 90.f) { if (!h->flick) { h->flick = 1; h->acc[0] = h->acc[1] = 0.f; } h->acc[0] += d0; h->acc[1] += d1; }
    else if (h->flick && rate < 30.f) {
        h->flick = 0;
        float mag = hb_abs(h->acc[0]) + hb_abs(h->acc[1]);
        if (mag > 8.f && hb_u() < (fight || mag > 25.f ? 0.8f : 0.5f)) {
            float A = hb_clamp(mag * (0.06f + 0.12f * hb_u()) + 0.4f + hb_u(), 0.8f, 7.f);
            float k = 1.9f * A * 11.f / mag;
            h->v[0] += h->acc[0] * k * 0.5f; h->v[1] += h->acc[1] * k;
            h->os_t = now; hb_stat[0]++;
        }
    }
    const float w0 = 11.f, z = 0.45f;
    for (int i = 0; i < 2; i++) {
        h->v[i] += (-w0 * w0 * h->o[i] - 2.f * z * w0 * h->v[i]) * dt;
        h->o[i] += h->v[i] * dt;
        h->o[i] = hb_clamp(h->o[i], -10.f, 10.f);
    }
    float sprayed = firing && h->fire_start ? (float)(now - h->fire_start) * 0.001f : 0.f;
    float amp = sprayed > 0.35f ? hb_clamp((sprayed - 0.35f) * 1.2f, 0.f, 1.8f) : 0.f;
    for (int i = 0; i < 2; i++) {
        h->dv[i] += (hb_n() * 6.f * amp - 3.f * h->dv[i] - 4.f * h->d[i]) * dt;
        h->d[i] += h->dv[i] * dt;
        if (amp == 0.f) h->d[i] *= 0.85f;
    }
    if (amp > 0.f) h->d[0] -= 0.6f * amp * dt;
    h->d[0] = hb_clamp(h->d[0], -3.f, 2.f); h->d[1] = hb_clamp(h->d[1], -2.5f, 2.5f);
    float tremor = fight ? 0.08f : 0.f;
    float p = raw[0] + h->o[0] + h->d[0] + hb_n() * tremor, y = raw[1] + h->o[1] + h->d[1] + hb_n() * tremor;
    /* [lookup] (2026-12-23) the command is not the view: view = command + the player's offset (ps+0x13c pitch, 0x140 yaw). The limit has to
     * hold for the view: with a large offset (Scrapyard: -170 after the match intro) it pinned the view to the sky, the bots saw nobody. */
    { float off = *(float *)(uintptr_t)(ps + 0x13c); if (off > -360.f && off < 360.f) p = hb_clamp(hb_wrap(p + off), -85.f, 85.f) - off; }
    ang[0] = hb_enc(p); ang[1] = hb_enc(y);
    if (hb_logs < 6 && hb_abs(h->o[1]) > 2.f) { hb_logs++; fprintf(stderr, "[lab] hb overshoot bot %d: view %.1f %.1f, offset %.2f %.2f, drift %.2f%s\n", id, raw[0], raw[1], h->o[0], h->o[1], h->d[1], firing ? ", firing" : ""); fflush(stderr); }
}
/* [moremodes] DMZ: grunts are one side, not rival squads (Luka 2026-12-18). The game's bot brain keeps the enemy it
 * picked by the BR squads (setting the team bytes ps+0x7bfc / 0x7bec of all grunts alike did not stop it, and one
 * script team for all grunts crashed the script VM), so the command layer holds the trigger
 * while the first body in the grunt's line of fire is another grunt. */
extern int rt_dmz_grunt_role(int id); extern int rt_dmz_exfil_n; extern int rt_dmz_exfil_gen;
/* 2026-12-19: the enemy comes from the AI's own team byte (sentient = entity +0x170, team at +0x10: 0x2279200 turns it into
 * the mask of enemy teams, the enemy is the handle at +0x4c). One value for every grunt: they never pick each other, and the
 * brain drops an enemy that is not in the mask any more (0x21f1528). */
static void dmz_grunt_side(uint64_t ent) {
    static int gen = -1, side = -1, nl; uint64_t se = BR_RD64(ent + 0x170); if (!se) return;
    volatile uint8_t *t = (volatile uint8_t *)(uintptr_t)(se + 0x10); int id = *(int16_t *)(uintptr_t)ent;
    if (gen != rt_dmz_exfil_gen) { gen = rt_dmz_exfil_gen; side = -1; nl = 0; }
    if (side < 0) side = *t;
    if (*t != side) { if (nl++ < 80) { fprintf(stderr, "[moremodes] DMZ grunt %d: AI side %d -> %d\n", id, *t, side); fflush(stderr); } *t = (uint8_t)side; }
}
/* [dgsight] (Luka 2026-12-20: "bots should just wander around slowly and only start chasing when they see you"): a grunt is
 * ALERTED until dg_alert[id] (level ms). What alerts it: its own brain wants to fire (the bot brain fires only at an enemy it
 * sees: the fire bit in the command, dmz_grunt_cmd), a hit from a player (dmz_grunt_damage), a player within DG_HEAR, or an
 * alerted grunt within DG_CALL that saw the player itself (dg_saw). Alerted: it runs to the player (GRUNT_RANGE) as before.
 * Not alerted: it walks (no sprint, tactical sprint or full stick: DG_WALK of the stick) and wanders around its spot. */
#define DG_ALERT_MS 15000
#define DG_HEAR 350.f
#define DG_CALL 900.f
#define DG_WALK 0.45f
#define DG_REACT 900
#define DG_BURST 700
#define DG_PAUSE 900
static volatile int dg_alert[BR_MAXC], dg_saw[BR_MAXC], dg_seen0[BR_MAXC];
/* [dgstock] (Luka 2026-12-21: "build ai that resembles the stock one", MWII DMZ's own AI soldiers): what a grunt knows is a
 * LAST KNOWN POSITION (dg_lkp, set when it sees or is shot by a player, from a squad mate's radio call, or from the noise of a
 * fight); without fresh sight it goes there and searches instead of homing in on the player. Squad radio: DG_RADIO, one second
 * after the call. A grunt that is shot or whose squad mate is shot brings the grunts within DG_FIGHT along. Shooting from range
 * (over DG_STAND), every second grunt kneels and stands still. The alert runs out after DG_ALERT_MS: back to the post. */
#define DG_RADIO 2000.f
#define DG_FIGHT 2500.f
#define DG_FRESH 4000
#define DG_STAND 1200.f
static float dg_lkp[BR_MAXC][3]; static volatile int dg_lkp_t[BR_MAXC], dg_tdist[BR_MAXC];
static void dg_know(int id, int now, const float *q) { if (id <= 0 || id >= BR_MAXC || !q) return; for (int j = 0; j < 3; j++) dg_lkp[id][j] = q[j]; dg_lkp_t[id] = now; }
static void dg_alert_set(int id, int now, int saw) { if (id <= 0 || id >= BR_MAXC || !now) return; dg_alert[id] = now + DG_ALERT_MS; if (saw) dg_saw[id] = now; }
static int dg_alerted(int id, int now) { int a = dg_alert[id]; return a && now < a && now > a - DG_ALERT_MS - 1000; }   /* (an old match's value: not alerted) */
static int dgn_t0;   /* defined with the patrol state below */
/* [dgcar] probe (WZM_DMZ_CARTEST=1): a grunt beside a vehicle tries each button; logs what changes */
static int ct_on = -1, ct_id, ct_t, ct_veh; static float ct_vp[3];
static int ct_enabled(void) { if (ct_on < 0) { const char *e = getenv("WZM_DMZ_CARTEST"); ct_on = e && *e == '1'; } return ct_on; }
static void ct_cmd(int id, uint64_t ps, uint8_t *cmd) {
    if (!ct_id || id != ct_id || !ct_t) return; int now = br_now(); if (now < ct_t) return;
    int slot = (now - ct_t) / 1200, ph = (now - ct_t) % 1200;
    static const int8_t bits[] = { 2, 3, 4, 5, 6, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
        41, 42, 43, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63 };
    signed char *mv = (signed char *)(cmd + 0xf4); mv[0] = mv[1] = 0;
    *(uint64_t *)cmd &= ~((1ULL << HB_FIRE) | (1ULL << HB_SPRINT));
    float *p = (float *)(uintptr_t)(ps + 0x40); float yaw = atan2f(ct_vp[1] - p[1], ct_vp[0] - p[0]) * 57.29578f;
    int32_t *ang = (int32_t *)(cmd + 0x2c); ang[0] = hb_enc(15.f); ang[1] = hb_enc(yaw);
    if (getenv("WZM_DMZ_CARBITS") && slot < (int)sizeof bits && ph < 900) *(uint64_t *)cmd |= 1ULL << bits[slot];
    static int lslot = -1; uint64_t ve = brd_ent(ct_veh);
    if (slot != lslot && slot <= (int)sizeof bits) { lslot = slot; float d = sqrtf(brd_d2(p, ct_vp));
        fprintf(stderr, "[dgcar] grunt %d bit %d: pm %d, at %.0f %.0f %.0f, %.0f from the car, z diff %.0f, veh +0x178 %llx, view %.0f %.0f want %.0f, ps+0x1c %x ps+0x14 %x\n", id, slot > 0 ? bits[slot - 1] : -1, BR_RD32(ps + 0x10), p[0], p[1], p[2], d, p[2] - ct_vp[2],
            (unsigned long long)(ve ? BR_RD64(ve + 0x178) : 0), *(float *)(uintptr_t)(ps + 0x2cc), *(float *)(uintptr_t)(ps + 0x2d0), yaw, BR_RD32(ps + 0x1c), BR_RD32(ps + 0x14)); fflush(stderr); }
}
static void ct_drive(Ctx *c, uint64_t ent, int now) {   /* moves the car on a circle (G_SetOrigin) and the grunt with it; logs whether it stays */
    if (!ct_t || now < ct_t) return; uint64_t ve = brd_ent(ct_veh); if (!ve) return;
    static int lt, last_set; static float want[3];
    float *cur = (float *)(uintptr_t)(ve + 0x148);
    if (now - lt >= 1000) { lt = now; fprintf(stderr, "[dgcar] t %d: car at %.0f %.0f %.0f, set %.0f %.0f %.0f (%.0f off)\n", now - ct_t, cur[0], cur[1], cur[2], want[0], want[1], want[2], sqrtf(brd_d2(cur, want))); fflush(stderr); }
    if (now - last_set < 50) return; last_set = now;
    float a = (float)(now - ct_t) * (6.2831853f / 20000.f);
    want[0] = ct_vp[0] + 600.f * cosf(a) - 600.f; want[1] = ct_vp[1] + 600.f * sinf(a); want[2] = ct_vp[2];
    lab_call(c, 0x3fcb1a8, ve, (uint64_t)(uintptr_t)want, 1, 0);
    float p[3] = { want[0], want[1], want[2] + 70.f }, ang[3] = { 0, a * 57.29578f + 90.f, 0 };
    if (getenv("WZM_DMZ_CARRIDE")) br_teleport(c, ent, p, ang);
}
static void ct_place(Ctx *c, int id, uint64_t ent, int now) {
    if (ct_id || !dgn_t0 || now - dgn_t0 < 15000) return;
    int best = -1; float bd = 1e30f; uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return; float *gp = (float *)(uintptr_t)(ps + 0x40);
    for (int i = 0; i < 2048; i++) { uint64_t e = brd_ent(i); if (!e) break; if (BR_RDU16(e + 8) != 14 || !BR_RD64(e + 0x178)) continue;
        float d = brd_d2((const float *)(uintptr_t)(e + 0x148), gp); if (d < bd) { bd = d; best = i; } }
    if (best < 0) return; uint64_t ve = brd_ent(best); memcpy(ct_vp, (const void *)(uintptr_t)(ve + 0x148), 12);
    float p[3] = { ct_vp[0] + 120.f, ct_vp[1], ct_vp[2] + 30.f }, ang[3] = { 0, 180.f, 0 };
    if (!__sync_bool_compare_and_swap(&ct_id, 0, id)) return; ct_veh = best; ct_t = now + 2500; br_teleport(c, ent, p, ang);
    fprintf(stderr, "[dgcar] grunt %d put beside vehicle %d at %.0f %.0f %.0f (it was %.0f away)\n", id, best, ct_vp[0], ct_vp[1], ct_vp[2], sqrtf(bd)); fflush(stderr);
}
static void dmz_grunt_cmd(uint64_t client, uint8_t *cmd) {
    if (!rt_dmz_exfil_n) return;
    uint64_t bot = BR_RD64(client + 0x6b0), ent = bot ? BR_RD64(bot) : 0; if (!ent) return;
    int id = *(int16_t *)(uintptr_t)ent; uint64_t ps;
    if (ct_enabled() && id == ct_id && ct_id) { uint64_t ps2 = BR_RD64(ent + 0x168); if (ps2) ct_cmd(id, ps2, cmd); return; }   /* [dgcar] */
    if (!rt_dmz_grunt_role(id) || !brd_alive(id, &ps)) return; dmz_grunt_side(ent);
    {   /* [dgsight] the brain shoots: it sees somebody (the grunts are one side, so a player or a player's bot). Not alerted: it walks. */
        int now = br_now();
        if (*(uint64_t *)cmd & (1ULL << HB_FIRE)) { static int nl; if (!dg_alerted(id, now)) { dg_seen0[id] = now; if (nl++ < 40) { fprintf(stderr, "[moremodes] DMZ grunt %d sees an enemy (it shoots): alerted\n", id); fflush(stderr); } } dg_alert_set(id, now, 1);
            /* [dgcalm] (Luka 2026-12-20: "bots should fight less aggressively in dmz"): DG_REACT ms before the first shot at
             * somebody it just saw, then bursts (DG_BURST ms firing, DG_PAUSE ms not, each grunt in its own rhythm), no tactical sprint */
            int since = now - dg_seen0[id], ph = (now + id * 397) % (DG_BURST + DG_PAUSE);
            if ((since >= 0 && since < DG_REACT) || ph >= DG_BURST) *(uint64_t *)cmd &= ~(1ULL << HB_FIRE);
            *(uint64_t *)cmd &= ~(1ULL << HB_TAC);
            if ((id & 1) && dg_tdist[id] > (int)DG_STAND) {   /* [dgstock] kneels and holds still to shoot from range */
                *(uint64_t *)cmd |= 1ULL << HB_CROUCH; *(uint64_t *)cmd &= ~(1ULL << HB_SPRINT); signed char *mv = (signed char *)(cmd + 0xf4); mv[0] = mv[1] = 0; } }
        else if (dg_alerted(id, now)) *(uint64_t *)cmd &= ~(1ULL << HB_TAC);   /* [dgcalm] */
        else {
            *(uint64_t *)cmd &= ~((1ULL << HB_SPRINT) | (1ULL << HB_TAC));
            signed char *mv = (signed char *)(cmd + 0xf4);
            for (int j = 0; j < 2; j++) mv[j] = (signed char)(int)((float)mv[j] * DG_WALK);
        }
    }
    if (!(*(uint64_t *)cmd & ((1ULL << HB_FIRE) | 0x200))) return;
    if (*(uint64_t *)cmd & 0x200) {   /* melee (command bit 0x200): only with a player within reach, never at a grunt */
        const float *o0 = (const float *)(uintptr_t)(ps + 0x40); int human = 0;
        for (int j = 0; j < brd_maxc() && !human; j++) { uint64_t p2; if (j == id || rt_dmz_grunt_role(j) || !brd_alive(j, &p2)) continue;
            if (brd_d2(o0, (const float *)(uintptr_t)(p2 + 0x40)) < 150.f * 150.f) human = 1; }
        if (!human) { *(uint64_t *)cmd &= ~0x200ULL; static int nm; if (nm++ < 6) { fprintf(stderr, "[moremodes] DMZ grunt %d: melee without a player in reach dropped\n", id); fflush(stderr); } }
    }
    if (!(*(uint64_t *)cmd & (1ULL << HB_FIRE))) return;
    const float *o = (const float *)(uintptr_t)(ps + 0x40);
    float pit = *(float *)(uintptr_t)(ps + 0x2cc) * 0.0174533f, yaw = *(float *)(uintptr_t)(ps + 0x2d0) * 0.0174533f;
    float dir[3] = { cosf(pit) * cosf(yaw), cosf(pit) * sinf(yaw), -sinf(pit) }, eye[3] = { o[0], o[1], o[2] + 60.f };
    float best = 1e30f; int who = -1;
    for (int j = 0; j < brd_maxc(); j++) {
        uint64_t p2; if (j == id || !brd_alive(j, &p2)) continue;
        const float *q = (const float *)(uintptr_t)(p2 + 0x40);
        float d[3] = { q[0] - eye[0], q[1] - eye[1], q[2] + 40.f - eye[2] };
        float al = d[0] * dir[0] + d[1] * dir[1] + d[2] * dir[2]; if (al <= 0.f) continue;
        float pp = d[0] * d[0] + d[1] * d[1] + d[2] * d[2] - al * al;
        float r = 45.f + al * 0.03f; if (pp > r * r || al >= best) continue;
        best = al; who = j;
    }
    if (who >= 0 && rt_dmz_grunt_role(who)) {
        *(uint64_t *)cmd &= ~(1ULL << HB_FIRE);
        static int nl; if (nl++ < 12) { fprintf(stderr, "[moremodes] DMZ grunt %d holds fire: grunt %d in the line of fire\n", id, who); fflush(stderr); }
    }
}
/* rt.c hook 0x21efd58 (bot user command builder, x0 = server client, x1 = usercmd): the game's command first, then the layer */
static void bot_budget_cmd(uint64_t client, const uint8_t *cmd); static void bot_budget(int lt);   /* [botbudget] */
static void brp_cmd(Ctx *c, uint64_t client, uint8_t *cmd);   /* [brpolish] br_polish.inc */
int zr_zombie(int id); static int zr_press_on(void); static void zr_press_cmd(Ctx *c, uint64_t client, uint64_t cmd);   /* [zrounds], after its include */
volatile int rt_fog_sight;   /* [winterfog] how far bots may shoot in the snow maps' fog, 0 = no fog (winter_maps.inc) */
#define WF_U64 uint64_t
#define WF_SIN sinf
#include "winter_sight.h"
static void wf_cmd(uint64_t client, uint64_t cmd) {
    uint64_t *btn = (uint64_t *)(uintptr_t)cmd, bot = BR_RD64(client + 0x6b0); if (!bot || !(*btn & (1ULL << HB_FIRE)) || !wf_blind(BR_RD64(bot), rt_fog_sight, br_cfg[0] != 0)) return;
    *btn &= ~(1ULL << HB_FIRE); static int n; if (++n == 1 || n % 5000 == 0) { fprintf(stderr, "[winterfog] bots held their fire at somebody behind the fog: %d frames\n", n); fflush(stderr); }
}
int lab_hb_hook(Ctx *c) {
    static __thread int in = 0;
    if (!in) { static int bl = -1; int lt = br_now(); if (lt != bl) { bl = lt; bot_budget(lt); } }   /* [botbudget] here: always the server thread */
    int zr = zr_press_on();   /* [zrounds] melee presses for MP zombies, after the game's command */
    if (in || (!hb_cfg_v(0) && !zr && !rt_fog_sight)) return 0;
    uint64_t client = c->x[0], cmd = c->x[1];
    in = 1; rt_call(c, IMG(0x21efd58)); in = 0;
    if (client && cmd && rt_fog_sight) wf_cmd(client, cmd);   /* [winterfog] before the layers that read the trigger */
    if (client && cmd && hb_cfg_v(0)) { BrSave s; br_save(c, &s); brp_cmd(c, client, (uint8_t *)(uintptr_t)cmd); hb_apply(c, client, (uint8_t *)(uintptr_t)cmd); br_load(c, &s); dmz_grunt_cmd(client, (uint8_t *)(uintptr_t)cmd); bot_budget_cmd(client, (const uint8_t *)(uintptr_t)cmd); }
    if (client && cmd && zr) zr_press_cmd(c, client, cmd);
    return 1;
}
/* the staging area (pre-match / Resurgence respawn holding spot: Rebirth x -13000..-14000 at sea, z -1400..-1700;
 * Verdansk x 36000..39000): off the map, i.e. outside the path nodes' box by 2000, or under its lowest node by 800.
 * Not "far from any node": Verdansk has open stretches with no node for 2500+ units. */
static int brd_staging(const float *p) {
    static uint64_t ka; static int kn; static float bb[6];
    int n; uint64_t a = brd_nodes(&n); if (!a) return 1;
    if (a != ka || n != kn) {
        float b0[6] = { 3.4e38f, 3.4e38f, 3.4e38f, -3.4e38f, -3.4e38f, -3.4e38f };
        for (int i = 0; i < n; i++) { float *q = brd_node(a, i); if (q[0] == 0.f && q[1] == 0.f) continue;
            for (int j = 0; j < 3; j++) { if (q[j] < b0[j]) b0[j] = q[j]; if (q[j] > b0[3 + j]) b0[3 + j] = q[j]; } }
        memcpy(bb, b0, sizeof bb); ka = a; kn = n;
        fprintf(stderr, "[lab] br nodes: %d, box x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f\n", n, bb[0], bb[3], bb[1], bb[4], bb[2], bb[5]); fflush(stderr);
    }
    const float m = 2000.f;
    return p[0] < bb[0] - m || p[0] > bb[3] + m || p[1] < bb[1] - m || p[1] > bb[4] + m || p[2] < bb[2] - 800.f;
}
/* [goalq] Setting or clearing a bot's goal notifies the scripts. The per-client hook below runs on several worker threads at
 * once, the script VM is for one thread: with many bots getting goals together the VM's stack was overwritten (2026-12-18,
 * crashes in 0x2e7c4a8 / 0x10f416c / 0x10f54ac since 2026-12-15, any Battle Royale match with bots). So the goals only go into
 * a queue, and lab_brd_goals sets them on the server thread right before the engine runs the waiting scripts (0x2e7ee64). */
static struct { int id, kind, type, retry; float p[3], r; uint64_t ms; } goalq[512];   /* kind 0 goal, 1 clear */
static int goalq_n; static volatile LONG goalq_l;
static int goalq_add(int id, int kind, const float *p, float radius, int type, int retry) {
    while (InterlockedExchange(&goalq_l, 1)) YieldProcessor();
    int k = goalq_n < 512 ? goalq_n++ : -1;
    if (k >= 0) { goalq[k].id = id; goalq[k].kind = kind; goalq[k].type = type; goalq[k].retry = retry; goalq[k].r = radius; goalq[k].ms = lab_now_ms(); for (int j = 0; j < 3; j++) goalq[k].p[j] = p ? p[j] : 0.f; }
    InterlockedExchange(&goalq_l, 0);
    return k >= 0;
}
/* 1 = queued; a goal the game refuses puts the bot's mode back to 0 (retry: clear the game's own goal and set it again) */
static int brd_goal(int id, float *p, float radius, int type, int retry) { return goalq_add(id, 0, p, radius, type, retry); }
static void brd_clear(int id) { goalq_add(id, 1, NULL, 0.f, 0, 0); }
static int goalq_set(Ctx *c, uint64_t bot, float *p, float radius, int type) {
    c->x[0] = bot; c->x[1] = (uint64_t)(uintptr_t)p; c->x[2] = (uint64_t)type; c->x[3] = 0; c->x[4] = 0;
    c->v[0].f[0] = radius; c->v[1].f[0] = -1.f; c->x[30] = 0;
    rt_call(c, IMG(0x2210f9c));
    return (int)(c->x[0] & 1);
}
/* a node for a drop: next to a living squad mate, else a free node inside the circle (spread from other drops) */
static int brd_pick_drop(int id, unsigned team, float *out) {
    int n; uint64_t a = brd_nodes(&n); if (!a) return 0;
    for (int j = 0, mc = brd_maxc(); j < mc; j++) {   /* squad mate */
        if (j == id || !brb[j].deployed) continue;
        uint64_t ps; if (!brd_alive(j, &ps)) continue;
        if (*(uint8_t *)(uintptr_t)(ps + 0x7bfc) != team || *(uint8_t *)(uintptr_t)(ps + 0x8824)) continue;
        if (!brb[j].deploy_t) continue;   /* not dropped yet: still riding the plane (bots sit there with pm 0) */
        float *mp = (float *)(uintptr_t)(ps + 0x40);
        if ((unsigned)(br_now() - brb[j].deploy_t) < 3000u) { mp = brd_spot[j]; if (mp[0] == 0.f && mp[1] == 0.f) continue; }   /* dropped this moment, maybe on another thread */
        else if (brd_staging(mp)) continue;
        int k = brd_nearest(mp, NULL); if (k < 0) continue;
        if (mp[2] - brd_node(a, k)[2] > 600.f) {   /* in the air (parachute): the ground under his jump ([droppath]) */
            if (brd_spot[j][0] == 0.f && brd_spot[j][1] == 0.f) continue;
            k = brd_nearest(brd_spot[j], NULL); if (k < 0) continue;
        }
        float *q = brd_node(a, k); int s = id % 4;
        out[0] = q[0] + (s & 1 ? 60.f : -60.f); out[1] = q[1] + (s & 2 ? 60.f : -60.f); out[2] = q[2] + 40.f;
        return 1;
    }
    int cand[512], nc = 0;
    for (int pass = 0; pass < 5 && !nc; pass++)   /* [droppath] passes 0-1 only near the aircraft's flight line */
        for (int i = 0; i < n && nc < 512; i++) {
            float *q = brd_node(a, i); if (q[0] == 0.f && q[1] == 0.f) continue;
            if (pass < 2 && brd_path_n >= 2 && brd_path_d2(q) > (pass ? 5000.f * 5000.f : 3000.f * 3000.f)) continue;
            if (pass < 2 && brd_path_n < 2) continue;   /* no line known: straight to the old passes */
            if (pass < 4 && !brd_inside(q, 0.7f)) continue;
            int close_by = 0;
            if (pass == 0 || pass == 2) for (int u = 0; u < brd_nused; u++) if (brd_d2(brd_node(a, brd_used[u]), q) < 1500.f * 1500.f) { close_by = 1; break; }
            if (!close_by) cand[nc++] = i;
        }
    if (!nc) return 0;
    int k = cand[brd_rand() % nc];
    if (brd_nused < 64) brd_used[brd_nused++] = k; else brd_used[brd_rand() % 64] = k;
    float *q = brd_node(a, k); int s = id % 4;
    out[0] = q[0] + (s & 1 ? 60.f : -60.f); out[1] = q[1] + (s & 2 ? 60.f : -60.f); out[2] = q[2] + 40.f;
    return 1;
}
static void brd_cfg_mark(int id, const float *p) { for (int j = 0; j < 3; j++) brd_spot[id][j] = p[j]; brb[id].deployed = 1; brb[id].dead = 0; brb[id].deploy_t = br_now(); }
static void brd_deploy(Ctx *c, int id, uint64_t ent, uint64_t ps, const char *why, int sky) {   /* sky: skydive from 4500 above */
    unsigned team = *(uint8_t *)(uintptr_t)(ps + 0x7bfc);
    float p[3]; brd_lock(); int got = brd_pick_drop(id, team, p);
    if (got) brd_cfg_mark(id, p);
    brd_unlock(); if (!got) return;
    float ang[3] = { 0, *(float *)(uintptr_t)(ps + 0x2d0), 0 };
    float ground = p[2];
    if (sky) p[2] += 4500.f;   /* a skydive down (brd_spot keeps the ground point for the squad) */
    br_teleport(c, ent, p, ang);
    for (int j = 0; j < 3; j++) *(float *)(uintptr_t)(ps + 0x4c + 4 * j) = 0;
    BrBot *b = &brb[id]; int now = br_now();
    if (b->mode) { uint64_t bs = brd_bot(id); if (bs) brd_clear(id); }   /* our old zone / hunt / roam goal is void now */
    b->deployed = 1; b->dead = 0; b->deploy_t = now; b->stage_t = 0; b->stg = 0; b->stg_t = now; b->mode = 0; b->next_t = now + 3000 + id * 97;
    b->last_move_t = now; for (int j = 0; j < 3; j++) b->last[j] = p[j]; b->last[2] = ground;
    br_cfg[16 + id * 8] = 3;   /* "landed" for the starter gun / fists swap */
    static int nlog; if (nlog++ < 160) { fprintf(stderr, "[lab] br deploy client %d (%s, squad %u) at %.0f %.0f %.0f\n", id, why, team, p[0], p[1], p[2]); fflush(stderr); }
}
/* ---- BR bot death drop (2026-12-07): a dead bot only left the game's loot bag, empty and not usable (bots get their guns
 * natively, never into the game's BR inventory). Its guns now fall to the ground as real weapon pickups, like the engine's
 * weapon drop (Drop_Weapon 0x40ae340, placement as sv_place_drop: the engine's placement call is an empty stub).
 * The firearms of every living bot are copied about once a second (the inventory may already be gone in the frame the
 * death shows), a death queues them with the position, and the bot think hook 0x4070928 spawns them: the same place the
 * bot guns are granted. Not in the per-client frame 0x40789c0: that runs on the server's worker threads, and a new
 * weapon handle there stops the server ("Trying to acquire weapon handle while processing weapon map workers"). [debug] br_bot_drops=0 turns it off. */
static int br_firearm(Ctx *c, uint64_t w); static uint64_t br_inv(uint64_t entries, unsigned h);
/* [stdparts] A gun made from a bare name ("iw9_pi_golf18_mp") or from a Gunsmith build (the changed parts only) has no receiver, barrel,
 * stock ...: it shoots, but there is nothing to draw in the hands (2026-12-19: X13 and BAS-P from the DMZ stash). The game's scripts
 * add the standard parts for loadouts and loot; here they come from the weapon definition: def +0x260 +16*slot {u16 count, +8 list
 * of parts}, beside the list of possible parts at +0x58 / +0x60 (numbers as in dmz_wpn_of). Every complete gun has a part in slot 0;
 * one that has it is left as it is. */
static int wpn_std_parts(uint8_t *d) {
    unsigned wid = *(uint16_t *)d; uint64_t def = wid ? BR_RD64(IMG(0xe0aabe0) + (uint64_t)wid * 8) : 0; int k = 0; if (!def || d[0x10]) return 0;
    for (int s = 0; s < 15; s++) { if (d[0x10 + s] || !BR_RDU16(def + 0x260 + 16 * (uint64_t)s)) continue;
        uint64_t sl = BR_RD64(def + 0x268 + 16 * (uint64_t)s), part = sl ? BR_RD64(sl) : 0, L = BR_RD64(def + 0x60 + 16 * (uint64_t)s); int n = BR_RDU16(def + 0x58 + 16 * (uint64_t)s);
        for (int i = 0; part && L && i < n && i < 255; i++) if (BR_RD64(L + 8 * (uint64_t)i) == part) { d[0x10 + s] = (uint8_t)(i + 1); k++; break; } }
    return k;
}
static int brdd_on(void) { static int on = -1; if (on < 0) { extern const char *rt_setting(const char *, const char *, const char *); const char *v = rt_setting("debug", "br_bot_drops", "1"); on = !(v && atoi(v) == 0); } return on; }
static uint8_t brdd_desc[BR_MAXC][3][0x60]; static uint8_t brdd_n[BR_MAXC]; static int32_t brdd_t[BR_MAXC];
typedef struct { int16_t id; uint8_t n, give; float pos[3]; uint8_t desc[3][0x60]; } BrDrop;   /* give: [bo6loot] not a dead bot's, a new gun for client id */
static BrDrop brdd_q[32]; static int brdd_qn; static volatile long brdd_lock;
/* the dropped-item spawner 0x40adf88 raises DEV ERROR 1128 (0x468, server disconnect) for a weapon without a world model
 * (weapon def table *(img+0x56579c8), model at def+0x38): seen 2026-12-07 with weapon 121, a hidden weapon every bot carries */
static int brdd_model(unsigned wid) { uint64_t t = BR_RD64(IMG(0x56579c8)); if (!t || !wid) return 0; uint64_t d = BR_RD64(t + (uint64_t)wid * 8); return d && BR_RD64(d + 0x38) != 0; }
static void brdd_snap(Ctx *c, int id, uint64_t ps, int now) {
    if (brdd_t[id] && now - brdd_t[id] < 1000 && now >= brdd_t[id]) return;
    brdd_t[id] = now ? now : 1;
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0); if (!map) return;
    uint64_t entries = BR_RD64(map + 8); if (!entries) return;
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8))); int n = 0;
    for (int i = 0; i < 15 && n < 3; i++) {
        uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
        uint64_t o = br_inv(entries, h); if (!br_firearm(c, o) || !brdd_model(BR_RDU16(o))) continue;
        memset(brdd_desc[id][n], 0, 0x60); memcpy(brdd_desc[id][n], (void *)(uintptr_t)o, 0x5e); n++;
    }
    brdd_n[id] = (uint8_t)n;
}
static void brdd_died(int id, const float *pos) {
    if (!brdd_n[id]) { static int n0; if (n0++ < 20) { fprintf(stderr, "[lab] br bot %d died with no droppable gun\n", id); fflush(stderr); } return; }
    while (__atomic_exchange_n(&brdd_lock, 1, __ATOMIC_ACQUIRE)) { while (brdd_lock) __builtin_ia32_pause(); }
    if (brdd_qn < 32) { BrDrop *d = &brdd_q[brdd_qn++]; d->id = (int16_t)id; d->n = brdd_n[id]; d->give = 0;
        for (int j = 0; j < 3; j++) d->pos[j] = pos[j]; memcpy(d->desc, brdd_desc[id], sizeof d->desc); }
    brdd_n[id] = 0; brdd_t[id] = 0;
    __atomic_store_n(&brdd_lock, 0, __ATOMIC_RELEASE);
}
static void brdd_run(Ctx *c) {   /* bot think (0x4070928): spawn the queued drops */
    if (!brdd_qn) return;
    BrDrop q[32]; int n;
    while (__atomic_exchange_n(&brdd_lock, 1, __ATOMIC_ACQUIRE)) { while (brdd_lock) __builtin_ia32_pause(); }
    n = brdd_qn; memcpy(q, brdd_q, sizeof(BrDrop) * n); brdd_qn = 0;
    __atomic_store_n(&brdd_lock, 0, __ATOMIC_RELEASE);
    for (int k = 0; k < n; k++) {
        uint64_t ent = brd_ent(q[k].id); if (!ent) continue;
        int got = 0;
        for (int j = 0; j < q[k].n && !(got && rt_dmz_exfil_n); j++) {   /* a DMZ grunt leaves one gun */
            static uint8_t w[0x60]; memcpy(w, q[k].desc[j], 0x60);
            if (!brdd_model(*(uint16_t *)w)) continue;
            uint64_t item = q[k].give ? 0 : lab_call6(c, 0x40ae340, ent, (uint64_t)(uintptr_t)w, 0, 0, 0, 0);
            if (!item) item = lab_call(c, 0x40adf88, ent, (uint64_t)(uintptr_t)w, 0, 0);
            if (!item) continue;
            if (q[k].give) lab_call(c, 0x40ff378, ent, item, (uint64_t)(uintptr_t)w, 0);   /* [bo6loot] its default ammo, as Drop_Weapon does for an entity without an inventory */
            if (BR_RD32(item + 0x14) != 4) {
                static float o[3]; float a = (float)j * 2.094f + (float)q[k].id;
                o[0] = q[k].pos[0] + 28.f * cosf(a); o[1] = q[k].pos[1] + 28.f * sinf(a); o[2] = q[k].pos[2] + 20.f;
                lab_call(c, 0x3fcb1a8, item, (uint64_t)(uintptr_t)o, 1, 0);
                *(volatile int32_t *)(uintptr_t)(item + 0x18) = br_now();
            }
            got++;
            static int nl2; if (nl2++ < 120) { fprintf(stderr, q[k].give ? "[bo6loot] client %d: weapon %u on the ground (item %#llx) at %.0f %.0f %.0f\n" : "[lab] br bot %d died: weapon %u dropped (item %#llx) at %.0f %.0f %.0f\n", q[k].id, (unsigned)*(uint16_t *)w, (unsigned long long)item, q[k].pos[0], q[k].pos[1], q[k].pos[2]); fflush(stderr); }
        }
        if (!got) { static int nf; if (nf++ < 20) { fprintf(stderr, "[lab] br bot %d died: drop failed (%d guns)\n", q[k].id, q[k].n); fflush(stderr); } }
    }
}
/* [droppath] the bots of a human's squad that the game ejected in the same moment (dropped < 3 s ago, before the human's
 * jump was handled): next to the ground point under the human's jump, as squads jump together */
#include "br_polish.inc"   /* [brpolish] original bot BR (aladdin), bots jump from the aircraft */
static void brd_regroup(Ctx *c, int id, unsigned team) {
    float *hs = brd_spot[id]; if (hs[0] == 0.f && hs[1] == 0.f) return;
    int now = br_now();
    for (int j = 0, mc = brd_maxc(); j < mc; j++) {
        if (j == id || !brd_is_bot(j)) continue;
        BrBot *o = &brb[j]; if (!o->jumped || !o->deploy_t || (unsigned)(now - o->deploy_t) > 3000u) continue;
        uint64_t ps; if (!brd_alive(j, &ps)) continue;
        if (*(uint8_t *)(uintptr_t)(ps + 0x7bfc) != team) continue;
        uint64_t e = brd_ent(j); if (!e) continue;
        int s = j % 4; float p[3] = { hs[0] + (s & 1 ? 60.f : -60.f), hs[1] + (s & 2 ? 60.f : -60.f), hs[2] + 40.f };
        float ang[3] = { 0, *(float *)(uintptr_t)(ps + 0x2d0), 0 };
        brd_lock(); brd_cfg_mark(j, p); brd_unlock();
        br_teleport(c, e, p, ang); for (int k = 0; k < 3; k++) *(float *)(uintptr_t)(ps + 0x4c + 4 * k) = 0;
        for (int k = 0; k < 3; k++) o->last[k] = p[k];
        fprintf(stderr, "[lab] br regroup client %d next to its squad's human %d at %.0f %.0f %.0f\n", j, id, p[0], p[1], p[2]); fflush(stderr);
    }
}
/* [moremodes] DMZ grunts (Luka 2026-12-17: "is the map filled with grunts?"; 3.10 has DMZ's AI scripts but not its AI
 * soldiers): in a DMZ match (exfil zones set, main.c) the enemy bot squads become guards. Each squad gets a post, path
 * nodes spread over Rebirth by farthest-point sampling (away from the exfil zones and the host's spawn); a bot is put at
 * its squad's post as soon as it is alive (DMZ's 3 Rebirth spawns only fit the players: bots spawned at the map origin
 * and died), attacks an enemy within GRUNT_RANGE and otherwise walks back to the post. The host's squad is left alone. */
extern int rt_dmz_exfil_n, rt_dmz_exfil_gen; extern float rt_dmz_exfil_pts[8][3];
/* (2026-12-18, Luka: "every grunt should use shadow company skins and some should have armour like inside prison should
 * be enemys that are armed to the teeth but in other pois there should be no armour, less bots and less weapons"; as
 * MWII DMZ: light patrols at most places, a stronghold full of armoured heavies). The prison block of Rebirth (the map's
 * own location volume "map_prison", mp_mgl_escape4.zone: centre -1805 3478 1007, half size 320 1472 545) is the
 * stronghold: about half of the grunts (3..8), spread over the path nodes inside it, role HEAVY: an assault rifle or LMG
 * blueprint and hits on them count as against a 3-plate vest. The others guard the other posts in pairs, role LIGHT: a
 * plain pistol or SMG and hits count as without a vest (dmz_grunt_damage). Skins: bot_rarity.inc (DMZ: Shadow Company only). */
#define GRUNT_POSTS 40   /* (2026-12-18: always the most bots, 64 on Rebirth: 8 in the prison, pairs at 28 posts) */
#define GRUNT_RANGE 2000.f
#define GRUNT_PRISON_MAX 24   /* [dgbuild] spread over the prison: inside, on the roof, around it */
/* [fort] (Luka 2026-12-19: "stronghold should have higher tier loot and more armed guards") the fort at Rebirth's south-west tip, "Security
 * Area" on the game's map: a garrison of up to 12 HEAVY grunts of its own, at path nodes spread over it, besides the prison's 8; the
 * chests there hold better things (rt.c dmz_chest). The helipad at its tip is an exfil zone (main.c dmz_exfil_pts). */
#define GRUNT_FORT_MAX 12
static const float dg_fort_lo[2] = { -4300.f, -13800.f }, dg_fort_hi[2] = { 1300.f, -9300.f };
static float dg_fort[GRUNT_FORT_MAX][3]; static int dg_nfort;
/* the fort has only 5 path nodes 300 apart, all outside: these are the helipad and places inside, in front of chests (the map's own list) */
static const float dg_fort_fix[][3] = { { 150, -12650, 236 }, { -1156, -11501, 209 }, { 76, -11066, 184 }, { -735, -13000, 184 }, { -1920, -12299, 184 }, { -806, -10785, 152 }, { -2823, -10581, 262 } };
static int dg_vd;   /* [dmzvd] the raid runs on Verdansk: no fort, the stronghold is the Superstore (dg_map) */
static int dg_in_fort(const float *q) { return !dg_vd && q[0] > dg_fort_lo[0] && q[0] < dg_fort_hi[0] && q[1] > dg_fort_lo[1] && q[1] < dg_fort_hi[1]; }
static float dg_prison_c[3] = { -1805.f, 3478.f, 1007.f }, dg_prison_h[3] = { 320.f, 1472.f, 545.f };
/* [dmzvd] DMZ on Verdansk (Luka 2026-12-21): its stronghold ("prison") is the Superstore, the store at the centre of the game's own
 * submap area (lab_offline.c poi_areas: ground -384, roofs up to about 180), held by the heavies; the chests there count as the
 * fort's (rt_dmz_in_fort). Set at the start of each raid and before a grunt's plates are read. */
static void dg_map(void) {
    extern const char *lab_match_map(void); const char *m = lab_match_map();
    static const float rc[3] = { -1805.f, 3478.f, 1007.f }, rh[3] = { 320.f, 1472.f, 545.f }, vc[3] = { -12996.f, 7554.f, -250.f }, vh[3] = { 1400.f, 1400.f, 450.f };
    dg_vd = m && !strcmp(m, "mp_mgl_verdansk");
    memcpy(dg_prison_c, dg_vd ? vc : rc, sizeof rc); memcpy(dg_prison_h, dg_vd ? vh : rh, sizeof rh);
}
static int dg_in_prison(const float *q, float m);
static float dg_post[GRUNT_POSTS][3], dg_pris[GRUNT_PRISON_MAX][3]; static int dg_nbuild, dg_n, dg_np, dg_gen = -1, dg_next, dg_total, dg_nheavy;
static volatile long dg_lk; static volatile int dg_ready;
static int8_t dg_bpost[BR_MAXC]; static uint8_t dg_role[BR_MAXC], dg_armed[BR_MAXC]; static uint8_t dg_placed[BR_MAXC]; static int dg_at[BR_MAXC], dg_tried;
static int16_t dg_lead[BR_MAXC]; static int dg_lastlead;   /* [dgpair] the first grunt of its pair (-1: it leads or is alone) */
static float dg_spot[BR_MAXC][3], dg_wr[BR_MAXC]; static uint8_t dg_back[BR_MAXC];   /* dg_wr: how far it wanders around its spot ([dgbuild]) */   /* died: back to a post when it spawns again (main.c dmz_respawn) */
int rt_dmz_in_fort(void) {   /* a player is there: the one who opens the chest (the script does not say who it is) */
    for (int j = 0, mc = brd_maxc(); j < mc; j++) { uint64_t p2; if (!brd_is_bot(j) && brd_alive(j, &p2) && (dg_vd ? dg_in_prison((const float *)(uintptr_t)(p2 + 0x40), 300.f) : dg_in_fort((const float *)(uintptr_t)(p2 + 0x40)))) return 1; }
    return 0;
}
int rt_dmz_grunt_role(int id) { return id >= 0 && id < BR_MAXC && rt_dmz_exfil_n && dg_gen == rt_dmz_exfil_gen ? dg_role[id] : 0; }
/* [dgbuild] (Luka 2026-12-21: "a lot of grunts should be patrolling outside prison, and a lot of them should be on top as well as
 * inside, scattered around. that should be true for all big buildings"): spots spread over a building, at least DGB_GAP apart:
 * the highest nodes first (the roof), then always the node farthest from the spots so far (inside, the floors, around it) */
#define DGB_GAP 250.f
static int dgb_scatter(uint64_t a, const int *cand, int nc, float (*out)[3], int have, int max) {
    for (int r = 0; r < 3 && have < max; r++) { int k = -1; float hz = -1e9f;   /* the roof: the 3 highest nodes */
        for (int c = 0; c < nc; c++) { float *q = brd_node(a, cand[c]), d = 3.4e38f; for (int j = 0; j < have; j++) { float e = brd_d2(q, out[j]); if (e < d) d = e; }
            if (d >= DGB_GAP * DGB_GAP && q[2] > hz) { hz = q[2]; k = cand[c]; } }
        if (k < 0) break; float *q = brd_node(a, k); for (int j = 0; j < 3; j++) out[have][j] = q[j]; have++; }
    while (have < max) { int k = -1; float best = DGB_GAP * DGB_GAP;
        for (int c = 0; c < nc; c++) { float *q = brd_node(a, cand[c]), d = 3.4e38f; for (int j = 0; j < have; j++) { float e = brd_d2(q, out[j]); if (e < d) d = e; }
            if (d > best) { best = d; k = cand[c]; } }
        if (k < 0) break; float *q = brd_node(a, k); for (int j = 0; j < 3; j++) out[have][j] = q[j]; have++; }
    return have;
}
/* [dgbuild] the prison has only 2 path nodes: spots where grunts stood in the test raids of 2026-12-20/21 (client dumps), spread
 * 250 apart, the highest first (roofs, walkways, the yard, around the walls) */
static const float dg_pris_fix[][3] = { { -799, 1770, 1372 }, { -1856, 3902, 1290 }, { -1586, 4447, 1249 }, { -1034, 2936, 1103 }, { -1879, 5275, 704 }, { -832, 5122, 1066 }, { -1650, 1584, 1171 }, { -1905, 2952, 1207 }, { -1108, 3758, 1072 }, { -1385, 2306, 1072 }, { -2035, 4545, 708 }, { -1459, 5091, 1207 }, { -861, 2401, 1199 }, { -1135, 4615, 1072 }, { -2204, 3958, 993 }, { -1830, 3397, 1207 }, { -1459, 4075, 1072 }, { -1969, 4334, 1072 }, { -1558, 3673, 1072 }, { -1140, 3320, 1072 }, { -1478, 4751, 1069 }, { -1296, 2653, 1072 }, { -1173, 5195, 1076 }, { -1954, 4954, 703 } };
static int dg_in_prison(const float *q, float m) { for (int k = 0; k < 3; k++) if (q[k] < dg_prison_c[k] - dg_prison_h[k] - m || q[k] > dg_prison_c[k] + dg_prison_h[k] + m) return 0; return 1; }
/* [dgedge] (Luka 2026-12-21: "there should be more spawns scattered around the edges of the island, an exception should be
 * stronghold"): each human squad starts at its own spot near the coast, picked per raid from path nodes in the outer quarter of
 * the island (away from the fort, the prison and the exfils, 9000 apart while there is room); a few seconds after the infil the squad is moved there */
/* [dgepier] (Luka 2026-12-22, six circles on the map picture) on Rebirth the squads start at these six places on the shore, one squad each:
 * x, y, z of the deck, yaw facing inland. Worked out from the map's own surfaces and placed models: a free spot of 76 x 76 for four
 * players, 40 from the edge. A seventh squad and Verdansk take a place near the coast as before. The same list: br_director.c. */
static const float dge_rb[6][4] = { { -3011, 12134, 84, -56 },   /* the pier at the north tip */
    { -4735, 6030, 151, 5 },     /* the platform on the north-west shore */
    { 1334, 10387, 88, -133 },   /* the pier in the north-east */
    { -5535, -4620, 126, 37 },   /* the quay south of the ship in the west */
    { 4155, 2200, 86, -164 },    /* the quay in the east, in line with the stairs onto the island (4160 2140 yaw 180 ran into their railing post) */
    { 4023, -8427, 86, 140 } };  /* the pier in the south */
#define DGE_MAX 8
static void dg_beside(const float *q, int m, float *out);
static float dge_pos[DGE_MAX][3], dge_yaw[DGE_MAX]; static uint8_t dge_team[DGE_MAX], dge_pier[DGE_MAX]; static int dge_n, dge_gen = -1, dge_t[BR_MAXC]; static uint8_t dge_done[BR_MAXC];
#define DG_NMAX 20000   /* [dmzvd] the path node table holds at most 20000 (brd_nodes); Rebirth has fewer than 4096 */
static int dg_fcmp(const void *x, const void *y) { float a = *(const float *)x, b = *(const float *)y; return a < b ? -1 : a > b; }
/* one more start: far from the other squads' (Luka 2026-12-22, players against players: 3000 units are only 75 m), nearer when the
 * coast has no such place left; not next to a grunt post when the posts are there already (a squad that came in late) */
static int dge_add_pier(uint8_t tm) {   /* one of the six places no other squad has, far from the others while there is one */
    int pick = -1, seen = 0; if (dg_vd || dge_n >= DGE_MAX) return -1;
    { const char *e = getenv("WZM_DMZ_START"); int w = e ? atoi(e) : 0; if (w >= 1 && w <= 6 && !dge_n) pick = w - 1; }   /* for tests: the first squad's place, 1 .. 6 */
    for (int r = 0; r < 2 && pick < 0; r++)   /* first without a grunt post near it (a squad that came in late) */
        for (float apart = 9000.f; pick < 0 && apart > 400.f; apart *= 0.8f)
            for (int i = 0; i < 6; i++) { int bad = 0;
                for (int k = 0; k < dge_n && !bad; k++) if (brd_d2(dge_rb[i], dge_pos[k]) < apart * apart) bad = 1;
                for (int k = 0; k < dg_n && !bad && !r; k++) if (brd_d2(dge_rb[i], dg_post[k]) < 2500.f * 2500.f) bad = 1;
                if (!bad && brd_rand() % (unsigned)++seen == 0) pick = i; }
    if (pick < 0) return -1;
    for (int j = 0; j < 3; j++) dge_pos[dge_n][j] = dge_rb[pick][j]; dge_yaw[dge_n] = dge_rb[pick][3]; dge_pier[dge_n] = 1; dge_team[dge_n] = tm;
    fprintf(stderr, "[moremodes] DMZ: squad %u starts at place %d, %.0f %.0f %.0f\n", tm, pick + 1, dge_rb[pick][0], dge_rb[pick][1], dge_rb[pick][2]); fflush(stderr);
    __sync_synchronize(); return dge_n++;
}
static int dge_add(uint64_t a, int n, uint8_t tm) {   /* under brd_lock or from dmz_grunt_posts */
    { int k = dge_add_pier(tm); if (k >= 0) return k; }
    if (n > DG_NMAX) n = DG_NMAX; if (n < 50 || dge_n >= DGE_MAX) return -1;
    double cx = 0, cy = 0; for (int i = 0; i < n; i++) { float *q = brd_node(a, i); cx += q[0]; cy += q[1]; } cx /= n; cy /= n;
    static float dist[DG_NMAX], srt[DG_NMAX]; for (int i = 0; i < n; i++) { float *q = brd_node(a, i), dx = q[0] - (float)cx, dy = q[1] - (float)cy; dist[i] = srt[i] = dx * dx + dy * dy; }
    qsort(srt, (size_t)n, sizeof *srt, dg_fcmp);   /* [dmzvd] Verdansk has many more nodes */
    float thr = srt[n * 3 / 4], apart = dg_vd ? 20000.f : 9000.f; int pick = -1, seen = 0;
    for (; pick < 0 && apart > 2900.f; apart *= 0.8f)
        for (int i = 0; i < n; i++) { float *q = brd_node(a, i); if (dist[i] < thr || dg_in_fort(q) || (!dg_vd && brd_d2(q, dg_fort_fix[0]) < 3500.f * 3500.f) || brd_d2(q, dg_prison_c) < 3000.f * 3000.f) continue;
            int bad = 0; for (int e = 0; e < rt_dmz_exfil_n && e < 8 && !bad; e++) if (brd_d2(q, rt_dmz_exfil_pts[e]) < 2000.f * 2000.f) bad = 1;
            for (int k = 0; k < dge_n && !bad; k++) if (brd_d2(q, dge_pos[k]) < apart * apart) bad = 1;
            for (int k = 0; k < dg_n && !bad; k++) if (brd_d2(q, dg_post[k]) < 2500.f * 2500.f) bad = 1;
            if (!bad) { int nb = 0; for (int j = 0; j < n && nb < 2; j++) if (j != i && brd_d2(brd_node(a, j), q) < 2000.f * 2000.f) nb++; if (nb < 2) bad = 1; }
            if (!bad && brd_rand() % (unsigned)++seen == 0) pick = i; }
    if (pick < 0) { fprintf(stderr, "[moremodes] DMZ: no coast start for squad %u (%d nodes)\n", tm, n); fflush(stderr); return -1; }
    float *q = brd_node(a, pick), near_ = 3.4e38f; for (int k = 0; k < dge_n; k++) { float d = brd_d2(q, dge_pos[k]); if (d < near_) near_ = d; }
    for (int j = 0; j < 3; j++) dge_pos[dge_n][j] = q[j]; dge_team[dge_n] = tm; dge_pier[dge_n] = 0;
    fprintf(stderr, "[moremodes] DMZ: squad %u starts at the coast, %.0f %.0f %.0f (nearest other squad %.0f)\n", tm, q[0], q[1], q[2], dge_n ? sqrtf(near_) : 0.f); fflush(stderr);
    __sync_synchronize(); return dge_n++;
}
static void dmz_edge_pick(uint64_t a, int n) {
    static int seeded; if (!seeded) { seeded = 1; __atomic_fetch_xor(&brd_rng_s, (uint64_t)lab_now_ms() * 0x9e3779b97f4a7c15ull ^ (uint64_t)time(NULL) << 20, __ATOMIC_RELAXED); }   /* the first raid after every start had the same spots */
    dge_n = 0; memset(dge_done, 0, sizeof dge_done); dge_gen = rt_dmz_exfil_gen;
    int mc = brd_maxc();
    for (int h = 0; h < mc && dge_n < DGE_MAX; h++) { if (brd_is_bot(h)) continue; uint64_t he = brd_ent(h), p2 = he ? BR_RD64(he + 0x168) : 0; if (!p2) continue; uint8_t tm = *(uint8_t *)(uintptr_t)(p2 + 0x7bfc); int dup = !tm || tm > 200;   /* 0 = an empty place, 201 = connected but not in a squad yet: it gets its place when it is in the raid */
        for (int k = 0; k < dge_n; k++) if (dge_team[k] == tm) dup = 1;
        if (!dup) dge_add(a, n, tm); }
}
extern int rt_dmz_holding(void); extern volatile int rt_dmz_hold_gen;
/* [dmzhold] when the raid starts the game puts everyone at the script's spawn once more (infilSequence, about 4 s after the wait; the player is
 * held, pm 1, for some seconds around it): a move before that is undone, and it is done only once (Retroid 2026-12-22, a raid that waited 92 s).
 * So: after the wait, when the player was held and is let go, else 25 s after the raid started (who came in later) */
static volatile uint64_t dmz_hold_end_ms; static volatile int dmz_hold_end_gen;   /* set by dmz_hold_tick; gen: of the raid that waited */
static uint8_t dge_held[BR_MAXC]; static int dge_held_gen[BR_MAXC];
static int dge_time(int id, int pm) {
    if (rt_dmz_holding()) return 0;
    if (!rt_dmz_hold_gen || dmz_hold_end_gen != rt_dmz_hold_gen) return 1;   /* no wait in this raid */
    if (dge_held_gen[id] != rt_dmz_hold_gen) { dge_held_gen[id] = rt_dmz_hold_gen; dge_held[id] = 0; }
    if (pm == 1) dge_held[id] = 1;
    return pm == 0 && (dge_held[id] || lab_now_ms() - dmz_hold_end_ms > 25000);
}
static void dmz_edge_move(Ctx *c, int id, uint64_t ent, uint64_t ps, int pm, int hp) {   /* a human, alive and on foot: to its squad's spot once */
    { float *q = (float *)(uintptr_t)(ps + 0x40); extern const char *lab_match_map(void); const char *m;   /* [dmzpoint] the safety net: nobody stays at 0 0 0, inside the hill (main.c dmz_points) */
      if (rt_dmz_exfil_n && hp > 0 && pm == 0 && fabsf(q[0]) < 48.f && fabsf(q[1]) < 48.f && q[2] < 300.f && (m = lab_match_map()) && !strcmp(m, "mp_mgl_escape4")) {
          float p[3] = { 4512.f, -3593.f + (float)(id % 4 - 2) * 40.f, 160.f }, ang[3] = { 0, 90.f, 0 };
          br_teleport(c, ent, p, ang); fprintf(stderr, "[dmzpoint] player %d came in at 0 0 0, moved to the squad spawn point\n", id); fflush(stderr); return; } }
    if (!rt_dmz_exfil_n || hp <= 0 || !dge_time(id, pm)) return;
    if (dge_gen != rt_dmz_exfil_gen || !dg_ready || dge_done[id] || pm != 0) return;
    uint8_t tm = *(uint8_t *)(uintptr_t)(ps + 0x7bfc); int k = -1; if (!tm || tm > 200) return; dge_done[id] = 1;
    brd_lock(); for (int i = 0; i < dge_n; i++) if (dge_team[i] == tm) k = i;
    if (k < 0) { int n; uint64_t a = brd_nodes(&n); k = dge_add(a, n, tm); }   /* a squad that came in after the others */
    brd_unlock(); if (k < 0) return;
    float p[3], ang[3] = { 0, (float)(id * 53 % 360), 0 };
    if (dge_pier[k]) {   /* [dgepier] the squad two by two, 48 wide (fits the stairs of place 5) and 76 deep, everyone facing inland */
        int m = 0; for (int i = 0; i < id; i++) { if (brd_is_bot(i)) continue; uint64_t e = brd_ent(i), q = e ? BR_RD64(e + 0x168) : 0; if (q && *(uint8_t *)(uintptr_t)(q + 0x7bfc) == tm) m++; }
        float r = dge_yaw[k] * 0.01745329f, u = m & 2 ? -38.f : 38.f, v = m & 1 ? -24.f : 24.f; ang[1] = dge_yaw[k];
        p[0] = dge_pos[k][0] + cosf(r) * u - sinf(r) * v; p[1] = dge_pos[k][1] + sinf(r) * u + cosf(r) * v; p[2] = dge_pos[k][2]; }
    else dg_beside(dge_pos[k], id % 4, p);
    p[2] += 40.f;
    br_teleport(c, ent, p, ang); dge_t[id] = br_now(); dge_done[id] = 2; fprintf(stderr, "[moremodes] DMZ: player %d moved to its squad's start at the coast, %.0f %.0f %.0f\n", id, p[0], p[1], p[2]); fflush(stderr);
}
static void dmz_grunt_posts(const float *host) {
    /* DMZ's squad spawns on Rebirth (main.c dmz_script): no post within 4500 of them (a test squad at 3000 reached the
     * spawn and downed the player before they moved), none within 2500 of an exfil zone, none within 3000 of the prison;
     * only nodes with 4 others within 2000 (inside the island, not a lone node at the edge of the node box) */
    static const float spawns_rb[4][3] = { { 3300, 3700, 260 }, { 4462, -3593, 190 }, { -2488, -5282, 840 }, { 3104, 3743, 260 } },
        spawns_vd[4][3] = { { -25639, 7915, -250 }, { 37600, -28600, -280 }, { -25339, 8215, -250 }, { 37900, -28300, -280 } };   /* main.c dmz_script */
    dg_map(); const float (*spawns)[3] = dg_vd ? spawns_vd : spawns_rb;
    int n; uint64_t a = brd_nodes(&n); dg_n = 0; dg_np = 0; if (!n) return;
    static float md[DG_NMAX]; if (n > DG_NMAX) n = DG_NMAX;
    /* [dmzvd] Verdansk's zone heights are the Rumble areas' own: each zone goes to the path node nearest to it (within 1500), so
     * it lies on the ground the player stands on (the zone check wants the player at most 150 below it) */
    if (dg_vd) for (int e = 0; e < rt_dmz_exfil_n && e < 8; e++) { int k = -1; float best = 1500.f * 1500.f;
        for (int r = 0; r < 2 && k < 0; r++, best = 3.4e38f)   /* none within 1500 (Promenade East, 2026-12-21 test): the nearest at all */
            for (int i = 0; i < n; i++) { float d = brd_d2(brd_node(a, i), rt_dmz_exfil_pts[e]); if (d < best) { best = d; k = i; } }
        if (k < 0) continue; float *q = brd_node(a, k);
        fprintf(stderr, "[dmzvd] exfil %d: %.0f %.0f %.0f -> path node %.0f %.0f %.0f\n", e, rt_dmz_exfil_pts[e][0], rt_dmz_exfil_pts[e][1], rt_dmz_exfil_pts[e][2], q[0], q[1], q[2]);
        for (int j = 0; j < 3; j++) rt_dmz_exfil_pts[e][j] = q[j]; }
    dmz_edge_pick(a, n);   /* [dgedge] */
    /* [dgbuild] the prison: inside its volume first, then the roof and around it (700 beyond its walls) */
    { static int cand[DG_NMAX]; int nc = 0;
        for (int i = 0; i < n; i++) if (dg_in_prison(brd_node(a, i), 0.f)) cand[nc++] = i;
        dg_np = 0; for (int i = 0; !dg_vd && i < (int)(sizeof dg_pris_fix / sizeof *dg_pris_fix) && dg_np < GRUNT_PRISON_MAX; i++) memcpy(dg_pris[dg_np++], dg_pris_fix[i], 12);
        dg_np = dgb_scatter(a, cand, nc, dg_pris, dg_np, GRUNT_PRISON_MAX);
        nc = 0; for (int i = 0; i < n; i++) { float *q = brd_node(a, i); if (dg_in_prison(q, 700.f) && q[2] > dg_prison_c[2] - dg_prison_h[2] - 200.f) cand[nc++] = i; }
        dg_np = dgb_scatter(a, cand, nc, dg_pris, dg_np, GRUNT_PRISON_MAX); }
    if (!dg_np) { int k = -1; float best = 1500.f * 1500.f;
        for (int i = 0; i < n; i++) { float d = brd_d2(brd_node(a, i), dg_prison_c); if (d < best) { best = d; k = i; } }
        if (k >= 0) { float *q = brd_node(a, k); for (int j = 0; j < 3; j++) dg_pris[0][j] = q[j]; dg_np = 1; } }
    /* [fort] its garrison: path nodes as far from each other as possible, at least 300 apart */
    for (dg_nfort = 0; !dg_vd && dg_nfort < (int)(sizeof dg_fort_fix / sizeof *dg_fort_fix); dg_nfort++) memcpy(dg_fort[dg_nfort], dg_fort_fix[dg_nfort], 12);
    for (; dg_nfort < GRUNT_FORT_MAX; dg_nfort++) { int k = -1; float best = 300.f * 300.f;
        for (int i = 0; i < n; i++) { float *q = brd_node(a, i), d = 3.4e38f; if (!dg_in_fort(q)) continue;
            for (int j = 0; j < dg_nfort; j++) { float e = brd_d2(q, dg_fort[j]); if (e < d) d = e; }
            if (d > best) { best = d; k = i; } }
        if (k < 0) break;
        float *q = brd_node(a, k); for (int j = 0; j < 3; j++) dg_fort[dg_nfort][j] = q[j]; }
    fprintf(stderr, "[moremodes] DMZ grunts: the fort (Security Area) with %d spots:", dg_nfort);
    for (int i = 0; i < dg_nfort; i++) fprintf(stderr, " (%.0f %.0f %.0f)", dg_fort[i][0], dg_fort[i][1], dg_fort[i][2]);
    fprintf(stderr, "\n");
    for (int i = 0; i < n; i++) { float *q = brd_node(a, i), m = brd_d2(q, host) < 4500.f * 4500.f ? -1.f : 3.4e38f;
        for (int e = 0; e < 4; e++) if (brd_d2(q, spawns[e]) < 4500.f * 4500.f) m = -1.f;
        for (int e = 0; e < rt_dmz_exfil_n && e < 8; e++) if (brd_d2(q, rt_dmz_exfil_pts[e]) < 2500.f * 2500.f) m = -1.f;
        if (dg_np && brd_d2(q, dg_prison_c) < 3000.f * 3000.f) m = -1.f;
        if (dg_in_fort(q)) m = -1.f;   /* [fort] */
        for (int e = 0; e < dge_n; e++) if (brd_d2(q, dge_pos[e]) < 3500.f * 3500.f) m = -1.f;   /* [dgedge] no grunts at a squad's start */
        if (m > 0) { int nb = 0; for (int j = 0; j < n && nb < 4; j++) if (j != i && brd_d2(brd_node(a, j), q) < 2000.f * 2000.f) nb++; if (nb < 4) m = -1.f; }
        md[i] = m; }
    /* [dgbuild] the big buildings: a node whose neighbours within 900 span the most height (floors, a roof) with at least 10 of
     * them; up to 6 buildings, 3000 apart, each with up to 6 spots scattered over it; posts as before for the rest */
    { static float zr[DG_NMAX]; static int cand[DG_NMAX]; float bc[6][3]; int nb = 0, st = n / 4096 + 1;   /* [dmzvd] every st-th node is tried: n * n on Verdansk took too long */
        for (int i = 0; i < n; i++) { zr[i] = -1.f; if (md[i] <= 0 || i % st) continue; float *q = brd_node(a, i), lo = q[2], hi = q[2]; int cnt = 0;
            for (int j = 0; j < n; j++) { float *r = brd_node(a, j), dx = r[0] - q[0], dy = r[1] - q[1]; if (dx * dx + dy * dy > 900.f * 900.f) continue; cnt++; if (r[2] < lo) lo = r[2]; if (r[2] > hi) hi = r[2]; }
            if (cnt >= 10 && hi - lo >= 250.f) zr[i] = (hi - lo) * 10.f + (float)cnt; }
        while (nb < 6) { int k = -1; float best = 0.f;
            for (int i = 0; i < n; i++) { if (zr[i] <= best) continue; int far_ = 1; for (int b = 0; b < nb && far_; b++) if (brd_d2(brd_node(a, i), bc[b]) < 3000.f * 3000.f) far_ = 0; if (far_) { best = zr[i]; k = i; } }
            if (k < 0) break; float *q = brd_node(a, k); for (int j = 0; j < 3; j++) bc[nb][j] = q[j]; nb++;
            int nc = 0; for (int i = 0; i < n; i++) { float *r = brd_node(a, i), dx = r[0] - q[0], dy = r[1] - q[1]; if (md[i] > 0 && dx * dx + dy * dy < 1000.f * 1000.f) cand[nc++] = i; }
            int before = dg_n; dg_n = dgb_scatter(a, cand, nc, dg_post, dg_n, dg_n + 6 > GRUNT_POSTS ? GRUNT_POSTS : dg_n + 6);
            for (int i = 0; i < n; i++) if (md[i] > 0) for (int j = before; j < dg_n; j++) { float d = brd_d2(brd_node(a, i), dg_post[j]); if (d < md[i]) md[i] = d; }
            fprintf(stderr, "[moremodes] DMZ grunts: building %d at %.0f %.0f %.0f (%.0f high), %d spots\n", nb, q[0], q[1], q[2], zr[k] / 10.f, dg_n - before); }
        dg_nbuild = dg_n; }
    while (dg_n < GRUNT_POSTS) {
        int k = -1; float best = dg_n ? 1100.f * 1100.f : -0.5f;   /* posts at least 1100 apart (the farthest ones first) */
        for (int i = 0; i < n; i++) if (md[i] > best) { best = md[i]; k = i; }
        if (k < 0) break;
        if (!dg_n) k = (int)(brd_rand() % (unsigned)n), k = md[k] > 0 ? k : (int)(brd_rand() % (unsigned)n);
        if (dg_n && md[k] <= 1100.f * 1100.f) break;
        if (md[k] < 0) { int f = -1; for (int i = 0; i < n; i++) if (md[i] > 0) { f = i; break; } if (f < 0) break; k = f; }
        float *q = brd_node(a, k); for (int j = 0; j < 3; j++) dg_post[dg_n][j] = q[j]; dg_n++;
        for (int i = 0; i < n; i++) if (md[i] > 0) { float d = brd_d2(brd_node(a, i), q); if (d < md[i]) md[i] = d; }
    }
    fprintf(stderr, "[moremodes] DMZ grunts: %s stronghold with %d spots (at least 150 apart), %d guard posts on %s:", dg_vd ? "Superstore" : "prison", dg_np, dg_n, dg_vd ? "Verdansk" : "Rebirth");
    for (int i = 0; i < dg_n; i++) fprintf(stderr, " (%.0f %.0f %.0f)", dg_post[i][0], dg_post[i][1], dg_post[i][2]);
    fprintf(stderr, "\n"); fflush(stderr);
}
/* where the m-th grunt of a post stands: at the m-th nearest path node on the same floor (a place beside the node can be
 * over the edge of a roof: they fell to their death, 2026-12-19 r302), or at the node itself */
static void dg_beside(const float *q, int m, float *out) {
    for (int k = 0; k < 3; k++) out[k] = q[k]; if (m <= 0) return;
    int n; uint64_t a = brd_nodes(&n); float last = 60.f * 60.f;
    for (; m > 0; m--) { int k = -1; float best = 900.f * 900.f;
        for (int i = 0; i < n; i++) { float *p = brd_node(a, i), dz = p[2] - q[2]; if (dz > 130.f || dz < -130.f) continue; float d = brd_d2(p, q); if (d > last && d < best) { best = d; k = i; } }
        if (k < 0) return; last = best; float *p = brd_node(a, k); for (int j = 0; j < 3; j++) out[j] = p[j]; }
}
/* [dgplates] the grunt's place among the grunts by client number (-1: not a grunt), and the plates its role gets: 3 in the prison
 * and the fort, 1 elsewhere (read by the vest script at its spawn, before it is placed) */
static int dg_rank(int id, unsigned hteam) {
    if (id <= 0 || id >= BR_MAXC || !brd_is_bot(id)) return -1; int r = 0;
    for (int j = 1; j < id; j++) { if (!brd_is_bot(j)) continue; uint64_t e = brd_ent(j), p2 = e ? BR_RD64(e + 0x168) : 0; if (p2 && *(uint8_t *)(uintptr_t)(p2 + 0x7bfc) != hteam) r++; }
    return r;
}
int rt_dmz_grunt_plates(int id) {
    if (id <= 0 || id >= BR_MAXC || !brd_is_bot(id)) return -1;
    if (dg_gen == rt_dmz_exfil_gen && dg_role[id]) return dg_role[id] == 1 ? 3 : 1;
    uint64_t e0 = brd_ent(0), p0 = e0 ? BR_RD64(e0 + 0x168) : 0; if (!p0) return 1; unsigned hteam = *(uint8_t *)(uintptr_t)(p0 + 0x7bfc);
    int tot = 0; for (int j = 1, mc = brd_maxc(); j < mc; j++) { if (!brd_is_bot(j)) continue; uint64_t e = brd_ent(j), p2 = e ? BR_RD64(e + 0x168) : 0; if (p2 && *(uint8_t *)(uintptr_t)(p2 + 0x7bfc) != hteam) tot++; }
    dg_map(); int nh = tot * 45 / 100; if (nh < 3) nh = 3; if (nh > GRUNT_PRISON_MAX) nh = GRUNT_PRISON_MAX; int nf = dg_vd ? 0 : tot / 5; if (nf > GRUNT_FORT_MAX) nf = GRUNT_FORT_MAX;
    int r = dg_rank(id, hteam); return r >= 0 && r < nh + nf ? 3 : 1;
}
/* the spot and role of grunt `id`: the first ones (about half, 3..8) hold the prison, the others guard the posts in pairs */
static void dmz_grunt_assign(int id, unsigned hteam) {
    if (!dg_total) { for (int j = 1, mc = brd_maxc(); j < mc; j++) { if (!brd_is_bot(j)) continue; uint64_t e = brd_ent(j), p2 = e ? BR_RD64(e + 0x168) : 0;
            if (p2 && *(uint8_t *)(uintptr_t)(p2 + 0x7bfc) != hteam) dg_total++; }
        dg_nheavy = dg_np ? dg_total * 45 / 100 : 0; if (dg_np && dg_nheavy < 3) dg_nheavy = 3; if (dg_nheavy > GRUNT_PRISON_MAX) dg_nheavy = GRUNT_PRISON_MAX;
        if (!dg_n && dg_nheavy < dg_total) dg_nheavy = dg_total;
        if (dg_nfort > dg_total / 5) dg_nfort = dg_total / 5; }   /* [fort] 12 of 64 */
    int k = dg_rank(id, hteam); if (k < 0) k = dg_next; dg_next++;   /* [dgplates] by client number: the vest at its spawn knew the role */
    dg_lead[id] = -1;
    if (k < dg_nheavy || !dg_n) { int np = dg_np ? dg_np : 1, r = (k / 2) / np; const float *q = dg_pris[(k / 2) % np];   /* [dgpair] in pairs */
        if (k & 1) dg_lead[id] = (int16_t)dg_lastlead; else dg_lastlead = id; r = r * 2 + (k & 1); for (int j = 0; j < 3; j++) dg_spot[id][j] = q[j];
        dg_spot[id][0] += (float)(r % 2 ? 90 * ((r + 1) / 2) : -90 * (r / 2)); dg_spot[id][1] += (float)(r % 3 == 2 ? 90 : 0); dg_bpost[id] = -2; dg_role[id] = 1;
        dg_wr[id] = dg_in_prison(q, 0.f) ? 300.f : 700.f; }   /* [dgbuild] around the prison: patrols wider */
    else if ((k -= dg_nheavy) < dg_nfort) { for (int j = 0; j < 3; j++) dg_spot[id][j] = dg_fort[k][j]; dg_bpost[id] = -3; dg_role[id] = 1; dg_wr[id] = 300.f; }   /* [fort] */
    else { k -= dg_nfort; int pi = (k / 2) % dg_n; const float *q = dg_post[pi];   /* [dgpair] (Luka 2026-12-21: "only in a pair of 2 but around the houses and walking around them") */
        int again = (k / 2) / dg_n;   /* more pairs than spots */
        if (k & 1) dg_lead[id] = (int16_t)dg_lastlead; else dg_lastlead = id;
        dg_beside(q, again * 2 + (k & 1), dg_spot[id]); dg_bpost[id] = (int8_t)pi; dg_role[id] = 2; dg_wr[id] = pi < dg_nbuild ? 700.f : 900.f; }
}
/* [dgnear] grunts near the players (Luka 2026-12-18: "spawn grunts in proximity to the player"): 64 bots on 28 posts left
 * most of them far from the fight. A light grunt farther than DGN_FAR from every player, or one that comes back after its
 * death, goes to a path node DGN_MIN..DGN_MAX from a player who has fewer than DGN_WANT grunts around: in pairs, one pair
 * per DGN_PACE ms, never in front of any player (60 degrees to each side of the view) unless it is DGN_HID away, not on
 * another grunt, not at an exfil zone or the prison (its heavies stay). Not in the first DGN_GRACE ms of a raid.
 * [game] dmz_grunts_near = 0: off, n = DGN_WANT. 1 = moved. The caller holds no lock. */
#define DGN_FAR 7000.f
#define DGN_NEAR 5500.f
#define DGN_MIN 2400.f
#define DGN_MAX 4800.f
#define DGN_HID 4000.f
#define DGN_PACE 8000
#define DGN_GRACE 45000
static int dgn_t0, dgn_next, dgn_left, dgn_first; static float dgn_at[3]; static int dgn_who, dg_pat[BR_MAXC], dg_wan[BR_MAXC];
static int dgn_want(void) { static int w = -1; if (w < 0) { extern int rt_setting_int(const char *, const char *, int); w = rt_setting_int("game", "dmz_grunts_near", 12); if (w < 0) w = 0; if (w > 40) w = 40; } return w; }
/* [dgstart] a player who is still within 1000 of its start place in the first 90 s after it was put there: no grunt is brought near it */
static int dge_safe(int id, int now, const float *p) {
    if (dge_gen != rt_dmz_exfil_gen || dge_done[id] != 2 || now - dge_t[id] > 90000) return 0;
    for (int k = 0; k < dge_n; k++) if (brd_d2(p, dge_pos[k]) < 1000.f * 1000.f) return 1;
    return 0;
}
static int dmz_grunt_near(int id, int now, const float *pos, int back) {
    int want = dgn_want(); if (!want || dg_role[id] != 2 || !dgn_t0 || now - dgn_t0 < DGN_GRACE || now < dgn_next) return 0;
    float hp[8][3], hy[8]; int hid[8], safe[8], nh = 0, mc = brd_maxc();
    for (int j = 0; j < mc && nh < 8; j++) { uint64_t p2; if (brd_is_bot(j) || !brd_alive(j, &p2)) continue;
        for (int k = 0; k < 3; k++) hp[nh][k] = *(float *)(uintptr_t)(p2 + 0x40 + 4 * k);
        hy[nh] = *(float *)(uintptr_t)(p2 + 0x2d0) * 0.0174533f; safe[nh] = dge_safe(j, now, hp[nh]); hid[nh++] = j; }
    if (!nh) return 0;
    if (!back) for (int h = 0; h < nh; h++) if (brd_d2(pos, hp[h]) < DGN_FAR * DGN_FAR) return 0;
    if (!__sync_bool_compare_and_swap(&dg_lk, 0, 1)) return 0;
    int ok = 0;
    if (now < dgn_next) goto out;
    if (dgn_left && now - dgn_first > 6000) dgn_left = 0;   /* no second one came */
    if (dgn_left) { dgn_left = 0; dgn_next = now + DGN_PACE;   /* the second of a pair: beside the first, if the place is still good */
        for (int h = 0; h < nh; h++) if (brd_d2(dgn_at, hp[h]) < (safe[h] ? DGN_NEAR * DGN_NEAR : DGN_MIN * DGN_MIN * 0.7f)) goto out;
        dg_beside(dgn_at, 1, dg_spot[id]); ok = 1; goto out; }
    int who = -1, few = want;
    for (int h = 0; h < nh; h++) { int n = 0; if (safe[h]) continue;
        for (int j = 0; j < mc; j++) { uint64_t p2; if (j != id && dg_role[j] == 2 && dg_placed[j] && brd_alive(j, &p2) && brd_d2((float *)(uintptr_t)(p2 + 0x40), hp[h]) < DGN_NEAR * DGN_NEAR) n++; }
        if (n < few) { few = n; who = h; } }
    if (who < 0) { dgn_next = now + 2000; goto out; }
    { int n; uint64_t a = brd_nodes(&n); int pick = -1, seen = 0;
      for (int i = 0; i < n; i++) { float *q = brd_node(a, i), d0 = brd_d2(q, hp[who]); if (d0 < DGN_MIN * DGN_MIN || d0 > DGN_MAX * DGN_MAX) continue;
          float dz = q[2] - hp[who][2]; int good = dz < 700.f && dz > -700.f;
          for (int h = 0; h < nh && good; h++) { float dx = q[0] - hp[h][0], dy = q[1] - hp[h][1], d = dx * dx + dy * dy;
              if (d < DGN_MIN * DGN_MIN || (safe[h] && d < DGN_NEAR * DGN_NEAR)) good = 0;
              else if (d < DGN_HID * DGN_HID && dx * cosf(hy[h]) + dy * sinf(hy[h]) > 0.5f * __builtin_sqrtf(d)) good = 0; }
          for (int e = 0; e < rt_dmz_exfil_n && e < 8 && good; e++) if (brd_d2(q, rt_dmz_exfil_pts[e]) < 1200.f * 1200.f) good = 0;
          if (good && dg_np && brd_d2(q, dg_prison_c) < 2500.f * 2500.f) good = 0;
          for (int j = 0; j < mc && good; j++) { uint64_t p2; if (j != id && dg_role[j] && brd_alive(j, &p2) && brd_d2((float *)(uintptr_t)(p2 + 0x40), q) < 900.f * 900.f) good = 0; }
          if (good && brd_rand() % (unsigned)++seen == 0) pick = i; }
      if (pick < 0) { dgn_next = now + 1500; goto out; }
      float *q = brd_node(a, pick); for (int k = 0; k < 3; k++) dg_spot[id][k] = dgn_at[k] = q[k];
      dgn_left = 1; dgn_first = now; dgn_who = hid[who]; ok = 1; }
out:
    __sync_lock_release(&dg_lk);
    if (ok) { static int nl; if (nl++ < 200) { float d = 3.4e38f; for (int h = 0; h < nh; h++) { float e = brd_d2(dg_spot[id], hp[h]); if (e < d) d = e; }
        fprintf(stderr, "[moremodes] DMZ grunt %d %s %.0f units from client %d at %.0f %.0f %.0f (%d there)\n", id, back ? "comes back" : "moves", __builtin_sqrtf(d), dgn_who, dg_spot[id][0], dg_spot[id][1], dg_spot[id][2], few); fflush(stderr); } }
    return ok;
}
/* a grunt that comes back does so out of sight: with a player within 2500 of its spot it takes the farthest post instead */
static void dmz_grunt_respot(int id) {
    for (int t = 0; t < 2; t++) {
        float nd = 3.4e38f;
        for (int j = 0, mc = brd_maxc(); j < mc; j++) { uint64_t p2; if (brd_is_bot(j) || !brd_alive(j, &p2)) continue;
            float d = brd_d2((float *)(uintptr_t)(p2 + 0x40), dg_spot[id]); if (d < nd) nd = d; }
        if (nd > 2500.f * 2500.f || t || !dg_n) return;
        int k = -1; float best = 0;
        for (int i = 0; i < dg_n; i++) { float m = 3.4e38f;
            for (int j = 0, mc = brd_maxc(); j < mc; j++) { uint64_t p2; if (j == id || !brd_alive(j, &p2)) continue;
                float d = brd_d2((float *)(uintptr_t)(p2 + 0x40), dg_post[i]); if (brd_is_bot(j)) d = d * 4.f + 1200.f * 1200.f; if (d < m) m = d; }
            if (m > best) { best = m; k = i; } }
        if (k < 0) return;
        dg_beside(dg_post[k], id % 6, dg_spot[id]);
    }
}
/* 1 = handled (a DMZ grunt), 0 = the director's normal logic. left_plane: this frame the bot left DMZ's infil.
 * Placement only after the infil (2026-12-17: grunts placed in the pre-match were taken into the infil anyway, dropped
 * near the squad spawns by the director, and the script VM crashed a second later with a stack underflow, 2 of 3 runs):
 * the director's drop is skipped for grunts, and 3 s after they leave the infil they are put at their post. */
static int dg_seen[BR_MAXC]; static float dg_seen_z[BR_MAXC];   /* [dmzwait] when and how high a bot without a post was first seen alive */
static int dmz_grunt(Ctx *c, int id, uint64_t ent, uint64_t ps, BrBot *b, int now, int left_plane) {
    if (!rt_dmz_exfil_n) return 0;
    uint64_t he = brd_ent(0), hps = he ? BR_RD64(he + 0x168) : 0; if (!hps) return 0;   /* the host may still be in the infil */
    unsigned team = *(uint8_t *)(uintptr_t)(ps + 0x7bfc), hteam = *(uint8_t *)(uintptr_t)(hps + 0x7bfc);
    if (!hteam || team == hteam) return 0;
    if (dg_gen != rt_dmz_exfil_gen) { dg_gen = rt_dmz_exfil_gen; memset(dg_seen, 0, sizeof dg_seen); memset(dg_bpost, -1, sizeof dg_bpost); memset(dg_role, 0, sizeof dg_role); memset(dg_armed, 0, sizeof dg_armed);
        memset(dg_placed, 0, sizeof dg_placed); memset(dg_at, 0, sizeof dg_at); memset(dg_back, 0, sizeof dg_back); dg_next = 0; dg_n = 0; dg_np = 0; dg_tried = 0; dg_total = 0; dg_nheavy = 0; dg_ready = 0; dgn_t0 = 0; dgn_next = 0; dgn_left = 0; memset(dg_pat, 0, sizeof dg_pat); memset(dg_wan, 0, sizeof dg_wan); memset((void *)dg_alert, 0, sizeof dg_alert); memset((void *)dg_saw, 0, sizeof dg_saw); memset((void *)dg_seen0, 0, sizeof dg_seen0); memset((void *)dg_lkp_t, 0, sizeof dg_lkp_t); memset((void *)dg_tdist, 0, sizeof dg_tdist); }
    if (dg_back[id] && dg_at[id]) {   /* spawned again after its death */
        dg_back[id] = 0; dg_placed[id] = 0; dg_armed[id] = 0; dg_at[id] = now + 300; if (!dmz_grunt_near(id, now, dg_spot[id], 1)) dmz_grunt_respot(id);
        b->jumped = 1; b->deployed = 1; b->dead = 0; b->deploy_t = now; b->mode = 0; return 1;
    }
    if (left_plane) { if (!dgn_t0) dgn_t0 = now ? now : 1; b->jumped = 1; b->deployed = 1; b->dead = 0; b->deploy_t = now; b->mode = 0; dg_at[id] = now + 3000; return 1; }
    if (!dg_at[id]) {
        /* DMZ has squad spawns for 4 squads only: the other bot squads are left at the map origin, where the infil
         * kills them (2026-12-17 r150: squads 4 and 5 never placed). Such a bot is placed as soon as the host is in
         * the infil (it gets no infil of its own, so the director does not drop it as well). */
        const float *bp = (const float *)(uintptr_t)(ps + 0x40);
        /* [dmzwait] While the raid waits for a player who loads slowly the bots stand at the origin, below the map. They walked off and
         * fell out of the world, so only some were still there when the infil began (Ally, 45 s: 18 of 64 got a post; the others came one by
         * one after their deaths). They are kept there, and all of them are placed: with the infil, or 3 s after the wait without one. */
        int hold = rt_dmz_holding(), waited = !hold && rt_dmz_hold_gen && dmz_hold_end_gen == rt_dmz_hold_gen;
        if (!dg_seen[id]) { dg_seen[id] = now ? now : 1; dg_seen_z[id] = bp[2]; }
        if ((hold || waited) && (bp[0] * bp[0] + bp[1] * bp[1] > 250.f * 250.f || bp[2] < dg_seen_z[id] - 1500.f)) {
            float p[3] = { 0, 0, dg_seen_z[id] + 4.f }, ang[3] = { 0, (float)(id * 47 % 360), 0 }; br_teleport(c, ent, p, ang); for (int j = 0; j < 3; j++) *(float *)(uintptr_t)(ps + 0x4c + 4 * j) = 0;   /* not falling any more */
            static int nl; if (nl++ < 5) { fprintf(stderr, "[dmzwait] bot %d walked off from the origin while the raid waits, put back\n", id); fflush(stderr); } }
        if (!hold && ((BR_RD32(hps + 0x10) == 1 && (waited || bp[0] * bp[0] + bp[1] * bp[1] < 400.f * 400.f)) || (waited && now - dg_seen[id] > 3000 && lab_now_ms() - dmz_hold_end_ms > 3000))) { b->jumped = 1; b->deployed = 1; b->dead = 0; b->deploy_t = now; b->mode = 0; dg_at[id] = now + 500; if (!dgn_t0) dgn_t0 = now ? now : 1; return 1; }
        return 0;   /* not out of the infil yet: the game's own behaviour */
    }
    /* the per-client frame runs on several worker threads: the posts and the roles one thread at a time (2026-12-18 r170:
     * another thread saw the prison spots before the other posts were there, and every grunt went to the prison) */
    if (!dg_ready || dg_bpost[id] == -1) {
        if (!__sync_bool_compare_and_swap(&dg_lk, 0, 1)) return 1;
        if (!dg_ready && !dg_tried) { dg_tried = 1; dmz_grunt_posts((float *)(uintptr_t)(hps + 0x40)); __sync_synchronize(); dg_ready = dg_n || dg_np; }
        if (dg_ready && dg_bpost[id] == -1) dmz_grunt_assign(id, hteam);
        __sync_synchronize(); dg_lk = 0;
        if (!dg_ready) return 0;
    }
    float *post = dg_spot[id], *pos = (float *)(uintptr_t)(ps + 0x40);
    if (now < dg_at[id]) return 1;
    if (!dg_placed[id]) {   /* 3 s after the infil: to its spot */
        dg_placed[id] = 1;
        float p[3] = { post[0], post[1], post[2] + 40.f }, ang[3] = { 0, (float)(id * 47 % 360), 0 };
        br_teleport(c, ent, p, ang); b->last_move_t = now; for (int j = 0; j < 3; j++) b->last[j] = p[j];
        b->deployed = 1; b->dead = 0; b->deploy_t = now; b->mode = 0; b->next_t = now + 2000 + id * 37;
        static int nl; if (nl++ < 160) { fprintf(stderr, "[moremodes] DMZ grunt %d (squad %u) %s at %.0f %.0f %.0f\n", id, team,
            dg_bpost[id] == -3 ? "holds the fort (heavy)" : dg_role[id] == 1 ? "holds the prison (heavy)" : "guards a post (light)", post[0], post[1], post[2]); fflush(stderr); }
        return 1;
    }
    if (ct_enabled()) { if (!ct_id && dg_role[id] == 2) ct_place(c, id, ent, now); if (id == ct_id) { brd_clear(id); ct_drive(c, ent, now); return 1; } }   /* [dgcar] probe */
    if (now < b->next_t) return 1;
    b->next_t = now + (dg_alerted(id, now) ? 1500 : 700);
    uint64_t bs = brd_bot(id); if (!bs) return 1;
    float best = GRUNT_RANGE * GRUNT_RANGE; int k = -1, mc = brd_maxc();
    for (int j = 0; j < mc; j++) { uint64_t p2; if (j == id || !brd_alive(j, &p2)) continue;
        if (*(uint8_t *)(uintptr_t)(p2 + 0x7bfc) == team) continue;
        if (brd_is_bot(j) && *(uint8_t *)(uintptr_t)(p2 + 0x7bfc) != hteam) continue;   /* grunts do not hunt other grunts */
        float d = brd_d2((float *)(uintptr_t)(p2 + 0x40), pos); if (d < best) { best = d; k = j; } }
    if (k >= 0) dg_tdist[id] = (int)__builtin_sqrtf(best);
    if (k >= 0 && best < DG_HEAR * DG_HEAR) {   /* [dgsight] a player right beside it: it knows */
        uint64_t p2; if (!dg_alerted(id, now)) { static int nl; if (nl++ < 40) { fprintf(stderr, "[moremodes] DMZ grunt %d alerted (a player right beside it)\n", id); fflush(stderr); } }
        dg_alert_set(id, now, 1); if (brd_alive(k, &p2)) dg_know(id, now, (const float *)(uintptr_t)(p2 + 0x40)); }
    if (k >= 0 && dg_saw[id] && now - dg_saw[id] < 1500 && now >= dg_saw[id]) { uint64_t p2; if (brd_alive(k, &p2)) dg_know(id, now, (const float *)(uintptr_t)(p2 + 0x40)); }   /* [dgstock] sees it: knows where */
    if (!dg_alerted(id, now)) {   /* [dgstock] squad radio: a grunt within DG_RADIO that saw a player calls it in, one second later */
        int from = -1;
        for (int j = 0; j < mc && from < 0; j++) { uint64_t p2; int s2 = dg_saw[j];
            if (j == id || !s2 || now - s2 > 4000 || now - s2 < 1000 || !dg_role[j] || !dg_lkp_t[j] || !brd_alive(j, &p2)) continue;
            if (brd_d2((float *)(uintptr_t)(p2 + 0x40), pos) < DG_RADIO * DG_RADIO) from = j; }
        if (from >= 0) { dg_alert_set(id, now, 0); dg_know(id, now, dg_lkp[from]); static int nl; if (nl++ < 40) { fprintf(stderr, "[moremodes] DMZ grunt %d alerted (radio call from grunt %d)\n", id, from); fflush(stderr); } }
    }
    int fresh = dg_saw[id] && now - dg_saw[id] < DG_FRESH && now >= dg_saw[id];
    if (!dg_alerted(id, now) || !fresh) k = -1;   /* [dgsight] nobody seen: no chase; [dgstock] seen a while ago: the last known position */
    if (k < 0 && dg_alerted(id, now) && dg_lkp_t[id] && now - dg_lkp_t[id] < DG_ALERT_MS && now >= dg_lkp_t[id]) {
        float *q = dg_lkp[id];
        if (brd_d2(pos, q) > 250.f * 250.f) { for (int j = 0; j < 3; j++) b->goal[j] = q[j]; if (brd_goal(id, b->goal, 150.f, 4, 0)) b->mode = 7;
            static int nv; if (nv++ < 40) { fprintf(stderr, "[moremodes] DMZ grunt %d moves to the last known position %.0f %.0f %.0f\n", id, q[0], q[1], q[2]); fflush(stderr); } }
        else if (b->mode == 7) {   /* there: searches a node nearby */
            int n, pick = -1, seen = 0; uint64_t a = brd_nodes(&n);
            for (int i = 0; i < n; i++) { float *r = brd_node(a, i), d = brd_d2(r, q), dz = r[2] - q[2]; if (d > 600.f * 600.f || d < 150.f * 150.f || dz > 150.f || dz < -150.f) continue;
                if (brd_rand() % (unsigned)++seen == 0) pick = i; }
            if (pick >= 0) { float *r = brd_node(a, pick); for (int j = 0; j < 3; j++) { b->goal[j] = r[j]; dg_lkp[id][j] = r[j]; } brd_goal(id, b->goal, 120.f, 4, 0); } }
        return 1;
    }
    if (k >= 0) {
        uint64_t p2; brd_alive(k, &p2); float *q = (float *)(uintptr_t)(p2 + 0x40);
        for (int j = 0; j < 3; j++) b->goal[j] = q[j];
        if (brd_goal(id, b->goal, 200.f, 4, 0)) b->mode = 2; else b->mode = 0;
        static int nh; if (nh++ < 40) { fprintf(stderr, "[moremodes] DMZ grunt %d attacks client %d (%.0f units)\n", id, k, __builtin_sqrtf(best)); fflush(stderr); }
        return 1;
    }
    if (dmz_grunt_near(id, now, pos, 0)) {   /* nobody near: to a player */
        float p[3] = { post[0], post[1], post[2] + 40.f }, ang[3] = { 0, (float)(id * 47 % 360), 0 };
        br_teleport(c, ent, p, ang); b->last_move_t = now; for (int j = 0; j < 3; j++) b->last[j] = p[j];
        b->mode = 0; b->next_t = now + 2000; return 1;
    }
    /* [dgnear] patrol: up to 4 of the grunts around a player walk past them (600..1800 away), the others hold their place */
    if (dg_role[id] == 2 && now >= dg_pat[id] && dg_lead[id] <= 0) {   /* ([dgpair] the second of a pair follows its leader) */
        dg_pat[id] = now + 12000 + (int)(brd_rand() % 10000u); int h = -1, np = 0, mc = brd_maxc(); float hd = DGN_NEAR * DGN_NEAR; uint64_t hp = 0;
        for (int j = 0; j < mc; j++) { uint64_t p2; if (brd_is_bot(j)) { if (j != id && dg_role[j] == 2 && brb[j].mode == 5) np++; continue; }
            if (!brd_alive(j, &p2) || dge_safe(j, now, (const float *)(uintptr_t)(p2 + 0x40))) continue;   /* [dgstart] nobody walks to who has just started */
            float d = brd_d2((float *)(uintptr_t)(p2 + 0x40), pos); if (d < hd) { hd = d; h = j; hp = p2; } }
        if (b->mode == 5) b->mode = 0;
        if (h >= 0 && np < 4) { int n, pick = -1, seen = 0; uint64_t a = brd_nodes(&n); const float *hq = (const float *)(uintptr_t)(hp + 0x40);
            for (int i = 0; i < n; i++) { float *q = brd_node(a, i), d = brd_d2(q, hq), dz = q[2] - hq[2]; if (d < 600.f * 600.f || d > 1800.f * 1800.f || dz > 400.f || dz < -400.f) continue;
                if (brd_rand() % (unsigned)++seen == 0) pick = i; }
            if (pick >= 0) { float *q = brd_node(a, pick); for (int j = 0; j < 3; j++) b->goal[j] = q[j]; if (brd_goal(id, b->goal, 150.f, 4, 0)) { b->mode = 5; static int lg; if (lg++ < 40) { fprintf(stderr, "[moremodes] DMZ grunt %d patrols to %.0f %.0f %.0f near client %d\n", id, q[0], q[1], q[2], h); fflush(stderr); } } } }
    }
    if (b->mode == 5) return 1;
    /* [dgsight] wander: every 10..22 s a path node near its spot on the same floor (light 900, heavy 300 around it), walked to */
    { int ld = dg_lead[id]; uint64_t lp;   /* [dgpair] the second of a pair walks with the first: every 3 s to a node beside it */
      if (ld > 0 && ld < BR_MAXC && ld != id && rt_dmz_grunt_role(ld) && brd_alive(ld, &lp) && !dg_alerted(id, now)) {
        if (now >= dg_wan[id]) { dg_wan[id] = now + 3000; const float *lq = (const float *)(uintptr_t)(lp + 0x40);
            if (brd_d2(pos, lq) > 180.f * 180.f) { float g[3]; dg_beside(lq, 1, g); for (int j = 0; j < 3; j++) b->goal[j] = g[j]; if (brd_goal(id, b->goal, 80.f, 4, 0)) b->mode = 6; } }
        return 1; } }
    if (now >= dg_wan[id] && !dg_alerted(id, now) && dg_bpost[id] == -2 && dg_np > 1) {   /* [dgbuild] prison guards walk between the prison spots */
        dg_wan[id] = now + 10000 + (int)(brd_rand() % 12000u); int pick = -1, seen = 0;
        for (int i = 0; i < dg_np; i++) { float d = brd_d2(dg_pris[i], pos), dz = dg_pris[i][2] - pos[2]; if (d > 1200.f * 1200.f || d < 150.f * 150.f || dz > 250.f || dz < -250.f) continue; if (brd_rand() % (unsigned)++seen == 0) pick = i; }
        if (pick >= 0) { for (int j = 0; j < 3; j++) { b->goal[j] = dg_pris[pick][j]; post[j] = dg_pris[pick][j]; } if (brd_goal(id, b->goal, 100.f, 4, 0)) b->mode = 6; }
    }
    if (now >= dg_wan[id] && !dg_alerted(id, now)) {
        dg_wan[id] = now + 10000 + (int)(brd_rand() % 12000u); float r = dg_wr[id] > 0.f ? dg_wr[id] : dg_role[id] == 1 ? 300.f : 900.f;
        int n, pick = -1, seen = 0; uint64_t a = brd_nodes(&n);
        for (int i = 0; i < n; i++) { float *q = brd_node(a, i), d = brd_d2(q, post), dz = q[2] - post[2]; if (d > r * r || d < 120.f * 120.f || dz > 150.f || dz < -150.f) continue;
            if (brd_rand() % (unsigned)++seen == 0) pick = i; }
        if (pick >= 0) { float *q = brd_node(a, pick); for (int j = 0; j < 3; j++) b->goal[j] = q[j]; if (brd_goal(id, b->goal, 100.f, 4, 0)) { b->mode = 6;
            static int lg; if (lg++ < 30) { fprintf(stderr, "[moremodes] DMZ grunt %d wanders to %.0f %.0f %.0f\n", id, q[0], q[1], q[2]); fflush(stderr); } } }
    }
    if (b->mode == 6 && brd_d2(pos, post) < (dg_role[id] == 1 ? 500.f * 500.f : 1300.f * 1300.f)) return 1;
    /* back to the post; at the post the goal simply stays (no brd_clear here: a crash in the script VM, 2026-12-17 r141,
     * had the clear call 0x21e9e14 on its stack) */
    if (b->mode != 3 && brd_d2(pos, post) > (dg_role[id] == 1 ? 300.f * 300.f : 500.f * 500.f) && (b->mode != 6 || brd_d2(pos, post) > (dg_role[id] == 1 ? 500.f * 500.f : 1300.f * 1300.f))) { for (int j = 0; j < 3; j++) b->goal[j] = post[j]; if (brd_goal(id, b->goal, 250.f, 4, 0)) b->mode = 3; }
    return 1;
}
/* [dgsleep] grunts far from every player sleep (Luka 2026-12-19: "why are grunts scattered across the map when we only need them
 * near players"): the engine's bot frame 0x21eb314 leaves out a bot with bit 1 of bot+0x4dbf set (no thinking, no command, no
 * movement). Farther than DGS_FAR from every living human a grunt gets one turn per second; a hit, a teleport or a player who
 * comes closer wakes it. [game] dmz_grunts_sleep = 0: off. */
#define DGS_FAR 5000.f
static int dgs_next[BR_MAXC], dgs_turn[BR_MAXC], dgs_hp[BR_MAXC], dgs_hit[BR_MAXC]; static uint8_t dgs_far[BR_MAXC], dgs_set[BR_MAXC]; static volatile int dgs_any;
static int dgs_count(void) { int n = 0; for (int i = 0; i < BR_MAXC; i++) n += dgs_far[i]; return n; }
static void dmz_grunt_sleep(int id, uint64_t ps, int hp, int now, const BrBot *b) {
    static int on = -1; if (on < 0) { extern int rt_setting_int(const char *, const char *, int); on = rt_setting_int("game", "dmz_grunts_sleep", 1) != 0; }
    int far_ = 0;
    if (on && rt_dmz_exfil_n && dg_gen == rt_dmz_exfil_gen && dg_role[id] && dg_placed[id] && !dg_back[id] && hp > 0 && now - b->last_move_t >= 3000) {
        if (now < dgs_turn[id] || now < dgs_hit[id] - 10000) { dgs_turn[id] = dgs_next[id] = dgs_hit[id] = 0; dgs_hp[id] = hp; }   /* a new match */
        if (hp < dgs_hp[id]) dgs_hit[id] = now + 10000;
        far_ = dgs_far[id];
        if (now >= dgs_next[id] || now + 1000 < dgs_next[id]) {
            dgs_next[id] = now + 250; far_ = now >= dgs_hit[id]; const float *o = (const float *)(uintptr_t)(ps + 0x40);
            for (int j = 0, mc = brd_maxc(); j < mc && far_; j++) { uint64_t p2; if (brd_is_bot(j) || !brd_alive(j, &p2)) continue;
                if (brd_d2(o, (const float *)(uintptr_t)(p2 + 0x40)) < DGS_FAR * DGS_FAR) far_ = 0; } }
    }
    dgs_hp[id] = hp; dgs_far[id] = (uint8_t)far_;
    int set = far_; if (far_ && now - dgs_turn[id] >= 1000) { dgs_turn[id] = now; set = 0; }
    if (set == dgs_set[id] && !set) return;
    uint64_t bot = brd_bot(id); if (!bot) { dgs_set[id] = 0; return; }
    volatile uint8_t *f = (volatile uint8_t *)(uintptr_t)(bot + 0x4dbf);
    if (set) { if (!(*f & 2)) *f |= 2; dgs_any = 1; } else *f &= (uint8_t)~2;
    dgs_set[id] = (uint8_t)set;
}
/* per client, server frame (0x40789c0) */
int brd_rumble;   /* [rumble] set by the BR start line (area field) */
/* A guest's raid or match stayed black behind the HUD (2026-12-19, S21 FE as the Ally's guest): the script's fade from black at the
 * start of the infil ("ui_world_fade", 1 = black) never came back to 0 for it. A player who stands in the match alive and free for
 * 6 s with the fade still full gets it taken away; index, value and setter are the engine's (0x131b4f8, 0x238bc70, 0x238c078). */
static void brd_guest_fade(Ctx *c, int id, uint64_t ps, int pm, int hp, int now) {
    static int since[BR_MAXC], next[BR_MAXC]; static uint8_t told[BR_MAXC];
    if (now < next[id] - 2000) { since[id] = 0; told[id] = 0; } else if (now < next[id]) return;
    next[id] = now + 500;
    if (pm != 0 || hp <= 0) { since[id] = 0; return; }
    uint64_t lv = BR_RD64(IMG(0x5657e08)), cl = lv ? BR_RD64(lv) : 0;   /* the player's HUD values: not there yet right after it joined (0x238bc70 then reads through 0) */
    if (!cl || !BR_RD64(cl + (uint64_t)id * 0x20fe8 + 0x81b0)) return;
    static const char nm[] = "ui_world_fade"; static __thread uint32_t v; v = 0;   /* the clients run on several threads */
    int ix = (int)lab_call(c, 0x131b4f8, (uint64_t)(uintptr_t)nm, 0, 0, 0); if (ix < 0) return;
    lab_call(c, 0x238bc70, (uint64_t)ix, (uint64_t)id, ps, (uint64_t)(uintptr_t)&v);
    if (v != 0x3f800000) { since[id] = 0; return; }
    if (!since[id]) { since[id] = now ? now : 1; return; }
    if (now - since[id] < 6000) return;
    v = 0; since[id] = 0; lab_call(c, 0x238c078, (uint64_t)ix, (uint64_t)id, ps, (uint64_t)(uintptr_t)&v);
    if (!told[id]) { told[id] = 1; fprintf(stderr, "[lab] player %d: the fade from black never ended, taken away (t %d)\n", id, now); fflush(stderr); }
}
static void brd_client(Ctx *c, uint64_t ent) {
    int id = *(int16_t *)(uintptr_t)ent; if (id < 0 || id >= BR_MAXC || id >= brd_maxc()) return;
    brd_srv_ms = lab_now_ms();
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return;
    BrBot *b = &brb[id]; int now = br_now();
    if (now + 5000 < brd_last_eject) brd_reset();   /* new match: the level clock went back */
    int pm = BR_RD32(ps + 0x10), hp = BR_RD32(ent + 0x1d0), bot = brd_is_bot(id);
    float *pos = (float *)(uintptr_t)(ps + 0x40);
    if (bot) dmz_grunt_sleep(id, ps, hp, now, b); else { brd_guest_fade(c, id, ps, pm, hp, now); dmz_edge_move(c, id, ent, ps, pm, hp); }
    if (hp <= 0) { if (b->deployed && !b->dead && bot && brdd_on() && !brp_aladdin()) brdd_died(id, pos); if (b->deployed) b->dead = 1; if (bot && rt_dmz_exfil_n && dg_placed[id]) dg_back[id] = 1; b->prev_pm = pm; b->stage_t = 0; return; }
    if (bot && brdd_on() && b->deployed && !brp_aladdin()) brdd_snap(c, id, ps, now);
    int prev = b->prev_pm; b->prev_pm = pm;
    if (pm == 1 && !b->jumped) {   /* [droppath] riding the aircraft: its flight line */
        if (!brd_path_n) { brd_path[0] = pos[0]; brd_path[1] = pos[1]; brd_path_n = 1; }
        else { brd_path[2] = pos[0]; brd_path[3] = pos[1]; brd_path_n = 2; }
    }
    if (pm != 0) return;
    if (*(uint8_t *)(uintptr_t)(ps + 0x8824)) return;   /* downed */
    int nn; brd_nodes(&nn); if (!nn) return;
    if (bot && dmz_grunt(c, id, ent, ps, b, now, prev == 1)) return;   /* [moremodes] DMZ grunts */
    if (prev == 1) {   /* left the plane */
        if (brd_last_eject < now) brd_last_eject = now;
        if (brd_rumble) {   /* [rumble] the game spawns everyone above its area (skydive + chute); a teleport here left the bots
            * stuck in the skydive state (standing, frozen). Only mark them deployed for the director's hunt / roam. */
            b->jumped = 1; b->deployed = 1; b->dead = 0; b->deploy_t = now; b->stage_t = 0; b->stg = 0; b->stg_t = now; b->mode = 0;
            b->next_t = now + 6000 + id * 97; b->last_move_t = now; for (int j = 0; j < 3; j++) b->last[j] = pos[j];
            br_cfg[16 + id * 8] = 3;
            return;
        }
        if (!b->jumped && !bot && !(rt_dmz_exfil_n && dge_gen == rt_dmz_exfil_gen && dge_done[id] == 2) && brd_offmap(pos)) {   /* [dgepier] not when just put on a pier: no path node near it */   /* [droppath] auto-ejected at the end of the flight line, past the
            * map edge (Rebirth: over the open sea, where you fall through and die): skydive above the map's nearest point */
            b->jumped = 1;
            int k = brd_nearest2d(pos);
            if (k >= 0) {
                int na; uint64_t a = brd_nodes(&na); float *q = brd_node(a, k), p[3] = { q[0], q[1], q[2] + 4500.f };
                float ang[3] = { 0, *(float *)(uintptr_t)(ps + 0x2d0), 0 };
                brd_lock(); brd_cfg_mark(id, q); brd_unlock();
                br_teleport(c, ent, p, ang); for (int j = 0; j < 3; j++) *(float *)(uintptr_t)(ps + 0x4c + 4 * j) = 0;
                b->deployed = 1; b->dead = 0; b->deploy_t = now; b->stage_t = 0; b->stg = 0; b->stg_t = now; b->mode = 0; b->next_t = now + 3000 + id * 97;
                b->last_move_t = now; for (int j = 0; j < 3; j++) b->last[j] = p[j]; b->last[2] = q[2];
                br_cfg[16 + id * 8] = 3;
                brd_regroup(c, id, (unsigned)*(uint8_t *)(uintptr_t)(ps + 0x7bfc));
                static int no; if (no++ < 40) { fprintf(stderr, "[lab] br jump client %d past the map edge at %.0f %.0f: skydive above the nearest map point %.0f %.0f %.0f\n", id, pos[0], pos[1], p[0], p[1], p[2]); fflush(stderr); }
                return;
            }
        }
        if (!b->jumped && !bot) {   /* [droppath] a human: the game's own jump, where the aircraft was (no teleport) */
            b->jumped = 1;
            int k = brd_nearest2d(pos); if (k >= 0) { int na; uint64_t a = brd_nodes(&na); float *q = brd_node(a, k); brd_lock(); brd_cfg_mark(id, q); brd_unlock(); }
            b->deployed = 1; b->dead = 0; b->deploy_t = now; b->stage_t = 0; b->stg = 0; b->stg_t = now; b->mode = 0; b->next_t = now + 3000 + id * 97;
            b->last_move_t = now; for (int j = 0; j < 3; j++) b->last[j] = pos[j];
            br_cfg[16 + id * 8] = 3;
            brd_regroup(c, id, (unsigned)*(uint8_t *)(uintptr_t)(ps + 0x7bfc));
            static int nh; if (nh++ < 40) { fprintf(stderr, "[lab] br jump client %d (where the aircraft was, squad %u) at %.0f %.0f %.0f\n", id, (unsigned)*(uint8_t *)(uintptr_t)(ps + 0x7bfc), pos[0], pos[1], pos[2]); fflush(stderr); }
            return;
        }
        if (!b->jumped && bot && (brp_aladdin() || (brp_jump_on() && !brd_offmap(pos)))) {   /* [brpolish] the bot jumped itself (the game's
            * aladdin bot think, or brp_cmd's jump): it skydives in like a player, no teleport */
            b->jumped = 1;
            int k = brd_nearest2d(pos); if (k >= 0) { int na; uint64_t a = brd_nodes(&na); float *q = brd_node(a, k); brd_lock(); brd_cfg_mark(id, q); brd_unlock(); }
            b->deployed = 1; b->dead = 0; b->deploy_t = now; b->stage_t = 0; b->stg = 0; b->stg_t = now; b->mode = 0; b->next_t = now + 20000 + id * 97;
            b->last_move_t = now + 20000; for (int j = 0; j < 3; j++) b->last[j] = pos[j];
            br_cfg[16 + id * 8] = 3;
            static int nb; if (nb++ < 80) { fprintf(stderr, "[brpolish] bot %d jumped from the aircraft itself (squad %u) at %.0f %.0f %.0f\n", id, (unsigned)*(uint8_t *)(uintptr_t)(ps + 0x7bfc), pos[0], pos[1], pos[2]); fflush(stderr); }
            return;
        }
        if (!b->jumped) { static int nx; if (nx++ < 40) { fprintf(stderr, "[brpolish] bot %d left the aircraft at %.0f %.0f %.0f (off the map %d, aladdin %d): put on a node\n", id, pos[0], pos[1], pos[2], brd_offmap(pos), brp_aladdin()); fflush(stderr); }
            b->jumped = 1; brd_deploy(c, id, ent, ps, "drop", brp_sky_on()); return; }   /* [brpolish] a skydive in, as the player (br_bot_sky) */   /* the first drop (bots) */
        /* a later plane exit: the game's Resurgence redeploy (a skydive from high above the map) - its own */
        b->deployed = 1; b->dead = 0; b->deploy_t = now; b->mode = 0; b->next_t = now + 3000 + id * 97; b->last_move_t = now;
        for (int j = 0; j < 3; j++) { brd_spot[id][j] = 0; b->last[j] = pos[j]; }
        br_cfg[16 + id * 8] = 3;
        static int nr; if (nr++ < 160) { fprintf(stderr, "[lab] br redeploy client %d (the game's, squad %u) at %.0f %.0f %.0f\n", id, (unsigned)*(uint8_t *)(uintptr_t)(ps + 0x7bfc), pos[0], pos[1], pos[2]); fflush(stderr); }
        return;
    }
    if (now - b->stg_t >= 500 || now < b->stg_t) { b->stg = brd_staging(pos); b->stg_t = now; }   /* cached: a nodes scan */
    if (b->stg) return;   /* the staging area is the gulag (a game mechanic: the winners are redeployed by the game) */
    b->stage_t = 0;
    b->stage_t = 0;
    if (brd_last_eject < 0) return;   /* pre-match / still in the plane: the game's own behaviour */
    if (!b->deployed) { b->deployed = 1; b->deploy_t = now; for (int j = 0; j < 3; j++) brd_spot[id][j] = 0; br_cfg[16 + id * 8] = 3; }
    if (bot && brd_elite() && (!b->skill_t || now - b->skill_t > 20000 || now < b->skill_t)) {   /* ELITE skill */
        uint64_t bs0 = brd_bot(id); if (bs0) { BrSave sv0; br_save(c, &sv0); brd_apply_skill(c, id, bs0); br_load(c, &sv0); } b->skill_t = now ? now : 1; }
    if (!bot || now < b->next_t) return;
    b->next_t = now + 2500;
    if (zr_zombie(id)) { b->mode = 0; return; }   /* [zrounds] zombies only go to the player, not to the safe circle (br_director.c: the same) */
    if (brp_aladdin()) return;   /* [brpolish] the game's own bot think (aladdin) owns goals, loot, shop and the circle */
    uint64_t bs = brd_bot(id); if (!bs) return;
    /* stuck: no progress for 30 s although the goal is away -> next node (only out of the humans' sight range) */
    if (brd_d2(pos, b->last) > 120.f * 120.f) { b->last_move_t = now; for (int j = 0; j < 3; j++) b->last[j] = pos[j]; }
    float *g = (float *)(uintptr_t)(bs + 0x2a0); int gtype = *(volatile int32_t *)(uintptr_t)(bs + 0x2d4);
    if (now - b->last_move_t > 30000 && gtype > 0 && brd_d2(pos, g) > 500.f * 500.f) {
        int seen = 0;
        for (int j = 0, mc = brd_maxc(); j < mc && !seen; j++) { uint64_t hp2; if (j == id || brd_is_bot(j) || !brd_alive(j, &hp2)) continue;
            if (brd_d2((float *)(uintptr_t)(hp2 + 0x40), pos) < 3000.f * 3000.f) seen = 1; }
        if (!seen) {
            int n; uint64_t a = brd_nodes(&n); int k = -1, cand[512], nc = 0;   /* a random node 600..3000 away (not the nearest: they piled up) */
            for (int i = 0; i < n && nc < 512; i++) { float *q = brd_node(a, i); float d = brd_d2(q, pos); if (d > 600.f * 600.f && d < 3000.f * 3000.f && brd_inside(q, 0.9f)) cand[nc++] = i; }
            if (nc) k = cand[brd_rand() % nc];
            if (k >= 0) { float *q = brd_node(a, k); float p[3] = { q[0], q[1], q[2] + 40.f }, ang[3] = { 0, 0, 0 };
                br_teleport(c, ent, p, ang); b->last_move_t = now; for (int j = 0; j < 3; j++) b->last[j] = p[j];
                static int ns; if (ns++ < 40) { fprintf(stderr, "[lab] br bot %d stuck at %.0f %.0f %.0f: moved to node %d\n", id, pos[0], pos[1], pos[2], k); fflush(stderr); } }
        }
    }
    float cx, cy, r; int haveC = brd_circle(&cx, &cy, &r);
    int n; uint64_t a = brd_nodes(&n);
    if (haveC && !brd_inside(pos, 0.9f)) {   /* outside the next circle: a node inside it, the nearest one */
        float best = 3.4e38f; int k = -1;
        for (int i = 0; i < n; i++) { float *q = brd_node(a, i); if (!brd_inside(q, 0.6f)) continue; float d = brd_d2(q, pos); if (d < best) { best = d; k = i; } }
        if (k >= 0 && (b->mode != 1 || brd_d2(brd_node(a, k), b->goal) > 1.f)) {
            float *q = brd_node(a, k); for (int j = 0; j < 3; j++) b->goal[j] = q[j];
            int ok = brd_goal(id, b->goal, 256.f, 5, 0); b->mode = 1;
            static int nz; if (nz++ < 80) { fprintf(stderr, "[lab] br bot %d out of the zone at %.0f %.0f -> node %.0f %.0f (%s)\n", id, pos[0], pos[1], q[0], q[1], ok ? "ok" : "refused"); fflush(stderr); }
        }
        return;
    }
    if (b->mode == 1) { brd_clear(id); b->mode = 0; }
    if (b->mode && (now > b->mode_until || brd_d2(pos, b->goal) < 300.f * 300.f)) { brd_clear(id); b->mode = 0; }
    if (b->mode) return;
    gtype = *(volatile int32_t *)(uintptr_t)(bs + 0x2d4);
    unsigned team = *(uint8_t *)(uintptr_t)(ps + 0x7bfc);
    if (brd_last_eject >= 0 && (brd_rand() % (brd_elite() ? 2 : 4)) == 0) {   /* hunt (ELITE: every other check, 5000 away): the nearest enemy inside the circle, within 3500 */
        float hr = brd_elite() ? 5000.f : 3500.f, best = hr * hr; int k = -1;
        for (int j = 0, mc = brd_maxc(); j < mc; j++) { uint64_t p2; if (j == id || !brd_alive(j, &p2)) continue;
            if (*(uint8_t *)(uintptr_t)(p2 + 0x7bfc) == team) continue;
            float *q = (float *)(uintptr_t)(p2 + 0x40); if (brd_staging(q) || !brd_inside(q, 0.9f)) continue;
            float d = brd_d2(q, pos); if (d < best) { best = d; k = j; } }
        if (k >= 0) {
            uint64_t p2; brd_alive(k, &p2); float *q = (float *)(uintptr_t)(p2 + 0x40); int kn = brd_nearest(q, NULL);
            float *t = brd_d2(brd_node(a, kn), q) < 800.f * 800.f ? brd_node(a, kn) : q;
            for (int j = 0; j < 3; j++) b->goal[j] = t[j];
            if (brd_goal(id, b->goal, 300.f, 4, 0)) { b->mode = 2; b->mode_until = now + 25000;
                static int nh; if (nh++ < 60) { fprintf(stderr, "[lab] br bot %d hunts client %d (%.0f units)\n", id, k, __builtin_sqrtf(best)); fflush(stderr); } }
            return;
        }
    }
    if (gtype <= 1 && haveC && (gtype == 0 || !brd_inside(g, 0.9f))) {   /* the game's goal is outside the circle (or none): roam inside */
        int cand[512], nc = 0;
        for (int i = 0; i < n && nc < 512; i++) { float *q = brd_node(a, i); if (brd_inside(q, 0.8f) && brd_d2(q, pos) < 4000.f * 4000.f) cand[nc++] = i; }
        if (!nc) for (int i = 0; i < n && nc < 512; i++) if (brd_inside(brd_node(a, i), 0.8f)) cand[nc++] = i;
        if (nc) { float *q = brd_node(a, cand[brd_rand() % nc]); for (int j = 0; j < 3; j++) b->goal[j] = q[j];
            if (brd_goal(id, b->goal, 256.f, 4, 0)) { b->mode = 3; b->mode_until = now + 45000; } }
    }
}
/* ---- [poispawn] Verdansk POI multiplayer maps without spawns of their own in 3.10 (2026-12-10). The map script
 * (2d2d6b1cd35470e5) knows locale 11 / 12 / 13 = scrapyard / tvstation / supercenter, but only Boneyard (11) and TV Station
 * (12) still have their TDM spawns; 13 (Superstore) falls back to spawns all over the map. For such areas every
 * (re)spawn is moved here to a path node inside the area, away from the enemies, and a player who leaves the area for
 * 3 s is put back. Areas: Superstore (locale 13: the box of the game's own submap minimap corners, poi_b.gsc), and
 * Storage Town (Lab locale 101, our own; the game's locale stays 0) = the box around the BR-TDM / rumble storage circle. */
typedef struct { int id; float x0, y0, x1, y1, cx, cy, sr, z0, z1; const char *name; } PoiArea;   /* box, spawn circle, spawn heights */
static const PoiArea poi_areas[] = {
    { 13, -17723.f, 3721.f, -8060.f, 13495.f, -12996.f, 7554.f, 2600.f, -700.f, -150.f, "Superstore" },   /* ground -384; not the roofs (-48, ~180) */
    { 101, -29900.f, 3700.f, -21400.f, 12100.f, -25639.f, 7915.f, 3000.f, -420.f, -260.f, "Storage Town" },
    { 102, 35200.f, -31000.f, 40000.f, -26200.f, 37600.f, -28600.f, 2000.f, -650.f, -480.f, "Vacant" },   /* not the raised node 37895 -28079 -466: bots stay stuck there */   /* Port of Verdansk (MW2019 Vacant = the Port GW map's C flag); located by aerial survey 2026-12-10 */   /* ground -312; not the unit roofs (-160..-220) */
};
static const PoiArea *poi_cur;
static struct { int8_t alive; int out_t, spawn_t, goal_t, far_t; } poi_st[BR_MAXC];
static uint32_t poi_seed = 12345;
static unsigned poi_rand(void) { poi_seed = poi_seed * 1103515245u + 12345u; return poi_seed >> 8; }
void poi_area_set(const char *map, int mp, int id) {
    poi_cur = NULL; memset(poi_st, 0, sizeof poi_st);
    if (mp && map && strstr(map, "verdansk"))
        for (unsigned i = 0; i < sizeof poi_areas / sizeof *poi_areas; i++) if (poi_areas[i].id == id) poi_cur = &poi_areas[i];
    if (poi_cur) { fprintf(stderr, "[poi] custom spawns: %s (locale %d)\n", poi_cur->name, id); fflush(stderr); }
}
int poi_lab_area(void) { return poi_cur && poi_cur->id >= 100; }   /* [poinfil] an area of our own: the game's locale is 0 */
static int poi_inside(const float *p, float m) {
    const PoiArea *a = poi_cur; return p[0] > a->x0 - m && p[0] < a->x1 + m && p[1] > a->y0 - m && p[1] < a->y1 + m;
}
#define POI_FEW 12
/* [poifew] (2026-12-23) Vacant has about four path nodes in three spots: whoever came in first took them all, and both teams started on top
 * of each other. With so few, for the first 20 s each team starts at its own end: the nodes nearer to one of the two farthest apart
 * (up to half of that distance). */
static int poi_ends(uint64_t a, const int *cand, int nc, unsigned team, int *mine) {
    int e1 = cand[0], e2 = cand[0], n = 0; float wide = 0.f;
    for (int i = 0; i < nc; i++) for (int j = i + 1; j < nc; j++) { float d = brd_d2(brd_node(a, cand[i]), brd_node(a, cand[j])); if (d > wide) { wide = d; e1 = cand[i]; e2 = cand[j]; } }
    if (wide < 600.f * 600.f) return 0;
    int own = team == 1 ? e1 : e2;
    for (int i = 0; i < nc; i++) if (brd_d2(brd_node(a, cand[i]), brd_node(a, own)) < 0.25f * wide) mine[n++] = cand[i];
    return n;
}
static int poi_pick(int self, unsigned team, float *out) {   /* a node in the spawn circle, far from the enemies */
    int n; uint64_t a = brd_nodes(&n); if (!a || n <= 0) return 0;
    const PoiArea *ar = poi_cur; float best = -1.f; int bi = -1;
    int cand[512], nc = 0;   /* every node of the circle (a small area has only a few dozen); local: several server threads */
    for (int i = 0; i < n && nc < 512; i++) { float *q = brd_node(a, i);
        float dx = q[0] - ar->cx, dy = q[1] - ar->cy; if (dx * dx + dy * dy > ar->sr * ar->sr || q[2] < ar->z0 || q[2] > ar->z1) continue;
        cand[nc++] = i; }
    if (!nc) return 0;
    int few = nc <= POI_FEW, mine[POI_FEW];   /* [poifew] */
    if (few && (team == 1 || team == 2) && br_now() < 20000) { int m = poi_ends(a, cand, nc, team, mine); if (m) { nc = m; for (int i = 0; i < m; i++) cand[i] = mine[i]; } }
    for (int t = 0; t < 48; t++) {
        int i = cand[poi_rand() % (unsigned)nc]; float *q = brd_node(a, i);
        float md = 9.0e6f; int mates = 0;
        for (int j = 0, mc = brd_maxc(); j < mc; j++) { uint64_t p2; if (j == self || !brd_alive(j, &p2)) continue;
            float *e = (float *)(uintptr_t)(p2 + 0x40); if (!poi_inside(e, 2000.f)) continue;
            float d = brd_d2(e, q); if (*(uint8_t *)(uintptr_t)(p2 + 0x7bfc) == team) { if (d < 160.f * 160.f) { mates++; d = few ? 640000.f : 0.f; } else continue; }
            if (d < md) md = d; }
        if (few && mates) { float s = 640000.f - 150000.f * mates; if (s < 90000.f) s = 90000.f; if (s < md) md = s; }   /* the spot with fewer team mates first */
        md += (float)(poi_rand() % 1000) * 400.f;   /* some randomness among the good ones */
        if (md > best) { best = md; bi = i; }
    }
    if (bi < 0) return 0;
    float *q = brd_node(a, bi); out[0] = q[0]; out[1] = q[1]; out[2] = q[2] + 8.f; return 1;
}
/* [poifew] A bot in an area with so few nodes stays where the game's own roaming leaves it: on Vacant a whole team stood at the foot of the way
 * up at 37895 -28079 or went round and round on the floor above, and nobody met (2026-12-23, six matches). So every 12 to 16 s a bot with
 * no enemy within 800 units gets a node at least 1100 away as its goal: the other side. The modes with an objective are not offered there. */
static int poi_cross(int self, unsigned team, const float *pos, float *out) {
    int n; uint64_t a = brd_nodes(&n); if (!a || n <= 0) return 0;
    const PoiArea *ar = poi_cur;
    int cand[POI_FEW], nc = 0, far_ = 0;
    for (int i = 0; i < n; i++) { float *q = brd_node(a, i);
        float dx = q[0] - ar->cx, dy = q[1] - ar->cy; if (dx * dx + dy * dy > ar->sr * ar->sr || q[2] < ar->z0 || q[2] > ar->z1) continue;
        if (nc == POI_FEW) return 0;   /* enough nodes: the game's own roaming is fine */
        cand[nc++] = i; }
    for (int j = 0, mc = brd_maxc(); j < mc; j++) { uint64_t p2; if (j == self || !brd_alive(j, &p2)) continue;
        float *e = (float *)(uintptr_t)(p2 + 0x40); unsigned t = *(uint8_t *)(uintptr_t)(p2 + 0x7bfc); if (t && t == team) continue;
        if (brd_d2(e, pos) < 800.f * 800.f && e[2] - pos[2] < 150.f && pos[2] - e[2] < 150.f) return 0; }   /* it has a fight to pick */
    for (int i = 0; i < nc; i++) if (brd_d2(brd_node(a, cand[i]), pos) > 1100.f * 1100.f) cand[far_++] = cand[i];
    if (!far_) return 0;
    float *q = brd_node(a, cand[poi_rand() % (unsigned)far_]); out[0] = q[0]; out[1] = q[1]; out[2] = q[2] + 8.f; return 1;
}
static void poi_client(Ctx *c, uint64_t ent) {
    int id = *(int16_t *)(uintptr_t)ent; if (id < 0 || id >= BR_MAXC) return;
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return;
    int alive = BR_RD32(ent + 0x1d0) > 0 && BR_RD32(ps + 0x10) == 0, now = br_now();
    float *pos = (float *)(uintptr_t)(ps + 0x40); unsigned team = *(uint8_t *)(uintptr_t)(ps + 0x7bfc);
    int why = 0;
    if (!alive) { poi_st[id].alive = 0; return; }
    if (!poi_st[id].alive) { poi_st[id].alive = 1; poi_st[id].out_t = 0; poi_st[id].far_t = now + 2000 + (int)(poi_rand() % 4000); why = 1; }   /* (re)spawned */
    else if (!poi_inside(pos, 0.f)) { if (!poi_st[id].out_t) poi_st[id].out_t = now; else if (now - poi_st[id].out_t > 3000) why = 2; }
    else poi_st[id].out_t = 0;
    float band = 0.25f * ((poi_cur->x1 - poi_cur->x0) < (poi_cur->y1 - poi_cur->y0) ? (poi_cur->x1 - poi_cur->x0) : (poi_cur->y1 - poi_cur->y0)) * 0.5f;
    if (band > 1200.f) band = 1200.f;
    if (!why && poi_inside(pos, 0.f) && !poi_inside(pos, -band) && now - poi_st[id].goal_t > 6000) {   /* a bot near the edge (inside): a goal back inside */
        uint64_t bs = brd_bot(id);
        if (bs) { float g[3]; poi_st[id].goal_t = now;
            if (poi_pick(id, team, g)) { int ok = brd_goal(id, g, 256.f, 4, 1);   /* 1: when the game's own goal refuses it, clear that and set it again */
                static int ng; if (ng++ < 30) { fprintf(stderr, "[poi] bot %d near the edge (%.0f %.0f): goal %.0f %.0f (%d)\n", id, pos[0], pos[1], g[0], g[1], ok); fflush(stderr); } } }
    }
    if (!why && now > poi_st[id].far_t) { poi_st[id].far_t = now + 12000 + (int)(poi_rand() % 4000);   /* [poifew] */
        float g[3]; if (brd_bot(id) && poi_cross(id, team, pos, g)) { int ok = brd_goal(id, g, 256.f, 4, 1);
            static int nx; if (nx++ < 60) { fprintf(stderr, "[poi] bot %d (%.0f %.0f) crosses to %.0f %.0f (%d)\n", id, pos[0], pos[1], g[0], g[1], ok); fflush(stderr); } } }
    if (!why) return;
    float p[3]; if (!poi_pick(id, team, p)) { static int nf; if (nf++ < 5) { int n; uint64_t a = brd_nodes(&n); fprintf(stderr, "[poi] client %d: no spawn node (%d path nodes at %#llx)\n", id, n, (unsigned long long)a); fflush(stderr); } return; }
    br_teleport(c, ent, p, (float *)(uintptr_t)(ps + 0x2cc));
    for (int j = 0; j < 3; j++) *(float *)(uintptr_t)(ps + 0x4c + 4 * j) = 0;
    poi_st[id].out_t = 0; poi_st[id].spawn_t = now;
    static int nl; if (nl++ < 80) { fprintf(stderr, "[poi] client %d (team %u) %s at %.0f %.0f %.0f\n", id, team, why == 1 ? "spawns" : "left the area: back", p[0], p[1], p[2]); fflush(stderr); }
}
/* [moremodes] DMZ exfil zones (main.c dmz_exfil sets them when it patches the exfil script): where the host is from the
 * nearest one, for the HUD line of wzmGraphics.lua (G.exfilTick), as exfil={d=..,h=..,t=..} in the graphics tick's cfg
 * table: d = distance in units, h = compass heading to it (0 = north, clockwise), t = whole seconds the host has stood
 * inside (the script extracts at 10). Written on the server thread, read on the main thread; stale after 2 s. */
int rt_dmz_exfil_n, rt_dmz_exfil_gen; float rt_dmz_exfil_pts[8][3];
static volatile float dx_d = -1, dx_h; static volatile int dx_t, dx_at;
static void dmz_stash(Ctx *c, uint64_t ent, int alive_ms, int inside_s);
/* [moremodes] DMZ dead drops (MWII DMZ: a drop box sends items to the stash during the raid): standing 5 s within 150
 * units of one sends every gun but the first one carried to the stash (dmz_dead_drop); leave and come back for the next.
 * Rebirth: three path-node spots away from the squad spawns (grunts may guard them). dd_d / dd_t: distance to the nearest one and whole seconds inside, for the
 * HUD (cfg exfil={...,dd=,ddt=,ddn=}; ddn = guns sent by the last drop) */
static const float dmz_drop_pts[][3] = { { -4716, 2292, 458 }, { 1997, 9369, 574 }, { -526, -9811, 477 } };
static volatile float dd_d = -1; static volatile int dd_t = -1, dd_n = -1;
static void dmz_dead_drop(Ctx *c, uint64_t ps);
static void dmz_guest_drop(Ctx *c, uint64_t ps, int in_ms); static int dmz_home_save(Ctx *c, uint64_t ps, uint64_t map); static uint64_t dmz_cl_map(void); static void dmz_human_run(Ctx *c, uint64_t ent, int id);   /* dmz_guest.inc */
static volatile int dmz_guest_saved, dmz_rz_on; static int dmz_left(void); static void dmz_rz_end(const char *why);
static void dop_client(uint64_t ent, int id); static void dop_hit(Ctx *c); static int dop_lost(void); static void dop_raid_start(void); static void dop_back(void); static long dop_home(long cash, int nv);   /* [dmzop] dmz_operators.inc */
static void dop_cmd(const char *v); static void dop_cfg(char *cfg, size_t cap); static int dop_vest(int v);
/* the own player (host: ent, from the server; guest: ent 0, from the client's copy, dmz_guest.inc): distance to the nearest exfil and dead drop, stash */
static void dmz_exfil_core(Ctx *c, uint64_t ent, uint64_t ps, int living, int up, int now) {
    const float *p = (const float *)(uintptr_t)(ps + 0x40); float bd = 1e30f; int bi = 0;
    for (int i = 0; i < rt_dmz_exfil_n && i < 8; i++) { float x = rt_dmz_exfil_pts[i][0] - p[0], y = rt_dmz_exfil_pts[i][1] - p[1], z = rt_dmz_exfil_pts[i][2] - p[2];
        float d = x * x + y * y + z * z; if (d < bd) { bd = d; bi = i; } }
    static int in_since = -1, alive_since = -1, gen = -1; if (gen != rt_dmz_exfil_gen) { gen = rt_dmz_exfil_gen; in_since = alive_since = -1; }
    float d = sqrtf(bd), ex = rt_dmz_exfil_pts[bi][0] - p[0], ey = rt_dmz_exfil_pts[bi][1] - p[1];
    /* inside, as for the extraction (dmz_guest.inc dmz_in_zone): 300 units on the flat, not more than 150 below the point. With
     * the distance in space here a player on a roof above a zone was extracted, but got "SQUAD ELIMINATED" and lost everything */
    if (ex * ex + ey * ey < 300.f * 300.f && p[2] > rt_dmz_exfil_pts[bi][2] - 150.f && living) { if (in_since < 0 || now < in_since) in_since = now; } else in_since = -1;
    float h = 90.f - atan2f(rt_dmz_exfil_pts[bi][1] - p[1], rt_dmz_exfil_pts[bi][0] - p[0]) * 57.29578f;
    while (h < 0) h += 360.f; while (h >= 360.f) h -= 360.f;
    dx_d = d; dx_h = h; dx_t = in_since < 0 ? -1 : (now - in_since) / 1000; dx_at = (int)lab_now_ms();
    static int hg; if (ent && hg != dmz_hold_end_gen) { hg = dmz_hold_end_gen; if (dmz_hold_end_gen == rt_dmz_hold_gen) alive_since = -1; }   /* [dmzhold] the raid starts now: the mode hands its spawn guns out again, the 9 s in which they are taken begin again (dmz_stash) */
    if (up) { if (alive_since < 0 || now < alive_since) alive_since = now; } else alive_since = -1;
    if (ent) dmz_stash(c, ent, alive_since < 0 ? -1 : now - alive_since, dx_t);
    else if (!dmz_guest_saved && dx_t >= 9) dmz_guest_saved = dmz_home_save(c, ps, dmz_cl_map());
    if (rt_dmz_exfil_n == 3 && !dg_vd) {   /* Rebirth (the drop spots are Rebirth's) */
        float db = 1e30f; for (int i = 0; i < 3; i++) { float x = dmz_drop_pts[i][0] - p[0], y = dmz_drop_pts[i][1] - p[1], z = dmz_drop_pts[i][2] - p[2];
            float d2 = x * x + y * y + z * z; if (d2 < db) db = d2; }
        static int dd_since = -1, dd_done, dd_gen = -1; float dd = sqrtf(db);
        if (dd_gen != rt_dmz_exfil_gen) { dd_gen = rt_dmz_exfil_gen; dd_since = -1; dd_done = 0; dd_n = -1; }
        if (dd < 150.f && up) { if (dd_since < 0 || now < dd_since) { dd_since = now; dd_done = 0; } } else { dd_since = -1; dd_done = 0; }
        dd_d = dd; dd_t = dd_since < 0 ? -1 : (now - dd_since) / 1000;
        if (!ent) dmz_guest_drop(c, ps, dd_since < 0 ? -1 : now - dd_since);
        else if (dd_since >= 0 && !dd_done && now - dd_since >= 5000) { dd_done = 1; dmz_dead_drop(c, ps); }
    }
}
static void dmz_exfil_track(Ctx *c, uint64_t ent) {
    extern int rt_in_frontend(void); if (rt_in_frontend()) return;   /* the menus run a server too: after a match it counted as a raid for ever, so the stash took no orders (Luka 2026-12-19) */
    int id = *(int16_t *)(uintptr_t)ent; if (!rt_dmz_exfil_n || id < 0) return;
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return;
    dop_client(ent, id);   /* [dmzop] kills for the raid XP */
    if (!id && dmz_rz_on) { static int down; int now = br_now(); if (BR_RD32(ent + 0x1d0) > 0) down = 0; else if (!down) down = now; else if (now - down > 1500) { down = 0; dmz_rz_end("dead"); } }   /* [raidcrash] */
    dmz_human_run(c, ent, id); if (id || BR_RD32(ps + 0x2c0) != 0) return;   /* dead and watching a friend: their state is not ours */
    int hp = BR_RD32(ent + 0x1d0); dmz_exfil_core(c, ent, ps, hp > 0, hp > 0 && BR_RD32(ps + 0x10) == 0, br_now());
}
static void dmz_exfil_cfg(char *cfg, size_t cap) {
    size_t l = strlen(cfg); int left = rt_dmz_exfil_n ? dmz_left() : 0;   /* [dmzguest] for the host's result page */
    if (left && l && cfg[l - 1] == '}') { snprintf(cfg + l - 1, cap - (l - 1), "%sdmz_left=%d}", (l > 2 && cfg[l - 2] != '{' && cfg[l - 2] != ',') ? "," : "", left); l = strlen(cfg); }
    if (!l || cfg[l - 1] != '}' || !rt_dmz_exfil_n || dx_d < 0 || (int)lab_now_ms() - dx_at > 2000) return;
    snprintf(cfg + l - 1, cap - (l - 1), "%sexfil={d=%.0f,h=%.0f,t=%d,dd=%.0f,ddt=%d,ddn=%d}}", (l > 2 && cfg[l - 2] != '{' && cfg[l - 2] != ',') ? "," : "", dx_d, dx_h, dx_t, dd_d, dd_t, dd_n);
}
/* [vehmap] (2026-12-18, Luka: "all cars are marked on the map") The game shows every vehicle to every player on the minimap
 * (entity flag 0x80 at +0x60 clear = shown; the scripts' per-player filter is off in Battle Royale). Set the flag on every
 * vehicle (entity type 14) twice a second: they also spawn during the match. Android: br_director.c vm_sweep. */
static void vm_sweep(void) {
    static volatile int64_t last; int64_t t = (int64_t)lab_now_ms(), l = last;
    if (t - l < 500 || !__sync_bool_compare_and_swap(&last, l, t)) return;   /* the per-client hook runs on several threads */
    int n = 0;
    for (int i = 0; i < 2048; i++) { uint64_t e = brd_ent(i); if (!e) return;
        if (BR_RDU16(e + 8) == 14 && BR_RD64(e + 0x178) && !(BR_RD32(e + 0x60) & 0x80)) { __sync_fetch_and_or((volatile int32_t *)(uintptr_t)(e + 0x60), 0x80); n++; } }
    static int nlog; if (n && nlog++ < 20) { fprintf(stderr, "[vehmap] %d vehicles taken off the map\n", n); fflush(stderr); }
}
/* [debug] helpers for test matches (client_dump, tp_file, bot_front): called per client in BR / Rumble matches and, when one of
 * them is set, in normal multiplayer too */
static void br_debug(Ctx *c, uint64_t ent) {
    int id = *(int16_t *)(uintptr_t)ent;
    if (id == 0) {   /* [debug] client_dump=1: every 10 s, pm / health / position / speed of clients 0..9 (Rumble bot diagnosis) */
        static int on = -1, last; if (on < 0) { extern const char *rt_setting(const char *, const char *, const char *); const char *v = rt_setting("debug", "client_dump", "0"); on = v && atoi(v) == 1; }
        int nw = br_now();
        { static int dd = -1, done; if (dd < 0) { const char *e = getenv("WZM_DVAR_DUMP"); dd = e && atoi(e) == 1; }
          if (nw < 20000) done = 0; else if (dd && !done && nw > 40000) { done = 1; extern void rt_dvar_dump(void); rt_dvar_dump(); } }
        if (on && (nw - last > 10000 || nw < last)) { last = nw; char line[1200]; int o = snprintf(line, sizeof line, "[clients] t %d:", nw);
            for (int j = 0; j < 10 && o < (int)sizeof line - 120; j++) { uint64_t e = brd_ent(j); if (!e) continue; uint64_t p = BR_RD64(e + 0x168); if (!p) continue;
                float *q = (float *)(uintptr_t)(p + 0x40), *v = (float *)(uintptr_t)(p + 0x4c);
                o += snprintf(line + o, sizeof line - o, " %d:pm%d hp%d t%u %.0f,%.0f,%.0f v%.0f%s", j, BR_RD32(p + 0x10), BR_RD32(e + 0x1d0), *(uint8_t *)(uintptr_t)(p + 0x7bfc),
                              q[0], q[1], q[2], __builtin_sqrtf(v[0] * v[0] + v[1] * v[1]), brd_is_bot(j) ? "b" : ""); }
            fprintf(stderr, "%s\n", line); fflush(stderr); }
    }
    if (id == 0) {   /* [debug] [game] tp_file=1: wzm_tp.txt "x y z [pitch yaw [health [client]]]" next to wzm.exe teleports the host, or that client (map surveys; with health 1 a fall ends the raid) */
        static int on = -1, last; if (on < 0) { extern const char *rt_setting(const char *, const char *, const char *); const char *v = rt_setting("debug", "tp_file", "0"); on = v && atoi(v) == 1; }
        int nw = br_now();
        if (on && (nw - last > 300 || nw < last)) { last = nw;
            FILE *f = fopen("wzm_tp.txt", "rb");
            if (f) { float v[7] = { 0, 0, 0, 0, 0, 0, 0 }; int k = fscanf(f, "%f %f %f %f %f %f %f", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]); fclose(f); remove("wzm_tp.txt");
                if (k >= 7 && v[6] >= 1 && v[6] < 8 && brd_ent((int)v[6])) ent = brd_ent((int)v[6]);
                uint64_t ps0 = BR_RD64(ent + 0x168);
                if (k >= 3 && ps0) { float ang[3] = { v[3], v[4], 0 }; if (k < 5) { ang[0] = *(float *)(uintptr_t)(ps0 + 0x2cc); ang[1] = *(float *)(uintptr_t)(ps0 + 0x2d0); }
                    br_teleport(c, ent, v, ang); for (int j = 0; j < 3; j++) *(float *)(uintptr_t)(ps0 + 0x4c + 4 * j) = 0; if (k >= 6 && v[5] >= 1) *(volatile int32_t *)(uintptr_t)(ent + 0x1d0) = (int)v[5];
                    fprintf(stderr, "[tp] client %d to %.0f %.0f %.0f (pitch %.0f yaw %.0f)\n", *(int16_t *)(uintptr_t)ent, v[0], v[1], v[2], ang[0], ang[1]); fflush(stderr); } } }
    }
    if (id == 0) {   /* [debug] bot_front=1 (effects that need kills: Havoc): 2 = only from 150 s on (the host has died and come back with its loadout), 3 = bots keep their own health. From 50 s on the host keeps 3000 health, from 85 s on the nearest living enemy bot
                      * is held 120 units in front of it with 1 health until it dies; the next one comes 1.5 s later */
        static int on = -1, last, cur = -1, kills; if (on < 0) { extern const char *rt_setting(const char *, const char *, const char *); const char *v = rt_setting("debug", "bot_front", "0"); on = v ? atoi(v) : 0; }
        int nw = br_now(); uint64_t hp = on > 0 && nw > (on == 2 ? 150000 : 50000) ? BR_RD64(ent + 0x168) : 0;
        if (nw < last) { last = nw; cur = -1; kills = 0; }
        if (hp && BR_RD32(hp + 0x10) == 0 && BR_RD32(ent + 0x1d0) > 0) {
            *(volatile int32_t *)(uintptr_t)(ent + 0x1d0) = 3000;
            float *q = (float *)(uintptr_t)(hp + 0x40);
            if (cur > 0) { uint64_t e = brd_ent(cur), b = e ? BR_RD64(e + 0x168) : 0;
                if (!b || BR_RD32(b + 0x10) != 0 || BR_RD32(e + 0x1d0) <= 0) { fprintf(stderr, "[botfront] t %d bot %d down (%d)\n", nw, cur, ++kills); fflush(stderr); cur = -1; last = nw; } }
            if (cur < 0 && nw > (on == 2 ? 152000 : 85000) && nw - last > 1500) { float bd = 1e18f;
                for (int j = 1; j < 64; j++) { if (!brd_is_bot(j)) continue; uint64_t e = brd_ent(j); if (!e) continue; uint64_t b = BR_RD64(e + 0x168);
                    if (!b || BR_RD32(b + 0x10) != 0 || BR_RD32(e + 0x1d0) <= 0 || *(uint8_t *)(uintptr_t)(b + 0x7bfc) == *(uint8_t *)(uintptr_t)(hp + 0x7bfc)) continue;
                    float *r = (float *)(uintptr_t)(b + 0x40), d = (r[0] - q[0]) * (r[0] - q[0]) + (r[1] - q[1]) * (r[1] - q[1]); if (d < bd) { bd = d; cur = j; } }
                if (cur < 0) last = nw; }
            static int lastp; if (nw < lastp) lastp = 0;
            if (cur > 0 && nw - lastp >= 200) { lastp = nw; uint64_t e = brd_ent(cur);
                float yaw = *(float *)(uintptr_t)(hp + 0x2d0), y = yaw * 0.01745329f, v[3] = { q[0] + 120 * __builtin_cosf(y), q[1] + 120 * __builtin_sinf(y), q[2] + 2 }, ang[3] = { 0, yaw + 180, 0 };
                br_teleport(c, e, v, ang); float *bv = (float *)(uintptr_t)(BR_RD64(e + 0x168) + 0x4c); bv[0] = bv[1] = bv[2] = 0;
                if (on != 3) *(volatile int32_t *)(uintptr_t)(e + 0x1d0) = 1; } }
    }
}
/* [dmzhold] ends the wait of main.c dmz_hold_script: the host is in (its squad is set, and it is alive or that was 3 s ago) and so is
 * every guest: the ones connected and the ones of the READY screen. A guest gets 90 s after the host, the host 10 minutes (there is no
 * raid without it). Called for every client each server frame, so the bots keep it going while the host loads.
 * WZM_DMZ_HOLD=<s> for tests: wait at least that long */
static int dmz_guests_want(void);
static void dmz_hold_tick(void) {
    extern void rt_dmz_hold_end(void);
    { static volatile int eg; static int hg; int g = rt_dmz_exfil_gen, was = eg;   /* once per raid: say so when the wait is not in */
      if (rt_dmz_exfil_n && g != was && __sync_bool_compare_and_swap(&eg, was, g)) { if (hg == rt_dmz_hold_gen) { fprintf(stderr, "[dmzhold] NO wait in this raid: who loads slowly can die on arrival\n"); fflush(stderr); } hg = rt_dmz_hold_gen; } }
    if (!rt_dmz_holding()) return;
    static volatile int lk; static int gen; static uint64_t t0, th, at[18]; uint64_t now = lab_now_ms();
    if (!__sync_bool_compare_and_swap(&lk, 0, 1)) return;
    if (!rt_dmz_holding()) { __sync_lock_release(&lk); return; }
    if (gen != rt_dmz_hold_gen) { gen = rt_dmz_hold_gen; t0 = now; th = 0; memset(at, 0, sizeof at); }
    { static int lt = -1, lh, lg; uint64_t e = brd_ent(0), ps = e ? BR_RD64(e + 0x168) : 0; int t = ps ? *(uint8_t *)(uintptr_t)(ps + 0x7bfc) : 0, h = e ? BR_RD32(e + 0x1d0) > 0 : 0;   /* what the wait sees of the host */
      if (t != lt || h != lh || gen != lg) { lt = t; lh = h; lg = gen; fprintf(stderr, "[dmzhold] host after %.1f s: squad %d, %s\n", (now - t0) / 1000., t, h ? "alive" : "not alive"); fflush(stderr); } }
    int in = 0, load = 0, want = dmz_guests_want(), mc = brd_maxc();
    for (int h = 0; h < 18 && h < mc; h++) {
        if (brd_is_bot(h)) continue;
        uint64_t e = brd_ent(h), ps = e ? BR_RD64(e + 0x168) : 0; if (!ps) continue;
        int tm = *(uint8_t *)(uintptr_t)(ps + 0x7bfc); if (!tm) { at[h] = 0; continue; }   /* an empty place */
        if (tm <= 200 && !at[h]) at[h] = now;
        if (tm > 200 || (BR_RD32(e + 0x1d0) <= 0 && now - at[h] < 3000)) { load++; continue; }   /* 201: connected, still loading */
        if (h) in++; else if (!th) th = now;
    }
    static int tmin = -1; if (tmin < 0) { const char *e = getenv("WZM_DMZ_HOLD"); tmin = e ? atoi(e) : 0; if (tmin < 0) tmin = 0; }
    int all = th && !load && in >= want, late = th ? now - th > 90000 : now - t0 > 600000;
    if ((all || late) && now - t0 >= (uint64_t)tmin * 1000) {
        dmz_hold_end_ms = now; dmz_hold_end_gen = rt_dmz_hold_gen; __sync_synchronize(); rt_dmz_hold_end();
        fprintf(stderr, "[dmzhold] raid starts after %.1f s (host in after %.1f s, %d of %d guests in, %d still loading%s)\n", (now - t0) / 1000., th ? (th - t0) / 1000. : -1., in, want, load, all ? "" : ", time is up"); fflush(stderr);
    }
    __sync_lock_release(&lk);
}
/* 0x40789c0 entry: the Lab's CModule on_enter, line by line */
static void br_place(Ctx *c, uint64_t ent) {
    uint32_t *cfg = br_cfg;
    int id = *(int16_t *)(uintptr_t)ent;
    if (id >= 0 && id <= 1) {   /* trace the host and the first bot: pm_type / health / position changes */
        static int lastpm[2] = { -9, -9 }, lasthp[2] = { -9, -9 }, nlog = 0;
        uint64_t ps0 = BR_RD64(ent + 0x168);
        if (ps0) {
            int pm0 = BR_RD32(ps0 + 0x10), hp0 = BR_RD32(ent + 0x1d0);
            if ((pm0 != lastpm[id] || (hp0 <= 0) != (lasthp[id] <= 0)) && nlog++ < 60) {
                fprintf(stderr, "[lab] br trace client %d: pm %d health %d at %.0f %.0f %.0f (t %d)\n", id, pm0, hp0,
                        *(float *)(uintptr_t)(ps0 + 0x40), *(float *)(uintptr_t)(ps0 + 0x44), *(float *)(uintptr_t)(ps0 + 0x48), br_now());
                fflush(stderr);
            }
            lastpm[id] = pm0; lasthp[id] = hp0;
        }
    }
    dmz_hold_tick();   /* [dmzhold] */
    dmz_exfil_track(c, ent);   /* [moremodes] */
    br_debug(c, ent);
    vm_sweep();   /* [vehmap] */
    if (poi_cur) poi_client(c, ent);   /* [poispawn] (multiplayer only: set by the MP start lines; br_cfg[0] is on for any Verdansk match) */
    if (brd_on()) { brd_client(c, ent); return; }   /* the BR bot director replaces the Lab grid below */
    if (id < (br_host_too ? 0 : 1) || id > 63) return;
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return;
    uint32_t *row = cfg + 16 + id * 8; int pm = BR_RD32(ps + 0x10);
    if (pm == 1) { if (!row[0]) row[0] = 1; return; }
    if (pm != 0 || BR_RD32(ent + 0x1d0) <= 0) return;
    int now = br_now(); float *saved = (float *)(row + 3);
    float floor_z = cfg[2] ? -2000.f : 0.f;
    if (row[0] == 2) {
        float z = *(float *)(uintptr_t)(ps + 0x48), vz = *(float *)(uintptr_t)(ps + 0x54);
        float dx = *(float *)(uintptr_t)(ps + 0x40) - saved[0], dy = *(float *)(uintptr_t)(ps + 0x44) - saved[1];
        if (z < floor_z || dx * dx + dy * dy > 250000.f) { row[0] = 4; return; }
        if (*(uint8_t *)(uintptr_t)(ps + 0x8824) || (now - (int)row[6] > 500 && z < saved[2] - 10 && vz > -1 && vz < 1)) { row[0] = 3; saved[2] = z; return; }
        if (now - (int)row[6] > 25000) { row[0] = 4; return; }
        float p[3] = { saved[0], saved[1], z - 1 };
        br_teleport(c, ent, p, (float *)(uintptr_t)(ps + 0x2cc));
        *(float *)(uintptr_t)(ps + 0x4c) = 0; *(float *)(uintptr_t)(ps + 0x50) = 0; *(float *)(uintptr_t)(ps + 0x54) = vz;
        return;
    }
    if (row[0] != 1) return;
    unsigned team = *(uint8_t *)(uintptr_t)(ps + 0x7bfc); if (team < 1 || team > cfg[1]) return;
    unsigned slot = cfg[600 + team]++;
    unsigned spots = cfg[1] < 16 ? cfg[1] : 16;   /* 16 spots; more squads than that share a spot, shifted */
    unsigned grp = (team - 1) % spots, layer = (team - 1) / spots;
    int index = spots > 1 ? (int)((grp * 15 + (spots - 1) / 2) / (spots - 1)) : 0;
    float off = (float)layer * 400.f;
    float p[3] = { (float)((index % 2) * 3000 - 1500 + (int)(slot % 2) * 90) + off, (float)((index / 2) * 3000 - 9000 + (int)(slot / 2) * 90), 2200.f };
    if (index == 15) { p[0] = -4500.f + (float)((slot % 2) * 90) + off; p[1] = (float)((slot / 2) * 90); }
    if (cfg[2]) { p[0] = (float)((index % 4) * 10000 - 15000 + (int)(slot % 2) * 90) + off; p[1] = (float)((index / 4) * 10000 - 15000 + (int)(slot / 2) * 90); p[2] = 4000.f; }
    if (!cfg[2] && (p[0] < -5000 || p[0] > 5000 || p[1] < -12000 || p[1] > 15000)) { row[0] = 4; return; }
    float ang[3] = { 0, 0, 0 }; row[0] = 2; row[1] = team; row[2] = slot; row[6] = (uint32_t)now;
    for (int j = 0; j < 3; j++) saved[j] = p[j];
    br_teleport(c, ent, p, ang);
    for (int j = 0; j < 3; j++) *(float *)(uintptr_t)(ps + 0x4c + 4 * j) = 0;
    static int n = 0; if (n++ < 64) { fprintf(stderr, "[lab] br drop: client %d squad %u slot %u at %.0f %.0f %.0f\n", id, team, slot, p[0], p[1], p[2]); fflush(stderr); }
}
/* starter guns (installBattleRoyaleBotWeapons) */
static int br_weapon_class(Ctx *c, uint64_t w) { return (int)lab_call(c, 0x46c5720, w, 0, 0, 0); }
static int br_firearm(Ctx *c, uint64_t w) {
    uint16_t id = BR_RDU16(w); uint32_t lim = *(volatile uint32_t *)(uintptr_t)IMG(0xe0aabd0);
    if (!id || id > lim) return 0;
    int k = br_weapon_class(c, w); return k >= 1 && k <= 6;
}
static uint64_t br_inv(uint64_t entries, unsigned h) { return entries + (uint64_t)h * 96 + 2; }
static void br_load_guns(Ctx *c) {
    static const char *refs[] = { "iw9_pi_golf18_mp", "iw9_pi_swhiskey_mp", "iw9_pi_papa220_mp", "iw9_pi_decho_mp",
                                  "iw9_ar_mike4_mp", "iw9_ar_golf3_mp", "iw9_sm_beta_mp", "iw9_sm_mpapa5_mp", "iw9_sm_alpha57_mp" };
    if (br_guns_done) return;
    uint64_t resolver = BR_RD64(IMG(0x566a038)); if (!resolver) return;
    static uint8_t w[0x60]; static const char pistol[] = "iw9_pi_golf17_mp";
    if (lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)pistol, (uint64_t)(uintptr_t)w, resolver, 0) & 0xffffffffu) br_pistol = *(uint16_t *)w;
    for (unsigned i = 0; i < sizeof refs / sizeof *refs && br_nguns < 16; i++) {
        memset(w, 0, sizeof w);
        if (!(lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)refs[i], (uint64_t)(uintptr_t)w, resolver, 0) & 0xffffffffu)) continue;
        if (!br_firearm(c, (uint64_t)(uintptr_t)w)) continue;
        wpn_std_parts(w); br_guns[br_nguns].id = *(uint16_t *)w; memcpy(br_guns[br_nguns].desc, w, 0x5e); br_guns[br_nguns].ref = refs[i]; br_nguns++;
    }
    br_guns_done = 1;
    fprintf(stderr, "[lab] br bot guns: %d of %d resolved\n", br_nguns, (int)(sizeof refs / sizeof *refs)); fflush(stderr);
}
#include "bot_rarity.inc"   /* [botrarity] rarer blueprints and skins for harder bots (MP + BR) */
static volatile int ftue_live;
#include "bo6_loot.inc"   /* [bo6loot] BO6 guns from chests, on bots and DMZ grunts */
static void br_arm(Ctx *c, int id) {
    if (id < 1 || id >= BR_MAXC || br_settled[id]) return;
    int now = br_now();
    if (now < br_last_clock) br_clear();
    br_last_clock = now;
    uint64_t all = BR_RD64(BR_RD64(IMG(0x56579d0))); if (!all) return;
    uint64_t ent = all + (uint64_t)id * 0x6d8, ps = BR_RD64(ent + 0x168);
    uint64_t clients = BR_RD64(IMG(0x5657e70)), client = clients ? BR_RD64(clients + (uint64_t)id * 8) : 0;
    uint32_t placement = br_cfg[16 + id * 8];
    if (placement != 3 || !ps || !client || *(uint8_t *)(uintptr_t)(client + 8) < 6 || BR_RD32(ent + 0x1d0) <= 0 ||
        BR_RD32(ps + 0x10) != 0 || *(uint8_t *)(uintptr_t)(ps + 0x8824)) { br_grounded[id] = -1; return; }
    if (br_grounded[id] < 0) br_grounded[id] = now;
    if (now - br_grounded[id] < 15000) return;
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0); if (!map) return;
    uint64_t entries = BR_RD64(map + 8); if (!entries) return;
    br_load_guns(c); if (!br_nguns) return;
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
    for (int i = 0; i < 15; i++) {   /* already has a gun (not the starter pistol)? */
        uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
        uint64_t owned = br_inv(entries, h);
        if (BR_RDU16(owned) != br_pistol && br_firearm(c, owned)) { br_settled[id] = 1; return; }
    }
    static uint8_t w[0x60];
    int pick = rand() % br_nguns; memset(w, 0, sizeof w); memcpy(w, br_guns[pick].desc, 0x5e);
    br_settled[id] = 1;
    uint64_t wp = (uint64_t)(uintptr_t)w;
    const char *bpn = NULL; int bpq = -1;   /* [botrarity] maybe a blueprint of the same gun */
    if (!rt_dmz_exfil_n && brr_pick(c, br_guns[pick].id, brr_level(id), w, &bpn, &bpq)) {   /* DMZ grunts: basic weapons only */
        if (!(lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) || (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) < 0) {
            fprintf(stderr, "[bots] br bot %d: blueprint %s rejected, plain starter\n", id, bpn); fflush(stderr);
            memset(w, 0, sizeof w); memcpy(w, br_guns[pick].desc, 0x5e); bpn = NULL;
        } else goto granted;
    }
    if (!(lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) || (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) < 0) {
        fprintf(stderr, "[lab] br bot %d: starter %s rejected\n", id, br_guns[pick].ref); fflush(stderr); return;
    }
granted:
    if (bpn) { static int nb; if (nb++ < 64) { fprintf(stderr, "[bots] br bot %d (level %d): starter blueprint %s (rarity %d)\n", id, brr_level(id), bpn, bpq); fflush(stderr); } }
    lab_call(c, 0x40ab14c, ps, wp, 0, 0);
    uint64_t handler = lab_call(c, 0x3ee98fc, 0, 0, 0, 0);
    lab_call(c, 0x45a4bfc, map, ps, wp, handler);
    static int n = 0; if (n++ < 64) { fprintf(stderr, "[lab] br bot %d: starter %s\n", id, br_guns[pick].ref); fflush(stderr); }
}
/* director: one better weapon some time after landing (offline the bots cannot loot); MW3 / MWII primaries, unresolved
 * names are skipped. Same grant path as the starter gun. */
static struct { uint8_t desc[0x5e]; const char *ref; } br_up[32]; static int br_nup, br_up_done;
static void br_upgrade(Ctx *c, int id) {
    if (rt_dmz_grunt_role(id)) return;   /* [moremodes] DMZ grunts keep the gun of their role */
    if (!brd_on() || id < 1 || id >= BR_MAXC || !br_settled[id] || brb[id].upgraded || !brb[id].deployed) return;
    int now = br_now(); if (now - brb[id].deploy_t < (brd_elite() ? 20000 + (id % 12) * 2500 : 60000 + (id % 12) * 4000)) return;
    uint64_t ent = brd_ent(id), ps; if (!ent || !brd_alive(id, &ps) || *(uint8_t *)(uintptr_t)(ps + 0x8824)) return;
    if (brd_staging((float *)(uintptr_t)(ps + 0x40))) return;
    brb[id].upgraded = 1;
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0); if (!map) return;
    if (!br_up_done) {
        static const char *refs[] = { "jup_jp01_ar_golf36_mp", "jup_jp02_ar_bromeo805_mp", "jup_jp19_ar_acharlie_mp", "jup_jp34_ar_balpha27_mp",
            "jup_jp44_ar_stango44_mp", "jup_jp02_sm_scharlie3_mp", "jup_jp04_sm_umike45_mp", "jup_jp07_sm_uzulup_mp", "jup_jp41_sm_kpappa50_mp",
            "jup_cp01_sm_pcharlie9_mp", "jup_jp01_lm_mgolf36_mp", "jup_jp03_br_aromeo200_mp", "jup_jp19_br_acharlie450_mp", "jup_cp08_br_xmike5_mp",
            "jup_jp19_dm_acharlied_mp", "jup_jp37_dm_kappa98_mp", "jup_jp13_sn_svictor_mp", "jup_jp17_sn_hsierra_mp", "jup_jp16_sh_recho870_mp",
            "iw9_ar_mike4_mp", "iw9_ar_golf3_mp", "iw9_sm_mpapa5_mp", "iw9_sm_alpha57_mp", "iw9_sm_beta_mp" };
        uint64_t resolver = BR_RD64(IMG(0x566a038)); if (!resolver) { brb[id].upgraded = 0; return; }
        static uint8_t w[0x60];
        for (unsigned i = 0; i < sizeof refs / sizeof *refs && br_nup < 32; i++) {
            memset(w, 0, sizeof w);
            if (!(lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)refs[i], (uint64_t)(uintptr_t)w, resolver, 0) & 0xffffffffu)) continue;
            if (!br_firearm(c, (uint64_t)(uintptr_t)w)) continue;
            wpn_std_parts(w); memcpy(br_up[br_nup].desc, w, 0x5e); br_up[br_nup].ref = refs[i]; br_nup++;
        }
        br_up_done = 1;
        fprintf(stderr, "[lab] br bot upgrade guns: %d of %d resolved\n", br_nup, (int)(sizeof refs / sizeof *refs)); fflush(stderr);
    }
    if (!br_nup) return;
    static uint8_t w[0x60]; int pick = rand() % br_nup; uint64_t wp = (uint64_t)(uintptr_t)w;
    if (bl_roll(BL_BOT)) { const char *bo6 = bl_pick(c, (1u << BL_KINDS) - 1 - (1u << BL_PI), w);   /* [bo6loot] */
        if (bo6 && (lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) && (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) >= 0) {
            lab_call(c, 0x40ab14c, ps, wp, 0, 0); lab_call(c, 0x45a4bfc, map, ps, wp, lab_call(c, 0x3ee98fc, 0, 0, 0, 0));
            static int n6; if (n6++ < 64) { fprintf(stderr, "[bo6loot] br bot %d: upgrade %s\n", id, bo6); fflush(stderr); } return; }
        if (bo6) { static int r6; if (r6++ < 20) { fprintf(stderr, "[bo6loot] br bot %d: %s rejected\n", id, bo6); fflush(stderr); } } }
    memset(w, 0, sizeof w); memcpy(w, br_up[pick].desc, 0x5e);
    const char *bpn = NULL; int bpq = -1;   /* [botrarity] maybe a blueprint of the same gun */
    if (brr_pick(c, *(uint16_t *)br_up[pick].desc, brr_level(id), w, &bpn, &bpq)) {
        if (!(lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) || (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) < 0) {
            fprintf(stderr, "[bots] br bot %d: blueprint %s rejected, plain upgrade\n", id, bpn); fflush(stderr);
            memset(w, 0, sizeof w); memcpy(w, br_up[pick].desc, 0x5e); bpn = NULL;
        } else goto granted;
    }
    if (!(lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) || (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) < 0) {
        static int nr; if (nr++ < 20) { fprintf(stderr, "[lab] br bot %d: upgrade %s rejected\n", id, br_up[pick].ref); fflush(stderr); } return;
    }
granted:
    if (bpn) { static int nb; if (nb++ < 64) { fprintf(stderr, "[bots] br bot %d (level %d): upgrade blueprint %s (rarity %d)\n", id, brr_level(id), bpn, bpq); fflush(stderr); } }
    lab_call(c, 0x40ab14c, ps, wp, 0, 0);
    uint64_t handler = lab_call(c, 0x3ee98fc, 0, 0, 0, 0);
    lab_call(c, 0x45a4bfc, map, ps, wp, handler);
    static int n = 0; if (n++ < 64) { fprintf(stderr, "[lab] br bot %d: upgrade %s\n", id, br_up[pick].ref); fflush(stderr); }
}
/* [moremodes] DMZ grunt guns (bot think, the server thread): 1 s after a grunt is at its spot every firearm it has is
 * taken and it gets the guns of its role, always the basic weapon, never a blueprint (Luka, 2026-12-18). HEAVY (the
 * prison): an assault rifle or LMG. LIGHT (the other posts): an SMG. Both carry a pistol as the secondary ([dgload]). */
static struct { uint8_t desc[0x5e]; const char *ref; uint8_t heavy, pistol, bo6; } dg_gun[60]; static int dg_ngun, dg_gun_done;
static const char *dg_ammo[BR_MAXC];   /* what it drops besides its gun (main.c dmz_grunt_drops) */
const char *rt_dmz_grunt_ammo(int i) { return i >= 0 && i < BR_MAXC && dg_ammo[i] ? dg_ammo[i] : "brloot_ammo_919"; }
static int8_t dg_gpick[BR_MAXC], dg_gside[BR_MAXC]; static int dg_refill[BR_MAXC];   /* [dgammo] the guns it was given, next refill */
static void dmz_grunt_arm(Ctx *c, int id) {
    int role = rt_dmz_grunt_role(id);
    if (role && dg_armed[id] && dg_gun_done) {   /* [dgammo] (Luka 2026-12-20: "bots should have infinite ammo"): every 3 s its two guns are filled up again */
        int now = br_now(); if (now >= dg_refill[id] || now + 4000 < dg_refill[id]) { dg_refill[id] = now + 3000; uint64_t ps2;
            if (brd_alive(id, &ps2)) for (int k = 0; k < 2; k++) { int g = k ? dg_gside[id] : dg_gpick[id]; if (g < 0 || g >= dg_ngun) continue;
                static uint8_t aw[0x60]; memset(aw, 0, sizeof aw); memcpy(aw, dg_gun[g].desc, 0x5e); lab_call(c, 0x40ab14c, ps2, (uint64_t)(uintptr_t)aw, 0, 0); } }
        return; }
    if (!role || dg_armed[id] || !dg_placed[id] || br_now() < dg_at[id] + 1000) return;
    uint64_t ent = brd_ent(id), ps; if (!ent || !brd_alive(id, &ps) || *(uint8_t *)(uintptr_t)(ps + 0x8824)) return;
    dg_armed[id] = 1;
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0), entries = map ? BR_RD64(map + 8) : 0; if (!entries) return;
    if (!dg_gun_done) {
        static const struct { const char *ref; uint8_t heavy, pistol; } refs[] = {
            { "jup_jp01_lm_mgolf36_mp", 1, 0 }, { "iw9_ar_mike4_mp", 1, 0 }, { "jup_jp01_ar_golf36_mp", 1, 0 }, { "jup_jp44_ar_stango44_mp", 1, 0 },
            { "jup_jp02_ar_bromeo805_mp", 1, 0 }, { "iw9_ar_golf3_mp", 1, 0 },
            { "iw9_pi_golf18_mp", 0, 1 }, { "iw9_pi_papa220_mp", 0, 1 }, { "iw9_pi_decho_mp", 0, 1 },
            { "iw9_sm_beta_mp", 0, 0 }, { "iw9_sm_mpapa5_mp", 0, 0 }, { "iw9_sm_alpha57_mp", 0, 0 } };
        uint64_t resolver = BR_RD64(IMG(0x566a038)); if (!resolver) { dg_armed[id] = 0; return; }
        static uint8_t w[0x60];
        for (unsigned i = 0; i < sizeof refs / sizeof *refs && dg_ngun < 16; i++) {
            memset(w, 0, sizeof w);
            if (!(lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)refs[i].ref, (uint64_t)(uintptr_t)w, resolver, 0) & 0xffffffffu) || !br_firearm(c, (uint64_t)(uintptr_t)w)) continue;
            wpn_std_parts(w); memcpy(dg_gun[dg_ngun].desc, w, 0x5e); dg_gun[dg_ngun].ref = refs[i].ref; dg_gun[dg_ngun].heavy = refs[i].heavy; dg_gun[dg_ngun].pistol = refs[i].pistol; dg_ngun++;
        }
        int plain = dg_ngun; if (bl_chance(BL_GRUNT) > 0) for (int i = 0; i < BL_N && dg_ngun < 60; i++) {   /* [bo6loot] heavy: assault rifles and LMGs, light: SMGs */
            int h = strstr(bl_gun[i].ref, "_ar_") || strstr(bl_gun[i].ref, "_lm_"); if ((!h && !strstr(bl_gun[i].ref, "_sm_")) || !bl_make(c, i, w)) continue;
            memcpy(dg_gun[dg_ngun].desc, w, 0x5e); dg_gun[dg_ngun].ref = bl_gun[i].ref; dg_gun[dg_ngun].heavy = (uint8_t)h; dg_gun[dg_ngun].pistol = 0; dg_gun[dg_ngun].bo6 = 1; dg_ngun++; }
        dg_gun_done = 1; if (dg_ngun > plain) fprintf(stderr, "[bo6loot] DMZ grunts: %d BO6 guns\n", dg_ngun - plain);
        fprintf(stderr, "[moremodes] DMZ grunt guns: %d of %d resolved\n", plain, (int)(sizeof refs / sizeof *refs)); fflush(stderr);
    }
    /* [dgload] a primary (HEAVY: assault rifle / LMG, LIGHT: SMG) and a pistol as the secondary (Luka 2026-12-20: "only a primary
     * with a pistol as secondary") */
    int cand[60], nc = 0, pcand[60], npc = 0, b6[60], nb6 = 0;
    for (int i = 0; i < dg_ngun; i++) { if (dg_gun[i].pistol) pcand[npc++] = i; else if (dg_gun[i].heavy == (role == 1)) { if (dg_gun[i].bo6) b6[nb6++] = i; else cand[nc++] = i; } }
    if (!nc) for (int i = 0; i < dg_ngun; i++) if (!dg_gun[i].pistol && !dg_gun[i].bo6) cand[nc++] = i;
    if (!nc) return;
    int alt = cand[rand() % nc]; if (nb6 && bl_roll(BL_GRUNT)) cand[0] = b6[rand() % nb6], nc = 1;   /* [bo6loot] */
    int pick = cand[rand() % nc], side = npc ? pcand[rand() % npc] : -1; dg_gpick[id] = (int8_t)pick; dg_gside[id] = -1;
    /* take every firearm it has (copies first: the inventory changes while taking) */
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8))); static uint8_t old[15][0x60]; int no = 0;
    for (int i = 0; i < 15; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
        uint64_t o = br_inv(entries, h); if (!br_firearm(c, o)) continue; memset(old[no], 0, 0x60); memcpy(old[no], (void *)(uintptr_t)o, 0x5e); no++; }
    for (int i = 0; i < no; i++) lab_call(c, 0x40aafe4, ps, (uint64_t)(uintptr_t)old[i], 0, 0);
    static uint8_t w[0x60]; memset(w, 0, sizeof w); memcpy(w, dg_gun[pick].desc, 0x5e);
    uint64_t wp = (uint64_t)(uintptr_t)w;
    int got = (lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) && (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) >= 0;
    if (!got && dg_gun[pick].bo6) { pick = alt; dg_gpick[id] = (int8_t)pick; memset(w, 0, sizeof w); memcpy(w, dg_gun[pick].desc, 0x5e);
        got = (lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) && (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) >= 0; }
    if (!got) {
        fprintf(stderr, "[moremodes] DMZ grunt %d: %s rejected (%d guns taken)\n", id, dg_gun[pick].ref, no); fflush(stderr); return; }
    dg_ammo[id] = strstr(dg_gun[pick].ref, "_ar_") || strstr(dg_gun[pick].ref, "_lm_") ? "brloot_ammo_762" : "brloot_ammo_919";
    lab_call(c, 0x40ab14c, ps, wp, 0, 0);
    int sok = 0;
    if (side >= 0) { static uint8_t w2[0x60]; memset(w2, 0, sizeof w2); memcpy(w2, dg_gun[side].desc, 0x5e); uint64_t wp2 = (uint64_t)(uintptr_t)w2;   /* [dgload] the pistol, not in the hands */
        if ((lab_call6(c, 0x40ee7c0, ps, 0, wp2, 0, 0, 0) & 0xffffffffu) && (int32_t)lab_call(c, 0x45a3d08, map, ps, wp2, 0) >= 0) { lab_call(c, 0x40ab14c, ps, wp2, 0, 0); sok = 1; dg_gside[id] = (int8_t)side; } }
    lab_call(c, 0x45a4bfc, map, ps, wp, lab_call(c, 0x3ee98fc, 0, 0, 0, 0));
    static int nl; if (nl++ < 40) { fprintf(stderr, "[moremodes] DMZ grunt %d (%s): %d guns taken, given %s, pistol %s\n", id, role == 1 ? "heavy" : "light", no, dg_gun[pick].ref, sok ? dg_gun[side].ref : "(none)"); fflush(stderr); }
}
/* [moremodes] DMZ grunt armour (damage 0x40a4a90, x5 = the damage): every player in DMZ spawns with the stash's vest
 * (script dvar 8f2b4d22dcdc9934 is global), so hits on a grunt are scaled to what its role should take: HEAVY as with a
 * 3-plate vest (250 points), LIGHT as with none (100), against 100 + 50 per plate of the vest they really have. */
#define DMZ_GRUNT_DMG 25   /* [dmzdmg] per cent of the damage grunts do to players (Luka 2026-12-22: "only a quarter"): every kind of hit, with and without armour. Android: DMZ_GRUNT_DMG in wzm_android.js */
static int dmz_grunt_damage(Ctx *c) {
    if (!rt_dmz_exfil_n || !c->x[0]) return 0;
    int vid = *(int16_t *)(uintptr_t)c->x[0]; int role = rt_dmz_grunt_role(vid);
    if (!role) {
        int aid = c->x[2] ? *(int16_t *)(uintptr_t)c->x[2] : -1, d = (int32_t)c->x[5];
        if (vid >= 0 && vid < BR_MAXC && vid < brd_maxc() && d > 0) {
            static int gen = -1, nl, no, sg[BR_MAXC], so[BR_MAXC]; int hp = (int)BR_RD32(c->x[0] + 0x1d0);   /* the log: per raid, with totals per player */
            /* A hit made on a worker only goes into a queue (0x40a4b0c: flag byte 0xc40c of **(img+0x5658120)) and comes through here again
             * from it: cut only the second time, or 78 became 19 and then 4 (Ally 2026-12-23) */
            uint64_t dq = BR_RD64(IMG(0x5658120)); if (dq) dq = BR_RD64(dq); if (dq && (*(volatile uint8_t *)(uintptr_t)(dq + 0xc40c) & 1)) return 0;
            if (gen != rt_dmz_exfil_gen) { gen = rt_dmz_exfil_gen; nl = no = 0; memset(sg, 0, sizeof sg); memset(so, 0, sizeof so); }
            if (!(aid > 0 && aid < BR_MAXC && rt_dmz_grunt_role(aid))) {   /* anything else that hurts a player: only logged, people only. By -1: nobody (a fall, the gas) */
                so[vid] += d; if (!brd_is_bot(vid) && no++ < 100) { fprintf(stderr, "[dmzdmg] player %d hit by %d%s, not a grunt: %d, means %d (health %d before, %d in all from others)\n", vid, aid, aid == vid ? " (own)" : "", d, (int)(int32_t)c->x[7], hp, so[vid]); fflush(stderr); }
                return 0; }
            int nd = (int)((int64_t)d * DMZ_GRUNT_DMG / 100); if (nd < 1) nd = 1;
            c->x[5] = (c->x[5] & ~0xffffffffull) | (uint32_t)nd;
            sg[vid] += nd; if (!brd_is_bot(vid) && nl++ < 300) { fprintf(stderr, "[dmzdmg] grunt %d hits player %d: %d -> %d (health %d before, %d in all from grunts)\n", aid, vid, d, nd, hp, sg[vid]); fflush(stderr); }
        }
        return 0;
    }
    if (c->x[2]) { int aid = *(int16_t *)(uintptr_t)c->x[2]; if (aid != vid && aid > 0 && aid < BR_MAXC && rt_dmz_grunt_role(aid)) {   /* grunts never hurt each other */
        static int nd; if (nd++ < 6) { fprintf(stderr, "[moremodes] DMZ: hit of grunt %d on grunt %d dropped\n", aid, vid); fflush(stderr); }
        c->x[0] = 0; return 1; } }
    if (c->x[2]) { int aid = *(int16_t *)(uintptr_t)c->x[2]; if (aid >= 0 && aid < BR_MAXC && !rt_dmz_grunt_role(aid)) { int now = br_now(); uint64_t pa, pv; dg_alert_set(vid, now, 1);   /* [dgsight] shot by a player */
        if (brd_alive(aid, &pa)) { const float *ap = (const float *)(uintptr_t)(pa + 0x40); dg_know(vid, now, ap);
            if (brd_alive(vid, &pv)) { const float *vp = (const float *)(uintptr_t)(pv + 0x40); int mc = brd_maxc(), nh = 0;   /* [dgstock] the fight is heard */
                for (int j = 0; j < mc; j++) { uint64_t p2; if (j == vid || !rt_dmz_grunt_role(j) || dg_alerted(j, now) || !brd_alive(j, &p2)) continue;
                    if (brd_d2((const float *)(uintptr_t)(p2 + 0x40), vp) < DG_FIGHT * DG_FIGHT) { dg_alert_set(j, now, 0); dg_know(j, now, ap); nh++; } }
                static int nl; if (nh && nl++ < 30) { fprintf(stderr, "[moremodes] DMZ: grunt %d shot, %d grunt(s) nearby hear the fight\n", vid, nh); fflush(stderr); } } } } }
    /* [dgplates] (Luka 2026-12-21: "prison guards should not have a higher amount of health, they should have 3 plates inserted,
     * normal grunts should have one"): no scaling any more, the grunts wear real vests (rt_dmz_grunt_plates, main.c dmz_vest_own) */
    int32_t dmg = (int32_t)c->x[5], nd = dmg;
    static int nl; if (dmg < 1000 && nl++ < 12) { fprintf(stderr, "[moremodes] DMZ grunt %d (%s) hit: %d -> %d (health %d)\n", vid, role == 1 ? "heavy" : "light", dmg, nd, (int)BR_RD32(c->x[0] + 0x1d0)); fflush(stderr); }
    return 0;
}
/* 0x4070b64 entry (ent, command): a fists request becomes the bot's gun; returns the command to use (or 0) */
static uint64_t br_command(Ctx *c, uint64_t ent, uint64_t cmd) {
    int id = *(int16_t *)(uintptr_t)ent;
    if (id < 1 || id >= BR_MAXC || !br_settled[id] || br_cfg[16 + id * 8] != 3) return 0;
    uint64_t ps = BR_RD64(ent + 0x168);
    if (!ps || BR_RD32(ent + 0x1d0) <= 0 || BR_RD32(ps + 0x10) != 0 || *(uint8_t *)(uintptr_t)(ps + 0x8824)) return 0;
    uint64_t req = cmd + 0x38; uint16_t rid = BR_RDU16(req);
    if (rid && (rid > *(volatile uint32_t *)(uintptr_t)IMG(0xe0aabd0) || br_weapon_class(c, req) != 15)) return 0;
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0); if (!map) return 0;
    uint64_t entries = BR_RD64(map + 8); if (!entries) return 0;
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
    uint64_t gun = 0, fallback = 0;
    for (int i = 0; i < 15 && !gun; i++) {
        uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
        uint64_t owned = br_inv(entries, h);
        if (!br_firearm(c, owned) || (int32_t)lab_call(c, 0x45b9f58, map, ps, owned, 0) <= 0) continue;
        if (BR_RDU16(owned) != br_pistol) gun = owned; else fallback = owned;
    }
    if (!gun) gun = fallback;
    if (!gun) return 0;
    memcpy(br_cmd[id], (void *)(uintptr_t)cmd, 0x258);
    memcpy(br_cmd[id] + 0x38, (void *)(uintptr_t)gun, 0x5e);
    return (uint64_t)(uintptr_t)br_cmd[id];
}
/* ---- [survival] Survival mode, native half (recomp_lab/wzmSurvival.lua is the wave logic) ----
 * Bots cannot be added or removed in a running match (survival/FINDINGS.md), so a Survival match starts with all its
 * enemy bots and the server side here "parks" the ones a wave does not use: a parked bot is held under the map (put back
 * on its spot every server frame, velocity 0) and damage to and from it is dropped; when a wave releases it, it is put
 * back where it was parked (its spawn point when it was parked right after spawning). The Lua sends commands as
 * "surv:..." lines of the graphics tick (lab_gfx_tick) and gets the counters back in the cfg table (surv={...}).
 *   per client, server frame (hook 0x40789c0, also the BR placement hook): team, alive / dead transitions, parking,
 *        deaths of humans, kills of enemy bots credited to a human who hit them in the last 5 s; client 0 runs the
 *        give queue (weapon / ammo / health), i.e. on the server thread, like the BR bot guns.
 *   damage (hook 0x40a4a90 = G_Damage(targ x0, inflictor x1, attacker x2, dir, point, damage w5, ...)): dropped for
 *        parked bots and during intermission, else scaled per wave (bots -> humans, humans -> bots).
 * Humans = the team of client 0 (the host). LAN guests count as humans; their own shop cannot give (not the server). */
static struct {
    volatile int armed, on, phase, cap, mul_pl, mul_bot;      /* phase 0 wave, 1 rest (all parked); mul in percent */
    int kills, kills_host, deaths, deaths_host, human_team, last_clock;
    uint8_t team[64], alive[64], parked[64], seen[64];
    float park[64][3];
    int last_att[64], last_t[64];
    int bots, active, nparked;
    volatile int lock, want_reset, humans, dev_weapons;   /* dev_weapons: "surv:devweapons=1" allows the untested weapon path */   /* humans: clients 0..humans-1 are players (host + LAN guests), the rest bots */   /* want_reset: the counters are cleared by the server thread (sv_client), not the UI thread */
    char q[8][96]; int nq;
    char res[8][96]; int nres, seq_done;
    /* [survival v3] drop_ttl: ms after which a weapon dropped by a purchase is removed (0 = only the engine's count limit);
     * pistol_spawn: every human spawns with one random pistol, loadout guns are taken in the first seconds after a spawn */
    volatile int drop_ttl, pistol_spawn;
    struct { int16_t num; int32_t stime, t; } drops[16]; int ndrops;
    int32_t spawn_t[64]; uint8_t spawn_step[64]; uint16_t allow[64][6];
    uint16_t loaded[96]; uint8_t loaded_cls[96]; int nloaded; int32_t loaded_t;   /* weapons some client carries now */
    uint8_t pdesc[16][0x60]; int npdesc; uint16_t hidden[8]; int nhidden, hidden_done, pool_waited;   /* hidden: pistols every player carries unusable */
    uint8_t ldesc[96][0x60];                                                      /* the carried descriptor per loaded weapon */                                          /* carried pistols (spawn pool) */
    float hpos[5]; char map[48]; char pistols[8][40]; int npistols; char last_pistol[40];
} sv = { .mul_pl = 100, .mul_bot = 100, .humans = 1, .drop_ttl = 0,
         .pistols = { "iw9_pi_golf17_mp", "iw9_pi_golf18_mp", "iw9_pi_swhiskey_mp", "iw9_pi_papa220_mp", "iw9_pi_decho_mp" }, .npistols = 5 };
static void sv_lock(void) { while (__atomic_exchange_n(&sv.lock, 1, __ATOMIC_ACQUIRE)) { } }
static void sv_unlock(void) { __atomic_store_n(&sv.lock, 0, __ATOMIC_RELEASE); }
static void sv_reset(void) {
    sv.want_reset = 0;
    sv.kills = sv.kills_host = sv.deaths = sv.deaths_host = 0; sv.human_team = 0; sv.last_clock = -1;
    memset(sv.team, 0, sizeof sv.team); memset(sv.alive, 0, sizeof sv.alive); memset(sv.parked, 0, sizeof sv.parked);
    memset(sv.seen, 0, sizeof sv.seen); memset(sv.last_att, -1, sizeof sv.last_att); sv.bots = sv.active = sv.nparked = 0;
    sv.ndrops = 0; memset(sv.spawn_step, 0, sizeof sv.spawn_step); memset(sv.allow, 0, sizeof sv.allow); sv.last_pistol[0] = 0;
    sv.nloaded = 0; sv.npdesc = 0; sv.loaded_t = 0; sv.nhidden = 0; sv.hidden_done = 0; sv.pool_waited = 0;
}
static void sv_result(int seq, const char *st, const char *msg) {
    sv_lock();
    if (sv.nres == 8) { memmove(sv.res[0], sv.res[1], sizeof sv.res[0] * 7); sv.nres = 7; }
    snprintf(sv.res[sv.nres++], sizeof sv.res[0], "%d:%s:%s", seq, st, msg);
    sv_unlock();
    fprintf(stderr, "[surv] give #%d %s %s\n", seq, st, msg); fflush(stderr);
}
/* a new match or Lua state: queued gives and old results go at once (the Lua numbers its gives anew), the counters are
 * cleared on the server thread's next frame (review items 3 and 6) */
static void sv_restart(void) {
    sv_lock(); sv.nq = 0; sv.nres = 0; sv_unlock();
    sv.kills = sv.kills_host = sv.deaths = sv.deaths_host = 0; sv.bots = sv.active = sv.nparked = 0; sv.human_team = 0;   /* what the Lua reads */
    sv.want_reset = 1;
}
/* switched off: nothing is parked or scaled any more (review item 2) */
static void sv_off(const char *why) {
    if (sv.on) { fprintf(stderr, "[surv] off (%s)\n", why); fflush(stderr); }
    sv.on = 0; sv.phase = 0; sv.cap = 0; sv.mul_pl = sv.mul_bot = 100; sv_restart();
}
/* "surv:" lines from the Lua: armed=0|1 on=0|1 reset phase=N cap=N mul=P,B give=<seq> <kind> <arg> */
static void surv_cmd(const char *s) {
    if (!strncmp(s, "armed=", 6)) { sv.armed = atoi(s + 6); if (!sv.armed) sv_off("disarmed"); fprintf(stderr, "[surv] armed=%d\n", sv.armed); fflush(stderr); }
    else if (!strncmp(s, "on=", 3)) {
        int v = atoi(s + 3);
        if (v) { sv_off("restart"); sv.phase = 1; sv.on = 1; }   /* a new Survival match always starts clean, all bots parked */
        else sv_off("lua");
        fprintf(stderr, "[surv] on=%d\n", v); fflush(stderr);
    }
    else if (!strcmp(s, "reset")) sv_restart();
    else if (!strncmp(s, "devweapons=", 11)) { sv.dev_weapons = atoi(s + 11); fprintf(stderr, "[surv] dev weapons %d\n", sv.dev_weapons); fflush(stderr); }
    else if (!strncmp(s, "dropttl=", 8)) { sv.drop_ttl = atoi(s + 8) * 1000; }
    else if (!strncmp(s, "pistolspawn=", 12)) { sv.pistol_spawn = atoi(s + 12); }
    else if (!strncmp(s, "pistols=", 8)) {   /* comma separated weapon names (the spawn pistol pool) */
        int n = 0; const char *q = s + 8;
        while (*q && n < 8) { const char *e = strchr(q, ','); size_t l = e ? (size_t)(e - q) : strlen(q); if (l > 0 && l < 40) { memcpy(sv.pistols[n], q, l); sv.pistols[n][l] = 0; n++; } if (!e) break; q = e + 1; }
        if (n) sv.npistols = n;
    }
    else if (!strncmp(s, "humans=", 7)) { int h = atoi(s + 7); sv.humans = h < 1 ? 1 : h > 32 ? 32 : h; }
    else if (!strncmp(s, "phase=", 6)) sv.phase = atoi(s + 6);
    else if (!strncmp(s, "cap=", 4)) sv.cap = atoi(s + 4);
    else if (!strncmp(s, "mul=", 4)) { int a = 100, b = 100; sscanf(s + 4, "%d,%d", &a, &b); sv.mul_pl = a; sv.mul_bot = b; }
    else if (!strncmp(s, "give=", 5)) {
        sv_lock();
        if (sv.nq < 8) { snprintf(sv.q[sv.nq++], sizeof sv.q[0], "%s", s + 5); sv_unlock(); }
        else { sv_unlock(); sv_result(atoi(s + 5), "err", "queue full"); }
    }
    if (strncmp(s, "give=", 5) && strncmp(s, "cap=", 4) && strncmp(s, "mul=", 4)) { fprintf(stderr, "[surv] cmd %s\n", s); fflush(stderr); }
}
/* appends surv={...}, before the closing brace of the cfg table */
static void lab_surv_cfg(char *cfg, size_t cap) {
    size_t l = strlen(cfg); if (!l || cfg[l - 1] != '}') return;
    l--;
    char tm[200]; int tl = 0; tm[0] = 0;   /* per client seen: team (p = parked, d = dead), for the dev console */
    for (int i = 0; i < 64 && tl < 180; i++) if (sv.seen[i]) tl += snprintf(tm + tl, sizeof tm - tl, "%d:%d%s ", i, sv.team[i], sv.parked[i] ? "p" : sv.alive[i] ? "" : "d");
    int o = snprintf(cfg + l, cap - l, "%ssurv={armed=%d,on=%d,k=%d,kh=%d,d=%d,dh=%d,bots=%d,act=%d,pk=%d,ht=%d,tm='%s',pos={%.0f,%.0f,%.0f,%.1f,%.1f},al=%d,map='%s',pistol='%s',drops=%d,res={",
                     (l > 1 && cfg[l - 1] != '{' && cfg[l - 1] != ',') ? "," : "", sv.armed, sv.on, sv.kills, sv.kills_host,
                     sv.deaths, sv.deaths_host, sv.bots, sv.active, sv.nparked, sv.human_team, tm,
                     sv.hpos[0], sv.hpos[1], sv.hpos[2], sv.hpos[3], sv.hpos[4], (int)sv.alive[0], sv.map, sv.last_pistol, sv.ndrops);
    if (o < 0 || (size_t)o >= cap - l - 4) { cfg[l] = '}'; cfg[l + 1] = 0; return; }
    l += (size_t)o;
    sv_lock();
    for (int i = 0; i < sv.nres; i++) { o = snprintf(cfg + l, cap - l, "'%s',", sv.res[i]); if (o < 0 || (size_t)o >= cap - l - 4) break; l += (size_t)o; }
    sv_unlock();
    o = snprintf(cfg + l, cap - l, "},loaded='"); if (o > 0 && (size_t)o < cap - l - 8) l += (size_t)o;
    for (int i = 0; i < sv.nloaded; i++) { o = snprintf(cfg + l, cap - l, "%u:%u,", (unsigned)sv.loaded[i], (unsigned)sv.loaded_cls[i]); if (o < 0 || (size_t)o >= cap - l - 8) break; l += (size_t)o; }
    snprintf(cfg + l, cap - l, "'}}");
}
static int sv_ent_team(uint64_t ent) { uint64_t ps = BR_RD64(ent + 0x168); return ps ? *(uint8_t *)(uintptr_t)(ps + 0x7bfc) : 0; }
static int sv_is_client(uint64_t ent) { if (!ent) return 0; int id = *(int16_t *)(uintptr_t)ent; return id >= 0 && id < 64 && BR_RD64(ent + 0x168) != 0; }

/* [survival v3] weapons: take / dropped-item lifetime / spawn pistol (survival/FINDINGS-weapons.md) */
static uint64_t sv_gents(void) { uint64_t p = BR_RD64(IMG(0x56579d0)); return p ? BR_RD64(p) : 0; }
static int sv_gun_class(int k) { return (k >= 1 && k <= 6) || k == 8; }
/* the engine's drop placement (game interface vtable +0x30 at *(img+0xe7c5a18)) is an empty stub in this build, so a
 * dropped weapon starts at the world origin and falls out of the map. It is put in front of the player's feet instead:
 * G_SetOrigin 0x3fcb1a8(ent, origin, link, 0) (trBase +0x20, currentOrigin +0x148, trTime +0x18 cleared), then trTime =
 * now so the item's gravity trajectory starts there and it settles on the ground */
static void sv_place_drop(Ctx *c, uint64_t ent, uint64_t item) {
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps || !item) return;
    float *pp = (float *)(uintptr_t)(ps + 0x40), yaw = *(float *)(uintptr_t)(ps + 0x2d0) * 3.14159265f / 180.f;
    static float o[3]; o[0] = pp[0] + 40.f * cosf(yaw); o[1] = pp[1] + 40.f * sinf(yaw); o[2] = pp[2] + 16.f;
    int tr = BR_RD32(item + 0x14);
    if (tr == 4) { fprintf(stderr, "[surv] drop: trajectory type 4 (encoded), not placed\n"); fflush(stderr); return; }
    lab_call(c, 0x3fcb1a8, item, (uint64_t)(uintptr_t)o, 1, 0);
    *(volatile int32_t *)(uintptr_t)(item + 0x18) = br_now();
    fprintf(stderr, "[surv] drop placed at %.0f %.0f %.0f (trType %d)\n", o[0], o[1], o[2], tr); fflush(stderr);
}
static void sv_track_drop(uint64_t item) {
    uint64_t all = sv_gents(); if (!item || !all || item < all) return;
    uint64_t num = (item - all) / 0x6d8; if (num >= 2048 || (item - all) % 0x6d8) return;
    if (sv.ndrops == 16) { memmove(&sv.drops[0], &sv.drops[1], sizeof sv.drops[0] * 15); sv.ndrops = 15; }
    sv.drops[sv.ndrops].num = (int16_t)num; sv.drops[sv.ndrops].stime = BR_RD32(item + 0x4a0); sv.drops[sv.ndrops].t = br_now(); sv.ndrops++;
    fprintf(stderr, "[surv] drop tracked: entity %d (t0 %d, ttl %d ms)\n", (int)num, (int)BR_RD32(item + 0x4a0), sv.drop_ttl); fflush(stderr);
}
/* the oldest tracked drop past its time is freed exactly as the engine frees a recycled drop (0x40ff118): the game
 * interface's free call (vtable +0x30) on the entity, then the ring slot (level+0xfb80, u16 entity+1 per 4 bytes) cleared */
static void sv_expire_drops(Ctx *c) {
    if (!sv.ndrops || sv.drop_ttl <= 0) return;
    if (br_now() - sv.drops[0].t < sv.drop_ttl) return;
    int num = sv.drops[0].num, stime = sv.drops[0].stime;
    memmove(&sv.drops[0], &sv.drops[1], sizeof sv.drops[0] * 15); sv.ndrops--;
    uint64_t all = sv_gents(), lv = BR_RD64(IMG(0x5657e08)); if (!all || !lv) return;
    uint64_t item = all + (uint64_t)num * 0x6d8, ring = lv + 0xfb80;
    uint64_t pa = BR_RD64(IMG(0x566b730)), pb = BR_RD64(IMG(0x566b738));
    int n = pa ? BR_RD32(pa) : 0, nb = pb ? BR_RD32(pb) : 0; if (nb > n) n = nb; if (n > 256) n = 256;
    for (int i = 0; i < n; i++) if (BR_RDU16(ring + 4 * i) == num + 1) {
        if (BR_RD32(item + 0x4a0) != stime) { fprintf(stderr, "[surv] drop %d: slot reused, left alone\n", num); fflush(stderr); return; }
        uint64_t gp = BR_RD64(IMG(0x5658050)), obj = gp ? BR_RD64(gp) : 0, vt = obj ? BR_RD64(obj) : 0, fn = vt ? BR_RD64(vt + 0x30) : 0;
        if (!fn) return;
        c->x[0] = obj; c->x[1] = item; c->x[30] = 0; rt_call(c, fn);
        lab_call(c, 0x4024830, ring + 4 * (uint64_t)i, 0, 0, 0);
        fprintf(stderr, "[surv] drop %d removed after %d s (ring slot %d of %d)\n", num, sv.drop_ttl / 1000, i, n); fflush(stderr);
        return;
    }
    fprintf(stderr, "[surv] drop %d: no longer in the ring (picked up or recycled by the engine)\n", num); fflush(stderr);
}

/* [survival v3] weapons whose assets are surely loaded on this map = the ones some client (host, bots) carries now.
 * Granting a weapon that is not loaded (e.g. the BR pistols iw9_pi_* or the GS45 on Meat) makes the server drop
 * (Com_Error longjmp, then "Server Disconnected" / access violation): every grant checks this list first. */
#ifdef _WIN32
static int sv_readable(uint64_t a, size_t n) {
    MEMORY_BASIC_INFORMATION mi; if (!a || !VirtualQuery((void *)(uintptr_t)a, &mi, sizeof mi)) return 0;
    if (mi.State != MEM_COMMIT || (mi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) || !(mi.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_WRITECOPY))) return 0;
    return a + n <= (uint64_t)(uintptr_t)mi.BaseAddress + mi.RegionSize;
}
#else
static int sv_readable(uint64_t a, size_t n) { (void)a; (void)n; return 0; }
#endif
/* [debug] the weapon's internal name, found as a string pointer in its definition (*(img+0x56579c8))[id]; "" if none */
static const char *sv_weapon_name(uint16_t wid) {
    static char nm[48]; nm[0] = 0;
    uint64_t tab = BR_RD64(IMG(0x56579c8)); if (!sv_readable(tab + 8ull * wid, 8)) return nm;
    uint64_t d = BR_RD64(tab + 8ull * wid); if (!sv_readable(d, 0x100)) return nm;
    for (int o = 0; o < 0x100; o += 8) { uint64_t q = BR_RD64(d + o); if (!sv_readable(q, 48)) continue;
        const char *t = (const char *)(uintptr_t)q; int k = 0, ok = 1;
        for (; k < 47 && t[k]; k++) if (!((t[k] >= 'a' && t[k] <= 'z') || (t[k] >= '0' && t[k] <= '9') || t[k] == '_')) { ok = 0; break; }
        if (ok && k >= 6 && k < 47 && !strcmp(t + k - 3, "_mp")) { memcpy(nm, t, k); nm[k] = 0; return nm; } }
    return nm;
}
static int sv_is_loaded(uint16_t wid) { for (int i = 0; i < sv.nloaded; i++) if (sv.loaded[i] == wid) return 1; return 0; }
static void sv_scan_loaded(Ctx *c) {
    int now = br_now(); if (sv.nloaded && now - sv.loaded_t < 2000 && now >= sv.loaded_t) return;
    sv.loaded_t = now;
    uint64_t all = sv_gents(); if (!all) return;
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0), entries = map ? BR_RD64(map + 8) : 0; if (!entries) return;
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
    for (int id = 0; id < 64; id++) {
        uint64_t e = all + (uint64_t)id * 0x6d8, ps = BR_RD64(e + 0x168); if (!ps) continue;
        for (int i = 0; i < 15; i++) {
            uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
            uint64_t o = br_inv(entries, h); uint16_t wid = BR_RDU16(o); if (!wid || sv_is_loaded(wid)) continue;
            int k = br_weapon_class(c, o); if (!sv_gun_class(k)) continue;
            /* the players' own pistol (id 104 on Meat) is a hidden third weapon that cannot be held (granted alone the
             * player ends up with the knife): pistols count only when a bot carries them */
            if (k == 6 && id < sv.humans) continue;
            { int hid = 0; for (int q = 0; q < sv.nhidden; q++) if (sv.hidden[q] == wid) hid = 1; if (hid) continue; }
            if (sv.nloaded < 96) { sv.loaded[sv.nloaded] = wid; sv.loaded_cls[sv.nloaded] = (uint8_t)k; memset(sv.ldesc[sv.nloaded], 0, 0x60); memcpy(sv.ldesc[sv.nloaded], (void *)(uintptr_t)o, 0x5e); sv.nloaded++; }
            if (k == 6 && sv.npdesc < 16) { memset(sv.pdesc[sv.npdesc], 0, 0x60); memcpy(sv.pdesc[sv.npdesc], (void *)(uintptr_t)o, 0x5e); sv.npdesc++; }
            fprintf(stderr, "[surv] loaded weapon %u (class %d, %s) carried by client %d\n", (unsigned)wid, k, sv_weapon_name(wid), id); fflush(stderr);
        }
    }
}
/* takes every firearm / launcher not in keep[] (n ids); returns how many were taken */
static int sv_take_guns(Ctx *c, uint64_t ps, const uint16_t *keep, int nkeep) {
    int taken = 0;
    for (int pass = 0; pass < 15; pass++) {
        uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0), entries = map ? BR_RD64(map + 8) : 0; if (!entries) return taken;
        uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8))); int found = 0;
        for (int i = 0; i < 15 && !found; i++) {
            uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
            uint64_t o = br_inv(entries, h); uint16_t wid = BR_RDU16(o); if (!wid) continue;
            int k = br_weapon_class(c, o); if (!sv_gun_class(k)) continue;
            int kept = 0; for (int j = 0; j < nkeep; j++) if (keep[j] && keep[j] == wid) kept = 1;
            if (kept) continue;
            static uint8_t tw[0x60]; memset(tw, 0, sizeof tw); memcpy(tw, (void *)(uintptr_t)o, 0x5e);
            lab_call(c, 0x40aafe4, ps, (uint64_t)(uintptr_t)tw, 0, 0); taken++; found = 1;
        }
        if (!found) break;
    }
    return taken;
}
/* resolve + grant + ammo + switch; 0 on failure */
static uint16_t sv_grant(Ctx *c, uint64_t ps, const char *name, const uint8_t *desc) {
    static uint8_t w[0x60]; memset(w, 0, sizeof w);
    if (desc) memcpy(w, desc, 0x5e);
    else {
        uint64_t resolver = BR_RD64(IMG(0x566a038)); if (!resolver) return 0;
        if (!(lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)name, (uint64_t)(uintptr_t)w, resolver, 0) & 0xffffffffu) || !*(uint16_t *)w) return 0;
        wpn_std_parts(w);
    }
    if (!sv_is_loaded(*(uint16_t *)w)) { fprintf(stderr, "[surv] grant %s: weapon %u not loaded on this map, skipped\n", name ? name : "(desc)", (unsigned)*(uint16_t *)w); fflush(stderr); return 0; }
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0); if (!map) return 0;
    uint64_t wp = (uint64_t)(uintptr_t)w;
    if (!(lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) || (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) < 0) return 0;
    lab_call(c, 0x40ab14c, ps, wp, 0, 0);
    uint64_t handler = lab_call(c, 0x3ee98fc, 0, 0, 0, 0); lab_call(c, 0x45a4bfc, map, ps, wp, handler);
    return *(uint16_t *)w;
}
/* switch to the first firearm / launcher carried; 1 if one was found */
static int sv_switch_any(Ctx *c, uint64_t ps) {
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0), entries = map ? BR_RD64(map + 8) : 0; if (!entries) return 0;
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
    for (int i = 0; i < 15; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
        uint64_t o = br_inv(entries, h); if (!sv_gun_class(br_weapon_class(c, o))) continue;
        static uint8_t sw[0x60]; memset(sw, 0, sizeof sw); memcpy(sw, (void *)(uintptr_t)o, 0x5e);
        uint64_t handler = lab_call(c, 0x3ee98fc, 0, 0, 0, 0); lab_call(c, 0x45a4bfc, map, ps, (uint64_t)(uintptr_t)sw, handler); return 1; }
    return 0;
}
/* [moremodes] the empty hands (Luka 2026-12-20: "when having no weapon equipped the game should give you fists"): the first carried
 * weapon that is not a gun (fists are class 15, the class a bot's fists request has in br_command) is taken in hand; the classes
 * carried go to the log. 1 if one was found. */
static int sv_switch_fists(Ctx *c, uint64_t ps) {
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0), entries = map ? BR_RD64(map + 8) : 0; if (!entries) return 0;
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8))); int pick = -1, kpick = 0; char seen[120]; size_t o = 0; seen[0] = 0;
    for (int i = 0; i < 15; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
        uint64_t w = br_inv(entries, h); uint16_t wid = BR_RDU16(w); if (!wid) continue; int k = br_weapon_class(c, w);
        if (o < sizeof seen - 16) o += (size_t)snprintf(seen + o, sizeof seen - o, " %u:%d", (unsigned)wid, k);
        if (sv_gun_class(k)) continue;
        if (pick < 0 || (k == 15 && kpick != 15)) { pick = i; kpick = k; } }
    fprintf(stderr, "[moremodes] DMZ: no stashed gun, the hands are empty (carried weapon:class%s)%s\n", seen[0] ? seen : " none", pick >= 0 ? "" : ", nothing to hold"); fflush(stderr);
    if (pick < 0) return 0;
    static uint8_t sw[0x60]; memset(sw, 0, sizeof sw); memcpy(sw, (void *)(uintptr_t)br_inv(entries, BR_RDU16(ps + 0x964 + 2 * pick)), 0x5e);
    uint64_t handler = lab_call(c, 0x3ee98fc, 0, 0, 0, 0); lab_call(c, 0x45a4bfc, map, ps, (uint64_t)(uintptr_t)sw, handler); return 1;
}
/* [moremodes] the DMZ stash (Luka 2026-12-17: "an inventory system outside of matches"): the guns the host carries
 * when an exfil zone extracts them (9 s inside) are written to wzm_dmz_stash.txt (one line each: weapon id, class and
 * the 0x5e-byte descriptor in hex, attachments included). In the next DMZ match, 5 s after the host is first alive on the ground,
 * the spawn guns are taken and the stashed ones granted; the file is emptied then, so the guns are in the raid: dying
 * loses them, extracting saves what the host carries again. Rebirth's weapon definitions hold no name (sv_weapon_name
 * finds none there), so a stashed gun is granted only when its id has a model in the weapon table (loaded) and its
 * descriptor still gives the same class. */
#define DMZ_STASH_FILE "wzm_dmz_stash.txt"
/* the names of the host's guns, from wzmGraphics.lua ("dmzn:<names>" while in a DMZ match); saved as "#names ..." */
static char dmz_cur_names[160];
#define DMZ_WPN 400
static char dmz_back[500];            /* [gunmod] the "R" line: what the borrowed loadout slot held before the Gunsmith opened on a stash gun */
static void dmz_wpn_word(char *d, const char *v, size_t n, size_t cap) { size_t j = 0; for (size_t i = 0; i < n && v[i] && j < cap - 1; i++) { unsigned char ch = (unsigned char)v[i]; if (isalnum(ch) || ch == '_' || ch == '+' || ch == '|' || ch == '#') d[j++] = (char)ch; } d[j] = 0; }
void dmz_names_cmd(const char *v) {
    char t[160]; size_t j = 0;
    for (; *v && j < sizeof t - 1; v++) { unsigned char ch = (unsigned char)*v;
        if (isalnum(ch) || ch == ' ' || ch == ',' || ch == '-' || ch == '.' || ch == '_') t[j++] = (char)ch; }
    t[j] = 0; memcpy(dmz_cur_names, t, j + 1);

}
/* Stash file, version 2 (2026-12-17, Luka: "an inventory/stash system like the new DMZ / Arc Raiders"): one item per line,
 *   G <loadout 0|1> <weapon id> <class> <descriptor hex> <name>   a gun
 *   V <loadout 0|1> <plates 1..3> <name>                          a plate carrier
 *   S                                                             [insure] after a gun's lines: this gun is insured (2026-12-19, Luka:
 *        "the insured weapon slot should be removed and be switched out into an voucher so you can insure every weapon you
 *        already have"). An insured gun stays in the file during a raid (loadout value 2): brought home it stays insured,
 *        lost it lies in the stash again and the insurance is used up.
 *   Y <vouchers> <Unix time of the last gift> <1 = the first gun was given>   [insure] 2 vouchers every 24 hours (at most 10 lie
 *        there from gifts), more from the 3D printer. The first gun: Warzone loadout 1's primary, insured (it was the insured
 *        slot of stash files from before this; "I" and "J" lines are that slot, a "J" gun is read as an insured stash gun).
 *   B <loadout 0|1> <quantity> <loot name> <icon> <name>          a backpack item (2026-12-18, Luka: "make the backpack an
 *        inventory"): vests, self-revives, field upgrades, valuables ... At most 9 in the loadout (the backpack's places).
 *   K <cash> <synthetics> <electronics> <chemicals> <metals> <bank> <items> <guns>   [dbase] the bank, the printer's
 *        resources and the levels (0..3) of the three upgrades (2026-12-19, Luka: "split the stash up in 2 types", "an
 *        upgrades tab", "craft", "a bank"; modelled on MW4's DMZ). Prices and recipes are in wzmGraphics.lua only ("dmzx:").
 *   Q <raids> <extractions> <cash> <valuables> <orders>            [dbase] what the player did so far (cash and valuables
 *        brought home) and the bits of the orders whose reward was taken.
 *   M <bits> <bits> <bits>                                          [manual] the weapon manuals brought home (2026-12-19, Luka:
 *        "add weapon receipts into dmz just like mw4"): bit n = gun n of G.DBMAN in wzmGraphics.lua, it can be bought for good.
 *   N <loadout 0|1> <engine weapon name> <name>                     a gun bought or modified there: like a G line, but its id and
 *        descriptor are only looked up when it goes into a raid (the menus do not know them).
 *   W <engine weapon name>                                          [gunmod] after a G line: how that gun is built, for MODIFY
 *        (2026-12-19, Luka: "make it possible to modify every gun but that cost money for each attachment just like mw4").
 *        Read from its descriptor: the parts stand there as "#x4<name hash>", which the name resolver takes too.
 *   P <id> <id> ...                                                 [bpvendor] the loot numbers of the weapon blueprints bought at the
 *        vendor: the 3D printer makes them (2026-12-19, Luka: "the vendor should sell 1-3 random weapon blueprints. After buying
 *        one you will be able to craft it").
 *   R <text>                                                        [gunmod] MODIFY borrows Warzone loadout 1's primary for the
 *        Gunsmith: what was there, until wzmGraphics.lua has put it back ("dmzr:").
 * Loadout values above 1 without an "S" line (an insured copy of long ago) are read as 0 (back in the stash).
 * Version-1 lines ("<weapon id> <class> <hex>", names in one "#names a,b" line) are read as guns in the loadout. The
 * loadout (at most 2 guns and 1 vest) goes into the next DMZ match and leaves the file then: dying loses it, extracting
 * writes what the host carries back as the new loadout. wzmGraphics.lua's STASH page moves items with "dmzl:<index>". */
#define DMZ_ITEMS 128   /* [dbase] 27 guns + 75 items at the highest upgrades, the loadout and what one raid brings */
#define DMZ_LOAD_GUNS 2
#define DMZ_BAG_MAX 12   /* [dmzop] the large backpack (the save held 11: main.c dmz_backpack, dmz_ddl12); without one a raid starts with the small one (6) */
#define DMZ_VOU_DAY 2   /* [insure] vouchers every 24 hours */
#define DMZ_VOU_MAX 10
typedef struct { char t; int l, ins; unsigned wid; int k, plates; char hex[0x5e * 2 + 1]; char name[40], ref[48], icon[64], wpn[DMZ_WPN], set[8]; } DmzItem;   /* 'B': k = how many */
static struct { long cash; int res[4], up[4]; long did[4]; unsigned orders, man[4]; } dmz_base;   /* the "K" line, read with the items */
static long dmz_bank_max(void) { static const long m[4] = { 100000, 250000, 500000, 1000000 }; return m[dmz_base.up[0] & 3]; }
static void dmz_bank_add(long v) { long m = dmz_bank_max(); dmz_base.cash += v; if (dmz_base.cash > m) dmz_base.cash = m; if (dmz_base.cash < 0) dmz_base.cash = 0; }
static int dmz_valuable(const DmzItem *x) { return x->t == 'B' && (!strncmp(x->ref, "brloot_valuable_", 16) || !strcmp(x->ref, "brloot_bunker_blueprints")); }   /* [manual] a weapon manual too: from a raid straight into the stash, where it is read */
/* [pack] a medium (7) or large (9) backpack; as a "B" line in the loadout it is worn and takes no place of its own (Luka
 * 2026-12-19: "backpacks should not get lost between round. So accommodate for larger backpacks also in every menu") */
static int dmz_pack_of(const DmzItem *x) { return x->t != 'B' ? 0 : !strcmp(x->ref, "brloot_backpack_large") ? 12 : !strcmp(x->ref, "brloot_backpack_medium") ? 9 : 0; }   /* [dmzop] Luka 2026-12-21: small 6, medium 9, large 12, medium and large plus the weapon slot */
static int dmz_pack(const DmzItem *it, int n) { for (int i = 0; i < n; i++) if (it[i].l == 1 && dmz_pack_of(&it[i])) return dmz_pack_of(&it[i]); return 6; }
static int dmz_raid_pack = 6; int rt_dmz_pack(void) { return dmz_raid_pack; }   /* what the next raid starts with (main.c script_dvar_dmz_bag) */
static void dmz_pack_make(DmzItem *x, int size) { memset(x, 0, sizeof *x); x->t = 'B'; x->l = x->k = 1; const char *s = size >= 11 ? "large" : "medium";
    snprintf(x->ref, sizeof x->ref, "brloot_backpack_%s", s); snprintf(x->icon, sizeof x->icon, "hud_icon_loot_backpack_%s", s); snprintf(x->name, sizeof x->name, "%s BACKPACK", size >= 11 ? "LARGE" : "MEDIUM"); }
/* valuables in the stash lie in stacks of up to 10 */
static int dmz_merge(DmzItem *it, int n) {
    for (int i = 0; i < n; i++) if (dmz_valuable(&it[i]) && it[i].l == 0) for (int j = i + 1; j < n && it[i].k < 10; j++)
        if (it[j].t == 'B' && it[j].l == 0 && !strcmp(it[j].ref, it[i].ref)) { int m = 10 - it[i].k; if (m > it[j].k) m = it[j].k; it[i].k += m; it[j].k -= m; }
    int o = 0; for (int i = 0; i < n; i++) if (it[i].t != 'B' || it[i].k > 0) it[o++] = it[i];
    return o;
}
#define DMZ_BPS 96
static struct { int n; unsigned id[DMZ_BPS]; } dmz_bps;   /* [bpvendor] the "P" line */
static struct { int n, done; long long at; } dmz_vou;   /* [insure] the "Y" line, read with the items */
/* a gun that goes back into the stash: with a real engine name its id and descriptor are looked up again on the next map */
static void dmz_home(DmzItem *x) { x->l = 0; if (x->t == 'G' && x->wpn[0] && x->wpn[0] != '#') { x->hex[0] = 0; x->wid = 0; } }
static int dmz_vest_plus;   /* [dmzop] how many of dmz_raid_vest's plates are the perk's: they do not come home */
static int dmz_raid_vest;   /* 0 = no vest (Luka 2026-12-18: "you should spawn without a plate vest when you don't have one") */
int rt_dmz_vest_plates(void) { return dmz_raid_vest; }   /* the plates the current / next raid starts with (main.c script_dvar_dmz_vest) */
static char dmz_bag_list[2][600]; static volatile int dmz_bag_cur;   /* the loot names the next raid's backpack starts with (read with the stash file) */
/* [bagstack] how many pieces of each item of the loadout (l 1) the raid's backpack can start with: 10 per place (hosts of older builds take no
 * bigger stack from a guest) and as many names as the script's list has room for. What does not come along stays in the stash; it was lost before */
static void dmz_carry(const DmzItem *it, int n, uint8_t *take) {
    size_t l = 0; int pk = dmz_pack(it, n), g = 0; memset(take, 0, DMZ_ITEMS);
    for (int i = 0; i < n; i++) if (it[i].t == 'B' && it[i].l == 1 && !dmz_pack_of(&it[i]) && g < pk) { g++;
        while (take[i] < it[i].k && take[i] < 10 && l + strlen(it[i].ref) + 2 < sizeof dmz_bag_list[0]) { l += strlen(it[i].ref) + (l ? 1 : 0); take[i]++; } }
}
/* the rest of a stack at the raid's start: 1 = something stays, in *x */
static int dmz_stays(DmzItem *x, const DmzItem *of, int take) {
    if (of->t != 'B' || of->l != 1 || dmz_pack_of(of) || of->k <= take) return 0;
    *x = *of; x->l = 0; x->k = of->k - take; fprintf(stderr, "[moremodes] DMZ stash: %d of %d %s come along, the others stay in the stash\n", take, of->k, of->name); return 1;
}
const char *rt_dmz_bag_items(void) { const char *e = getenv("WZM_DMZ_BAG"); return e ? e : dmz_bag_list[dmz_bag_cur]; }
static void dmz_clean(char *d, const char *v, size_t cap) {
    size_t j = 0; while (*v == ' ') v++;
    for (; *v && j < cap - 1; v++) { unsigned char ch = (unsigned char)*v;
        if (isalnum(ch) || ch == ' ' || ch == '-' || ch == '.' || ch == '_') d[j++] = (char)ch; }
    d[j] = 0; while (j && d[j - 1] == ' ') d[--j] = 0;
}
/* one item line (G / N / V / B / version 1) into x: 1 = a new item; S and W lines change prev, the gun before them */
/* [bo6onoff] A gun's id and descriptor count places in the weapon lists, and those are other ones with the BO6 set than without it (or with
 * another set). "T <set>" after a gun's lines says with which set it was written, no line = without one. Read with another set: a gun with
 * an engine name is looked up by it again, any other one (found in a raid, its name is a hash) stays in the stash as it is until its set is
 * back, and so does a BO6 gun while the set is not in use: they are taken out of the loadout. x->set is only filled for those. */
static const char *lab_w452_tag(void); static int lab_w452_lost(const char *s);
static int dmz_set_locked(const DmzItem *x) { return x->t == 'G' && (x->set[0] || (!lab_w452_tag()[0] && strstr(x->wpn, "t10_")) || lab_w452_lost(x->wpn)); }
static void dmz_set_fit(DmzItem *it, int n) {
    const char *now = lab_w452_tag(); if (!now[0]) now = "-";
    for (int i = 0; i < n; i++) { DmzItem *x = &it[i]; if (x->t != 'G') continue;
        if (!x->hex[0]) x->set[0] = 0;
        else { if (!x->set[0]) strcpy(x->set, "-");
        if (!strcmp(x->set, now)) x->set[0] = 0;
        else if (x->wpn[0] && x->wpn[0] != '#') { x->hex[0] = x->set[0] = 0; x->wid = 0; } }
        if (x->l == 1 && dmz_set_locked(x)) x->l = 0; }
}
static int dmz_item_line(const char *line, DmzItem *x, DmzItem *prev, int *v1) {
    int off = 0; memset(x, 0, sizeof *x);
    if (line[0] == 'S') { if (prev && prev->t == 'G') prev->ins = 1; return 0; }
    if (line[0] == 'T') { if (prev && prev->t == 'G') sscanf(line, "T %7[a-z-]", prev->set); return 0; }
    if (line[0] == 'W') { if (prev && prev->t == 'G' && line[1] == ' ') dmz_wpn_word(prev->wpn, line + 2, strlen(line + 2), DMZ_WPN); return 0; }
    if (line[0] == 'G' && sscanf(line, "G %d %u %d %188s %n", &x->l, &x->wid, &x->k, x->hex, &off) >= 4 && strlen(x->hex) == 0x5e * 2) {
        x->t = 'G'; if (off) dmz_clean(x->name, line + off, sizeof x->name); return 1; }
    if (line[0] == 'N' && sscanf(line, "N %d %399s %n", &x->l, x->wpn, &off) >= 2 && x->wpn[0]) {
        x->t = 'G'; if (off) dmz_clean(x->name, line + off, sizeof x->name); return 1; }
    if (line[0] == 'V' && sscanf(line, "V %d %d %n", &x->l, &x->plates, &off) >= 2 && x->plates >= 1 && x->plates <= 3) {
        x->t = 'V'; if (off) dmz_clean(x->name, line + off, sizeof x->name); return 1; }
    if (line[0] == 'B' && sscanf(line, "B %d %d %47s %63s %n", &x->l, &x->k, x->ref, x->icon, &off) >= 4 && x->k >= 1 && x->k <= 99) {
        x->t = 'B'; if (off) dmz_clean(x->name, line + off, sizeof x->name); return 1; }
    if (v1 && line[0] >= '0' && line[0] <= '9' && sscanf(line, "%u %d %188s", &x->wid, &x->k, x->hex) == 3 && strlen(x->hex) == 0x5e * 2) {
        x->t = 'G'; x->l = 1; x->name[0] = 0; (*v1)++; return 1; }
    memset(x, 0, sizeof *x); return 0;
}
/* the line(s) of one item; pre = "" or "o<slot> " for a loadout an operator slot keeps [dmzop] */
static void dmz_item_put(FILE *f, const char *pre, const DmzItem *x) {
    if (x->t == 'G' && !x->hex[0]) fprintf(f, "%sN %d %s %s\n", pre, x->l, x->wpn, x->name[0] ? x->name : "GUN");
    else if (x->t == 'G') { fprintf(f, "%sG %d %u %d %s %s\n", pre, x->l, x->wid, x->k, x->hex, x->name[0] ? x->name : "GUN"); if (x->wpn[0]) fprintf(f, "%sW %s\n", pre, x->wpn); }
    if (x->t == 'G' && x->ins) fprintf(f, "%sS\n", pre);
    if (x->t == 'G' && x->hex[0]) { const char *s = x->set[0] ? x->set : lab_w452_tag(); if (s[0] && s[0] != '-') fprintf(f, "%sT %s\n", pre, s); }   /* [bo6onoff] */
    if (x->t == 'V') fprintf(f, "%sV %d %d %s\n", pre, x->l, x->plates, x->name[0] ? x->name : "PLATE CARRIER");
    else if (x->t == 'B') fprintf(f, "%sB %d %d %s %s %s\n", pre, x->l, x->k, x->ref, x->icon, x->name[0] ? x->name : "ITEM");
}
static int dop_line(const char *line); static void dop_loaded(void); static void dop_put(FILE *f);   /* [dmzop] dmz_operators.inc */
/* [raidcrash] what is in the raid now is noted in the stash file, saved together with the loadout that leaves it:
 *   Z <1 = a raid is on> <day> <crashes made good that day>      z <item line>   what went in (dmz_brought)
 * It is taken off again when the raid ends for this player: extracted, dead, left, or 5 s in the menus. Still there at the first read of a
 * new start = the game ended in the middle of the raid. Closing the game (the window, Alt+F4, the game's own exit) leaves DMZ_QUIT_FILE:
 * lost, as always. Without it: gear and operator come back, DMZ_CRASHES times a day at most. Not to be told apart from a crash: ending the
 * game in the Task Manager, a power cut, Windows shutting down; that is what the limit is for. The phone asks Android why it ended. */
#define DMZ_QUIT_FILE "wzm_dmz_quit.flag"
#define DMZ_CRASHES 3
static volatile int dmz_file_gen;
static struct { int live, n; long long day; } dmz_rz; static volatile int dmz_rz_on;   /* on: the same for a look without the lock */
static struct { int k, ok, n; } dmz_cr;   /* for the menus: k 1 = tell the player (until "dmzo:..;x0"), ok 0 = the limit was reached */
static DmzItem dmz_brought[DMZ_BAG_MAX + 8]; static int dmz_nbrought;
static void dmz_bring(const DmzItem *x) { if (dmz_nbrought < (int)(sizeof dmz_brought / sizeof *dmz_brought)) dmz_brought[dmz_nbrought++] = *x; }
static void dmz_unbring(const char *hex) {   /* a gun that is back in the stash (dead drop) must not come back twice */
    for (int i = 0; i < dmz_nbrought; i++) if (dmz_brought[i].t == 'G' && hex[0] && !strcmp(dmz_brought[i].hex, hex)) {
        memmove(&dmz_brought[i], &dmz_brought[i + 1], (size_t)(--dmz_nbrought - i) * sizeof *dmz_brought); return; }
}
static int dmz_rz_line(const char *line) {   /* dmz_load: NULL = a new read starts */
    static DmzItem spare;
    if (!line) { memset(&dmz_rz, 0, sizeof dmz_rz); dmz_nbrought = 0; return 0; }
    if (line[0] == 'Z' && line[1] == ' ') { sscanf(line, "Z %d %lld %d", &dmz_rz.live, &dmz_rz.day, &dmz_rz.n); if (dmz_rz.n < 0) dmz_rz.n = 0; return 1; }
    if (line[0] != 'z' || line[1] != ' ') return 0;
    int room = dmz_nbrought < (int)(sizeof dmz_brought / sizeof *dmz_brought);
    if (dmz_item_line(line + 2, room ? &dmz_brought[dmz_nbrought] : &spare, dmz_nbrought ? &dmz_brought[dmz_nbrought - 1] : NULL, NULL) && room) dmz_brought[dmz_nbrought++].l = 1;
    return 1;
}
static void dmz_rz_put(FILE *f) {
    if (dmz_rz.live || dmz_rz.n) fprintf(f, "Z %d %lld %d\n", dmz_rz.live != 0, dmz_rz.day, dmz_rz.n);
    for (int i = 0; dmz_rz.live && i < dmz_nbrought; i++) dmz_item_put(f, "z ", &dmz_brought[i]);
}
static void dmz_rz_set(int on) { dmz_rz.live = dmz_rz_on = on; if (!on) dmz_nbrought = 0; else remove(DMZ_QUIT_FILE); }   /* the caller saves */
void rt_dmz_mark_quit(void) { if (!dmz_rz_on) return; FILE *f = fopen(DMZ_QUIT_FILE, "w"); if (f) { fputs("closed by the player in a raid\n", f); fclose(f); } }   /* window closed / the game's own exit */
/* [stashsafe] (code review 2026-12-22) The stash file and what is read with it (dmz_base, dmz_vou, dmz_bps, dmz_back, dop) are used by the
 * main thread (dmz_stash_cfg every 2 s, the menu lines) and by the server / client thread (raid start, dead drop, extraction): one lock from
 * dmz_load to the end of the change. Some of these functions call the engine in between, and an engine error can leave them without coming
 * back here, so a lock older than 5 s is taken over; the lobby's cfg never waits (it keeps what it read last). */
static uint64_t dmz_lk;   /* 0 = free, else the owner's number << 48 | the time it took the lock: one word, so only one thread can take over */
static __thread int dmz_lk_n;
static uint64_t dmz_lk_new(void) { static uint32_t last; static __thread uint32_t me; if (!me) me = __atomic_add_fetch(&last, 1, __ATOMIC_RELAXED) % 65535 + 1;
    return (uint64_t)me << 48 | (lab_now_ms() & 0xffffffffffffull); }
static int dmz_lk_mine(void) { uint64_t w = __atomic_load_n(&dmz_lk, __ATOMIC_ACQUIRE); return w && w >> 48 == dmz_lk_new() >> 48; }
static int dmz_lock(int wait) {
    for (;;) {
        uint64_t w = __atomic_load_n(&dmz_lk, __ATOMIC_ACQUIRE), me = dmz_lk_new(); int own = w && w >> 48 == me >> 48;
        int old = w && (me & 0xffffffffffffull) > (w & 0xffffffffffffull) + 5000;
        if (own && !old) { dmz_lk_n++; return 1; }   /* a function inside another one */
        if ((!w || old) && __atomic_compare_exchange_n(&dmz_lk, &w, me, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            if (old) { fprintf(stderr, "[moremodes] DMZ stash: a lock older than 5 s was taken over\n"); fflush(stderr); }
            dmz_lk_n = 1; return 1; }
        if (!wait) return 0;
        Sleep(1);
    }
}
static void dmz_unlock(int *held) {   /* at the end of the block (DMZ_LOCK) */
    uint64_t w = __atomic_load_n(&dmz_lk, __ATOMIC_ACQUIRE);
    if (!*held || !w || w >> 48 != dmz_lk_new() >> 48) return;   /* taken over meanwhile */
    if (--dmz_lk_n > 0) return;
    __atomic_compare_exchange_n(&dmz_lk, &w, 0, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}
#define DMZ_LOCK(wait) __attribute__((cleanup(dmz_unlock))) int dmz_held = dmz_lock(wait)
#ifdef _WIN32
#include <io.h>
static int dmz_file_sync(FILE *f) { return fflush(f) || _commit(_fileno(f)); }
static int dmz_file_over(const char *from, const char *to) { return MoveFileExA(from, to, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? 0 : -1; }   /* rename() does not replace a file on Windows */
#else
static int dmz_file_sync(FILE *f) { return fflush(f) || fsync(fileno(f)); }
static int dmz_file_over(const char *from, const char *to) { return rename(from, to); }
#endif
static int dmz_unread;   /* the file is there but could not be opened: nothing is written over it until a read works */
static FILE *dmz_open(void) {
    for (int i = 0; ; i++) { errno = 0; FILE *f = fopen(DMZ_STASH_FILE, "r"); if (f || errno == ENOENT) { dmz_unread = 0; return f; }
        if (i >= 20) { if (!dmz_unread) { fprintf(stderr, "[moremodes] DMZ stash: the file could not be opened (error %d): nothing is saved until it can be read\n", errno); fflush(stderr); } dmz_unread = 1; return NULL; }
        Sleep(10); }
}
static int dmz_load(DmzItem *it) {
    FILE *f = dmz_open();
    dmz_bps.n = 0;
    if (!f) {   /* no stash yet: it starts with one 1-plate vest, put on for the first raid */
        dop_line(NULL); dop_loaded(); dmz_rz_line(NULL);
        memset(&dmz_base, 0, sizeof dmz_base); memset(&dmz_vou, 0, sizeof dmz_vou); memset(&it[0], 0, sizeof it[0]); it[0].t = 'V'; it[0].l = 1; it[0].plates = 1; snprintf(it[0].name, sizeof it[0].name, "1-PLATE VEST"); return 1; }
    char line[1024], names[4][40]; int n = 0, nn = 0, v1 = 0, over = 0; static DmzItem spare;
    memset(&dmz_base, 0, sizeof dmz_base); memset(&dmz_vou, 0, sizeof dmz_vou); dmz_back[0] = 0; static DmzItem slot; memset(&slot, 0, sizeof slot); dop_line(NULL); dmz_rz_line(NULL);
    while (fgets(line, sizeof line, f)) {   /* [stashsafe] to the end: the operators come after the items, a full stash lost them */
        line[strcspn(line, "\r\n")] = 0; DmzItem *x = n < DMZ_ITEMS ? &it[n] : &spare; memset(x, 0, sizeof *x); int off = 0;
        if (!strncmp(line, "#names ", 7)) { char *q = line + 7; while (*q && nn < 4) { char *e = strchr(q, ','); if (e) *e = 0; dmz_clean(names[nn++], q, 40); if (!e) break; q = e + 1; } continue; }
        if (line[0] == 'K') { int *r = dmz_base.res, *u = dmz_base.up; sscanf(line, "K %ld %d %d %d %d %d %d %d %d", &dmz_base.cash, r, r + 1, r + 2, r + 3, u, u + 1, u + 2, u + 3);   /* [dmzop] u[3] = operator recovery */
            for (int q = 0; q < 4; q++) if (r[q] < 0 || r[q] > 9999) r[q] = 0; for (int q = 0; q < 4; q++) if (u[q] < 0 || u[q] > 3) u[q] = 0; dmz_bank_add(0); continue; }
        if (line[0] == 'Q') { long *d = dmz_base.did; sscanf(line, "Q %ld %ld %ld %ld %u", d, d + 1, d + 2, d + 3, &dmz_base.orders); for (int q = 0; q < 4; q++) if (d[q] < 0 || d[q] > 99999999) d[q] = 0; continue; }
        if (line[0] == 'M') { unsigned *m = dmz_base.man; sscanf(line, "M %u %u %u %u", m, m + 1, m + 2, m + 3); continue; }
        if (line[0] == 'P') { char *q = line + 1, *e; for (unsigned long v; dmz_bps.n < DMZ_BPS && (v = strtoul(q, &e, 10), e != q); q = e) if (v) dmz_bps.id[dmz_bps.n++] = (unsigned)v; continue; }
        if (line[0] == 'I') continue;
        if (line[0] == 'J') { static char w[DMZ_WPN]; int l = 1; if (sscanf(line, "J %d %399s %n", &l, w, &off) >= 2) { slot.t = 'G'; slot.l = l != 0; slot.ins = 1; dmz_wpn_word(slot.wpn, w, sizeof w, DMZ_WPN); if (off) dmz_clean(slot.name, line + off, sizeof slot.name); } continue; }
        if (line[0] == 'Y') { sscanf(line, "Y %d %lld %d", &dmz_vou.n, &dmz_vou.at, &dmz_vou.done); if (dmz_vou.n < 0 || dmz_vou.n > 999) dmz_vou.n = 0; continue; }
        if (line[0] == 'R') { snprintf(dmz_back, sizeof dmz_back, "%s", line[1] == ' ' ? line + 2 : ""); continue; }
        if (dop_line(line)) continue;   /* [dmzop] operator slots and the loadouts they keep */
        if (dmz_rz_line(line)) continue;   /* [raidcrash] */
        (void)off; if (n < DMZ_ITEMS) n += dmz_item_line(line, x, n ? &it[n - 1] : NULL, &v1);
        else over |= dmz_item_line(line, x, over ? NULL : &it[n - 1], NULL);   /* full: only what still belongs to the last item */
    }
    fclose(f);
    dop_loaded();
    for (int i = 0; i < n; i++) if (it[i].t == 'G' && (it[i].l < 0 || it[i].l > 2 || (it[i].l == 2 && !it[i].ins))) it[i].l = 0;
    if (slot.wpn[0] && n < DMZ_ITEMS) { it[n++] = slot; dmz_vou.done = 1; }
    dmz_set_fit(it, n); dmz_set_fit(dmz_brought, dmz_nbrought);   /* [bo6onoff]; the operators' loadouts in dop_loaded */
    for (int i = 0, g = 0; i < n && v1; i++) if (it[i].t == 'G' && !it[i].name[0] && g < nn) memcpy(it[i].name, names[g++], 40);
    return n;
}
static void dmz_save(const DmzItem *it, int n) {   /* [stashsafe] into a second file first, so a crash or a full disk leaves the old stash */
    if (!dmz_lk_mine()) { fprintf(stderr, "[moremodes] DMZ stash: not saved, another thread has taken the lock over (this one was too slow)\n"); fflush(stderr); return; }
    if (dmz_unread) { fprintf(stderr, "[moremodes] DMZ stash: not saved, the old file could not be read\n"); fflush(stderr); return; }
    FILE *f = fopen(DMZ_STASH_FILE ".tmp", "w"); if (!f) { fprintf(stderr, "[moremodes] DMZ stash: not saved (error %d)\n", errno); fflush(stderr); return; }
    fprintf(f, "#wzm dmz stash 2\n");
    fprintf(f, "K %ld %d %d %d %d %d %d %d %d\n", dmz_base.cash, dmz_base.res[0], dmz_base.res[1], dmz_base.res[2], dmz_base.res[3], dmz_base.up[0], dmz_base.up[1], dmz_base.up[2], dmz_base.up[3]);
    fprintf(f, "Q %ld %ld %ld %ld %u\n", dmz_base.did[0], dmz_base.did[1], dmz_base.did[2], dmz_base.did[3], dmz_base.orders);
    if (dmz_base.man[0] | dmz_base.man[1] | dmz_base.man[2] | dmz_base.man[3]) fprintf(f, "M %u %u %u %u\n", dmz_base.man[0], dmz_base.man[1], dmz_base.man[2], dmz_base.man[3]);
    if (dmz_vou.n || dmz_vou.at || dmz_vou.done) fprintf(f, "Y %d %lld %d\n", dmz_vou.n, dmz_vou.at, dmz_vou.done);
    if (dmz_bps.n) { fprintf(f, "P"); for (int i = 0; i < dmz_bps.n; i++) fprintf(f, " %u", dmz_bps.id[i]); fprintf(f, "\n"); }
    if (dmz_back[0]) fprintf(f, "R %s\n", dmz_back);
    for (int i = 0; i < n; i++) dmz_item_put(f, "", &it[i]);
    dop_put(f);   /* [dmzop] */
    dmz_rz_put(f);   /* [raidcrash] */
    int bad = ferror(f) | dmz_file_sync(f); bad |= fclose(f);
    if (bad) { fprintf(stderr, "[moremodes] DMZ stash: not saved, writing failed (error %d): the old file stays\n", errno); fflush(stderr); remove(DMZ_STASH_FILE ".tmp"); return; }
    for (int i = 0; dmz_file_over(DMZ_STASH_FILE ".tmp", DMZ_STASH_FILE); i++) {   /* a virus scanner can hold the file for a moment */
        if (i >= 50) { fprintf(stderr, "[moremodes] DMZ stash: not saved, the file is in use; the new one is " DMZ_STASH_FILE ".tmp\n"); fflush(stderr); return; }
        Sleep(10); }
}
static int dmz_back_items(DmzItem *it, int n, int *k) {   /* what was brought into a raid is the loadout again */
    for (int j = 0; j < dmz_nbrought; j++) { DmzItem *b = &dmz_brought[j]; int own = -1; if (b->t == 'G' && b->ins) for (int i = 0; i < n; i++) if (it[i].t == 'G' && it[i].l == 2 && !strcmp(it[i].name, b->name)) own = i;
        if (own >= 0) { dmz_home(&it[own]); it[own].l = 1; ++*k; } else if (n < DMZ_ITEMS) { it[n] = *b; if (b->t == 'G') dmz_home(&it[n]); it[n++].l = 1; ++*k; } }
    return n;
}
/* [raidcrash] the raid is over for this player */
static void dmz_rz_end(const char *why) {
    if (!dmz_rz_on) return; DMZ_LOCK(1); static DmzItem it[DMZ_ITEMS]; int n = dmz_load(it); if (dmz_unread) return;
    dmz_rz_set(0); dmz_save(it, n); dmz_file_gen++; fprintf(stderr, "[raidcrash] the raid is over (%s): a crash gives nothing back any more\n", why); fflush(stderr);
}
/* the first read of this start (dmz_stash_cfg, with the lock): 1 = something changed */
static int dmz_rz_boot(DmzItem *it, int *n) {
    int quit = remove(DMZ_QUIT_FILE) == 0, k = 0; if (!dmz_rz.live) return 0;
    long long day = (long long)time(NULL) / 86400; if (dmz_rz.day != day) { dmz_rz.day = day; dmz_rz.n = 0; }
    int ok = !quit && dmz_rz.n < DMZ_CRASHES;
    if (ok) { dmz_rz.n++; *n = dmz_back_items(it, *n, &k); dop_back(); }
    dmz_rz_set(0); if (!quit) { dmz_cr.k = 1; dmz_cr.ok = ok; dmz_cr.n = dmz_rz.n; }
    if (ok) fprintf(stderr, "[raidcrash] the game ended in the middle of a raid: %d things and the operator come back (%d of %d today)\n", k, dmz_rz.n, DMZ_CRASHES);
    else fprintf(stderr, "[raidcrash] the game %s in the middle of a raid: gear and operator are lost\n", quit ? "was closed" : "ended once more");
    fflush(stderr); return 1;
}
static int dmz_in_raid(void) { return dx_d >= 0 && (int)lab_now_ms() - dx_at < 3000; }   /* the exfil tracker ran lately */
static volatile int dmz_plates_seen, dmz_plates_gen = -1;   /* the most plates the host had in this raid ("dmzv:<n>" from the HUD Lua) */
void dmz_plates_cmd(const char *v) {
    int p = atoi(v); if (p < 0 || p > 3) return;
    if (dmz_plates_gen != rt_dmz_exfil_gen) { dmz_plates_gen = rt_dmz_exfil_gen; dmz_plates_seen = 0; }
    if (p > dmz_plates_seen) dmz_plates_seen = p;
}
/* "dmzb:@<places>;<loot name>*<quantity>*<icon>*<name>;..." from the HUD Lua: the size of the host's backpack and what it holds now (sent on every change) */
static DmzItem dmz_bag_now[DMZ_BAG_MAX]; static volatile int dmz_bag_n, dmz_bag_size, dmz_bag_gen = -1;
static void dmz_word(char *d, const char *v, size_t n, size_t cap) { size_t j = 0; for (size_t i = 0; i < n && j < cap - 1; i++) { unsigned char ch = (unsigned char)v[i]; if (isalnum(ch) || ch == '_') d[j++] = (char)ch; } d[j] = 0; }
void dmz_bag_cmd(const char *v) {
    int n = 0; dmz_bag_size = 6;
    if (*v == '@') { int z = atoi(v + 1); if (z == 9 || z == 12) dmz_bag_size = z; const char *e = strchr(v, ';'); v = e ? e + 1 : ""; }
    while (*v && n < DMZ_BAG_MAX) {
        const char *e = strchr(v, ';'); size_t m = e ? (size_t)(e - v) : strlen(v); char b[240]; if (m > sizeof b - 1) m = sizeof b - 1; memcpy(b, v, m); b[m] = 0;
        char *q = strchr(b, '*'), *ic = q ? strchr(q + 1, '*') : NULL, *nm = ic ? strchr(ic + 1, '*') : NULL;
        if (nm) { DmzItem *x = &dmz_bag_now[n]; memset(x, 0, sizeof *x); x->t = 'B'; x->l = 1; x->k = atoi(q + 1);
            dmz_word(x->ref, b, (size_t)(q - b), sizeof x->ref); dmz_word(x->icon, ic + 1, (size_t)(nm - ic - 1), sizeof x->icon); dmz_clean(x->name, nm + 1, sizeof x->name);
            if (!x->icon[0]) snprintf(x->icon, sizeof x->icon, "none");
            if (dmz_pack_of(x)) x->l = 0;   /* a spare backpack is not worn */
            if (x->ref[0] && x->k >= 1 && (x->k <= 99 || (x->k <= 100000 && !strncmp(x->ref, "brloot_plunder_", 15)))) n++; }
        if (!e) break; v = e + 1;
    }
    dmz_bag_n = n; dmz_bag_gen = rt_dmz_exfil_gen;
}
/* "dmzc:<dollars>": the cash the host has in the pocket (it is not in a backpack place) */
static volatile long dmz_cash_now; static volatile int dmz_cash_gen = -1;
void dmz_cash_cmd(const char *v) { long c = atol(v); if (c < 0 || c > 10000000) return; dmz_cash_now = c; dmz_cash_gen = rt_dmz_exfil_gen; }
static void dmz_lo_build(const DmzItem *it, int n);
static volatile int dmz_file_gen;   /* bumped on every change, so the lobby's cfg reads the file again at once */
/* "dmzl:<index>" from the STASH page: an item into the loadout or back to the stash (at most 2 guns, 1 vest: a second
 * vest swaps with the one in the loadout, a third gun with the first) */
void dmz_loadout_cmd(const char *v) {
    if (dmz_in_raid()) return;   /* not during a raid */
    DMZ_LOCK(1); static DmzItem it[DMZ_ITEMS]; int n = dmz_load(it), i = atoi(v);
    if (i < 0 || i >= n || it[i].l > 1) return;
    if (it[i].l) it[i].l = 0;
    else {
        if (it[i].t == 'B' && it[i].k > 1 && n < DMZ_ITEMS && (dmz_valuable(&it[i]) || dmz_pack_of(&it[i]))) { it[n] = it[i]; it[n].k = 1; it[i].k--; i = n++; }   /* [dbase] one piece of a stack */
        if (it[i].t == 'V') for (int j = 0; j < n; j++) if (it[j].t == 'V' && it[j].l == 1) it[j].l = 0;
        if (it[i].t == 'G') { int g = 0, first = -1; for (int j = 0; j < n; j++) if (it[j].t == 'G' && it[j].l == 1) { g++; if (first < 0) first = j; }
            if (g >= DMZ_LOAD_GUNS && first >= 0) it[first].l = 0; }
        if (dmz_pack_of(&it[i])) { for (int j = 0; j < n; j++) if (it[j].l == 1 && dmz_pack_of(&it[j])) it[j].l = 0; }   /* [pack] one is worn */
        else if (it[i].t == 'B') { int g = 0, first = -1; for (int j = 0; j < n; j++) if (it[j].t == 'B' && it[j].l == 1 && !dmz_pack_of(&it[j])) { g++; if (first < 0) first = j; }
            if (g >= dmz_pack(it, n) && first >= 0) it[first].l = 0; }
        it[i].l = 1;
    }
    fprintf(stderr, "[moremodes] DMZ stash: item %d (%s) %s\n", i, it[i].name, it[i].l ? "into the loadout" : "back to the stash"); fflush(stderr);
    n = dmz_merge(it, n); dmz_save(it, n); dmz_file_gen++;
}
/* [insure] "dmzi:<engine weapon name>;<name>" while cfg vou.done is 0: the first gun (Warzone loadout 1's primary), insured */
void dmz_insured_cmd(const char *v) {
    const char *e = strchr(v, ';'); if (dmz_in_raid() || !e || e == v) return;
    DMZ_LOCK(1); static DmzItem it[DMZ_ITEMS]; int n = dmz_load(it), g = 0; if (dmz_vou.done || n >= DMZ_ITEMS) return;
    for (int j = 0; j < n; j++) if (it[j].t == 'G' && it[j].l == 1) g++;
    DmzItem *x = &it[n++]; memset(x, 0, sizeof *x); x->t = 'G'; x->l = g < DMZ_LOAD_GUNS; x->ins = 1; dmz_vou.done = 1;
    dmz_wpn_word(x->wpn, v, (size_t)(e - v), DMZ_WPN); dmz_clean(x->name, e + 1, sizeof x->name);
    fprintf(stderr, "[moremodes] DMZ stash: the first gun, insured: %s (%s)\n", x->wpn, x->name); fflush(stderr);
    dmz_save(it, n); dmz_file_gen++;
}
/* "dmzr:<text>": the "R" line; empty = the borrowed loadout slot has its own gun again */
void dmz_back_cmd(const char *v) {
    if (dmz_in_raid()) return; DMZ_LOCK(1); static DmzItem it[DMZ_ITEMS]; int n = dmz_load(it); size_t j = 0;
    for (; *v && j < sizeof dmz_back - 1; v++) { unsigned char ch = (unsigned char)*v; if (isalnum(ch) || strchr("_|;,:-", ch)) dmz_back[j++] = (char)ch; }
    dmz_back[j] = 0; dmz_save(it, n); dmz_file_gen++;
}
/* [dbase] "dmzx:<nonce>;c<cash>;r<s>,<e>,<c>,<m>;t<loot name>*<n>;i<index>*<kind><loot name>*<n>;g<kind>*<n>*<loot name>*<icon>*<name>;u<0..2>;o<0..31>;m<0..95>"
 * from the STASH pages: one trade, done as a whole or not at all. c, r: added to the bank / the resources (negative = the
 * price); t: n of this item out of the stash; i: n of the item at this place (selling); g: a new item into the stash
 * (kind V: n = plates; kind G: a gun by its engine name); u: one upgrade level; o: the reward of this order is taken; m: this
 * weapon manual is known from now on; w<index>*<engine name>*<name>: this gun is built like that now
 * [gunmod]; p<loot number>: this weapon blueprint can be printed from now on [bpvendor]; y<n>: insurance vouchers, s<index>: this gun is insured [insure]. The prices are the Lua's: the file is the player's own anyway. */
void dmz_trade_cmd(const char *v) {
    static DmzItem it[DMZ_ITEMS]; static char last[24]; char b[1400], why[60] = ""; snprintf(b, sizeof b, "%s", v);
    if (dmz_in_raid()) return;
    DMZ_LOCK(1); int n = dmz_load(it); char *q = b; int first = 1;
    while (q && !why[0]) { char *e = strchr(q, ';'); if (e) *e++ = 0;
        if (first) { first = 0; if (!strncmp(q, last, sizeof last - 1)) return; snprintf(last, sizeof last, "%s", q); q = e; continue; }
        if (*q == 'c') { long d = atol(q + 1); if (dmz_base.cash + d < 0) snprintf(why, sizeof why, "not enough cash"); else dmz_bank_add(d); }
        else if (*q == 'r') { int d[4] = { 0 }; sscanf(q + 1, "%d,%d,%d,%d", d, d + 1, d + 2, d + 3);
            for (int i = 0; i < 4; i++) { dmz_base.res[i] += d[i]; if (dmz_base.res[i] < 0) snprintf(why, sizeof why, "not enough resources"); if (dmz_base.res[i] > 9999) dmz_base.res[i] = 9999; } }
        else if (*q == 'o') { int k = atoi(q + 1); if (k < 0 || k > 31 || dmz_base.orders >> k & 1) snprintf(why, sizeof why, "order done already"); else dmz_base.orders |= 1u << k; }
        else if (*q == 'm') { int k = atoi(q + 1); if (k < 0 || k > 127 || dmz_base.man[k / 32] >> (k % 32) & 1) snprintf(why, sizeof why, "manual known already"); else dmz_base.man[k / 32] |= 1u << (k % 32); }
        else if (*q == 'u') { int k = atoi(q + 1); if (k < 0 || k > 3 || dmz_base.up[k] >= 3) snprintf(why, sizeof why, "no such upgrade");   /* [dmzop] 3 = operator recovery */ else dmz_base.up[k]++; }
        else if (*q == 'w') { char *w = strchr(q, '*'), *nm = w ? strchr(w + 1, '*') : NULL; int i = atoi(q + 1); if (i == -1) i = n - 1;   /* -1 = the gun this trade added */   /* [gunmod] */
            if (!nm || nm == w + 1) snprintf(why, sizeof why, "bad build");
            else if (i < 0 || i >= n || it[i].t != 'G') snprintf(why, sizeof why, "the gun moved");
            else { it[i].hex[0] = 0; it[i].wid = 0; dmz_wpn_word(it[i].wpn, w + 1, (size_t)(nm - w - 1), DMZ_WPN); dmz_clean(it[i].name, nm + 1, sizeof it[i].name); } }
        else if (*q == 'p') { unsigned v = (unsigned)strtoul(q + 1, NULL, 10); int h = !v; for (int i = 0; i < dmz_bps.n; i++) if (dmz_bps.id[i] == v) h = 1;   /* [bpvendor] */
            if (h) snprintf(why, sizeof why, "blueprint known already"); else if (dmz_bps.n >= DMZ_BPS) snprintf(why, sizeof why, "no place for the blueprint"); else dmz_bps.id[dmz_bps.n++] = v; }
        else if (*q == 'y') { dmz_vou.n += atoi(q + 1); if (dmz_vou.n < 0) snprintf(why, sizeof why, "no voucher"); if (dmz_vou.n > 999) dmz_vou.n = 999; }   /* [insure] */
        else if (*q == 's') { int i = atoi(q + 1); if (i < 0 || i >= n || it[i].t != 'G' || it[i].ins || it[i].l > 1) snprintf(why, sizeof why, "the gun moved"); else it[i].ins = 1; }
        else if (*q == 't') { char ref[48]; int c = 0; if (sscanf(q + 1, "%47[^*]*%d", ref, &c) != 2 || c < 1) snprintf(why, sizeof why, "bad item");
            for (int i = 0; i < n && c > 0; i++) if (it[i].t == 'B' && it[i].l == 0 && !strcmp(it[i].ref, ref)) { int m = it[i].k < c ? it[i].k : c; it[i].k -= m; c -= m; }
            if (c > 0) snprintf(why, sizeof why, "%s missing", ref); }
        else if (*q == 'i') { int i = -1, c = 0, off = 0; char t = 0; if (sscanf(q + 1, "%d*%c%n", &i, &t, &off) < 2 || i < 0 || i >= n || it[i].t != t || it[i].l) snprintf(why, sizeof why, "the item moved");
            else if (t == 'B') { char ref[48] = ""; if (sscanf(q + 1 + off, "%47[^*]*%d", ref, &c) != 2 || c < 1 || c > it[i].k || strcmp(ref, it[i].ref)) snprintf(why, sizeof why, "the item moved"); else it[i].k -= c; }
            else it[i].t = 'x'; }
        else if (*q == 'g') { char t = 0, ref[48] = "", ic[64] = ""; int c = 0, off = 0;
            if (n >= DMZ_ITEMS || sscanf(q + 1, "%c*%d*%47[^*]*%63[^*]*%n", &t, &c, ref, ic, &off) < 4 || !off || (t != 'B' && t != 'V' && t != 'G') || c < 1 || c > (t == 'V' ? 3 : 99)) snprintf(why, sizeof why, "no place for it");
            else { DmzItem *x = &it[n++]; memset(x, 0, sizeof *x); x->t = t; if (t == 'V') x->plates = c; else if (t == 'G') dmz_wpn_word(x->wpn, ref, strlen(ref), DMZ_WPN); else { x->k = c; dmz_word(x->ref, ref, strlen(ref), sizeof x->ref); dmz_word(x->icon, ic, strlen(ic), sizeof x->icon); }
                dmz_clean(x->name, q + 1 + off, sizeof x->name); } }
        q = e;
    }
    if (why[0]) { fprintf(stderr, "[moremodes] DMZ base: refused (%s): %s\n", why, v); fflush(stderr); dmz_load(it); dmz_file_gen++; return; }
    int o = 0; for (int i = 0; i < n; i++) if (it[i].t != 'x' && (it[i].t != 'B' || it[i].k > 0)) it[o++] = it[i];
    n = dmz_merge(it, o); dmz_save(it, n); dmz_file_gen++;
    fprintf(stderr, "[moremodes] DMZ base: %s -> $%ld, resources %d %d %d %d, upgrades %d %d %d, %d items\n", v, dmz_base.cash, dmz_base.res[0], dmz_base.res[1], dmz_base.res[2], dmz_base.res[3], dmz_base.up[0], dmz_base.up[1], dmz_base.up[2], n); fflush(stderr);
}
/* main thread: dmz_stash={n=..,names='..',vest=..,items={{t='G',l=1,n='M4'},..}} for the lobby (the file read at most
 * every 2 s, or at once after a change) */
static void dmz_stash_cfg(char *cfg, size_t cap) {
    static uint64_t at, dmz_out; static int n, gen = -1; static DmzItem it[DMZ_ITEMS];
    uint64_t now = lab_now_ms(); int dmz_fresh = !at || now - at > 2000 || gen != dmz_file_gen;
    DMZ_LOCK(0); if (!dmz_held) dmz_fresh = 0;   /* a raid is being saved right now: next time */
    if (dmz_fresh) { at = now; gen = dmz_file_gen; n = dmz_load(it);
        if (!dmz_in_raid()) {
            int v = 0, ch = 0; long long t = (long long)time(NULL);
            static int booted; if (!booted && !dmz_unread) { booted = 1; ch |= dmz_rz_boot(it, &n); }   /* [raidcrash] */
            for (int i = 0; i < n; i++) if (it[i].t == 'V' && it[i].l == 1) v = it[i].plates;
            if (!dmz_out) dmz_out = now;   /* [insure] 5 s without a raid: one that was not brought home is lost, its insurance brings it back */
            for (int i = 0; i < n && now - dmz_out > 5000; i++) if (it[i].t == 'G' && it[i].l == 2) { dmz_home(&it[i]); it[i].ins = 0; ch = 1;
                fprintf(stderr, "[moremodes] DMZ stash: insured %s lost in the raid: back in the stash, its insurance is used up\n", it[i].name); fflush(stderr); }
            if (now - dmz_out > 5000 && dmz_rz.live) { dmz_rz_set(0); ch = 1; }   /* [raidcrash] */
            if (now - dmz_out > 5000 && dop_lost()) ch = 1;   /* [dmzop] the operator of a raid that was not extracted is killed in action */
            if (dmz_vou.at > t) dmz_vou.at = t;
            if (t - dmz_vou.at >= 86400) { long long d = dmz_vou.at ? (t - dmz_vou.at) / 86400 : 1; dmz_vou.at = dmz_vou.at ? dmz_vou.at + d * 86400 : t; ch = 1;
                if (dmz_vou.n < DMZ_VOU_MAX) { dmz_vou.n = d * DMZ_VOU_DAY + dmz_vou.n > DMZ_VOU_MAX ? DMZ_VOU_MAX : dmz_vou.n + (int)d * DMZ_VOU_DAY; }
                fprintf(stderr, "[moremodes] DMZ stash: insurance vouchers of the day, %d now\n", dmz_vou.n); fflush(stderr); }
            for (int i = 0, g = 0; i < n; i++) if (it[i].l == 1 && dmz_pack_of(&it[i]) && ++g > 1) { it[i].l = 0; ch = 1; }   /* [pack] only one is worn */
            int pk = dmz_pack(it, n); dmz_raid_pack = pk;
            for (int i = 0, g = 0; i < n; i++) if (it[i].t == 'B' && it[i].l == 1 && !dmz_pack_of(&it[i]) && ++g > pk) { it[i].l = 0; ch = 1; }   /* more than fits: into the stash */
            if (ch) dmz_save(it, n);
            dmz_raid_vest = dop_vest(v); dmz_vest_plus = dmz_raid_vest - v;   /* [dmzop] dmz_plated: one more plate, for the raid only */
            int nx = !dmz_bag_cur; size_t bl = 0; dmz_bag_list[nx][0] = 0;
            uint8_t take[DMZ_ITEMS]; dmz_carry(it, n, take);
            for (int i = 0; i < n; i++) {
                for (int q = 0; q < take[i]; q++) bl += (size_t)snprintf(dmz_bag_list[nx] + bl, sizeof dmz_bag_list[0] - bl, "%s%s", bl ? "," : "", it[i].ref); }
            if (strcmp(dmz_bag_list[nx], dmz_bag_list[dmz_bag_cur])) dmz_bag_cur = nx; }
        else dmz_out = 0; }
    if (dmz_fresh && !dmz_in_raid()) dmz_lo_build(it, n);   /* [dmzguest] */
    size_t l = strlen(cfg); if (!l || cfg[l - 1] != '}') return;
    static char items[18000]; char names[200] = ""; size_t ni = 0, nm = 0; items[0] = 0;
    for (int i = 0; i < n; i++) {
        if (it[i].l == 1 && it[i].t != 'B') nm += (size_t)snprintf(names + nm, nm < sizeof names ? sizeof names - nm : 0, "%s%s", nm ? ", " : "", it[i].name);
        if (ni + 220 + strlen(it[i].wpn) > sizeof items) break;
        int lo = it[i].l == 1;
        /* a valuable's name, icon and worth are in the Lua: only its loot name is sent */
        if (dmz_valuable(&it[i])) ni += (size_t)snprintf(items + ni, sizeof items - ni, "{t='B',l=%d,q=%d,r='%s'},", lo, it[i].k, it[i].ref + 7);
        else if (it[i].t == 'B') ni += (size_t)snprintf(items + ni, sizeof items - ni, "{t='B',l=%d,n='%s',q=%d,m='%s',r='%s'},", lo, it[i].name, it[i].k, it[i].icon, !strncmp(it[i].ref, "brloot_", 7) ? it[i].ref + 7 : it[i].ref);
        else if (it[i].t == 'V') ni += (size_t)snprintf(items + ni, sizeof items - ni, "{t='V',l=%d,n='%s',p=%d},", lo, it[i].name, it[i].plates);
        else ni += (size_t)snprintf(items + ni, sizeof items - ni, "{t='G',l=%d,s=%d,n='%s',w='%s'%s},", it[i].l, it[i].ins, it[i].name, it[i].wpn, dmz_set_locked(&it[i]) ? ",b=1" : "");
    }
    int vm = dmz_vou.at ? (int)((dmz_vou.at + 86400 - (long long)time(NULL) + 59) / 60) : 0; if (vm < 0) vm = 0;   /* minutes until the next vouchers */
    if (nm >= sizeof names) names[sizeof names - 1] = 0;
    static char head[3000]; char bps[DMZ_BPS * 11 + 1]; { size_t o = 0; bps[0] = 0; for (int i = 0; i < dmz_bps.n; i++) o += (size_t)snprintf(bps + o, sizeof bps - o, "%s%u", i ? "," : "", dmz_bps.id[i]); }
    int hl = snprintf(head, sizeof head, "%sdmz_stash={n=%d,names='%s',vest=%d,pack=%d,rpack=%d,k={%ld,%d,%d,%d,%d,%d,%d,%d,%d},q={%ld,%ld,%ld,%ld,%u},man={%u,%u,%u,%u},back='%s',vou={n=%d,m=%d,d=%d},bps={%s},items={", (l > 2 && cfg[l - 2] != '{' && cfg[l - 2] != ',') ? "," : "",
             n, names, dmz_raid_vest, dmz_pack(it, n), dmz_raid_pack, dmz_base.cash, dmz_base.res[0], dmz_base.res[1], dmz_base.res[2], dmz_base.res[3], dmz_base.up[0], dmz_base.up[1], dmz_base.up[2], dmz_base.up[3],
             dmz_base.did[0], dmz_base.did[1], dmz_base.did[2], dmz_base.did[3], dmz_base.orders, dmz_base.man[0], dmz_base.man[1], dmz_base.man[2], dmz_base.man[3],
             dmz_back, dmz_vou.n, vm, dmz_vou.done, bps);
    if (hl < 0 || hl >= (int)sizeof head) return;
    if (l + (size_t)hl + ni + 8 > cap) { if (l + (size_t)hl + 8 > cap) return; while (ni && l + (size_t)hl + ni + 8 > cap) { ni--; while (ni && !(items[ni - 1] == ',' && ni > 1 && items[ni - 2] == '}')) ni--; } items[ni] = 0; }   /* only whole items */
    snprintf(cfg + l - 1, cap - (l - 1), "%s%s}}}", head, items);
}
/* [buildcode] "clip:set=<code>" copies a build code, "clip:get" reads one: cfg.clip='<n>:<text>' (n counts the reads; only
 * letters, digits and dashes of the first 60 characters, "" when there is nothing of that kind) */
static char clip_txt[64]; static int clip_n;
static void clip_cmd(const char *v) {
    extern int rt_clip_set(const char *), rt_clip_get(char *, size_t); char t[64]; size_t j = 0;
    if (!strncmp(v, "set=", 4)) { for (v += 4; *v && j < sizeof t - 1; v++) if (isalnum((unsigned char)*v) || *v == '-') t[j++] = *v; t[j] = 0;
        int ok = rt_clip_set(t); fprintf(stderr, "[gfx] build code copied%s\n", ok ? "" : ": failed"); fflush(stderr); return; }
    if (strcmp(v, "get")) return;
    char b[61]; rt_clip_get(b, sizeof b); for (char *q = b; *q; q++) if (isalnum((unsigned char)*q) || *q == '-') t[j++] = *q; else if (!isspace((unsigned char)*q)) { j = 0; break; }
    t[j] = 0; memcpy(clip_txt, t, j + 1); clip_n++;
}
static void clip_cfg(char *cfg, size_t cap) {
    size_t l = strlen(cfg); if (!clip_n || !l || cfg[l - 1] != '}' || l + sizeof clip_txt + 32 > cap) return;
    snprintf(cfg + l - 1, cap - (l - 1), "%sclip='%d:%s'}", (l > 2 && cfg[l - 2] != '{' && cfg[l - 2] != ',') ? "," : "", clip_n, clip_txt);
}
static volatile uint64_t dmz_grant_ent; static volatile int dmz_grant_alive;   /* the host waits for the stash loadout */
/* [gunmod] a weapon descriptor as an engine weapon name "#x4<hash>+#x4<hash>|<variation>+...+loot<n>": weapon defs at 0xe0aabe0[id]
 * (+0 name hash), parts per slot at def +0x58 +16*slot {u16 count, +8 list of parts (+0 name hash)}; the descriptor holds
 * the number in the list + 1 at +0x10+slot and the variation at +0x1f+slot; slot 15 is a bit mask at +0xe; blueprint
 * at +0x41 (number + 1). The camo is left out. */
static void dmz_wpn_of(uint64_t o, char *out, size_t cap) {
    const uint8_t *d = (const uint8_t *)(uintptr_t)o; out[0] = 0; unsigned wid = *(const uint16_t *)d; uint64_t def = wid ? BR_RD64(IMG(0xe0aabe0) + (uint64_t)wid * 8) : 0; if (!def) return;
    size_t l = (size_t)snprintf(out, cap, "#x4%016llx", (unsigned long long)(BR_RD64(def) & 0x7fffffffffffffffull)); unsigned mask = *(const uint16_t *)(d + 0xe);
    for (int s = 0; s < 15 + 16; s++) { int sl = s < 15 ? s : 15, i = s < 15 ? d[0x10 + s] - 1 : mask >> (s - 15) & 1 ? s - 15 : -1;
        if (i < 0 || i >= BR_RDU16(def + 0x58 + 16 * (uint64_t)sl)) continue;
        uint64_t L = BR_RD64(def + 0x60 + 16 * (uint64_t)sl), a = L ? BR_RD64(L + 8 * (uint64_t)i) : 0; if (!a || l + 40 > cap) continue;
        l += (size_t)snprintf(out + l, cap - l, "+#x4%016llx|%d", (unsigned long long)(BR_RD64(a) & 0x7fffffffffffffffull), d[0x1f + s]); }
    if (d[0x41] && l + 12 < cap) snprintf(out + l, cap - l, "+loot%d", d[0x41] - 1);
}
static struct { char hex[0x5e * 2 + 1], wpn[DMZ_WPN], name[40]; } dmz_took[DMZ_LOAD_GUNS + 1]; static int dmz_ntook, dmz_nolo;   /* dmz_nolo [loack]: a guest in a raid whose host never had the loadout: vest and backpack are still in the stash. dmz_took: what went into this raid: a gun that comes back unchanged keeps its name and camo */
/* extracted: what the player carries is the new loadout, the rest of the stash stays. map = the weapon map the inventory of ps is in (server's or client's) */
static int dmz_home_save(Ctx *c, uint64_t ps, uint64_t map) {
    uint64_t entries = map ? BR_RD64(map + 8) : 0; if (!entries) return 0;
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
    static DmzItem it[DMZ_ITEMS]; DMZ_LOCK(1);
    int n0 = dmz_load(it), g = 0, n = 0; dmz_rz_set(0);   /* [raidcrash] */
    for (int i = 0; i < n0; i++) { if (it[i].l == 1) it[i].l = 0; it[n++] = it[i]; }
    char names[4][40] = { "", "", "", "" }; { const char *q = dmz_cur_names; for (int j = 0; j < 4 && *q; j++) { const char *e = strchr(q, ','); char t[40]; size_t m = e ? (size_t)(e - q) : strlen(q); if (m > 39) m = 39; memcpy(t, q, m); t[m] = 0; dmz_clean(names[j], t, 40); if (!e) break; q = e + 1; } }
    int named = 0; for (int j = 0; j < 4; j++) if (names[j][0]) named = j + 1;   /* the HUD's guns; the runtime keeps a hidden extra one */
    if (!named) named = 3;
    for (int i = 0; i < 15 && g < named && g < 3 && n < DMZ_ITEMS; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
        uint64_t o = br_inv(entries, h); uint16_t wid = BR_RDU16(o); int k = wid ? br_weapon_class(c, o) : 0;
        if (!wid || !sv_gun_class(k) || !brdd_model(wid)) continue;
        char hx[0x5e * 2 + 1]; for (int b2 = 0; b2 < 0x5e; b2++) snprintf(hx + 2 * b2, 3, "%02x", *(uint8_t *)(uintptr_t)(o + b2));
        int in = -1; for (int j = 0; j < n0 && in < 0; j++) if (it[j].t == 'G' && it[j].l == 2 && !strcmp(hx, it[j].hex)) in = j;   /* [insure] it never left the file */
        if (in >= 0) { dmz_home(&it[in]); it[in].l = g < DMZ_LOAD_GUNS; g++; fprintf(stderr, "[moremodes] DMZ stash: extracted with the insured %s, it stays insured\n", it[in].name); continue; }
        DmzItem *x = &it[n++]; memset(x, 0, sizeof *x); x->t = 'G'; x->l = g < DMZ_LOAD_GUNS; x->wid = wid; x->k = k;
        memcpy(x->hex, hx, sizeof hx); int tk = -1; for (int j = 0; j < dmz_ntook; j++) if (!strcmp(dmz_took[j].hex, hx)) tk = j;
        if (tk >= 0 && dmz_took[tk].wpn[0]) memcpy(x->wpn, dmz_took[tk].wpn, DMZ_WPN); else dmz_wpn_of(o, x->wpn, DMZ_WPN);
        snprintf(x->name, sizeof x->name, "%s", tk >= 0 && dmz_took[tk].name[0] ? dmz_took[tk].name : names[g][0] ? names[g] : "GUN");
        fprintf(stderr, "[moremodes] DMZ stash: extracted with weapon %u (class %d, %s)\n", (unsigned)wid, k, x->name); g++; }
    for (int i = 0; i < n; i++) if (it[i].t == 'G' && it[i].l == 2) { dmz_home(&it[i]); it[i].ins = 0; fprintf(stderr, "[moremodes] DMZ stash: insured %s was left in the raid: back in the stash, its insurance is used up\n", it[i].name); }
    int vest = dmz_nolo ? 0 : dmz_raid_vest; if (dmz_plates_gen == rt_dmz_exfil_gen && dmz_plates_seen > vest) vest = dmz_plates_seen;
    if (!dmz_nolo && vest == dmz_raid_vest) vest -= dmz_vest_plus;   /* [dmzop] PLATED made the vest bigger for good, one plate per raid */
    if (vest > 0 && n < DMZ_ITEMS) { DmzItem *x = &it[n++]; memset(x, 0, sizeof *x); x->t = 'V'; x->l = 1; x->plates = vest;
        snprintf(x->name, sizeof x->name, "%d-PLATE VEST", x->plates); }
    int nb = 0, nv = 0; long cash = dmz_cash_gen == rt_dmz_exfil_gen ? dmz_cash_now : 0; if (dmz_bag_gen == rt_dmz_exfil_gen) for (int i = 0; i < dmz_bag_n && n < DMZ_ITEMS; i++) {
        DmzItem *x = &dmz_bag_now[i];
        if (!strncmp(x->ref, "brloot_plunder_", 15)) { cash += 10L * x->k; continue; }   /* [dbase] cash goes to the bank, valuables into the stash */
        nb++; it[n] = *x; if (dmz_valuable(x)) { it[n].l = 0; dmz_base.did[3] += x->k; nv += x->k; } n++; }
    /* [pack] the backpack this raid ended with stays on; with the small one a bigger one that was inside is put on */
    int pz = dmz_bag_gen == rt_dmz_exfil_gen ? dmz_bag_size : dmz_nolo ? 6 : dmz_raid_pack, wear = -1;
    if (pz > 6 && n < DMZ_ITEMS) dmz_pack_make(&it[n++], pz);
    else for (int i = n - nb; i < n; i++) if (i >= 0 && dmz_pack_of(&it[i]) && (wear < 0 || dmz_pack_of(&it[i]) > dmz_pack_of(&it[wear]))) wear = i;
    if (wear >= 0) it[wear].l = 1;
    fprintf(stderr, "[moremodes] DMZ stash: the backpack of %d places comes home%s\n", pz, wear >= 0 ? ", the bigger one inside is put on" : "");
    cash = dop_home(cash, nv);   /* [dmzop] the operator extracted: raid XP, cash perk */
    dmz_base.did[1]++; dmz_base.did[2] += cash; dmz_bank_add(cash); n = dmz_merge(it, n);
    fprintf(stderr, "[moremodes] DMZ bank: $%ld brought home, $%ld of $%ld in the bank\n", cash, dmz_base.cash, dmz_bank_max());
    dmz_save(it, n); dmz_file_gen++;
    fprintf(stderr, "[moremodes] DMZ stash: %d backpack items saved\n", nb);
    fprintf(stderr, "[moremodes] DMZ stash: %d guns and a %d-plate vest saved (raid started with %d), %d items in the stash\n", g, vest, dmz_raid_vest, n); fflush(stderr);
    return 1;
}
static int dmz_give_guns(Ctx *c, uint64_t ps, uint8_t (*d)[0x60], int nd, const char *who); static void dmz_guest_think(Ctx *c);
static uint16_t gen_guard[DMZ_LOAD_GUNS]; static int gen_guard_n = -1;   /* [nospawngun] the guns this raid started with (-1: no guard) */
static void dmz_stash(Ctx *c, uint64_t ent, int alive_ms, int inside_s) {
    static int gen = -1, saved, granted;
    if (gen != rt_dmz_exfil_gen) { gen = rt_dmz_exfil_gen; saved = 0; granted = 0; gen_guard_n = -1; }
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps || alive_ms < 0) return;
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0); if (!map || !BR_RD64(map + 8)) return;
    static DmzItem it[DMZ_ITEMS];
    if (!saved && inside_s >= 9) { saved = 1; dmz_home_save(c, ps, map); return; }
    if (granted && alive_ms < 9000 && (gen_guard_n >= 0)) {   /* [nospawngun] the mode hands its spawn gun out again a moment after the swap: taken again */
        int t = sv_take_guns(c, ps, gen_guard, gen_guard_n);
        if (t) { fprintf(stderr, "[moremodes] DMZ stash: the spawn gun came back after %d ms, %d taken again\n", alive_ms, t); fflush(stderr);
            if (!gen_guard_n) sv_switch_fists(c, ps); }
        return; }
    if (granted || alive_ms < 1000) return;   /* [nospawngun] 1 s after the spawn (was 5 s: the mode's spawn M4 showed in the hands until the swap; Luka 2026-12-20) */
    /* a gun that is not on the map yet needs a new weapon handle, and the engine drops the server for that while its
     * weapon-map workers run ("Trying to acquire weapon handle while processing weapon map workers"; every per-client
     * frame 0x40789c0 is inside them): the loadout is handed over from the client think 0x4070928 (dmz_stash_think) */
    if (*(volatile uint8_t *)(uintptr_t)(map + 0x70)) { dmz_grant_ent = ent; dmz_grant_alive = alive_ms; return; }
    granted = 1; dmz_grant_ent = 0;
    DMZ_LOCK(1); int n = dmz_load(it), keep = 0; dmz_base.did[0]++; dop_raid_start();   /* [dmzop] */
    static uint8_t d[DMZ_LOAD_GUNS][0x60]; int nd = 0, kept[DMZ_LOAD_GUNS], asked = 0; dmz_ntook = 0; uint8_t take[DMZ_ITEMS]; dmz_carry(it, n, take); dmz_rz_set(1); dmz_nbrought = 0;   /* [raidcrash] */
    for (int i = 0; i < n; i++) {
        if (it[i].l != 1) { it[keep++] = it[i]; continue; }   /* the loadout leaves the file: it is in the raid now */
        { DmzItem rest; int st = dmz_stays(&rest, &it[i], take[i]); if (st) it[i].k = take[i]; if (it[i].t != 'G' && (it[i].t != 'B' || it[i].k > 0)) dmz_bring(&it[i]);   /* [raidcrash] */
          if (st) { it[keep++] = rest; continue; } }   /* [bagstack] */
        if (it[i].t == 'G') asked++;
        if (it[i].t == 'G' && !it[i].wpn[0] && it[i].wid && brdd_model(it[i].wid)) {   /* [gunmod] a gun from before the "W" line */
            uint8_t o2[0x60] = { 0 }; for (int b2 = 0; b2 < 0x5e; b2++) { unsigned v; sscanf(it[i].hex + 2 * b2, "%2x", &v); o2[b2] = (uint8_t)v; }
            if (br_weapon_class(c, (uint64_t)(uintptr_t)o2) == it[i].k) dmz_wpn_of((uint64_t)(uintptr_t)o2, it[i].wpn, DMZ_WPN); }
        if (it[i].t == 'G' && !it[i].hex[0]) {   /* [manual] a bought gun: its id and descriptor on this map */
            static uint8_t nw[0x60]; uint64_t rs = BR_RD64(IMG(0x566a038)); memset(nw, 0, sizeof nw); DmzItem *x = &it[i];
            if (rs && (lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)x->wpn, (uint64_t)(uintptr_t)nw, rs, 0) & 0xffffffffu) && *(uint16_t *)nw && sv_gun_class(br_weapon_class(c, (uint64_t)(uintptr_t)nw)) && brdd_model(*(uint16_t *)nw)) {
                wpn_std_parts(nw); x->wid = *(uint16_t *)nw; x->k = br_weapon_class(c, (uint64_t)(uintptr_t)nw); for (int b2 = 0; b2 < 0x5e; b2++) snprintf(x->hex + 2 * b2, 3, "%02x", nw[b2]);
            } else { fprintf(stderr, "[moremodes] DMZ stash: the bought %s is not on this map, stays in the stash\n", x->wpn); x->l = 0; it[keep++] = *x; continue; }
        }
        if (it[i].t == 'G' && it[i].wid && brdd_model(it[i].wid)) {   /* [stdparts] brought home before standard parts were added */
            uint8_t o2[0x60] = { 0 }; for (int b2 = 0; b2 < 0x5e; b2++) { unsigned v = 0; sscanf(it[i].hex + 2 * b2, "%2x", &v); o2[b2] = (uint8_t)v; }
            if (br_weapon_class(c, (uint64_t)(uintptr_t)o2) == it[i].k && wpn_std_parts(o2)) for (int b2 = 0; b2 < 0x5e; b2++) snprintf(it[i].hex + 2 * b2, 3, "%02x", o2[b2]); }
        int same = 0; for (int j = 0; j < nd; j++) if (it[i].t == 'G' && !strcmp(it[i].hex, dmz_took[j].hex)) same = 1;   /* granted, the second one would merge into the first and be gone */
        if (it[i].t == 'G' && (same || nd >= DMZ_LOAD_GUNS)) { fprintf(stderr, "[moremodes] DMZ stash: %s stays in the stash (%s)\n", it[i].name, same ? "built like the first gun" : "no free gun place"); dmz_home(&it[i]); it[keep++] = it[i]; continue; }
        if (it[i].t != 'G' || nd >= DMZ_LOAD_GUNS) continue;
        memset(d[nd], 0, 0x60); for (int b2 = 0; b2 < 0x5e; b2++) { unsigned v; sscanf(it[i].hex + 2 * b2, "%2x", &v); d[nd][b2] = (uint8_t)v; }
        /* the same weapon loaded here: its id has a model and the descriptor gives the same class */
        if (*(uint16_t *)d[nd] != it[i].wid || !brdd_model(it[i].wid) || br_weapon_class(c, (uint64_t)(uintptr_t)d[nd]) != it[i].k) {
            fprintf(stderr, "[moremodes] DMZ stash: weapon %u not loaded here, stays in the stash\n", it[i].wid); dmz_home(&it[i]); it[keep++] = it[i]; continue; }
        memcpy(dmz_took[dmz_ntook].hex, it[i].hex, sizeof it[i].hex); memcpy(dmz_took[dmz_ntook].wpn, it[i].wpn, DMZ_WPN); memcpy(dmz_took[dmz_ntook].name, it[i].name, 40); dmz_ntook++; dmz_bring(&it[i]);
        kept[nd] = -1; if (it[i].ins) { it[i].l = 2; kept[nd] = keep; it[keep++] = it[i]; fprintf(stderr, "[moremodes] DMZ stash: insured %s comes into this raid\n", it[kept[nd]].name); }   /* [insure] it stays in the file */
        nd++;
    }
    dmz_save(it, keep); dmz_file_gen++;   /* saved first (the slot is "in the raid" now), so a failed grant cannot repeat every match */
    fprintf(stderr, "[moremodes] DMZ stash: raid with a %d-plate vest, %d stashed guns\n", dmz_raid_vest, nd); fflush(stderr);
    if (!nd && !asked) { int t = sv_take_guns(c, ps, NULL, 0); gen_guard_n = 0; fprintf(stderr, "[moremodes] DMZ stash: no gun in the loadout, %d spawn gun(s) taken: fists\n", t); sv_switch_fists(c, ps); return; }   /* [fists] no spawn gun for an empty loadout (Luka 2026-12-20) */
    if (!nd) return;   /* stashed guns that could not come: the mode's spawn guns stay */
    int got = dmz_give_guns(c, ps, d, nd, ""), ch = 0;
    gen_guard_n = 0; for (int i = 0; i < nd; i++) if (got >> i & 1) gen_guard[gen_guard_n++] = *(uint16_t *)d[i];
    for (int i = 0; i < nd; i++) if (!(got >> i & 1) && kept[i] >= 0) { dmz_unbring(it[kept[i]].hex); dmz_home(&it[kept[i]]); ch = 1; }
    if (ch) dmz_save(it, keep);
}
static void dmz_stash_think(Ctx *c, int id) {   /* 0x4070928, any client: outside the weapon-map workers */
    dmz_guest_think(c);
    uint64_t ent = dmz_grant_ent; if (!ent || !rt_dmz_exfil_n) return;
    if (BR_RD32(ent + 0x1d0) <= 0) { dmz_grant_ent = 0; return; }
    dmz_stash(c, ent, dmz_grant_alive, -1);
}
static void dmz_dead_drop(Ctx *c, uint64_t ps) {
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0), entries = map ? BR_RD64(map + 8) : 0; if (!entries) return;
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
    char names[4][40] = { "", "", "", "" }; int named = 0;
    { const char *q = dmz_cur_names; for (int j = 0; j < 4 && *q; j++) { const char *e = strchr(q, ','); size_t m = e ? (size_t)(e - q) : strlen(q); char t[40];
        if (m > 39) m = 39; memcpy(t, q, m); t[m] = 0; dmz_clean(names[j], t, 40); named = j + 1; if (!e) break; q = e + 1; } }
    if (!named) named = 3;
    DMZ_LOCK(1); static DmzItem it[DMZ_ITEMS]; int n = dmz_load(it), g = 0, sent = 0;
    static uint8_t tw[3][0x60]; int nt = 0;
    for (int i = 0; i < 15 && g < named && g < 3; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
        uint64_t o = br_inv(entries, h); uint16_t wid = BR_RDU16(o); int k = wid ? br_weapon_class(c, o) : 0;
        if (!wid || !sv_gun_class(k)) continue;
        if (g++ == 0 || !brdd_model(wid) || n >= DMZ_ITEMS) continue;   /* the first gun stays in the hands */
        DmzItem *x = &it[n]; memset(x, 0, sizeof *x); x->t = 'G'; x->l = 0; x->wid = wid; x->k = k;
        for (int b2 = 0; b2 < 0x5e; b2++) snprintf(x->hex + 2 * b2, 3, "%02x", *(uint8_t *)(uintptr_t)(o + b2));
        snprintf(x->name, sizeof x->name, "%s", names[g - 1][0] ? names[g - 1] : "GUN"); dmz_wpn_of(o, x->wpn, DMZ_WPN);
        int in = -1; for (int j = 0; j < n && in < 0; j++) if (it[j].t == 'G' && it[j].l == 2 && !strcmp(x->hex, it[j].hex)) in = j;   /* [insure] */
        dmz_unbring(x->hex); if (in >= 0) { x = &it[in]; dmz_home(x); } else n++;
        memset(tw[nt], 0, 0x60); memcpy(tw[nt], (void *)(uintptr_t)o, 0x5e); nt++; sent++;
        fprintf(stderr, "[moremodes] DMZ dead drop: %s (weapon %u) sent to the stash\n", x->name, (unsigned)wid);
    }
    if (sent) { dmz_save(it, n); dmz_file_gen++; for (int i = 0; i < nt; i++) lab_call(c, 0x40aafe4, ps, (uint64_t)(uintptr_t)tw[i], 0, 0); sv_switch_any(c, ps); }
    dd_n = sent;
    fprintf(stderr, "[moremodes] DMZ dead drop: %d gun(s) sent, %d items in the stash\n", sent, n); fflush(stderr);
}
#include "dmz_guest.inc"   /* [dmzguest] */
#include "dmz_operators.inc"   /* [dmzop] operator slots, buy-back, raid XP and perks */
static void sv_allow(int id, uint16_t wid) {
    if (id < 0 || id > 63 || !wid) return;
    for (int j = 0; j < 6; j++) if (sv.allow[id][j] == wid) return;
    for (int j = 0; j < 6; j++) if (!sv.allow[id][j]) { sv.allow[id][j] = wid; return; }
    memmove(&sv.allow[id][1], &sv.allow[id][2], sizeof sv.allow[id][0] * 4); sv.allow[id][5] = wid;
}
/* a human just spawned (step 0 after 0.5 s): loadout guns taken, one random pistol granted; steps 1..10 (every 0.5 s,
 * the first ~5 s of a life): guns that were not granted here or bought (the game's loadout / class change) are taken */
static void sv_spawn_weapons(Ctx *c, uint64_t ent, int id) {
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return;
    int step = sv.spawn_step[id];
    if (step == 0) {
        memset(sv.allow[id], 0, sizeof sv.allow[id]);
        if (!sv.hidden_done) {   /* the pistol(s) of the FIRST spawn loadout of the match (the hidden one, id 104 on Meat,
             * every client carries it but it cannot be held): never a spawn pistol or a shop item. Only the first spawn:
             * later spawns can still hold the pistol granted in the previous life */
            uint64_t map0 = lab_call(c, 0x3f97164, 0, 0, 0, 0), en0 = map0 ? BR_RD64(map0 + 8) : 0; uint16_t lim0 = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
            for (int i = 0; i < 15 && en0; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim0) continue;
                uint64_t o = br_inv(en0, h); uint16_t wid = BR_RDU16(o); if (br_weapon_class(c, o) != 6) continue;
                int dup = 0; for (int q = 0; q < sv.nhidden; q++) if (sv.hidden[q] == wid) dup = 1;
                if (!dup && sv.nhidden < 8) { sv.hidden[sv.nhidden++] = wid; fprintf(stderr, "[surv] spawn-loadout pistol %u excluded\n", (unsigned)wid); fflush(stderr);
                    /* drop it from the lists if a bot's copy got there first */
                    for (int q = 0; q < sv.nloaded; q++) if (sv.loaded[q] == wid) { sv.nloaded--; sv.loaded[q] = sv.loaded[sv.nloaded]; sv.loaded_cls[q] = sv.loaded_cls[sv.nloaded]; memcpy(sv.ldesc[q], sv.ldesc[sv.nloaded], 0x60); q--; }
                    for (int q = 0; q < sv.npdesc; q++) if (*(uint16_t *)sv.pdesc[q] == wid) { sv.npdesc--; memcpy(sv.pdesc[q], sv.pdesc[sv.npdesc], 0x60); q--; } }
            }
        }
        sv_scan_loaded(c);
        /* the pool: named pistols that are loaded here, and the pistols clients carry (by descriptor); random pick */
        uint64_t resolver = BR_RD64(IMG(0x566a038)); static uint8_t pool[24][0x60]; char pname[24][40]; int np = 0;
        for (int j = 0; j < sv.npistols && np < 24 && resolver; j++) { memset(pool[np], 0, 0x60);
            if ((lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)sv.pistols[j], (uint64_t)(uintptr_t)pool[np], resolver, 0) & 0xffffffffu) && *(uint16_t *)pool[np] && sv_is_loaded(*(uint16_t *)pool[np])) {
                wpn_std_parts(pool[np]); snprintf(pname[np], 40, "%s", sv.pistols[j]); np++; } }
        for (int j = 0; j < sv.npdesc && np < 24; j++) { int dup = 0; for (int q = 0; q < np; q++) if (*(uint16_t *)pool[q] == *(uint16_t *)sv.pdesc[j]) dup = 1;
            if (!dup) { memcpy(pool[np], sv.pdesc[j], 0x60); snprintf(pname[np], 40, "weapon %u", (unsigned)*(uint16_t *)sv.pdesc[j]); np++; } }
        sv.hidden_done = 1;
        if (!np) {   /* the bots have not spawned yet: wait (the loadout stays until a pistol can be given) */
            if (!sv.pool_waited && br_now() - sv.spawn_t[id] < 12000) return;   /* only the match's first spawn waits */
            sv.pool_waited = 1;
            /* no bot carries a pistol in this match (Hardhat 2026-12-02): the smallest gun a bot carries instead, SMG first,
             * then shotgun (a carried descriptor, so it is loaded); none at all -> the loadout stays */
            for (int want = 4; want <= 5 && !np; want++)
                for (int q = 0; q < sv.nloaded && np < 24; q++) if (sv.loaded_cls[q] == want) {
                    memcpy(pool[np], sv.ldesc[q], 0x60); snprintf(pname[np], 40, "weapon %u (no bot pistol: class %d)", (unsigned)sv.loaded[q], want); np++; }
            if (!np) { fprintf(stderr, "[surv] client %d: no bot pistol / SMG / shotgun on this map, loadout kept\n", id); fflush(stderr); sv.spawn_step[id] = 99; return; }
        }
        int t = sv_take_guns(c, ps, NULL, 0);
        uint16_t got = 0; int start = np ? rand() % np : 0;
        for (int j = 0; j < np && !got; j++) { int q = (start + j) % np; got = sv_grant(c, ps, pname[q], pool[q]); if (got) snprintf(sv.last_pistol, sizeof sv.last_pistol, "%s", pname[q]); }
        sv_allow(id, got);
        fprintf(stderr, "[surv] client %d spawned: %d loadout guns taken, pistol %s\n", id, t, got ? sv.last_pistol : "(none granted)"); fflush(stderr);
        if (!got) { sv.spawn_step[id] = 99; return; }
    } else {
        int t = sv_take_guns(c, ps, sv.allow[id], 6);
        if (t) {
            fprintf(stderr, "[surv] client %d: %d loadout gun(s) taken again (step %d)\n", id, t, step); fflush(stderr);
            uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0); uint64_t entries = map ? BR_RD64(map + 8) : 0;
            uint16_t cur = BR_RDU16(ps + 0xcb8), lim = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
            if (entries && (!cur || cur >= lim || !sv_gun_class(br_weapon_class(c, br_inv(entries, cur))))) {
                for (int i = 0; i < 15; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
                    uint64_t o = br_inv(entries, h); if (BR_RDU16(o) != sv.allow[id][0]) continue;
                    static uint8_t sw[0x60]; memset(sw, 0, sizeof sw); memcpy(sw, (void *)(uintptr_t)o, 0x5e);
                    uint64_t handler = lab_call(c, 0x3ee98fc, 0, 0, 0, 0); lab_call(c, 0x45a4bfc, map, ps, (uint64_t)(uintptr_t)sw, handler); break; }
            }
        }
    }
    sv.spawn_step[id] = (uint8_t)(step + 1);
}
/* the give queue, on client 0's server frame */
static void sv_give(Ctx *c, uint64_t ent, char *cmd) {
    int seq = atoi(cmd); char kind[32] = "", arg[64] = ""; sscanf(cmd, "%*d %31s %63s", kind, arg);
    /* [debug] "<item>:a:b" passes a / b as the 3rd / 4th argument of the ammo call (equipment charge tests) */
    uint64_t xa = 0, xb = 0; { char *q = strchr(arg, ':'); if (q) { *q = 0; xa = (uint64_t)strtoull(q + 1, &q, 0); if (*q == ':') xb = (uint64_t)strtoull(q + 1, NULL, 0); } }
    uint64_t ps = BR_RD64(ent + 0x168);
    if (!ps || BR_RD32(ent + 0x1d0) <= 0 || BR_RD32(ps + 0x10) != 0) { sv_result(seq, "err", "not alive"); return; }
    if (!strcmp(kind, "health")) {
        int hp = atoi(arg); if (hp < 1) hp = 100; if (hp > 1000) hp = 1000;
        *(volatile int32_t *)(uintptr_t)(ent + 0x1d0) = hp; sv_result(seq, "ok", "health"); return;
    }
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0); uint64_t entries = map ? BR_RD64(map + 8) : 0;
    if (!entries) { sv_result(seq, "err", "no weapon map"); return; }
    if (!strcmp(kind, "ammo")) {
        uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8))); int n = 0;
        for (int i = 0; i < 15; i++) {
            uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
            uint64_t owned = br_inv(entries, h); if (!br_firearm(c, owned)) continue;
            static uint8_t w[0x60]; memset(w, 0, sizeof w); memcpy(w, (void *)(uintptr_t)owned, 0x5e);
            lab_call(c, 0x40ab14c, ps, (uint64_t)(uintptr_t)w, 0, 0); n++;
        }
        char m[32]; snprintf(m, sizeof m, "ammo %d weapons", n); sv_result(seq, n ? "ok" : "err", m); return;
    }
    if (!strcmp(kind, "dropheld") && sv.dev_weapons) {   /* [debug] Drop_Weapon on the held weapon only */
        uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8))), cur = BR_RDU16(ps + 0xcb8);
        if (!cur || cur >= lim) { sv_result(seq, "err", "no held weapon"); return; }
        static uint8_t cw[0x60]; memset(cw, 0, sizeof cw); memcpy(cw, (void *)(uintptr_t)br_inv(entries, cur), 0x5e);
        uint64_t d = lab_call6(c, 0x40ae340, ent, (uint64_t)(uintptr_t)cw, 0, 0, 0, 0);
        sv_place_drop(c, ent, d); sv_track_drop(d); sv_switch_any(c, ps);
        char m[96]; snprintf(m, sizeof m, "dropped %u -> %#llx", (unsigned)*(uint16_t *)cw, (unsigned long long)d); sv_result(seq, "ok", m); return;
    }
    if (!strcmp(kind, "inv") && sv.dev_weapons) {   /* [debug] inventory and tracked drops to the log */
        uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
        fprintf(stderr, "[surv] inv: cur %u alt %u lim %u\n", (unsigned)BR_RDU16(ps + 0xcb8), (unsigned)BR_RDU16(ps + 0xcba), (unsigned)lim);
        for (int i = 0; i < 15; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h) continue;
            uint64_t o = h < lim ? br_inv(entries, h) : 0;
            char hx[0x34 * 2 + 1]; for (int b2 = 0; b2 < 0x34; b2++) snprintf(hx + 2 * b2, 3, "%02x", *(uint8_t *)(uintptr_t)(ps + 0x984 + 0x34 * i + b2));
            fprintf(stderr, "[surv] inv slot %d: handle %u id %u class %d state %s\n", i, (unsigned)h, o ? (unsigned)BR_RDU16(o) : 0, o ? br_weapon_class(c, o) : -1, hx); }
        uint64_t all = sv_gents();
        for (int i = 0; i < sv.ndrops && all; i++) { uint64_t it = all + (uint64_t)sv.drops[i].num * 0x6d8;
            fprintf(stderr, "[surv] drop %d at %.0f %.0f %.0f (t0 %d now %d)\n", sv.drops[i].num, *(float *)(uintptr_t)(it + 0x148), *(float *)(uintptr_t)(it + 0x14c), *(float *)(uintptr_t)(it + 0x150), (int)BR_RD32(it + 0x4a0), br_now()); }
        { float *pf = (float *)(uintptr_t)(ps + 0x40); fprintf(stderr, "[surv] inv: ps pos %.1f %.1f %.1f\n", pf[0], pf[1], pf[2]);
          /* entity offsets holding the player's position (to find the origin fields) */
          for (int o = 0; o + 12 <= 0x6d8; o += 4) { float *e = (float *)(uintptr_t)(ent + o);
              if (e[0] > pf[0] - 2 && e[0] < pf[0] + 2 && e[1] > pf[1] - 2 && e[1] < pf[1] + 2) fprintf(stderr, "[surv] inv: player ent +%#x = %.1f %.1f %.1f\n", o, e[0], e[1], e[2]); } }
        if (sv.ndrops && all) { uint64_t it = all + (uint64_t)sv.drops[sv.ndrops - 1].num * 0x6d8; char line[1200]; int l = 0;
            for (int o = 0; o < 0x300 && l < 1100; o += 4) { float f = *(float *)(uintptr_t)(it + o); if (f != 0 && f > -1e6 && f < 1e6 && (f > 1 || f < -1)) l += snprintf(line + l, sizeof line - l, "%x:%.0f ", o, f); }
            fprintf(stderr, "[surv] inv: last drop floats %s\n", line); }
        { uint64_t o2 = BR_RD64(IMG(0xe7c5a18)), vt2 = o2 ? BR_RD64(o2) : 0;
          if (vt2) fprintf(stderr, "[surv] inv: drop iface vt+0x18 %#llx +0x20 %#llx +0x30 %#llx\n", (unsigned long long)(BR_RD64(vt2 + 0x18) - rt_img_base), (unsigned long long)(BR_RD64(vt2 + 0x20) - rt_img_base), (unsigned long long)(BR_RD64(vt2 + 0x30) - rt_img_base)); }
        fflush(stderr); sv_result(seq, "ok", "inv logged"); return;
    }
    if (!strcmp(kind, "tp") && sv.dev_weapons) {   /* [debug] teleport the host: "<seq> tp x,y,z" */
        float p[3] = { 0, 0, 0 }; if (sscanf(arg, "%f,%f,%f", &p[0], &p[1], &p[2]) != 3) { sv_result(seq, "err", "tp x,y,z"); return; }
        br_teleport(c, ent, p, (float *)(uintptr_t)(ps + 0x2cc)); sv_result(seq, "ok", "teleported"); return;
    }
    if ((!strcmp(kind, "snap") || !strcmp(kind, "diff")) && sv.dev_weapons) {   /* [debug] playerstate snapshot / changed bytes since (charge field search) */
        static uint8_t snap[0x8900]; static int have = 0;
        if (!strcmp(kind, "snap")) { memcpy(snap, (void *)(uintptr_t)ps, sizeof snap); have = 1; sv_result(seq, "ok", "snap"); return; }
        if (!have) { sv_result(seq, "err", "no snap"); return; }
        int n = 0; for (int o = 0; o < (int)sizeof snap && n < 120; o++) { uint8_t v = *(uint8_t *)(uintptr_t)(ps + o); if (v != snap[o]) { fprintf(stderr, "[surv] diff ps+%#x: %u -> %u\n", o, snap[o], v); n++; } }
        fflush(stderr); char m[64]; snprintf(m, sizeof m, "%d bytes changed", n); sv_result(seq, "ok", m); return;
    }
    if (!strcmp(kind, "switchgun") && sv.dev_weapons) {   /* [debug] switch to the first firearm carried */
        if (sv_switch_any(c, ps)) sv_result(seq, "ok", "switched"); else sv_result(seq, "err", "no gun"); return;
    }
    if (!strcmp(kind, "spawnpistol") && sv.dev_weapons) {   /* [debug] run the spawn routine now */
        int id0 = *(int16_t *)(uintptr_t)ent; sv.spawn_step[id0] = 0; sv_spawn_weapons(c, ent, id0);
        char m[96]; snprintf(m, sizeof m, "pistol %s", sv.last_pistol); sv_result(seq, "ok", m); return;
    }
    if (!strcmp(kind, "weapon") || !strcmp(kind, "weaponid") || !strcmp(kind, "equipment") || !strcmp(kind, "resolve")) {
        static uint8_t w[0x60]; memset(w, 0, sizeof w);
        /* weaponid <id>: the exact descriptor (weapon + attachments) a client carries on this map. Granting the resolved
         * base weapon by name crashed the server even for a weapon the bots carry (2026-12-02: WSP Swarm 208 by name ->
         * Com_Error in 0x40ee7c0 -> 0x46d55c0, "Server Disconnected", access violation 0x25f656c), while granting a
         * carried descriptor works (spawn pistols): only the carried variant's assets are loaded. */
        int byid = !strcmp(kind, "weaponid");
        if (byid) {
            sv_scan_loaded(c); unsigned want = (unsigned)strtoul(arg, NULL, 10); int f = -1;
            for (int i = 0; i < sv.nloaded; i++) if (sv.loaded[i] == want) f = i;
            if (f < 0) { char m[96]; snprintf(m, sizeof m, "weapon %u not carried on this map", want); sv_result(seq, "err", m); return; }
            memcpy(w, sv.ldesc[f], 0x5e); strcpy(kind, "weapon");
        } else {
            uint64_t resolver = BR_RD64(IMG(0x566a038)); if (!resolver) { sv_result(seq, "err", "no resolver"); return; }
            if (!(lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)arg, (uint64_t)(uintptr_t)w, resolver, 0) & 0xffffffffu) || !*(uint16_t *)w) {
                char m[96]; snprintf(m, sizeof m, "unknown %s", arg); sv_result(seq, "err", m); return; }
            wpn_std_parts(w);
        }
        int cls = br_weapon_class(c, (uint64_t)(uintptr_t)w);
        if (!strcmp(kind, "resolve")) { sv_scan_loaded(c); char m[96]; snprintf(m, sizeof m, "%s class %d id %u", arg, cls, (unsigned)*(uint16_t *)w); sv_result(seq, "ok", m); return; }
        if (!strcmp(kind, "weapon")) { sv_scan_loaded(c); if (!sv_is_loaded(*(uint16_t *)w)) { char m[96]; snprintf(m, sizeof m, "not loaded on this map %s", arg); sv_result(seq, "err", m); return; } }
        /* equipment: no new grant (granting into full slots killed the server, 2026-12-02 test); an item the player
         * already carries gets its charges refilled */
        if (!strcmp(kind, "equipment")) {
            uint16_t want = *(uint16_t *)w, lim = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
            for (int i = 0; i < 15; i++) {
                uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim || h != want) continue;
                uint64_t owned = br_inv(entries, h); if (!owned) continue;
                static uint8_t ow[0x60]; memset(ow, 0, sizeof ow); memcpy(ow, (void *)(uintptr_t)owned, 0x5e);
                lab_call(c, 0x40ab14c, ps, (uint64_t)(uintptr_t)ow, 0, 0);
                char m[96]; snprintf(m, sizeof m, "%s refilled", arg); sv_result(seq, "ok", m); return;
            }
            /* offhands are not in that list: the ammo call on the resolved item (the Lua only sends items the player carries
             * and checks the charges afterwards) */
            uint64_t rv = lab_call(c, 0x40ab14c, ps, (uint64_t)(uintptr_t)w, xa, xb);
            char m[96]; snprintf(m, sizeof m, "%s ammo call (%llu,%llu) -> %#llx", arg, (unsigned long long)xa, (unsigned long long)xb, (unsigned long long)rv); sv_result(seq, "ok", m); return;
        }
        /* weapon: granting a third weapon (both slots full, as in every MP loadout) crashed the server thread
         * ("Server Disconnected", access violation) in the 2026-12-02 test: refused until a take-weapon path is known */
        if (!strcmp(kind, "weapon") && !byid && !sv.dev_weapons) { sv_result(seq, "err", "unsupported (by name: dev only)"); return; }
        if (!strcmp(kind, "weapon")) {
            /* [survival, UNTESTED] like the engine's weapon pickup with full slots (0x40abdc8): the held firearm is dropped
             * as a world pickup with Drop_Weapon 0x40ae340(ent, weapon, 0, 0, 0) (spawns the item 0x40adf88, takes the
             * weapon 0x40aafe4; the engine recycles old drops by count, ring at level+0xfb80), then the grant, ammo and
             * switch as the Lab BR bot code. survival/FINDINGS-weapons.md */
            uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8))); int nfire = 0;
            for (int i = 0; i < 15; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
                uint64_t o = br_inv(entries, h); int k = br_weapon_class(c, o); if ((k >= 1 && k <= 6) || k == 8) nfire++;
                if (BR_RDU16(o) == *(uint16_t *)w) { char m[96]; snprintf(m, sizeof m, "already carried %s", arg); sv_result(seq, "err", m); return; } }
            uint64_t dropped = 0;
            if (nfire >= 2) {
                uint16_t cur = BR_RDU16(ps + 0xcb8); uint64_t co = (cur && cur < lim) ? br_inv(entries, cur) : 0; int ck = co ? br_weapon_class(c, co) : 0;
                if (!co || !((ck >= 1 && ck <= 6) || ck == 8)) { sv_result(seq, "err", "hold a gun to swap"); return; }
                static uint8_t cw[0x60]; memset(cw, 0, sizeof cw); memcpy(cw, (void *)(uintptr_t)co, 0x5e);
                dropped = lab_call6(c, 0x40ae340, ent, (uint64_t)(uintptr_t)cw, 0, 0, 0, 0);
                fprintf(stderr, "[surv] dropped held weapon %u -> item entity %#llx\n", (unsigned)*(uint16_t *)cw, (unsigned long long)dropped); fflush(stderr);
                sv_place_drop(c, ent, dropped); sv_track_drop(dropped);
                map = lab_call(c, 0x3f97164, 0, 0, 0, 0); entries = map ? BR_RD64(map + 8) : 0;
                if (!entries) { sv_result(seq, "err", "no weapon map after drop"); return; }
            }
        }
        uint64_t wp = (uint64_t)(uintptr_t)w;
        if (!(lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) || (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) < 0) {
            char m[96]; snprintf(m, sizeof m, "rejected %s", arg); sv_result(seq, "err", m); return; }
        lab_call(c, 0x40ab14c, ps, wp, 0, 0);
        if (!strcmp(kind, "weapon")) { uint64_t handler = lab_call(c, 0x3ee98fc, 0, 0, 0, 0); lab_call(c, 0x45a4bfc, map, ps, wp, handler);
            sv_allow(*(int16_t *)(uintptr_t)ent, *(uint16_t *)w); }
        char m[96]; snprintf(m, sizeof m, "%s class %d", arg, cls); sv_result(seq, "ok", m); return;
    }
    sv_result(seq, "err", "unsupported");
}
/* [w452 diag] WZM_W452_TRACE=1: in a match (client 0, server frame) the registered weapons are logged once: how many,
 * the new ones by name, and the resolver's answer for the new guns of wzm_w452_names.txt and one 3.10 gun */
static volatile int w452_rearm = 0;   /* the map's weapon list was served: log again */
static void lab_w452_diag(Ctx *c, uint64_t ent) {
    static int trace = -1; if (trace < 0) { const char *e = getenv("WZM_W452_TRACE"); trace = e && *e == '1'; }
    if (!trace || !ent || *(int16_t *)(uintptr_t)ent != 0) return;
    static int calls = 0, done = 0; if (w452_rearm) { w452_rearm = 0; calls = 0; done = 0; }
    if (done || ++calls < 2000) return;
    done = 1;
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8))); int nt = 0;
    for (unsigned w = 1; w < lim; w++) { const char *n = sv_weapon_name((uint16_t)w);
        if (strncmp(n, "t10_", 4) == 0) { fprintf(stderr, "[w452] registered weapon %u %s\n", w, n); nt++; } }
    fprintf(stderr, "[w452] registered weapons: %u (new %d)\n", (unsigned)lim, nt);
    uint64_t resolver = BR_RD64(IMG(0x566a038));
    static const char *probe[] = { "iw9_ar_akilo74_mp", "iw9_ar_akilo74_mp+rec_akilo74", "t10_ar_p02_aking74_mp",
                                   "t10_ar_p02_aking74_mp+t10_rec_aking74", "t10_ar_p02_aking74_mp+t10_bar_ar_p02+t10_mag_ar_p02" };
    for (unsigned i = 0; i < sizeof probe / sizeof *probe && resolver; i++) {
        static uint8_t w[0x60]; memset(w, 0, sizeof w);
        uint64_t ok = lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)probe[i], (uint64_t)(uintptr_t)w, resolver, 0);
        char hx[0x60 * 2 + 1]; for (int k = 0; k < 0x5e; k++) snprintf(hx + 2 * k, 3, "%02x", w[k]);
        fprintf(stderr, "[w452] resolve %s -> %llu id %u desc %s\n", probe[i], (unsigned long long)(ok & 0xffffffff), (unsigned)*(uint16_t *)w, hx);
    }
    {   static const char *an[][2] = { {"60", "t10_ar_p02_aking74_mp"}, {"60", "iw9_ar_akilo74_mp"}, {"79", "ncs_wep_wzm_bo6test_list7"},
                                         {"79", "ncs_wep_global_stream_mp"}, {"79", "ncs_wep_level"} };
        for (unsigned i = 0; i < sizeof an / sizeof *an; i++) {
            uint64_t h = lab_call(c, 0xfc2274, (uint64_t)atoi(an[i][0]), (uint64_t)(uintptr_t)an[i][1], 0, 0);
            fprintf(stderr, "[w452] asset %s %s -> %#llx", an[i][0], an[i][1], (unsigned long long)h);
            if (h && an[i][0][1] == '9') fprintf(stderr, " type %u group %u count %u", *(uint32_t *)(uintptr_t)(h + 8), *(uint32_t *)(uintptr_t)(h + 0xc), *(uint32_t *)(uintptr_t)(h + 0x14));
            fprintf(stderr, "\n");
        }
        uint64_t pool = lab_call(c, 0x22eb2c8, 79, 0, 0, 0);
        if (pool) fprintf(stderr, "[w452] netconst pool %#llx count field %u\n", (unsigned long long)pool, *(uint32_t *)(uintptr_t)(pool + 0xb8));
    }
    uint64_t ps = BR_RD64(ent + 0x168);
    if (ps) { char b[200]; int l = 0; for (int i = 0; i < 15; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (h) l += snprintf(b + l, sizeof b - l, "%u ", h); }
        fprintf(stderr, "[w452] client 0 weapons: %s(held %u)\n", l ? b : "", (unsigned)BR_RDU16(ps + 0xcb8)); }
    fflush(stderr);
}
static void sv_client(Ctx *c, uint64_t ent) {
    int id = *(int16_t *)(uintptr_t)ent; if (id < 0 || id > 63) return;
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return;
    int now = br_now();
    if (sv.want_reset || now < sv.last_clock) sv_reset();   /* requested, or a new map */
    sv.last_clock = now;
    int team = *(uint8_t *)(uintptr_t)(ps + 0x7bfc), hp = BR_RD32(ent + 0x1d0), pm = BR_RD32(ps + 0x10);
    /* the engine puts the host on team 1 or 2 at random, so a Survival match has bots on BOTH teams (defaultLua.lua):
     * the enemies are the bots on the other team, the bots on the host's team are held parked for the whole match.
     * (Moving the host by writing ps+0x7bfc was tried: the game's scripts / HUD still treated the bots as team mates.) */
    int alive = hp > 0 && pm == 0;
    if (id == 0) sv.human_team = team;
    sv.team[id] = (uint8_t)team; sv.seen[id] = 1;
    int human = sv.human_team && team == sv.human_team && id < sv.humans;
    int allybot = sv.human_team && team == sv.human_team && id >= sv.humans;
    /* died = health went to 0 (a pm_type change alone, e.g. the loadout menu / spectating at the start, is no death) */
    if (sv.alive[id] && hp <= 0) {
        if (human) { sv.deaths++; if (id == 0) sv.deaths_host++; }
        else if (allybot) { }
        else if (sv.last_att[id] >= 0 && sv.last_att[id] < sv.humans && now - sv.last_t[id] < 5000 && sv.human_team && sv.team[sv.last_att[id]] == sv.human_team) {
            sv.kills++; if (sv.last_att[id] == 0) sv.kills_host++;
        }
        sv.last_att[id] = -1;
    }
    if (human && alive && !sv.alive[id]) { sv.spawn_t[id] = now; sv.spawn_step[id] = 0; }
    if (human && alive && sv.pistol_spawn && sv.spawn_step[id] <= 10 && now - sv.spawn_t[id] >= 500 + 500 * sv.spawn_step[id]) sv_spawn_weapons(c, ent, id);
    sv.alive[id] = (uint8_t)alive;
    if (id == 0) {
        for (int j = 0; j < 3; j++) sv.hpos[j] = *(float *)(uintptr_t)(ps + 0x40 + 4 * j);
        sv.hpos[3] = *(float *)(uintptr_t)(ps + 0x2cc); sv.hpos[4] = *(float *)(uintptr_t)(ps + 0x2d0);
        sv_expire_drops(c);
        if (alive) sv_scan_loaded(c);
    }
    if (id == 0 && sv.nq) {   /* one give per server frame */
        char cmd[96]; sv_lock(); snprintf(cmd, sizeof cmd, "%s", sv.q[0]); memmove(sv.q[0], sv.q[1], sizeof sv.q[0] * 7); sv.nq--; sv_unlock();
        sv_give(c, ent, cmd);
    }
    if (id == 0) {   /* totals over the enemy bots, once per frame */
        int b = 0, a = 0, p = 0;
        for (int i = 1; i < 64; i++) if (sv.seen[i] && sv.team[i] && sv.team[i] != sv.human_team) { b++; if (sv.parked[i]) p++; else if (sv.alive[i]) a++; }
        sv.bots = b; sv.active = a; sv.nparked = p;
    }
    if (human || !sv.human_team || !team) { sv.parked[id] = 0; return; }
    if (!alive) return;
    float *pos = (float *)(uintptr_t)(ps + 0x40);
    if (allybot && !sv.parked[id]) {
        sv.parked[id] = 1; for (int j = 0; j < 3; j++) sv.park[id][j] = pos[j];
        static int n = 0; if (n++ < 50) { fprintf(stderr, "[surv] ally bot %d parked for the match (spawn %.0f %.0f %.0f)\n", id, pos[0], pos[1], pos[2]); fflush(stderr); }
    }
    if (sv.parked[id]) {
        if (!allybot && sv.phase == 0 && sv.active < sv.cap) {   /* released: back where it was parked */
            sv.parked[id] = 0; sv.active++; sv.nparked--;
            br_teleport(c, ent, sv.park[id], (float *)(uintptr_t)(ps + 0x2cc));
            for (int j = 0; j < 3; j++) *(float *)(uintptr_t)(ps + 0x4c + 4 * j) = 0;
            static int n = 0; if (n++ < 200) { fprintf(stderr, "[surv] bot %d released at %.0f %.0f %.0f\n", id, sv.park[id][0], sv.park[id][1], sv.park[id][2]); fflush(stderr); }
            return;
        }
        float p[3] = { sv.park[id][0], sv.park[id][1], sv.park[id][2] - 6000.f };
        br_teleport(c, ent, p, (float *)(uintptr_t)(ps + 0x2cc));
        for (int j = 0; j < 3; j++) *(float *)(uintptr_t)(ps + 0x4c + 4 * j) = 0;
        return;
    }
    if (sv.phase != 0 || sv.active > sv.cap) {   /* park it */
        sv.parked[id] = 1; sv.active--; sv.nparked++;
        for (int j = 0; j < 3; j++) sv.park[id][j] = pos[j];
        static int n = 0; if (n++ < 200) { fprintf(stderr, "[surv] bot %d parked from %.0f %.0f %.0f\n", id, pos[0], pos[1], pos[2]); fflush(stderr); }
    }
}
/* damage hook: 1 = drop the hit */
static int sv_damage(Ctx *c) {
    uint64_t targ = c->x[0], att = c->x[2];
    if (!sv_is_client(targ)) return 0;
    int tid = *(int16_t *)(uintptr_t)targ, tteam = sv_ent_team(targ);
    int aid = sv_is_client(att) ? *(int16_t *)(uintptr_t)att : -1, ateam = aid >= 0 ? sv_ent_team(att) : 0;
    int thuman = sv.human_team && tteam == sv.human_team, ahuman = aid >= 0 && sv.human_team && ateam == sv.human_team;
    if (tid < 64 && sv.parked[tid]) return 1;
    if (aid >= 0 && aid < 64 && sv.parked[aid]) return 1;
    if (aid >= sv.humans && ahuman) return 1;   /* an ally bot (held parked anyway) */
    if (sv.phase != 0 && aid >= 0 && thuman != ahuman) return 1;   /* rest between waves: no fighting */
    int32_t dmg = (int32_t)c->x[5];
    if (thuman && aid >= 0 && !ahuman) dmg = (int32_t)((int64_t)dmg * sv.mul_pl / 100);
    else if (!thuman && ahuman) { dmg = (int32_t)((int64_t)dmg * sv.mul_bot / 100); sv.last_att[tid] = aid; sv.last_t[tid] = br_now(); }
    else return 0;
    if (dmg < 1) dmg = 1;
    c->x[5] = (c->x[5] & ~0xffffffffull) | (uint32_t)dmg;
    return 0;
}
/* ---- [zrounds] ZOMBIE ROUNDS, native half: the same code as Android (tools/android/zrounds.c, see there); the rounds
 * are recomp_lab/wzmZombies.lua ("zr:<key>=<value>" lines, cfg zr={...}). Hooks: per client 0x40789c0 (zr_frame) and
 * the damage function 0x40a4a90 (zr_dmg, the damage argument w5 changed in place; < 1 makes the game drop the hit). */
#define ZR_PC 1
#include "../tools/android/zrounds.c"
int lab_zr_goal_hook(Ctx *c, int set) { if (!zr_goal_keep(c->x[0])) return 0; if (set) c->x[0] = 1; return 1; }   /* rt.c hooks 0x2210f9c, 0x21e9e14 */
int lab_zr_pick_hook(Ctx *c) {   /* rt.c hook 0x21f1528: the bot brain picks its enemy */
    static __thread int in = 0; if (in) return 0;
    int old = 0; zu64 t = zr_pick_side(c->x[0], &old); if (!t) return 0;
    in = 1; rt_call(c, IMG(0x21f1528)); in = 0;
    ZU8(t) = (unsigned char)old; return 1;
}
int lab_zr_far(void) { return zr_st.armed && !zr_st.mp; }   /* main.c script_dvar_zr_far: resting zombies stay in a Rebirth match */
static int zr_press_on(void) { return zr_st.armed && zr_st.on; }
static void zr_press_cmd(Ctx *c, uint64_t client, uint64_t cmd) { (void)c; zr_client_press(client, cmd); }
static void zr_cmd(const char *s) {
    static const char *const K[] = { "on", "armed", "phase", "cap", "budget", "mulpl", "mulz", "lives", "infect", "reset", "killmode", "autokill", "arena", "mp", "nofists", "show" };
    const char *e = strchr(s, '='); if (!e) return;
    for (int k = 0; k < (int)(sizeof K / sizeof K[0]); k++) if ((size_t)(e - s) == strlen(K[k]) && !strncmp(s, K[k], (size_t)(e - s))) {
        zr_set(k, atoi(e + 1));
        if (k != 3 && k != 4 && k != 5 && k != 6) { fprintf(stderr, "[zr] %s\n", s); fflush(stderr); }
        return;
    }   /* zxp=: PC sets the zombie-players dvar itself (main.c script_dvar_zombies) */
}
static const char *const zr_ev_fmt[] = { "", "infect: bot %d killed (squad %d)", "bot %d is a zombie (health %d, after %d ds) at %d %d %d",
    "zombie %d released at %d %d %d (%d left in the round)", "zombie %d down by client %d after %d ds", "zombie %d died for real (client %d, %d ds after release)",
    "reserve squad %d (bot %d) held under the map", "reserve bot %d parked from %d %d %d", "zombie %d lost, back in at %d %d %d",
    "player %d saved from a lethal hit (health %d, damage %d), lives left %d (attacker %d)",
    "arena at %d %d %d, radius %d", "player %d: health %d, move type %d, downed %d, lives %d at %d %d", "player %d held at the arena wall (%d %d)", "fists taken from bot %d (weapon %d): zombies only punch", "player %d hit by client %d (kind %d): damage %d -> %d, health %d, lives %d", "fists found in the kit of zombie %d (weapon %d, weapon number %d): MP zombies only punch",
    "DEBUG new thread %d for %d (seen %d times on the first)", "zombie %d presses melee (distance squared %d)", "DEBUG melee check runs for zombie %d", "DEBUG melee: %d presses (distance squared %d)",
    "zombie %d punches (damage %d, punch %d)", "zombie %d gets the zombie skin (model index %d, skin %d; -1 = model missing, skins off)",
    "DEBUG hit on %d by %d (damage %d) queued by the game: left as it is", "DEBUG show: zombie %d placed at %d %d %d",
    "zombie %d stood still at %d %d %d and could not reach the player (distance squared: %d thousand)", "a goal for a bot that has left the match was left out (slot %d)" };
/* appends zr={...} before the closing brace of the cfg table; logs the native events */
static void lab_zr_cfg(char *cfg, size_t cap) {
    int v[8]; static int nlog[26];
    while (zr_pop(v)) if (v[0] > 0 && v[0] < (int)(sizeof zr_ev_fmt / sizeof zr_ev_fmt[0]) && v[0] < 26 && nlog[v[0]]++ < 200) {
        fprintf(stderr, "[zr] "); fprintf(stderr, zr_ev_fmt[v[0]], v[1], v[2], v[3], v[4], v[5], v[6], v[7]); fprintf(stderr, "\n"); fflush(stderr); }
    size_t l = strlen(cfg); if (!l || cfg[l - 1] != '}') return;
    l--;
    static const char *const N[] = { "on", "armed", "k", "kh", "downs", "lives", "bots", "zomb", "park", "act", "inf", "wait", "res", "hp", "dead", "bud", "phase", "rel", "hum", "pts", "arena", "mp" };
    int o[32]; int n = zr_get(o);
    int w = snprintf(cfg + l, cap - l, "%szr={", (l > 1 && cfg[l - 1] != '{' && cfg[l - 1] != ',') ? "," : "");
    for (int i = 0; i < n && i < (int)(sizeof N / sizeof N[0]) && w > 0 && l + (size_t)w < cap; i++) w += snprintf(cfg + l + w, cap - l - w, "%s%s=%d", i ? "," : "", N[i], o[i]);
    if (w > 0 && l + (size_t)w + 2 < cap) { cfg[l + w] = '}'; cfg[l + w + 1] = '}'; cfg[l + w + 2] = 0; } else cfg[l] = '}';
}
/* [svtime] server timing (2026-12-11, "Warzone feels like high ping with bots"): the per-client hook 0x40789c0 runs on the
 * server thread inside each server frame; a new level time = a new frame. Every 30 s (with [debug] svtime != 0, default on
 * in dev builds) one line: frames, server speed (level ms per real ms), how far frames were late against real time (spread of
 * real - level time in the window), the longest gap between two frames and how many gaps were over 75 ms. A gap of
 * 100+ ms means the client got no snapshot for that long: felt as lag / rubber-banding. */
static double sv_cpu_ms(void) {   /* CPU time of the calling (server) thread */
#ifdef _WIN32
    FILETIME a, b, k, u; if (!GetThreadTimes(GetCurrentThread(), &a, &b, &k, &u)) return 0;
    return (double)(((uint64_t)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((uint64_t)u.dwHighDateTime << 32 | u.dwLowDateTime)) / 1e4;
#else
    struct timespec ts; clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts); return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
#endif
}
static double sv_wall_ms(void) { struct timespec ts; timespec_get(&ts, TIME_UTC); return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6; }
/* [botbudget] Many bots take more time than a server frame has (2026-12-19, Luka: "performance inside dmz as it feels like
 * high ping"): 64 DMZ grunts = 70 ms of work for a 50 ms frame, so the match ran at 70 % speed, the 150-player Verdansk at 23 %.
 * About 60 % of that is the bots' thinking and moving. The engine has a budget for it that is off by default (bot frame
 * 0x21eb314, dvars at 0xbec95a0.. = on, 0xbec95b0 / b8 = least / most ms per frame, 0xbec95c0 = 30 frames at most without
 * a turn): bots near a human and bots that waited long come first, the others keep their place for this frame. It is
 * switched on with more than 16 bots, and the ms follow the server's speed (level ms per real ms, over about a second): behind = a
 * quarter less, three seconds in time = a little more. (The thread's CPU time is no measure: the engine moves this work between threads.)
 * A bot that had no turn for a while does not make up for that time (bot_budget_cmd), else its movement costs the same.
 * [perf] bot_budget=0 switches it off. */
static volatile float bot_budget_ms;   /* 0 = off */
static void bot_budget(int lt) {
    static int on = -1, lt0, good; static double w0; static float b = 4.f;
    if (on < 0) { extern const char *rt_setting(const char *, const char *, const char *); const char *v = rt_setting("perf", "bot_budget", "1"); on = !(v && atoi(v) == 0); }
    if (!on) return;
    if (lt >= lt0 && lt - lt0 < 1000) return;
    int nb = 0; for (int i = 0, m = brd_maxc(); i < m; i++) if (brd_is_bot(i)) nb++;
    double w = sv_wall_ms(); int ok = lt0 && lt > lt0 && lt - lt0 < 5000 && w > w0; double sp = ok ? (double)(lt - lt0) / (w - w0) : 1.0; lt0 = lt; w0 = w;
    uint64_t den = BR_RD64(IMG(0xbec95a0)), dmin = BR_RD64(IMG(0xbec95b0)), dmax = BR_RD64(IMG(0xbec95b8)); if (!den || !dmin || !dmax) return;
    int want = nb > 16;
    if (want) { if (sp < 0.95) { b *= 0.75f; good = 0; } else if (ok && ++good >= 3) { b *= 1.1f; good = 0; } if (b < 2.5f) b = 2.5f; if (b > 12.f) b = 12.f;
        *(volatile float *)(uintptr_t)(dmin + 0x28) = b; *(volatile float *)(uintptr_t)(dmax + 0x28) = b; }
    if (want || bot_budget_ms > 0.f) *(volatile uint8_t *)(uintptr_t)(den + 0x28) = (uint8_t)want;
    if (want != (bot_budget_ms > 0.f)) { fprintf(stderr, "[botbudget] %s (%d bots)\n", want ? "on" : "off", nb); fflush(stderr); if (!want) b = 4.f; }
    bot_budget_ms = want ? b : 0.f;
}
static void bot_budget_cmd(uint64_t client, const uint8_t *cmd) {
    if (!(bot_budget_ms > 0.f) && !dgs_any) return;
    uint64_t bot = BR_RD64(client + 0x6b0), ent = bot ? BR_RD64(bot) : 0, ps = ent ? BR_RD64(ent + 0x168) : 0; if (!ps) return;
    static const int co[3] = { 0x24, 0x18, 0x28 };   /* as the engine's own "no turn for this client" 0x4072bd8 does it */
    for (int i = 0; i < 3; i++) { volatile int32_t *t = (volatile int32_t *)(uintptr_t)(ps + 4 * (uint64_t)i); int ct = *(const int32_t *)(cmd + co[i]);
        if (ct - *t > 150) { *t = ct - 100; *(volatile int32_t *)(uintptr_t)(ps + 0x1bf4 + 4 * (uint64_t)i) = ct - 100; } }
}
static void sv_timing(void) {
    static int on = -1, last = -1, lt0, nfr, nlate, nlog; static double w0, wlast, wwin, lagmin, lagmax, gapmax, cpu0; static int gh[7], sh[4];
    if (on < 0) { extern const char *rt_setting(const char *, const char *, const char *); const char *v = rt_setting("debug", "svtime", WZM_DEV ? "1" : "0"); on = v && atoi(v) != 0; }
    if (!on) return;
    int lt = br_now(); if (lt == last) return;
    double w = sv_wall_ms();
    if (last < 0 || lt < last || lt - last > 5000) { last = lt; lt0 = lt; w0 = w; wlast = w; wwin = w; lagmin = 1e9; lagmax = -1e9; gapmax = 0; nfr = 0; nlate = 0; cpu0 = sv_cpu_ms(); return; }
    double gap = w - wlast, lag = (w - w0) - (double)(lt - lt0);
    if (gap > gapmax) gapmax = gap; if (gap > 75.0) nlate++;
    gh[gap < 30 ? 0 : gap < 45 ? 1 : gap < 60 ? 2 : gap < 75 ? 3 : gap < 100 ? 4 : gap < 150 ? 5 : 6]++;
    { int st = lt - last; sh[st <= 34 ? 0 : st <= 50 ? 1 : st <= 100 ? 2 : 3]++; }
    if (lag < lagmin) lagmin = lag; if (lag > lagmax) lagmax = lag;
    nfr++; last = lt; wlast = w;
    if (w - wwin >= 30000.0) {
        double sp = (double)(lt - lt0) / (w - w0) * 100.0, cpu = sv_cpu_ms(), busy = (cpu - cpu0) / (w - wwin) * 100.0; cpu0 = cpu;
        if (nlog++ < 400) { fprintf(stderr, "[svtime] last 30 s: %d frames, server speed %.0f%%, frames late by up to %.0f ms (spread), longest gap %.0f ms, gaps over 75 ms %d; gaps ms <30/45/60/75/100/150/more %d/%d/%d/%d/%d/%d/%d; level steps <=34/50/100/more %d/%d/%d/%d; server thread %.0f%%, bot budget %.1f ms, %d grunts asleep\n",
            nfr, sp, lagmax - lagmin, gapmax, nlate, gh[0], gh[1], gh[2], gh[3], gh[4], gh[5], gh[6], sh[0], sh[1], sh[2], sh[3], busy, (double)bot_budget_ms, dgs_count()); fflush(stderr); }
        lt0 = lt; w0 = w; wwin = w; lagmin = 1e9; lagmax = -1e9; gapmax = 0; nfr = 0; nlate = 0; memset(gh, 0, sizeof gh); memset(sh, 0, sizeof sh);
    }
}
/* [ftue] The tutorial (mp_mgl_ftue_downtown) is a small town with nothing around it. Its script keeps the BR intro on
 * (72a1bb2fb20cbdba: br_infils_disabled = 0), and offline that intro flies the players in a heli on a path laid out for
 * the whole map box (random, ~180 000 units long) that usually misses the town: nobody jumps, the heli ejects everyone at
 * the end of its path over nothing, and they fall for ever (log 2026-12-16: z -217 000 after 2 min). Here, per client:
 *   - leaving the heli (pm_type 1 -> 0 high up): put 4000 units above the tutorial's start spot (20980 -7872 -365,
 *     3218324da667674a), so the skydive ends in the town, next to the first "move here" marker;
 *   - a fall below the map (z under -8000): put back on the start spot.
 * Dev: [debug] ftue_dump = 1 logs the host's position / view / pm_type / health about every 2 s, and wzm_tp.txt "x y z
 * [pitch yaw]" next to wzm.exe teleports the host there. */
static volatile int ftue_live;
static void ftue_client(Ctx *c, uint64_t ent) {
    static const float spot[3] = { 20980.f, -7872.f, -365.f };
    static int dump = -1, fr, lastpm[64], nlog;
    if (dump < 0) { extern int rt_setting_int(const char *, const char *, int); dump = rt_setting_int("debug", "ftue_dump", 0) == 1; }
    if (!ent) return;
    int id = *(int16_t *)(uintptr_t)ent; if (id < 0 || id >= 64) return;
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return;
    float *q = (float *)(uintptr_t)(ps + 0x40), *v = (float *)(uintptr_t)(ps + 0x4c);
    int pm = BR_RD32(ps + 0x10), was = lastpm[id]; lastpm[id] = pm + 1;   /* 0 = not seen yet */
    float to[3] = { 0, 0, 0 }; const char *why = NULL;
    if (pm == 0 && was == 2 && q[2] > 5000.f) { to[0] = spot[0] + (float)(id % 4) * 160.f; to[1] = spot[1] + (float)(id / 4 % 4) * 160.f; to[2] = spot[2] + 4000.f; why = "left the heli: over the town"; }
    else if (pm == 0 && q[2] < -8000.f && BR_RD32(ent + 0x1d0) > 0) { to[0] = spot[0] + (float)(id % 4) * 120.f; to[1] = spot[1]; to[2] = spot[2] + 60.f; why = "fell below the map: back on the start spot"; }
    if (why) {
        float ang[3] = { *(float *)(uintptr_t)(ps + 0x2cc), *(float *)(uintptr_t)(ps + 0x2d0), 0 };
        br_teleport(c, ent, to, ang); for (int j = 0; j < 3; j++) v[j] = 0;
        if (nlog++ < 40) { fprintf(stderr, "[ftue] client %d %s (%.0f %.0f %.0f)\n", id, why, to[0], to[1], to[2]); fflush(stderr); }
        return;
    }
    if (!dump) return;
    /* dev: while wzm_aim.txt exists the host's view follows the nearest living client within 4000 units that the file
     * does not list (client numbers: list the squad mate), so the shooting steps can be done from scripts */
    static float cpos[64][3]; static int chp[64], cfr[64];
    cpos[id][0] = q[0]; cpos[id][1] = q[1]; cpos[id][2] = q[2]; chp[id] = BR_RD32(ent + 0x1d0); cfr[id] = fr;
    if (id != 0) return;
    if (fr % 2 == 0) { static int aim = 0; static int chk;
        static char skip[64];
        if (++chk % 15 == 0) { FILE *a = fopen("wzm_aim.txt", "rb"); aim = a != NULL; memset(skip, 0, sizeof skip);
            if (a) { int k; while (fscanf(a, "%d", &k) == 1) { if (k >= 0 && k < 64) skip[k] = 1;
                    if (k == -1 && chk % 150 == 0) for (int j = 1; j < 64; j++) if (cfr[j]) { fprintf(stderr, "[ftue] client %d at %.0f %.0f %.0f hp %d age %d\n", j, cpos[j][0], cpos[j][1], cpos[j][2], chp[j], fr - cfr[j]); fflush(stderr); } }
                fclose(a); } }
        if (aim) { int best = -1; float bd = 4000.f * 4000.f; static int lastbest = -1;
            for (int k = 1; k < 64; k++) { if (skip[k] || chp[k] <= 0 || fr - cfr[k] > 8) continue;
                float dx = cpos[k][0] - q[0], dy = cpos[k][1] - q[1], dz = cpos[k][2] - q[2], d = dx * dx + dy * dy + dz * dz;
                if (d < bd) { bd = d; best = k; } }
            if (best != lastbest) { lastbest = best; if (best > 0) { fprintf(stderr, "[ftue] aim at client %d (%.0f %.0f %.0f)\n", best, cpos[best][0], cpos[best][1], cpos[best][2]); fflush(stderr); } }
            if (best > 0) { float dx = cpos[best][0] - q[0], dy = cpos[best][1] - q[1], dz = (cpos[best][2] + 40.f) - (q[2] + 60.f);
                float ang[3] = { -atan2f(dz, sqrtf(dx * dx + dy * dy)) * 57.29578f, atan2f(dy, dx) * 57.29578f, 0 }, here[3] = { q[0], q[1], q[2] };
                br_teleport(c, ent, here, ang); } } }
    if (++fr % 40 == 0) { fprintf(stderr, "[ftue] host %.0f %.0f %.0f v %.0f %.0f %.0f view %.0f %.0f pm %d hp %d\n", q[0], q[1], q[2], v[0], v[1], v[2], *(float *)(uintptr_t)(ps + 0x2cc), *(float *)(uintptr_t)(ps + 0x2d0), pm, BR_RD32(ent + 0x1d0)); fflush(stderr); }
    if (fr % 10 == 0) { FILE *f = fopen("wzm_tp.txt", "rb");
        if (f) { float t[5] = { 0, 0, 0, 0, 0 }; int k = fscanf(f, "%f %f %f %f %f", &t[0], &t[1], &t[2], &t[3], &t[4]); fclose(f); remove("wzm_tp.txt");
            if (k >= 3) { float ang[3] = { *(float *)(uintptr_t)(ps + 0x2cc), *(float *)(uintptr_t)(ps + 0x2d0), 0 };
                if (k == 5) { ang[0] = t[3]; ang[1] = t[4]; }
                br_teleport(c, ent, t, ang); for (int j = 0; j < 3; j++) v[j] = 0;
                fprintf(stderr, "[ftue] tp host to %.0f %.0f %.0f\n", t[0], t[1], t[2]); fflush(stderr); } } }
}
/* [ftue] With the BR intro off, the end of the warm-up "spawns" the players where they stand (75377e59f5becac8
 * forcespawnplayers) and takes their guns for a parachute drop that never comes (parachutetakeweaponscb): the
 * tutorial's pistol (iw9_pi_golf17_mp, 3218324da667674a) went. Bot think (main thread, like the BR starter guns): once
 * the host has had a gun and holds none any more, the pistol is given back (up to 3 times in 15 s, as the take runs a
 * while). The hands stay empty until the rifle on the crate is picked up: the game's own switch to fists holds them
 * (a server-side switch to the pistol does not show); the pistol is the second weapon after that, as in the release. */
static void ftue_pistol(Ctx *c) {
    static int state, last = -1, t0, gives; int now = br_now();
    if (now < last) { state = 0; gives = 0; } last = now;   /* level clock back = new match */
    if (state == 3) return;
    uint64_t all = BR_RD64(BR_RD64(IMG(0x56579d0))); if (!all) return;
    uint64_t ps = BR_RD64(all + 0x168); if (!ps || BR_RD32(all + 0x1d0) <= 0 || BR_RD32(ps + 0x10) != 0) return;
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0); if (!map) return;
    uint64_t entries = BR_RD64(map + 8); if (!entries) return;
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
    for (int i = 0; i < 15; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i);
        if (h && h < lim && br_firearm(c, br_inv(entries, h))) { if (!state) state = 1; else if (state == 2 && gives && now - t0 > 15000) state = 3; return; } }
    if (state == 1) { state = 2; t0 = now + 1500; return; }   /* the guns were just taken: give it back in 1.5 s (the take runs a while) */
    if (state != 2 || now < t0 || gives >= 3) return;
    gives++; t0 = now;
    uint64_t resolver = BR_RD64(IMG(0x566a038)); if (!resolver) return;
    static uint8_t w[0x60]; static const char pistol[] = "iw9_pi_golf17_mp"; memset(w, 0, sizeof w);
    uint64_t wp = (uint64_t)(uintptr_t)w;
    if (!(lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)pistol, wp, resolver, 0) & 0xffffffffu) || wpn_std_parts(w) < 0 ||
        !(lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) || (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) < 0) {
        fprintf(stderr, "[ftue] pistol not given back\n"); fflush(stderr); return; }
    lab_call(c, 0x40ab14c, ps, wp, 0, 0);
    lab_call(c, 0x45a4bfc, map, ps, wp, lab_call(c, 0x3ee98fc, 0, 0, 0, 0));
    fprintf(stderr, "[ftue] the warm-up end took the tutorial pistol: given back (%d)\n", gives); fflush(stderr);
}
static int lab_run_chunk(Ctx *c, uint64_t L, const char *src, char *out, size_t n);
#include "rain_mood.inc"   /* [rain] Rebirth Island rain mood (vision suffix _rain) */
#include "winter_snow.inc"   /* [winter] falling snow on the winter Nuketown */
#include "winter_maps.inc"   /* [wintermaps] snowy Rebirth Island and Verdansk */
/* [goalq] 0x2e7ee64(vm) called by the server frame (return address 0x40b9238): server thread, no script running */
void lab_brd_goals(Ctx *c) {
    if (c->x[30] != IMG(0x40b9238)) return;
    if (zr_st.armed && zr_st.on) { BrSave z1; br_save(c, &z1); zr_flush(c); br_load(c, &z1); }   /* [zrounds] queued zombie moves / AI goals */
    if (!goalq_n) return;
    static __typeof__(goalq[0]) q[512];
    while (InterlockedExchange(&goalq_l, 1)) YieldProcessor();
    int n = goalq_n; memcpy(q, goalq, sizeof q[0] * n); goalq_n = 0;
    InterlockedExchange(&goalq_l, 0);
    BrSave sb; br_save(c, &sb); uint64_t t = lab_now_ms();
    for (int i = 0; i < n; i++) {
        uint64_t ps, bot = t - q[i].ms < 2000 && brd_alive(q[i].id, &ps) ? brd_bot(q[i].id) : 0;
        if (!bot || !BR_RD64(bot)) continue;   /* [goalgone] no entity in its state: a bot that is leaving. Setting or clearing a goal reads entity 0 + 0x1c0: the host crashed (PC Rebirth 2026-12-23); as zr_bs_ok in zrounds.c */
        if (q[i].kind) { lab_call(c, 0x21e9e14, bot, 0, 0, 0); continue; }
        int ok = goalq_set(c, bot, q[i].p, q[i].r, q[i].type);
        if (!ok && q[i].retry) { lab_call(c, 0x21e9e14, bot, 0, 0, 0); ok = goalq_set(c, bot, q[i].p, q[i].r, q[i].type); }
        if (!ok && q[i].type == 4) brb[q[i].id].mode = 0;
    }
    br_load(c, &sb);
}
/* [wmapbusy] (2026-12-25) The bot think 0x4070928 is not always outside the weapon-map workers: ClientSpawn 0x4076eb4 calls it too, and in
 * Resurgence the server spawns a redeployed bot inside its client phase (0x4079f58 -> 0x21bacfc -> 0x4078fd0), with the map's "workers
 * running" byte (+0x70) set. A new weapon handle at that moment stops the match ("Trying to acquire weapon handle while processing weapon
 * map workers"): the Ally's 64-bot Rebirth match ended 3 minutes after the landing, a dropped gun, 502 of 1,023 handles used. So nothing
 * that gives or drops a gun runs then; all of it waits for the next think, which the server frame calls for every bot. */
static int wmap_busy(void) { uint64_t m = BR_RD64(IMG(0xe503e28)); return m && *(volatile uint8_t *)(uintptr_t)(m + 0x70) != 0; }
int lab_br_hook(Ctx *c, uint64_t off) {
    if (off == 0x4070928 && wmap_busy()) {
        static int n; if (brdd_qn && n++ < 20) { fprintf(stderr, "[lab] bot %d spawns while the weapon map is busy: %d gun drop(s) wait\n", (int)(int32_t)c->x[0], brdd_qn); fflush(stderr); }
        return 0; }
    if (off == 0x4070928 && ftue_live) { BrSave sp; br_save(c, &sp); ftue_pistol(c); br_load(c, &sp); }   /* [ftue] pistol back */
    if (off == 0x40789c0 && ftue_live) { BrSave sf; br_save(c, &sf); ftue_client(c, sf.x[0]); br_load(c, &sf); }   /* [ftue] heli exit / fall below the map */
    if (off == 0x4070928 && !sv.on) { BrSave sb; br_save(c, &sb); brr_think(c, (int)(int32_t)sb.x[0]); br_load(c, &sb); }   /* [botrarity] */
    if (off == 0x40789c0 && !sv.on) { BrSave sb; br_save(c, &sb); brr_skins(c, 0); br_load(c, &sb); }
    if (off == 0x40789c0) { BrSave sw; br_save(c, &sw); lab_w452_diag(c, sw.x[0]); br_load(c, &sw); }   /* [w452 diag] */                         /* [botrarity] skins */
    if (zr_st.armed && zr_st.on) {   /* [zrounds] */
        if (off == 0x40a4a90 && c->x[0]) { int d = (int)(int32_t)c->x[5], nd = zr_dmg(c->x[0], c->x[2], d); if (nd != d) c->x[5] = (c->x[5] & ~0xffffffffull) | (uint32_t)nd; }
        else if (off == 0x40789c0) { BrSave z0; br_save(c, &z0); zr_frame(c, z0.x[0]); br_load(c, &z0); }
        else if (off == 0x4070b64 && !br_cfg[0]) { BrSave z1; br_save(c, &z1); zr_botcmd(c, z1.x[0], z1.x[1]); br_load(c, &z1); }   /* MP maps: the BR path below never runs there, so the guns stayed (PC 2026-12-22) */
    }
    if (sv.on) {   /* [survival] */
        if (off == 0x40a4a90) { if (c->x[0] && sv_damage(c)) { c->x[0] = 0; return 1; } }
        else if (off == 0x40789c0) { BrSave s0; br_save(c, &s0); sv_client(c, s0.x[0]); br_load(c, &s0); }
    }
    if (off == 0x40a4a90 && rt_dmz_exfil_n) dop_hit(c);   /* [dmzop] who hit whom, for the raid XP */
    if (off == 0x40a4a90 && rt_dmz_exfil_n && dmz_grunt_damage(c)) return 1;   /* [moremodes] DMZ grunt armour */
    if (off == 0x40a4a90) return 0;
    if (off == 0x40789c0) sv_timing();   /* [svtime] */
    if (off == 0x40789c0 && c->x[0]) { BrSave r; br_save(c, &r); rain_client(c, r.x[0]); br_load(c, &r); }   /* [rain] */
    if (!br_cfg[0]) {   /* normal multiplayer: only the [debug] test helpers, when set */
        static int dbg = -1; if (dbg < 0) { extern int rt_setting_int(const char *, const char *, int);
            dbg = rt_setting_int("debug", "client_dump", 0) == 1 || rt_setting_int("debug", "tp_file", 0) == 1 || rt_setting_int("debug", "bot_front", 0) > 0; }
        if (dbg && off == 0x40789c0 && c->x[0]) { BrSave d; br_save(c, &d); br_debug(c, d.x[0]); br_load(c, &d); }
        return 0;
    }
    BrSave s; br_save(c, &s);
    if (off == 0x40789c0) { br_place(c, s.x[0]); br_load(c, &s); return 0; }
    if (off == 0x4070928) { if (brdd_on()) { brdd_run(c); br_load(c, &s); } if (rt_dmz_exfil_n) { dmz_stash_think(c, (int)(int32_t)s.x[0]); br_load(c, &s); } dmz_grunt_arm(c, (int)(int32_t)s.x[0]); br_load(c, &s); br_arm(c, (int)(int32_t)s.x[0]); br_load(c, &s); br_upgrade(c, (int)(int32_t)s.x[0]); br_load(c, &s); return 0; }
    if (off == 0x4070b64) { uint64_t nc = br_command(c, s.x[0], s.x[1]); br_load(c, &s); if (nc) c->x[1] = nc;
        if (zr_st.armed) { br_save(c, &s); zr_botcmd(c, c->x[0], c->x[1]); br_load(c, &s); }   /* [zrounds] zombies only punch */
        return 0; }
    br_load(c, &s); return 0;
}

const char *lab_match_map(void) { return sv.map; }   /* the map of the match being created / played (main.c dmz_script) */
/* a new match starts: the raid before it is over. Only the DMZ script's own start (main.c dmz_exfil) cleared this, so in a multiplayer match after a
 * hosted raid its raid roles could still count (hits between bots, omni.inc mw_want; code review 2026-12-22) */
static void dmz_match_new(void) { if (rt_dmz_exfil_n) { fprintf(stderr, "[moremodes] DMZ: the raid's state is cleared for the new match\n"); fflush(stderr); } rt_dmz_exfil_n = 0; dmz_grant_ent = 0; }
static void lab_create_match(Ctx *c, const char *map, int squad) {
    dmz_match_new();
    snprintf(sv.map, sizeof sv.map, "%s", map);   /* [survival] buy-station table key */
    { extern void rt_set_cur_map(const char *); rt_set_cur_map(map); }   /* device tier: Verdansk keeps the game's own (rt.c 0x2a340a4) */
    uint64_t saved[32]; memcpy(saved, c->x, sizeof saved);
    lab_call(c, 0x20e5690, 0, 0, 0, 0);
    uint64_t flags = lab_call(c, 0x145c3ac, 0, 0, 0, 0) & 0xffffffffu;
    uint64_t p1 = *(volatile uint64_t *)(uintptr_t)IMG(0x5658b98), p2 = p1 ? *(volatile uint64_t *)(uintptr_t)p1 : 0;
    int32_t max_players = p2 ? *(volatile int32_t *)(uintptr_t)(p2 + 0x28) : 18;
    uint64_t party = lab_call(c, 0x118ca08, 0, 0, 0, 0);
    if (!party) { fprintf(stderr, "[lab] create match: no party object, not created\n"); memcpy(c->x, saved, sizeof saved); return; }
    lab_call(c, 0x119e908, party, 0, 1, 0);
    lab_call6(c, 0x145c9f0, party, 0, 0, flags, (uint64_t)(uint32_t)max_players, 0);
    fprintf(stderr, "[lab] local match lobby created: map %s, squad %d, max players %d, flags %#llx\n", map, squad, max_players, (unsigned long long)flags);
    lab_br_reset(map, squad, max_players);
    fflush(stderr);
    memcpy(c->x, saved, sizeof saved);
}

/* [modeleft] (2026-12-23, online round) a multiplayer start on a hosted lobby makes no local lobby, so nothing cleared what the match before
 * had set: after a DMZ raid or Battle Royale the map (DMZ exfil zones for mp_mgl_escape4), the bot director and placement, the area,
 * the tutorial stayed on. Same as "local-create-match-lobby" does. realistic: "<team 1>:<team 2>" or NULL. */
static void ftue_map(const char *map);
static void lab_mp_match(const char *map, const char *realistic) {
    extern void rt_set_cur_map(const char *), rt_rumble_set(const char *), rt_infil_map(const char *);
    dmz_match_new(); hb_real_parse(realistic);
    snprintf(sv.map, sizeof sv.map, "%s", map); rt_set_cur_map(map);
    rt_rumble_set(NULL); brd_rumble = 0; rt_infil_map(map); ftue_map(map);
    lab_br_reset(map, 2, 12);
    fprintf(stderr, "[lab] online multiplayer start: map %s\n", map); fflush(stderr);
}

/* Handle the one-line result the injected Lua returns each tick: log transitions, act on match creation.
 * ("equipment-save:" goes to the equipment store above.) */
/* Frontend session state [0xba14c08]. The frame loop (0x1447348 / 0x144914c / 0x144c160 via 0x1f6d9ac / 0x1f6d8ac)
 * restarts the frontend 3D scene whenever it is not 5 (or 6); online the UI scripts move it to 5 after sign-in
 * through 0x111ee0c ("enter frontend session": setter 0x1f6d9fc -> 0x1f6d320(5), 0x20a9a78, an event post). Offline nothing does,
 * so the scene looped 1 -> 2 -> 5 -> 1, registering a new stream each time, until the 14-slot stream table was
 * full (DEV ERROR 7215, fatal). Call that routine once the scene has started. WZM_SESSION_FIX=0 off. */
static void lab_session_fix(Ctx *c) {
    static int on = -1, done = 0, tries = 0;
    if (on < 0) { const char *e = getenv("WZM_SESSION_FIX"); on = !(e && !strcmp(e, "0")); }
    if (!on || done) return;
    int sess = *(volatile int32_t *)(uintptr_t)IMG(0xba14c08), scene = *(volatile int32_t *)(uintptr_t)IMG(0xba11cb8);
    if (sess == 5 || sess == 6) { done = 1; return; }
    if (scene < 1) return;
    uint64_t saved[32]; memcpy(saved, c->x, sizeof saved);
    lab_call(c, 0x1f6d9fc, 0, 0, 0, 0);   /* the setter only: 0x111ee0c also posts a synchronous event (0x144224c) that
                                           * waits for the main loop, which deadlocked here inside the Lua tick */
    memcpy(c->x, saved, sizeof saved);
    int now = *(volatile int32_t *)(uintptr_t)IMG(0xba14c08);
    fprintf(stderr, "[lab] frontend session %d -> %d (entered offline; scene state %d)\n", sess, now, scene); fflush(stderr);
    if (now == 5 || now == 6 || ++tries >= 5) done = 1;
}

/* ---- Equipment persistence (what the Lab script's labSaveEquipment / labSavedEquipmentLua do, lab_script.js L5-37) ----
 * defaultLua tracks the profile writes of loadouts, weapons (Gunsmith), operators and customization and hands them over
 * as "equipment-save:[{"group":..,"mode":..,"path":[..],"value":..},..]". Each record is kept by its group / mode / path
 * (a newer value replaces the older one and moves to the end), saved to wzm_equipment.json next to wzm_settings.ini
 * (written to .tmp, then swapped in; the previous file stays as .bak), and given back to every new UI Lua state as
 * ProjectWZMSavedEquipment = {records} in front of defaultLua, which applies them in order at start-up
 * ("persistence-probe:restored=N"). WZM_EQUIP_SAVE=0 off. */
#define EQ_FILE "wzm_equipment.json"
#define EQ_MAX  50000
/* [bo6onoff] While the BO6 set is not in use its guns, attachments, camos and blueprints have no place in the game's lists. Their fields stay
 * in wzm_equipment.json as they are and are not given to the game (held): a weapon slot whose gun or attachment is BO6's as a whole
 * (the game shows its default gun there), any other field alone. What is picked in such a slot meanwhile goes into EQ_OFF_FILE and is
 * used until the set is on again. So nothing of the save is ever lost; EQ_BAK_FILE is a copy of the file from before, all the same. */
#define EQ_OFF_FILE "wzm_equipment_no_bo6.json"
#define EQ_BAK_FILE "wzm_equipment_before_bo6_off.json"
#define EQ_LOST_FILE "wzm_equipment_bo6_left_out.json"   /* [bo6safe] the same while single guns are left out: their slots only */
typedef struct { char *key, *obj; int w; } EqRec;   /* w: 0 in use, 1 held, 2 from EQ_OFF_FILE */
static char **eq_hp; static int eq_nhp; static int lab_w452_held(const char *s), lab_w452_lost(const char *s), w452_nlost;   /* what is held: the start of the keys */
static const char *eq_offf(void) { return w452_nlost ? EQ_LOST_FILE : EQ_OFF_FILE; }
static EqRec *eq_recs; static int eq_n, eq_cap, eq_loaded, eq_dirty_src = 1;
static char *eq_src;                       /* restore prefix + defaultLua */
typedef struct { char *p; size_t n, cap; } EqBuf;
static void eqb_put(EqBuf *b, const char *s, size_t n) {
    if (b->n + n + 1 > b->cap) { size_t c = b->cap ? b->cap : 4096; while (c < b->n + n + 1) c *= 2; b->p = realloc(b->p, c); b->cap = c; }
    memcpy(b->p + b->n, s, n); b->n += n; b->p[b->n] = 0;
}
static void eqb_str(EqBuf *b, const char *s) { eqb_put(b, s, strlen(s)); }
static int eq_on(void) { static int on = -1; if (on < 0) { const char *e = getenv("WZM_EQUIP_SAVE"); on = !(e && !strcmp(e, "0")); } return on; }
/* one JSON string (s points at the opening quote) -> a Lua string literal; returns the position after the closing quote */
static const char *eq_jstr(const char *s, const char *end, EqBuf *b) {
    eqb_str(b, "\"");
    for (s++; s < end && *s != '"'; s++) {
        unsigned cp; char tmp[8];
        if (*s == '\\' && s + 1 < end) {
            s++;
            switch (*s) {
            case 'n': cp = '\n'; break; case 't': cp = '\t'; break; case 'r': cp = '\r'; break;
            case 'b': cp = '\b'; break; case 'f': cp = '\f'; break;
            case 'u': { cp = 0; for (int i = 1; i <= 4 && s + i < end; i++) { char h = s[i]; cp = cp * 16 + (unsigned)(h >= 'a' ? h - 'a' + 10 : h >= 'A' ? h - 'A' + 10 : h - '0'); } s += 4; break; }
            default: cp = (unsigned char)*s; break;   /* \" \\ \/ */
            }
        } else cp = (unsigned char)*s;
        unsigned char u[4]; int k = 0;
        if (cp < 0x80 || (unsigned char)*s >= 0x80) u[k++] = (unsigned char)cp;   /* raw UTF-8 bytes pass through */
        else if (cp < 0x800) { u[k++] = (unsigned char)(0xc0 | cp >> 6); u[k++] = (unsigned char)(0x80 | (cp & 63)); }
        else { u[k++] = (unsigned char)(0xe0 | cp >> 12); u[k++] = (unsigned char)(0x80 | ((cp >> 6) & 63)); u[k++] = (unsigned char)(0x80 | (cp & 63)); }
        for (int i = 0; i < k; i++) {
            unsigned char ch = u[i];
            if (ch == '"' || ch == '\\') { tmp[0] = '\\'; tmp[1] = (char)ch; eqb_put(b, tmp, 2); }
            else if (ch < 32 || ch == 127) { snprintf(tmp, sizeof tmp, "\\%03u", ch); eqb_str(b, tmp); }
            else eqb_put(b, (const char *)&ch, 1);
        }
    }
    eqb_str(b, "\"");
    return s < end ? s + 1 : end;
}
/* one JSON value (objects / arrays / strings / numbers / true / false / null) -> a Lua table constructor expression */
static int eq_json_lua(const char *s, size_t n, EqBuf *b) {
    const char *end = s + n; char st[40]; int d = 0, key = 0;
    while (s < end) {
        char ch = *s;
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n' || ch == ':') { s++; continue; }
        if (ch == '{' || ch == '[') { if (d >= 39) return -1; st[d++] = ch; key = ch == '{'; eqb_str(b, "{"); s++; continue; }
        if (ch == '}' || ch == ']') { if (d > 0) d--; key = 0; eqb_str(b, "}"); s++; continue; }
        if (ch == ',') { eqb_str(b, ","); key = d > 0 && st[d - 1] == '{'; s++; continue; }
        if (ch == '"') {
            if (key) { eqb_str(b, "["); s = eq_jstr(s, end, b); eqb_str(b, "]="); key = 0; }
            else s = eq_jstr(s, end, b);
            continue;
        }
        if (!strncmp(s, "null", 4)) { eqb_str(b, "nil"); s += 4; continue; }
        if (!strncmp(s, "true", 4)) { eqb_str(b, "true"); s += 4; continue; }
        if (!strncmp(s, "false", 5)) { eqb_str(b, "false"); s += 5; continue; }
        if ((ch >= '0' && ch <= '9') || ch == '-') { const char *t = s; while (t < end && strchr("0123456789+-.eE", *t)) t++; eqb_put(b, s, (size_t)(t - s)); s = t; continue; }
        return -1;
    }
    return 0;
}
static int eq_held(const char *key) {
    for (int i = 0; i < eq_nhp; i++) { size_t n = strlen(eq_hp[i]); if (!strncmp(key, eq_hp[i], n) && (!key[n] || key[n] == ',' || key[n] == ']')) return 1; }
    return 0;
}
static void eq_hold(void) {   /* the set is not in use: marks what belongs to it */
    int n = 0;
    for (int i = 0; i < eq_n; i++) {
        const char *k = eq_recs[i].key, *v = strstr(eq_recs[i].obj, ",\"value\":\""); char name[128]; size_t m;
        if (!v) continue;
        v += 10; m = strcspn(v, "\""); if (!m || m >= sizeof name) continue;
        memcpy(name, v, m); name[m] = 0; if (!lab_w452_held(name)) continue;
        const char *s = strstr(k, "\"weaponSetups\","); size_t kn = strlen(k);
        if (s && !strstr(s, "\"camo\"")) { s += 15; while (*s >= '0' && *s <= '9') s++; kn = (size_t)(s - k); }
        char *p = malloc(kn + 1), **l = p ? realloc(eq_hp, (size_t)(eq_nhp + 1) * sizeof *l) : NULL; if (!l) { free(p); continue; }
        memcpy(p, k, kn); p[kn] = 0; eq_hp = l; if (eq_held(p)) free(p); else eq_hp[eq_nhp++] = p;
    }
    for (int i = 0; i < eq_n; i++) if (eq_held(eq_recs[i].key)) { eq_recs[i].w = 1; n++; }
    if (n) { fprintf(stderr, "[w452] %d saved fields of %d BO6 places stay in the file, unused while their BO6 guns are off or left out\n", n, eq_nhp); fflush(stderr); }
}
/* add / replace one record object; 1 = changed */
static int eq_off_only;   /* reading EQ_OFF_FILE */
static int eq_put(const char *obj, size_t n) {
    if (n < 12 || strncmp(obj, "{\"group\":", 9) || obj[n - 1] != '}') return 0;
    char *o = malloc(n + 1); memcpy(o, obj, n); o[n] = 0;
    char *v = strstr(o, ",\"value\":"); if (!v) { free(o); return 0; }
    size_t kn = (size_t)(v - o); char *k = malloc(kn + 1); memcpy(k, o, kn); k[kn] = 0;
    int w = eq_nhp && eq_held(k) ? 2 : 0;   /* [bo6onoff] */
    if (eq_off_only && !w) { free(o); free(k); return 0; }
    for (int i = 0; i < eq_n; i++) if (eq_recs[i].w == w && !strcmp(eq_recs[i].key, k)) {
        if (!strcmp(eq_recs[i].obj, o)) { free(o); free(k); return 0; }
        free(eq_recs[i].key); free(eq_recs[i].obj);
        memmove(eq_recs + i, eq_recs + i + 1, (size_t)(eq_n - i - 1) * sizeof *eq_recs); eq_n--;
        break;
    }
    if (eq_n >= EQ_MAX) { free(o); free(k); return 0; }
    if (eq_n == eq_cap) { eq_cap = eq_cap ? eq_cap * 2 : 256; eq_recs = realloc(eq_recs, (size_t)eq_cap * sizeof *eq_recs); }
    eq_recs[eq_n].key = k; eq_recs[eq_n].obj = o; eq_recs[eq_n].w = w; eq_n++;
    return 1;
}
/* every top-level object of a JSON array; returns how many changed */
static int eq_put_all(const char *s, size_t n) {
    int d = 0, str = 0, changed = 0; const char *start = NULL;
    for (size_t i = 0; i < n; i++) {
        char ch = s[i];
        if (str) { if (ch == '\\') i++; else if (ch == '"') str = 0; continue; }
        if (ch == '"') str = 1;
        else if (ch == '{' || ch == '[') { if (ch == '{' && d == 1) start = s + i; d++; }
        else if (ch == '}' || ch == ']') { d--; if (ch == '}' && d == 1 && start) { changed += eq_put(start, (size_t)(s + i + 1 - start)); start = NULL; } }
    }
    return changed;
}
static void eq_load(void) {
    if (eq_loaded) return;
    eq_loaded = 1;
    const char *names[2] = { EQ_FILE, EQ_FILE ".bak" };
    for (int t = 0; t < 2 && eq_n == 0; t++) {
        FILE *f = fopen(names[t], "rb"); if (!f) continue;
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        char *s = malloc((size_t)(n > 0 ? n : 0) + 1); size_t got = n > 0 ? fread(s, 1, (size_t)n, f) : 0; s[got] = 0; fclose(f);
        eq_put_all(s, got);
        fprintf(stderr, "[lab] equipment store: %d fields from %s\n", eq_n, names[t]); fflush(stderr);
        if (eq_n && (!lab_w452_tag()[0] || w452_nlost)) {   /* [bo6onoff] [bo6safe] */
            eq_hold();
            if (eq_nhp && !w452_nlost && (f = fopen(EQ_BAK_FILE, "wb"))) { fwrite(s, 1, got, f); fclose(f); }
        }
        free(s);
    }
    FILE *f = eq_nhp ? fopen(eq_offf(), "rb") : NULL;
    if (f) {   /* only fields of places that are held now are taken from it */
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        char *s = malloc((size_t)(n > 0 ? n : 0) + 1); size_t got = n > 0 ? fread(s, 1, (size_t)n, f) : 0; s[got] = 0; fclose(f);
        eq_off_only = 1; eq_put_all(s, got); eq_off_only = 0; free(s);
    }
}
static void eq_save(void) {
    EqBuf b = {0}, z = {0}; int nb = 0, nz = 0;
    eqb_str(&b, "["); eqb_str(&z, "[");
    for (int i = 0; i < eq_n; i++) { EqBuf *t = eq_recs[i].w == 2 ? &z : &b; int *n = eq_recs[i].w == 2 ? &nz : &nb; if ((*n)++) eqb_str(t, ",\n"); eqb_str(t, eq_recs[i].obj); }
    eqb_str(&b, "]\n"); eqb_str(&z, "]\n");
    if (nz) {   /* [bo6onoff] */
        const char *of = eq_offf(); char tmp[64]; snprintf(tmp, sizeof tmp, "%s.tmp", of);
        FILE *f = fopen(tmp, "wb"); int ok = f && fwrite(z.p, 1, z.n, f) == z.n; if (f) ok = fclose(f) == 0 && ok;
        if (ok) { remove(of); ok = rename(tmp, of) == 0; }
        if (!ok) { fprintf(stderr, "[lab] equipment save FAILED (%s)\n", of); fflush(stderr); }
    }
    free(z.p);
    FILE *f = fopen(EQ_FILE ".tmp", "wb"); int ok = 0;
    if (f) { ok = fwrite(b.p, 1, b.n, f) == b.n; ok = (fclose(f) == 0) && ok; }
    if (ok) { remove(EQ_FILE ".bak"); rename(EQ_FILE, EQ_FILE ".bak"); ok = rename(EQ_FILE ".tmp", EQ_FILE) == 0; }
    if (!ok) { fprintf(stderr, "[lab] equipment save FAILED (%s)\n", EQ_FILE); fflush(stderr); }
    free(b.p);
}
/* [nktown] 1 while the match being started is Nuketown: the start line names Hardhat with Lab locale 201. rt.c (zone open)
 * then loads mp_mgl_nuketown.ff in place of mp_mgl_hardhat.ff, and the map counts as a converted one. */
volatile int lab_nk_live;   /* 2 = the winter edition (Lab locale 202, mp_mgl_nuketown_winter.ff) */
#if WZM_OLDMAPS
/* [oldmap] maps converted from 2.11.3 (not in the 3.10 manifest): offered in the Multiplayer map list only when their zone
 * is installed in files/zone. defaultLua appends the ones named in ProjectWZMOldMapsFound to ProjectWZMMPMaps. */
static const char *oldmaps_prefix(void) {
    extern const char *wzm_channel(void);
    static char buf[512]; static int done;
    if (done) return buf;
    done = 1;
    static const char *refs[] = { "mp_mgl_catedral", "mp_mgl_luxury", "mp_scrapyard_mobile", "mp_mgl_shipment_iw9", "mp_shoothouse2_mobile", "mp_mgl_favela_alt" };
    extern const char *rt_host_path(const char *g, char *out, size_t n);
    size_t o = (size_t)snprintf(buf, sizeof buf, "rawset(_G,\"ProjectWZMOldMapsFound\",{");
    int n = 0;
    for (size_t i = 0; i < sizeof refs / sizeof *refs; i++) {
        char g[256], hp[2048]; int ok = 1;
        static const char *parts[] = { "%s.ff", "srv_%s.ff", "%s.xpak" };
        for (int k = 0; k < 3 && ok; k++) {
            char nm[96]; snprintf(nm, sizeof nm, parts[k], refs[i]);
            snprintf(g, sizeof g, "/storage/emulated/0/Android/data/com.activision.callofduty.wzm310x/files/zone/%s", nm);
            rt_host_path(g, hp, sizeof hp);
            FILE *f = fopen(hp, "rb"); if (f) fclose(f); else ok = 0;
        }
        if (ok && !strcmp(refs[i], "mp_mgl_favela_alt")) {   /* Bitvela needs its own shader zone with the 3.9.0 shaders inside
             * (7 MB): the 9 KB one without them stops every match start, another map's shaders do not fit its materials */
            snprintf(g, sizeof g, "/storage/emulated/0/Android/data/com.activision.callofduty.wzm310x/files/zone/techsets_%s_default.ff", refs[i]);
            rt_host_path(g, hp, sizeof hp);
            FILE *f = fopen(hp, "rb"); long sz = 0; if (f) { fseek(f, 0, SEEK_END); sz = ftell(f); fclose(f); }
            if (sz < 1000000) { ok = 0; fprintf(stderr, "[oldmap] %s not offered: techsets_%s_default.ff is %s\n", refs[i], refs[i], sz ? "the one without shaders" : "missing"); }
        }
        if (ok && o + 40 < sizeof buf) { o += (size_t)snprintf(buf + o, sizeof buf - o, "%s\"%s\"", n ? "," : "", refs[i]); n++; }
    }
    {   /* [nktown] Nuketown (4.0.0 zone converted onto Hardhat, development): one zone file + a stream pack that the game
         * opens next to Hardhat's own streams. It is started as Hardhat with Lab locale 201 (see lab_nk_live). */
        static const char *nk[] = { "mp_mgl_nuketown.ff", "ww_mp_mgl_hardhat.xpak", "ww_mp_mgl_hardhat-00000.xsub" }; int ok = 1;
        for (int k = 0; k < 3 && ok; k++) { char g[256], hp[2048];
            snprintf(g, sizeof g, "/storage/emulated/0/Android/data/com.activision.callofduty.wzm310x/files/zone/%s", nk[k]);
            rt_host_path(g, hp, sizeof hp); FILE *f = fopen(hp, "rb"); if (f) fclose(f); else ok = 0; }
        if (ok && o + 40 < sizeof buf) { o += (size_t)snprintf(buf + o, sizeof buf - o, "%s\"mp_mgl_nuketown\"", n ? "," : ""); n++; }
        if (ok) {   /* [winter] the winter edition: one more zone file; its pictures are in the same pack */
            /* SWITCH (Luka, 2026-12-24: "Christmas nuketown should not be in this next release", back when it looks like the BO6 one): offered only
             * with the marker of pack r5, which no public pack has. The pack with the new look brings it and turns the winter edition on
             * again, also for this build. Android: wzm_android.js [winter], keep both in step.
             * Why there is a marker at all: in packs before the third 14 meshes of the winter edition have the number of normal Nuketown's, and
             * the game draws one version's mesh with the other's sizes (grey slabs on winter Nuketown, Ally 2026-12-23: 5 of 8 runs with the
             * old numbers, 0 of 10 with new ones). Not the grey areas on normal Nuketown in the second match, which have another cause.
             * Later packs keep the marker. */
            static const char *nw[] = { "mp_mgl_nuketown_winter.ff", "mp_mgl_nuketown_r5.txt" };
            for (int k = 0; k < 2 && ok; k++) { char g[256], hp[2048];
                snprintf(g, sizeof g, "/storage/emulated/0/Android/data/com.activision.callofduty.wzm310x/files/zone/%s", nw[k]);
                rt_host_path(g, hp, sizeof hp); FILE *f = fopen(hp, "rb"); if (f) fclose(f); else ok = 0;
                if (!ok && k) fprintf(stderr, "[winter] winter Nuketown is not in this version, the normal one is used\n"); }
            if (ok && o + 40 < sizeof buf) { o += (size_t)snprintf(buf + o, sizeof buf - o, "%s\"mp_mgl_nuketown_winter\"", n ? "," : ""); n++; }
        }
    }
    snprintf(buf + o, sizeof buf - o, "}) rawset(_G,\"ProjectWZMWinterSeason\",%s) rawset(_G,\"ProjectWZMBetaBuild\",%s)\n",
             rt_winter_season() ? "true" : "false", !strcmp(wzm_channel(), "beta") ? "true" : "false");   /* [season] [poistable] */
    fprintf(stderr, "[oldmap] %d converted map(s) installed for the Multiplayer list\n", n); fflush(stderr);
    return buf;
}
#endif /* WZM_OLDMAPS */
/* the source handed to loadstring: the restore table (if anything is saved) in front of defaultLua */
static const char *eq_source(void) {
#if WZM_OLDMAPS
    if (!eq_on()) {
        static char *src;
        if (!src) { const char *pre = oldmaps_prefix(); size_t a = strlen(pre), l = strlen((const char *)lab_default_lua);
                    src = malloc(a + l + 1); if (!src) return (const char *)lab_default_lua; memcpy(src, pre, a); memcpy(src + a, lab_default_lua, l + 1); }
        return src;
    }
#else
    if (!eq_on()) return (const char *)lab_default_lua;
#endif /* WZM_OLDMAPS */
    eq_load();
    if (eq_dirty_src || !eq_src) {
        EqBuf b = {0};
#if WZM_OLDMAPS
        eqb_str(&b, oldmaps_prefix());
#endif /* WZM_OLDMAPS */
        if (eq_n > 0) {
            eqb_str(&b, "if not rawget(_G,\"ProjectWZMSavedEquipment\") then rawset(_G,\"ProjectWZMSavedEquipment\",{");
            for (int i = 0; i < eq_n; i++) {
                if (eq_recs[i].w == 1) continue;   /* [bo6onoff] */
                size_t mark = b.n;
                if (eq_json_lua(eq_recs[i].obj, strlen(eq_recs[i].obj), &b) != 0) { b.n = mark; b.p[mark] = 0; continue; }
                eqb_str(&b, ",");
            }
            eqb_str(&b, "}) end\n");
        }
        eqb_str(&b, (const char *)lab_default_lua);
        free(eq_src); eq_src = b.p; eq_dirty_src = 0;
    }
    return eq_src;
}
static void eq_from_lua(const char *json) {
    if (!eq_on()) return;
    eq_load();
    int changed = eq_put_all(json, strlen(json));
    if (changed) {
        eq_save(); eq_dirty_src = 1;
        fprintf(stderr, "[lab] equipment saved: %d change(s), %d fields\n", changed, eq_n); fflush(stderr);
    }
}

/* [ftue] The original WZM orientation match (the first-boot tutorial on mp_mgl_ftue_downtown, 2026-12-16). Its match
 * scripts (3f30c82464ac941e.gsc, decompiled with gsc-tool) run the scripted tutorial steps (infil, move, pick up a weapon,
 * reload, armor, ADS, final fight, heli) only when script string dvar 12e53040d5281856 is "scripted"; online the FTUE
 * playlist set it, offline nobody registers it, so the map ran as a plain Battle Royale. The playlist also turned the
 * BR parts off that would take the player away from the tutorial's start spot (br.gsc, 1e4a61db11011446): the infil
 * (98f4cdf3fa51a9d0, else a helicopter drops everyone far away), the gas circle (0d65846276aeae13) and the drop spawn at
 * the end of the warm-up (d182f4551b978e2b). All four are registered on the first tutorial start and set per local match
 * start: on mp_mgl_ftue_downtown "scripted" / 1, on every other map "" / 0 (the scripts' own defaults).
 * No helicopter: the release tutorial has no BR heli ride (YouTube walkthroughs: a loading screen, the squad mate's
 * greeting, then you stand in the town with a pistol while a Little Bird flies over). The tutorial's own BR setup
 * (72a1bb2fb20cbdba _id_A3DB364A0CCC4FD8, run after br.gsc main) writes level.br_infils_disabled = 0, so offline the
 * end of the 15 s warm-up put everyone in the BR heli for ~80 s. lab_ftue_stream() changes that one store while the
 * zone ingame_base_mp streams in (bytecode "GetByte 1, SetLevelFieldVariableField disableannouncer, GetZero,
 * SetLevelFieldVariableField br_infils_disabled", hash 0x6c020ff9f98a8366): it writes a field nobody reads instead,
 * so br.gsc's value stays (dvar 98f4cdf3fa51a9d0 = 1 here): the warm-up ends where the player stands and the loot
 * (the rifle and ammo on the crates, hidden during the warm-up) shows up. The script only runs in the tutorial. */
int lab_ftue_stream(uint8_t *dst, uint64_t sz) {
    static const uint8_t pat[] = { 0x16, 0x01, 0x2f, 0x3e, 0xb3, 0x16, 0xa1, 0x8d, 0xac, 0xb2, 0x4c, 0x51,
                                   0x2f, 0x66, 0x83, 0x8a, 0xf9, 0xf9, 0x0f, 0x02, 0x6c, 0x5f };
    /* The "= 1" store before it (level.disableannouncer, which gamelogic's startgametype sets again anyway) now sets
     * level._id_376762409014cc8e: br_ammo_player_init (724736fcf0fb6604) gives a spawn before "prematch_done" full BR
     * ammo unless it is set. The original tutorial spawned the player after the infil, with no ammo; here the player
     * stays from the warm-up spawn, so the AMMO step's pick-up said "FULL" and the step never ended. With the flag
     * every spawn starts at 0 BR ammo (the tutorial rifle brings its magazine); else only one BR mode sets it (dvar
     * d7b1d34d99c190a8). */
    static const uint8_t flag[] = { 0x8e, 0xcc, 0x14, 0x90, 0x40, 0x62, 0x67, 0x37 };
    if (sz < sizeof pat || sz > (1u << 20) || !dst) return 0;
    for (uint8_t *q = dst, *e = dst + sz - sizeof pat; q <= e; q++) {
        q = memchr(q, 0x16, (size_t)(e - q) + 1); if (!q) break;
        if (memcmp(q, pat, sizeof pat)) continue;
        memcpy(q + 3, flag, sizeof flag);   /* disableannouncer -> _id_376762409014cc8e */
        q[13] ^= 0x01;                      /* br_infils_disabled 0x6c020ff9f98a8366 -> ...67 */
        fprintf(stderr, "[ftue] tutorial script: BR infil and warm-up ammo stores patched (block of %llu bytes)\n", (unsigned long long)sz); fflush(stderr);
        return 1;
    }
    return 0;
}
static const struct { uint64_t h; int str; } FTUE_DV[] = {
    { 0x12e53040d5281856ull, 1 }, { 0x98f4cdf3fa51a9d0ull, 0 }, { 0x0d65846276aeae13ull, 0 }, { 0xd182f4551b978e2bull, 0 },
    { 0x23d1658a551572beull, 0 } };   /* dev only ([debug] ftue_auto = 1): each tutorial step waits at most 15 s (1a81bc4d0bda1aa6) */
enum { FTUE_N = sizeof FTUE_DV / sizeof *FTUE_DV };
static uint8_t ftue_node[FTUE_N][0x58] __attribute__((aligned(16)));
static uint8_t *volatile ftue_np[FTUE_N];
static int ftue_reg;
static const char ftue_on[] = "scripted", ftue_off[] = "";
static void ftue_map(const char *map) {
    int on = map && !strcmp(map, "mp_mgl_ftue_downtown");
    if (!ftue_reg) {
        if (!on || !rt_img_base) return;   /* never asked for: leave the dvars unregistered */
        ftue_reg = 1;
        extern int rt_setting_int(const char *, const char *, int);
        int autostep = rt_setting_int("debug", "ftue_auto", 0) == 1;
        for (int i = 0; i < FTUE_N; i++) {
            const uint64_t h = FTUE_DV[i].h;
            if (h == 0x23d1658a551572beull && !autostep) continue;
            volatile uint64_t *bucket = (volatile uint64_t *)(uintptr_t)IMG(0x626ccd8) + (h % 0x36fc);
            uint64_t p = *bucket;
            for (int g = 0; p && g < 256; g++) {
                if (*(volatile uint64_t *)(uintptr_t)p == h) break;
                p = *(volatile uint64_t *)(uintptr_t)(p + 8);
            }
            if (p) {   /* the game has its own: adopted if it is of the expected type */
                uint8_t *n = (uint8_t *)(uintptr_t)p;
                fprintf(stderr, "[ftue] script dvar %016llx already registered by the game (type %u)\n", (unsigned long long)h, n[0x15]); fflush(stderr);
                if (n[0x15] == (FTUE_DV[i].str ? 0x0a : 0x05)) ftue_np[i] = n;
                continue;
            }
            uint8_t *n = ftue_node[i]; memset(n, 0, 0x58);
            *(uint64_t *)n = h;
            n[0x11] = 0x01; n[0x12] = 0x08; n[0x14] = 0x02; n[0x15] = FTUE_DV[i].str ? 0x0a : 0x05;   /* flags 0x00080100, script dvar */
            if (!FTUE_DV[i].str) { *(uint32_t *)(n + 0x18) = 0x80000000u; *(uint32_t *)(n + 0x1c) = 0x7fffffffu; n[0x20] = 0xda; n[0x21] = 0xbb; n[0x22] = 0x01; }
            for (int o = 0x28; o <= 0x48; o += 0x10) {
                if (FTUE_DV[i].str) *(const char **)(n + o) = ftue_off;
                else { *(int32_t *)(n + o) = 0; n[o + 9] = 0x01; n[o + 10] = 0x08; }
            }
            *(volatile uint64_t *)(n + 8) = *bucket;
            __sync_synchronize();
            *bucket = (uint64_t)(uintptr_t)n;
            ftue_np[i] = n;
        }
        fprintf(stderr, "[ftue] tutorial script dvars registered offline\n"); fflush(stderr);
    }
    for (int i = 0; i < FTUE_N; i++) {
        uint8_t *n = ftue_np[i]; if (!n) continue;
        if (FTUE_DV[i].str) { const char *v = on ? ftue_on : ftue_off; *(const char *volatile *)(n + 0x28) = v; *(const char *volatile *)(n + 0x38) = v; }
        else { *(volatile int32_t *)(n + 0x28) = on; *(volatile int32_t *)(n + 0x38) = on; }
    }
    ftue_live = on;
    fprintf(stderr, "[ftue] %s: tutorial scripts %s (scripted, no infil / gas / drop spawn)\n", map ? map : "?", on ? "on" : "off"); fflush(stderr);
}
static void lab_dispatch(Ctx *c, const char *result) {
    lab_session_fix(c);
    static char last[256] = {0};
    if (strncmp(last, result, sizeof last - 1) != 0) {
        snprintf(last, sizeof last, "%s", result);
        fprintf(stderr, "[lab] %s\n", result);
        fflush(stderr);
    }
    static const char eqp[] = "equipment-save:";
    if (!strncmp(result, eqp, sizeof eqp - 1)) eq_from_lua(result + sizeof eqp - 1);
    static const char pfx[] = "local-create-match-lobby:";
    if (!strncmp(result, pfx, sizeof pfx - 1)) {
        char map[64] = ""; int squad = 2; const char *m = result + sizeof pfx - 1, *colon = strchr(m, ':');
        size_t n = colon ? (size_t)(colon - m) : strlen(m); if (n >= sizeof map) n = sizeof map - 1;
        memcpy(map, m, n); map[n] = 0; if (colon) squad = atoi(colon + 1);
        { const char *c2 = colon ? strchr(colon + 1, ':') : NULL; extern int brd_diff; brd_diff = c2 ? atoi(c2 + 1) : 4;   /* BR bot difficulty 0..4 */
          const char *c3 = c2 ? strchr(c2 + 1, ':') : NULL; hb_real_parse(c3 ? c3 + 1 : NULL);   /* [realistic] */
          { char ra[32] = ""; if (c3 && ((c3[1] >= 'a' && c3[1] <= 'z') || (c3[1] >= 'A' && c3[1] <= 'Z'))) {   /* [rumble] BR line map:squad:diff:area */
                int k = 0; for (const char *q = c3 + 1; *q && *q != ':' && k < 31; q++) ra[k++] = *q; ra[k] = 0; }
            extern void rt_rumble_set(const char *); rt_rumble_set(ra[0] ? ra : NULL); brd_rumble = ra[0] != 0; } }
        { extern void rt_infil_map(const char *); rt_infil_map(map); }   /* [infil] Verdansk: the plane */
        ftue_map(map);   /* [ftue] the scripted tutorial on its map */
        { int nc = 0; const char *q5 = NULL; for (const char *q = m; *q; q++) if (*q == ':' && ++nc == 5) q5 = q + 1;   /* [locale] multiplayer lines:
           * map:squad:0:r1:r2[:locale] (BR: map:squad:diff) */
          int lid = q5 ? atoi(q5) : 0; poi_area_set(map, nc >= 4, lid);   /* [poispawn] Lab areas >= 100: the game's locale stays 0 */
          { extern volatile int lab_nk_live; int nk = nc >= 4 && (lid == 201 || lid == 202) && !strcmp(map, "mp_mgl_hardhat") ? lid - 200 : 0;   /* [nktown] */
            if (nk != lab_nk_live) { lab_nk_live = nk; fprintf(stderr, "[nktown] %s\n", nk == 2 ? "winter Nuketown start: the Hardhat map zone is replaced by mp_mgl_nuketown_winter" : nk ? "Nuketown start: the Hardhat map zone is replaced by mp_mgl_nuketown" : "stock Hardhat again"); fflush(stderr); } }
          extern void rt_locale_set(const char *, int, int); rt_locale_set(map, nc >= 4, lid >= 100 ? 0 : lid); }
        lab_create_match(c, map, squad);
    }
    /* Online (hosted lobby with guests): "local-play:lan-lobby-start:<members>[:<map>:<squad>:<diff>]" (BR only has the
     * map part). The match starts on the lobby we already host (no new local lobby), so only the BR setup that
     * lab_create_match does is run here: bot difficulty, squad placement / bot director state for the map. (2026-12-07) */
    static const char lps[] = "local-play:lan-lobby-start:";
    static char lps_last[160] = "";
    if (!strncmp(result, lps, sizeof lps - 1) && strcmp(lps_last, result)) {
        snprintf(lps_last, sizeof lps_last, "%s", result); dmz_match_new();
        const char *m = strchr(result + sizeof lps - 1, ':');
        /* ":mp" alone or ":mp:...": the Battle Royale maps' names start with "mp_" too, so every online BR start was taken for a multiplayer
         * one (no bot director, no squad placement, 16 players at most; found 2026-12-19 with the S21 FE as the guest) */
        if (m && !strncmp(m, ":mp", 3) && (!m[3] || m[3] == ':')) { hb_real_parse(m[3] == ':' ? m + 4 : NULL);   /* [realistic] online multiplayer start */
            const char *q = m[3] == ':' ? strchr(m + 4, ':') : NULL; q = q ? strchr(q + 1, ':') : NULL;   /* [locale] :mp:t1:t2:locale (the map: sv.map / lobby dvar) */
            { int lid = q ? atoi(q + 1) : 0, nk = lid == 201 || lid == 202 ? lid - 200 : 0; if (nk) lid = 0; poi_area_set(q ? "mp_mgl_verdansk" : NULL, 1, lid);   /* [poispawn] */
            { extern volatile int lab_nk_live; lab_nk_live = nk; }   /* [nkguest] Nuketown online: the guests load it too (G.guestMap) */
            extern void rt_locale_set(const char *, int, int); rt_locale_set(q ? "mp_mgl_verdansk" : NULL, 1, lid >= 100 ? 0 : lid); }
            const char *mm = q ? strchr(q + 1, ':') : NULL; if (mm && mm[1]) lab_mp_match(mm + 1, m + 4);   /* [modeleft] the map is last */
            m = NULL; }
        else { poi_area_set(NULL, 0, 0); if (!m) hb_real_parse(NULL); }   /* [poinfil] an online BR start after an online Storage Town / Vacant match kept that area (its spawns, no match intros) */
        if (m) {
            char map[64] = ""; int squad = 2, diff = 4; m++;
            const char *colon = strchr(m, ':'); size_t n = colon ? (size_t)(colon - m) : strlen(m); if (n >= sizeof map) n = sizeof map - 1;
            memcpy(map, m, n); map[n] = 0;
            if (colon) { squad = atoi(colon + 1); const char *c2 = strchr(colon + 1, ':'); if (c2) diff = atoi(c2 + 1); }
            snprintf(sv.map, sizeof sv.map, "%s", map);
            { extern void rt_set_cur_map(const char *); rt_set_cur_map(map); }
            { extern void rt_infil_map(const char *); rt_infil_map(map); }   /* [infil] Verdansk: the plane */
            { extern void rt_rumble_set(const char *), rt_locale_set(const char *, int, int); rt_rumble_set(NULL); brd_rumble = 0; ftue_map(map); rt_locale_set(map, 0, 0); }   /* [modeleft] */
            { extern int brd_diff; brd_diff = diff; }
            uint64_t p1 = *(volatile uint64_t *)(uintptr_t)IMG(0x5658b98), p2 = p1 ? *(volatile uint64_t *)(uintptr_t)p1 : 0;
            int32_t max_players = p2 ? *(volatile int32_t *)(uintptr_t)(p2 + 0x28) : 18;
            fprintf(stderr, "[lab] online BR start: map %s, squad %d, bot difficulty %d, max players %d\n", map, squad, diff, max_players);
            /* Player limit: the hosted lobby was made by xstartlobby with the limit of that moment (16), and the bots are
             * lobby members too, so only ~14 bots fitted. The Lua set the limit dvar to bots + host (whole squads) just
             * before this line; raise the lobby's own limit to it with the game's setter 0x119a7e0(party, max) (what
             * 0x145cae4 calls when it creates a lobby: party+0x51ec0 = max, +0x51ec4 = its bit count). Only up. */
            uint64_t saved[32]; memcpy(saved, c->x, sizeof saved);
            uint64_t party = lab_call(c, 0x118ca08, 0, 0, 0, 0);
            if (party && max_players > 0 && max_players <= 100) {
                int32_t before = *(volatile int32_t *)(uintptr_t)(party + 0x51ec0);
                if (max_players > before) lab_call(c, 0x119a7e0, party, (uint64_t)(uint32_t)max_players, 0, 0);
                fprintf(stderr, "[lab] online lobby player limit %d -> %d\n", before, *(volatile int32_t *)(uintptr_t)(party + 0x51ec0));
            }
            memcpy(c->x, saved, sizeof saved);
            lab_br_reset(map, squad, max_players); wzs_start(squad, max_players);
            fflush(stderr);
        }
    }
    if (!strncmp(result, "local-play:phase=", 17)) lps_last[0] = 0;   /* next start may repeat the same line */
}

/* Inject defaultLua into the live lua_State L, read the result, restore the stack (stack-neutral). */
/* (2026-12-07, stutter) The Lab script (saved equipment + defaultLua.lua, ~60 KB) used to be compiled again every 1.5 s
 * on the game's main thread: 10-50 ms each time in matches, a hitch every 1.5 s. Now it is compiled once per Lua state
 * and source version (wrapped as a function, kept in _G.__wzmInjFn with the source's hash in _G.__wzmInjKey); the
 * other injections only call it (a tiny chunk). Same code runs, same result. */
static uint32_t inj_hash(const char *s) { uint32_t h = 2166136261u; for (; *s; s++) { h ^= (uint8_t)*s; h *= 16777619u; } return h; }
static int lab_run_chunk(Ctx *c, uint64_t L, const char *src, char *out, size_t n);
#include "hidden_ops.inc"   /* [hiddenops] operators and skins of 3.10 that no table row names */
static void lab_w452_cfg(char *cfg, size_t cap); static void lab_w452_ui_newstate(void); static void lab_w452_ui_request(Ctx *c); static const char *lab_w452_tag(void);   /* [w452] w452_zones.inc */
static int w452_told, w452_why, w452_again; static int lab_w452_guard(int set);   /* [bo6safe] w452_zones.inc */
static void lab_inject(Ctx *c, uint64_t L) {
    hop_install(c);
    static const char loader[] = "loadstring";
    uint64_t top = lab_call(c, LUA_GETTOP, L, 0, 0, 0);
    lab_call(c, LUA_GETFIELD, L, (uint64_t)(int64_t)LUA_GLOBALSINDEX, (uint64_t)(uintptr_t)loader, 0);
    static int probe = -1; if (probe < 0) { const char *e = getenv("WZM_LAB_PROBE"); probe = (e && strcmp(e, "0")) ? 1 : 0; }
    const char *src = probe ? lab_probe_lua : eq_source();
    static char fast[200]; static char *wrapped; static uint32_t wkey; static long long nfull, nfast;
    int use_fast = 0;
    if (!probe) {
        /* the saved-equipment part (guarded by "if not rawget(_G,'ProjectWZMSavedEquipment')") only acts once per Lua
         * state: run it only while that global is missing, so an equipment save does not force a recompile */
        const char *dl = (const char *)lab_default_lua;
        size_t tot = strlen(src), dlen = strlen(dl);
        if (tot > dlen && !strcmp(src + tot - dlen, dl)) {
            char have[16];
            if (lab_run_chunk(c, L, "return tostring(rawget(_G,'ProjectWZMSavedEquipment')~=nil)", have, sizeof have) == 0 && strcmp(have, "true")) {
                char *eqp = malloc(tot - dlen + 1);
                if (eqp) { memcpy(eqp, src, tot - dlen); eqp[tot - dlen] = 0; char er[256]; int es = lab_run_chunk(c, L, eqp, er, sizeof er); free(eqp);
                           fprintf(stderr, "[lab] saved equipment applied (%zu bytes)%s%s\n", tot - dlen, es ? ": ERROR " : "", es ? er : ""); fflush(stderr); }
            }
        }
        if (!wrapped) {   /* defaultLua is constant: wrap it once */
            uint32_t k = inj_hash(dl); size_t need = dlen + 200;
            wrapped = malloc(need);
            if (wrapped) snprintf(wrapped, need, "rawset(_G,'__wzmInjFn',function(...) %s\nend) rawset(_G,'__wzmInjKey',%u) return __wzmInjFn(...)", dl, k);
            wkey = k;
        }
        if (wrapped) {
            snprintf(fast, sizeof fast, "local f=rawget(_G,'__wzmInjFn') if f and rawget(_G,'__wzmInjKey')==%u then return f() end return '\001miss'", wkey);
            use_fast = 1;
        }
    }
    if (use_fast) {   /* try the compiled one first */
        lab_call(c, LUA_PUSHSTRING, L, (uint64_t)(uintptr_t)fast, 0, 0);
        uint64_t st0 = lab_call(c, LUA_PCALL, L, 1, 1, 0);
        if ((int)st0 == 0) st0 = lab_call(c, LUA_PCALL, L, 0, 1, 0);
        uint64_t rp0 = lab_call(c, LUA_TOLSTRING, L, (uint64_t)(int64_t)(-1), 0, 0);
        const char *r0 = rp0 ? (const char *)HP(rp0) : NULL;
        if ((int)st0 == 0 && !(r0 && r0[0] == 1 && !strcmp(r0, "\001miss"))) {
            nfast++;
            if (r0) lab_dispatch(c, r0);
            lab_call(c, LUA_SETTOP, L, top, 0, 0);
            return;
        }
        if ((int)st0 != 0) { static int n0; if (n0++ < 10) { fprintf(stderr, "[lab] lua error (cached Lab script): %s\n", r0 ? r0 : "(no message)"); fflush(stderr); } }
        lab_call(c, LUA_SETTOP, L, top, 0, 0);
        lab_call(c, LUA_GETFIELD, L, (uint64_t)(int64_t)LUA_GLOBALSINDEX, (uint64_t)(uintptr_t)loader, 0);
        src = wrapped;
        if (nfull++ < 20) { fprintf(stderr, "[lab] Lab script compiled (%zu bytes; %lld calls of the compiled one since the last compile)\n", strlen(wrapped), nfast); fflush(stderr); }
    }
    lab_call(c, LUA_PUSHSTRING, L, (uint64_t)(uintptr_t)src, 0, 0);
    uint64_t status = lab_call(c, LUA_PCALL, L, 1, 1, 0);           /* loadstring(src) -> chunk */
    if ((int)status == 0)
        status = lab_call(c, LUA_PCALL, L, 0, 1, 0);               /* chunk() -> result */
    uint64_t rp = lab_call(c, LUA_TOLSTRING, L, (uint64_t)(int64_t)(-1), 0, 0);
    if ((int)status == 0) {
        if (rp) lab_dispatch(c, (const char *)HP(rp));
    } else {
        static int n = 0;
        if (n++ < 20) { fprintf(stderr, "[lab] lua error: %s\n", rp ? (const char *)HP(rp) : "(no message)"); fflush(stderr); }
    }
    lab_call(c, LUA_SETTOP, L, top, 0, 0);
}


/* ---- ADVANCED GRAPHICS menu (recomp_lab/wzmGraphics.lua, runtime/gfx_settings.c) ----
 * About 5 times a second: once the menu's Lua table (ProjectWZMGfx) exists only a small call is compiled,
 * "return ProjectWZMGfx.tick(<current values>, <F10 pressed>)"; otherwise the whole script runs with those two values
 * as locals. The result holds "set:key=value" lines (handed to rt_gfx_command) and "log:..." lines. */
static int lab_run_chunk(Ctx *c, uint64_t L, const char *src, char *out, size_t n) {   /* stack-neutral; 0 = ok */
    static const char loader[] = "loadstring";
    uint64_t top = lab_call(c, LUA_GETTOP, L, 0, 0, 0);
    lab_call(c, LUA_GETFIELD, L, (uint64_t)(int64_t)LUA_GLOBALSINDEX, (uint64_t)(uintptr_t)loader, 0);
    lab_call(c, LUA_PUSHSTRING, L, (uint64_t)(uintptr_t)src, 0, 0);
    uint64_t status = lab_call(c, LUA_PCALL, L, 1, 1, 0);
    if ((int)status == 0) status = lab_call(c, LUA_PCALL, L, 0, 1, 0);
    uint64_t rp = lab_call(c, LUA_TOLSTRING, L, (uint64_t)(int64_t)(-1), 0, 0);
    snprintf(out, n, "%s", rp ? (const char *)HP(rp) : "");
    lab_call(c, LUA_SETTOP, L, top, 0, 0);
    return (int)status;
}
/* Live Lua console for development (WZM_LUA_EXEC=1): when wzm_exec.lua appears next to wzm.exe it is run once in the
 * frontend Lua state and its result (tostring of the first return value, or the error) goes to wzm_exec_out.txt. */
#if WZM_DEV
static void lab_exec_file(Ctx *c, uint64_t L) {
    static int on = -1; if (on < 0) { const char *e = getenv("WZM_LUA_EXEC"); on = e && !strcmp(e, "1"); }
    if (!on) return;
    FILE *f = fopen("wzm_exec.lua", "rb"); if (!f) return;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    char *src = malloc((size_t)(n > 0 ? n : 0) + 1); size_t got = n > 0 ? fread(src, 1, (size_t)n, f) : 0; src[got] = 0; fclose(f);
    remove("wzm_exec.lua");
    static const char loader[] = "loadstring";
    uint64_t top = lab_call(c, LUA_GETTOP, L, 0, 0, 0);
    lab_call(c, LUA_GETFIELD, L, (uint64_t)(int64_t)LUA_GLOBALSINDEX, (uint64_t)(uintptr_t)loader, 0);
    lab_call(c, LUA_PUSHSTRING, L, (uint64_t)(uintptr_t)src, 0, 0);
    uint64_t status = lab_call(c, LUA_PCALL, L, 1, 1, 0);
    if ((int)status == 0) status = lab_call(c, LUA_PCALL, L, 0, 1, 0);
    size_t len = 0;
    uint64_t rp = lab_call(c, LUA_TOLSTRING, L, (uint64_t)(int64_t)(-1), (uint64_t)(uintptr_t)&len, 0);
    FILE *o = fopen("wzm_exec_out.tmp", "wb");
    if (o) {
        if ((int)status != 0) fputs("ERROR: ", o);
        if (rp) fwrite(HP(rp), 1, len, o); else fputs("(no string result)", o);
        fclose(o); remove("wzm_exec_out.txt"); rename("wzm_exec_out.tmp", "wzm_exec_out.txt");
    }
    lab_call(c, LUA_SETTOP, L, top, 0, 0);
    fprintf(stderr, "[gfx] wzm_exec.lua ran (%ld bytes): status %d, %zu bytes out\n", n, (int)status, len); fflush(stderr);
    free(src);
}
#else
static void lab_exec_file(Ctx *c, uint64_t L) { (void)c; (void)L; }
#endif
/* ---- LAN play (System Link), driven by the LAN PLAY page of wzmGraphics.lua. The game's own LAN code is intact but its
 * server browser menu (MPSystemLinkMenu) is missing from the mobile build, so the page calls the browser's natives:
 *   search: what the browser's refresh does (0x17a7760): clear the list, then broadcast "getinfo" to UDP ports
 *           26016..26025 (0x14c6b14(controller, {0, 0, port 26016, count 10})); hosts answer "inforesponse".
 *   list:   found hosts at [[0x5657880]+0x75c] (count, 0xf45f04), info string per entry (0xf45f6c(index, out, size)).
 *   join:   what the browser's join does (0x17a797c): copy the entry's host record (0xf45f1c(index, out)), leave a
 *           party we are in (0x1244370 / 0x12443c0 / 0x12445cc), then join the host's party (0x14c76f8(controller, rec)).
 * The host's party then takes us into its match when it starts. */
#define LAN_COUNT   0xf45f04
#define LAN_INFO    0xf45f6c
#define LAN_ENTRY   0xf45f1c
#define LAN_CLEAR   0xf464e0
#define LAN_RESET   0xf45d64
#define LAN_SEARCH  0x14c6b14
#define LAN_JOIN    0x14c76f8
#define LAN_MAX     12
static char lan_info[LAN_MAX][320]; static int lan_n = 0, lan_gen = 0;
volatile int rt_lan_poll_want = 0;   /* set while the LAN PLAY page is open: the found-games list is read each tick */
/* ---- [side] keep our lobby slot on the side picked on the main menu (SPECGRU = team 2 / KORTAC = team 1) ----
 * Player report 2026-12-07 (RC40, ROG Ally): SPECGRU picked, spawned on KORTAC. The Lua's party_requestTeam is not
 * enough: in the local lobby phase the game puts slot 0's team back to 0 a few times a second (a periodic copy from the
 * second party 0x5d38d68), and the match then balances the host onto the team with fewer players. Same fix as Android
 * (wzm_android.js sideKeep, 2026-12-05): every frame on the main thread (entry of 0x209f6f0 from 0x1449cec), while
 * wzmGraphics.lua G.sideKeepTick says so (front end, we host, slot 0 is us, a team mode: "set:side_keep=1|2", refreshed
 * every second; dropped after 15 s without a refresh), the party's own setter 0x1246bf0(party, slot 0, team) runs on
 * both parties that are active (+0x51ec9), hold our player in slot 0 (member id at +0x2100 = the lobby party's) and have
 * team 0, 1 or 2 there (+0x22e0) different from the side's. WZM_SIDE_KEEP=0 turns it off. */
static volatile int side_keep_want;
static volatile uint64_t side_keep_at;
static int side_keep_sets, side_keep_logged_want = -1;
void lab_side_keep_set(int w) {
    if (w != 1 && w != 2) w = 0;
    if (w != side_keep_want || w != side_keep_logged_want) {
        if (!w && side_keep_sets) fprintf(stderr, "[side] keep off (lobby team set %d time(s) since the last change)\n", side_keep_sets);
        else if (w) fprintf(stderr, "[side] keep our lobby slot on team %d (%s)\n", w, w == 1 ? "KORTAC" : "SPECGRU");
        fflush(stderr);
        side_keep_logged_want = w; side_keep_sets = 0;
    }
    side_keep_want = w; side_keep_at = lab_now_ms();
}
void lab_side_keep_frame(Ctx *c) {
    static int on = -1; if (on < 0) { const char *e = getenv("WZM_SIDE_KEEP"); on = !(e && !strcmp(e, "0")); }
    int w = side_keep_want;
    if (!on || (w != 1 && w != 2)) return;
    if (lab_now_ms() - side_keep_at > 15000) { side_keep_want = 0; fprintf(stderr, "[side] keep dropped (no refresh for 15 s; lobby team set %d time(s))\n", side_keep_sets); fflush(stderr); side_keep_sets = 0; side_keep_logged_want = 0; return; }
    static const uint64_t parts[2] = { 0x5da2db8, 0x5d38d68 };
    uint64_t me = ld64(IMG(0x5da2db8) + 0x2100);
    int need = 0, team[2] = {0, 0};
    for (int i = 0; i < 2; i++) {
        uint64_t P = IMG(parts[i]);
        if (!*(volatile uint8_t *)HP(P + 0x51ec9) || ld64(P + 0x2100) != me) continue;
        int t = (int)(int32_t)ld32(P + 0x22e0); team[i] = t;
        if (t != w && (t == 0 || t == 1 || t == 2)) need |= 1 << i;
    }
    if (!need) return;
    static __thread Ctx *sv; if (!sv) { sv = malloc(sizeof *sv); if (!sv) return; }
    *sv = *c;
    for (int i = 0; i < 2; i++) if (need & (1 << i)) {
        uint64_t P = IMG(parts[i]);
        uint64_t ret = lab_call(c, 0x1246bf0, P, 0, (uint64_t)w, 0);
        side_keep_sets++;
        static int nlog = 0; static int lastkey[2] = { -1, -1 };
        int key = team[i] * 4 + w;
        if (key != lastkey[i] && nlog < 60) { nlog++; lastkey[i] = key;
            fprintf(stderr, "[side] party %llx slot 0 team %d -> %d (ret %llu, now %d, sets %d)\n", (unsigned long long)parts[i], team[i], w,
                    (unsigned long long)(ret & 0xff), (int)(int32_t)ld32(P + 0x22e0), side_keep_sets); fflush(stderr); }
    }
    *c = *sv;
}

/* [rejoin] (2026-12-23, online round) a second JOIN while the first one was loading or already in the match took the party away
 * under the running match and crashed. 2 = in a match, 1 = a join is under way (12 s, 60 s once a host with a running
 * match took us; over when the party was left with an error, or when we are in the lobby of a host that has not started), 0 = free. Lua: cfg.lan_busy (wzmGraphics.lua G.lanJoin). */
static volatile uint64_t lan_join_at; static int lan_join_lobby;
static int lan_busy(void) {
    extern int rt_in_frontend(void); if (!rt_in_frontend()) return 2;
    uint64_t at = lan_join_at, P = IMG(0x5da2db8); if (!at) return 0;
    int guest = *(volatile uint8_t *)HP(P + 0x51ec9) && !*(volatile uint8_t *)HP(P + 0x51ec8);
    if (guest && lan_join_lobby) return 0;
    return lab_now_ms() - at < (guest ? 60000u : 12000u);
}
static void lab_lan_cmd(Ctx *c, const char *cmd);
void rt_lab_lobby_poll(Ctx *c) { lab_lan_cmd(c, "lobby_poll"); }   /* [guestxp] dmz_guest.inc */
static void lab_lan_cmd(Ctx *c, const char *cmd) {
    if (!strcmp(cmd, "search") || !strcmp(cmd, "lobby_poll")) {   /* lobby_poll: [lobby] a guest asks the host for its settings (quiet) */
        lab_call(c, LAN_CLEAR, (uint64_t)-1, 1, 0, 0);
        lab_call(c, LAN_RESET, 0, 0, 0, 0);
        static uint32_t params[6]; memset(params, 0, sizeof params); params[4] = 26016; params[5] = 10;
        lab_call(c, LAN_SEARCH, 0, (uint64_t)params, 0, 0);
        if (cmd[0] == 'l') return;
        /* the game's list is empty now: so is ours, with a new generation, so wzmGraphics.lua G.laTick never joins from the
         * list of an earlier search (join by IP after the host restarted its lobby took an empty record, error 41) */
        lan_n = 0; memset(lan_info, 0, sizeof lan_info); lan_gen++;
        fprintf(stderr, "[lan] search: getinfo broadcast to UDP 26016..26025\n"); fflush(stderr);
    } else if (!strncmp(cmd, "lobby_mpstart=", 14)) {   /* [modeleft] G.lanStart (lobby_: Android passes on only those): <map>:<team 1 realistic>:<team 2 realistic> */
        char map[64]; const char *q = strchr(cmd + 14, ':'); size_t n = q ? (size_t)(q - cmd - 14) : strlen(cmd + 14); if (n >= sizeof map) n = sizeof map - 1;
        memcpy(map, cmd + 14, n); map[n] = 0; lab_mp_match(map, q ? q + 1 : NULL);
    } else if (!strcmp(cmd, "lobby_leave_join") && lan_busy()) {   /* [rejoin] JOIN pressed again: the join is refused, so nothing is left either */
        fprintf(stderr, "[lobby] leave for a join: not now (busy %d)\n", lan_busy()); fflush(stderr);
    } else if (!strcmp(cmd, "lobby_leave") || !strcmp(cmd, "lobby_leave_join")) {   /* [lobby] LEAVE LOBBY of a guest: leave the host's lobby party the way the game's own
         * leave command (handler 0x20ee400) does: lobby party 0x118ca08() = img+0x5da2db8, active (+0x51ec9) and not its host
         * (+0x51ec8) -> member ref = 0x118ee8c(party, controller 0), reason = 0x2893508(&err, &0, 0x17), then 0x12467d0 =
         * 0x1246174(party, &ref, show_error 0, &err). The host is told (its member list drops us), ours is a fresh solo one. */
        uint64_t P = IMG(0x5da2db8);
        uint8_t act = *(uint8_t *)HP(P + 0x51ec9), host = *(uint8_t *)HP(P + 0x51ec8);
        if (act && !host) {
            static uint64_t ref[2], err[8], z;
            ref[0] = lab_call(c, 0x118ee8c, P, 0, 0, 0); ref[1] = 0; memset(err, 0, sizeof err); z = 0;
            lab_call(c, 0x2893508, (uint64_t)err, (uint64_t)&z, 0x17, 0);
            lab_call(c, 0x1246174, P, (uint64_t)ref, 0, (uint64_t)err);
            lan_join_at = 0; lan_join_lobby = 0;   /* [rejoin] free for the next join at once */
            fprintf(stderr, "[lobby] left the host's lobby (party now active %d, members %u)\n", *(uint8_t *)HP(P + 0x51ec9), *(uint32_t *)HP(P + 0x20200));
        } else fprintf(stderr, "[lobby] leave: not a guest in a lobby (active %d, host %d)\n", act, host);
        fflush(stderr);
    } else if (!strncmp(cmd, "lobby_area=", 11)) {   /* [poilan] (2026-12-22) the first online match of a lobby (G.lanStart) has no start line of the Lab:
           * the area of its map entry (Storage Town 101, Vacant 102, 0 = none), as "lan-lobby-start" does it above; 0 also for a guest */
        int lid = atoi(cmd + 11); extern volatile int lab_nk_live; extern void rt_locale_set(const char *, int, int);
        int nk = lid == 201 || lid == 202 ? lid - 200 : 0; if (lid < 0 || lid >= 200) lid = 0;   /* [nkguest] */
        lab_nk_live = nk; poi_area_set(lid ? "mp_mgl_verdansk" : NULL, 1, lid); rt_locale_set(lid ? "mp_mgl_verdansk" : NULL, 1, lid >= 100 ? 0 : lid);
        fprintf(stderr, "[poi] online match: area %d\n", lid); fflush(stderr);
    } else if (!strcmp(cmd, "lobby_wake")) {   /* [lobbykeep] (2026-12-22) back in the menu after a match, still in the lobby: its party
         * stayed in the state of the running match (awake byte +0x51eca = 0, flags +0x5203c = 0x220), so the host's next
         * start did nothing and hung at LOADING MAP. 0x119e908(party, controller 0, 1) = the game's own "party awake", as
         * xstartlobby (0x20ee374) calls it: awake 1, flags back to waiting. Host and guest each wake their own side. */
        uint64_t P = IMG(0x5da2db8);
        uint8_t act = *(uint8_t *)HP(P + 0x51ec9), host = *(uint8_t *)HP(P + 0x51ec8), was = *(uint8_t *)HP(P + 0x51eca);
        if (act && !was) lab_call(c, 0x119e908, P, 0, 1, 0);
        /* the private party's "leaving" byte (+0x51ecd): set by every leave (0x1197fcc, which does nothing while it is set) and
         * only cleared when the parties are stopped. In a kept lobby it stayed set: LEAVE GAME did nothing in the next match */
        uint8_t *lv = (uint8_t *)HP(IMG(0x5d38d68) + 0x51ecd), lvw = *lv; if (act) *lv = 0;
        fprintf(stderr, "[lobby] after the match: party active %d, host %d, awake %d -> %d, flags %#x, members %u, leaving %d -> %d\n", act, host, was,
                *(uint8_t *)HP(P + 0x51eca), *(uint32_t *)HP(P + 0x5203c), *(uint32_t *)HP(P + 0x20200), lvw, *lv);
        fflush(stderr);
    } else if (!strncmp(cmd, "lobby_kick=", 11)) {   /* [kick] (2026-12-10) the lobby host removes a player: lan:lobby_kick=<slot>:<xuid>
         * (wzmGraphics.lua: KICK on ONLINE, MAX PLAYERS). The game's own party kick 0x1457d00(party, slot, &reason), as its
         * kick-by-id 0x17ad564 calls it: lobby party 0x118ca08() = img+0x5da2db8, active (+0x51ec9) and ours (+0x51ec8);
         * the member's id at +slot*0x240+0x22f8 must give the same slot back (0x119561c) and match the id from the Lua
         * (a double there: compared with a small tolerance); reason = 0x2893380(&err, &0x7fb884c72fcb9707, 0x13). The host
         * sends ipa_kick_player to the member (0x1247994) and drops it from both parties; the guest gets the game's drop. */
        int slot = -1; double want = 0; sscanf(cmd + 11, "%d:%lf", &slot, &want);
        uint64_t P = IMG(0x5da2db8);
        uint8_t act = *(uint8_t *)HP(P + 0x51ec9), host = *(uint8_t *)HP(P + 0x51ec8);
        uint64_t x = (slot >= 1 && slot < 18) ? ld64(P + (uint64_t)slot * 0x240 + 0x22f8) : 0;
        int s2 = x ? (int)(int32_t)lab_call(c, 0x119561c, P, x, 0, 0) : -1;
        double d = (double)x - want; if (d < 0) d = -d;
        int same = want <= 0 || d <= want * 1e-12 + 1.0;
        unsigned before = *(uint32_t *)HP(P + 0x20200);
        if (act && host && x && s2 == slot && same) {
            static uint64_t err[8], h; memset(err, 0, sizeof err); h = 0x7fb884c72fcb9707ull;
            lab_call(c, 0x2893380, (uint64_t)err, (uint64_t)&h, 0x13, 0);
            lab_call(c, 0x1457d00, P, (uint64_t)slot, (uint64_t)err, 0);
            fprintf(stderr, "[lobby] kicked slot %d (id %llx): members %u -> %u\n", slot, (unsigned long long)x, before, *(uint32_t *)HP(P + 0x20200));
        } else fprintf(stderr, "[lobby] kick slot %d refused (active %d, host %d, id %llx, slot of id %d, id matches %d)\n", slot, act, host, (unsigned long long)x, s2, same);
        fflush(stderr);
    } else if (!strncmp(cmd, "lobby_", 6)) {   /* [lobby] host settings for the guests / Lua note (lab_lobby_cmd, below) */
        extern void lab_lobby_cmd_x(const char *); lab_lobby_cmd_x(cmd);
    } else if (!strncmp(cmd, "online=", 7)) {   /* ONLINE: internet players may be answered (shims_io.c) */
        extern volatile int rt_net_online; rt_net_online = atoi(cmd + 7) != 0;
        fprintf(stderr, "[lan] online play %s\n", rt_net_online ? "on" : "off"); fflush(stderr);
    } else if (!strncmp(cmd, "p2p_peer=", 9)) {   /* online (virtual LAN, wzmnet.c), phase 1: a player's real address to call */
        extern void wzmnet_add_peer(const char *); wzmnet_add_peer(cmd + 9);
    } else if (!strncmp(cmd, "net_", 4)) {   /* internet server browser (wzmnet.c): net_host=, net_join=, net_cancel, net_p2p= */
        extern void wzmnet_cmd(const char *); wzmnet_cmd(cmd);
    } else if (!strncmp(cmd, "ip=", 3)) {   /* JOIN BY IP: the next searches also ask that address (shims_io.c imp_sendto) */
        extern volatile uint32_t rt_lan_direct_ip;
        extern int rt_setting_set(const char *, const char *, const char *); extern int rt_settings_save(void);
        unsigned a, b, cc, d; char tail = 0;
        if (sscanf(cmd + 3, "%u.%u.%u.%u%c", &a, &b, &cc, &d, &tail) == 4 && a < 256 && b < 256 && cc < 256 && d < 256) {
            rt_lan_direct_ip = (a << 24) | (b << 16) | (cc << 8) | d;
            char t[24]; snprintf(t, sizeof t, "%u.%u.%u.%u", a, b, cc, d);
            rt_setting_set("lan", "last_ip", t); rt_settings_save();
            fprintf(stderr, "[lan] join by ip: %s\n", t);
        } else { rt_lan_direct_ip = 0; fprintf(stderr, "[lan] join by ip: off ('%s')\n", cmd + 3); }
        fflush(stderr);
    } else if (!strncmp(cmd, "join=", 5)) {
        int i = atoi(cmd + 5), busy = lan_busy();
        if (busy) { fprintf(stderr, "[lan] join %d: refused, %s\n", i, busy == 2 ? "already in a match" : "a join is under way"); fflush(stderr); return; }   /* [rejoin] */
        static unsigned char rec[0x400]; memset(rec, 0, sizeof rec);
        if (!(lab_call(c, LAN_ENTRY, (uint64_t)i, (uint64_t)rec, 0, 0) & 1)) { fprintf(stderr, "[lan] join %d: no such entry\n", i); fflush(stderr); return; }
        { char hx[0x54 * 3 + 64]; int o = 0; for (int k = 0; k < 0x54; k++) o += snprintf(hx + o, sizeof hx - o, "%02x%s", rec[k], (k & 3) == 3 ? " " : "");
          fprintf(stderr, "[lan] join %d host record: %s name '%.40s'\n", i, hx, (const char *)rec + 0x54); fflush(stderr); }
        { int z = 1; for (int k = 0; k < 0x54 && z; k++) if (rec[k]) z = 0;
          if (z) { fprintf(stderr, "[lan] join %d: empty host record (the list was cleared by a new search): not joined\n", i); fflush(stderr); return; } }
        uint64_t me = lab_call(c, 0x1196d68, 0, 0, 0, 0);
        uint64_t party = *(uint64_t *)HP(IMG(0x5658320));
        if (lab_call(c, 0x1244370, party, me, 0, 0) & 1) {
            if (lab_call(c, 0x12443c0, party, (uint64_t)rec, 0, 0) & 1) { fprintf(stderr, "[lan] join %d: already in that party\n", i); fflush(stderr); return; }
            static uint64_t tmp[4], v; memset(tmp, 0, sizeof tmp); v = *(uint64_t *)HP(IMG(0x567b5c8));
            lab_call(c, 0x2893508, (uint64_t)tmp, (uint64_t)&v, 0x1e, 0);
            lab_call(c, 0x12445cc, party, (uint64_t)tmp, 0, 0);
        }
        lab_call(c, LAN_JOIN, 0, (uint64_t)rec, 0, 0);
        lan_join_lobby = i >= 0 && i < lan_n && strstr(lan_info[i], "|islobby|1") != NULL; lan_join_at = lab_now_ms();   /* [rejoin] */
        dmz_ack = 0;   /* [loack] another host has nothing of ours yet */
        fprintf(stderr, "[lan] join %d: %s\n", i, i >= 0 && i < lan_n ? lan_info[i] : "?"); fflush(stderr);
    }
}
/* [channel] (2026-12-23, online round: beta games did not find each other) the found-games list is not the host's answer:
 * LAN_INFO writes a new info string of the fields the game knows (hostname, mapname, clients, ...), \wzv\ is not one of
 * them. So the answer's tag is kept here by hostname when the answer comes in (lab_lobby_info_hook, "rejected"; '' = an
 * answer without one) and put back in front of the list entry of that hostname (lan_wzv_tag). No age limit: the LAN page keeps
 * reading the list without a new search, and a new answer replaces the old tag. 24 hosts, the oldest makes room. */
static const char *lobby_val(const char *info, const char *key, size_t *len);
static void lobby_clean(char *d, size_t cap, const char *p, size_t n);
static void lobby_lock(void); static void lobby_unlock(void);
static struct { char host[64]; char v[24]; uint64_t at; } lan_wzv[24];
static void lan_wzv_put(const char *info) {   /* a host's answer: its tag by its hostname */
    size_t hl = 0, vl = 0; const char *hv = lobby_val(info, "hostname", &hl), *vv = lobby_val(info, "wzv", &vl);
    if (!hv || !hl) return;
    char h[64], v[24]; lobby_clean(h, sizeof h, hv, hl); lobby_clean(v, sizeof v, vv ? vv : "", vv ? vl : 0);
    int slot = -1, old = 0; lobby_lock();
    for (int i = 0; i < 24; i++) if (lan_wzv[i].at && !strcmp(lan_wzv[i].host, h)) { slot = i; break; }
    if (slot < 0) { for (int i = 1; i < 24; i++) if (lan_wzv[i].at < lan_wzv[old].at) old = i; slot = old; }
    int ch = strcmp(lan_wzv[slot].host, h) || strcmp(lan_wzv[slot].v, v);
    snprintf(lan_wzv[slot].host, sizeof lan_wzv[slot].host, "%s", h); snprintf(lan_wzv[slot].v, sizeof lan_wzv[slot].v, "%s", v); lan_wzv[slot].at = lab_now_ms();
    lobby_unlock();
    static int n = 0; if (ch && n++ < 100) { fprintf(stderr, "[lan] answer from '%s': version %s\n", h, v[0] ? v : "(none: an older build)"); fflush(stderr); }
}
static void lan_wzv_tag(char *buf, size_t cap) {   /* a list entry: \wzv\<tag> in front, from the last answer of its hostname */
    size_t hl = 0; const char *hv = lobby_val(buf, "hostname", &hl); if (!hv || !hl) return;
    char h[64], v[24] = ""; lobby_clean(h, sizeof h, hv, hl);
    lobby_lock();
    for (int i = 0; i < 24; i++) if (lan_wzv[i].at && !strcmp(lan_wzv[i].host, h)) { snprintf(v, sizeof v, "%s", lan_wzv[i].v); break; }   /* (one slot per hostname) */
    lobby_unlock();
    size_t vl = strlen(v), bl = strlen(buf);
    if (!vl || bl + vl + 6 > cap || strstr(buf, "\\wzv\\")) return;
    memmove(buf + vl + 5, buf, bl + 1); memcpy(buf, "\\wzv\\", 5); memcpy(buf + 5, v, vl);
}
static void lab_lan_poll(Ctx *c) {
    int n = (int)lab_call(c, LAN_COUNT, 0, 0, 0, 0); if (n < 0) n = 0; if (n > LAN_MAX) n = LAN_MAX;
    static char buf[0x400]; int changed = n != lan_n;
    for (int i = 0; i < n; i++) {
        buf[0] = 0; lab_call(c, LAN_INFO, (uint64_t)i, (uint64_t)buf, sizeof buf, 0);
        lan_wzv_tag(buf, sizeof buf);   /* [channel] */
        char t[320]; size_t k = 0;
        for (const char *p = buf; *p && k + 2 < sizeof t; p++) { unsigned char ch = (unsigned char)*p; t[k++] = (ch == '\'' || ch < 32 || ch > 126) ? ' ' : ch == '\\' ? '|' : ch == '|' ? '/' : (char)ch; }
        t[k] = 0;
        if (strcmp(t, lan_info[i])) { changed = 1; snprintf(lan_info[i], sizeof lan_info[i], "%s", t); }
    }
    if (changed) { lan_gen++; static int nl = 0; if (nl++ < 50) { fprintf(stderr, "[lan] %d game(s) found%s%s\n", n, n ? ": " : "", n ? lan_info[0] : ""); fflush(stderr); } }
    lan_n = n;
}
/* appends lan_gen=..,lan_list={'..',..}, before the closing brace of the cfg table */
static void lab_lan_cfg(char *cfg, size_t cap) {
    size_t l = strlen(cfg); if (!l || cfg[l - 1] != '}') return;
    extern const char *rt_setting(const char *, const char *, const char *), *rt_player_name(void);   /* the player's name, for the PC main menu */
    const char *pn = rt_player_name(); char q[64]; size_t k = 0;
    for (; pn && *pn && k + 1 < sizeof q; pn++) if ((unsigned char)*pn >= 32 && *pn != '\'' && *pn != '\\') q[k++] = *pn;
    q[k] = 0;
    extern const char *rt_lan_my_ip(void);
    char last[24]; size_t j = 0;   /* LAN GAME: this PC's address (HOST) and the address typed last time (JOIN BY IP) */
    for (const char *p = rt_setting("lan", "last_ip", ""); p && *p && j + 1 < sizeof last; p++) if ((*p >= '0' && *p <= '9') || *p == '.') last[j++] = *p;
    last[j] = 0;
    l--; int o = snprintf(cfg + l, cap - l, "%splayer_name='%s',lan_my_ip='%s',lan_last_ip='%s',lan_busy=%d,lan_gen=%d,lan_list={", (l > 1 && cfg[l - 1] != '{' && cfg[l - 1] != ',') ? "," : "", q, rt_lan_my_ip(), last, lan_busy(), lan_gen);
    if (o < 0 || (size_t)o >= cap - l) { cfg[l] = '}'; return; }
    l += (size_t)o;
    for (int i = 0; i < lan_n; i++) { o = snprintf(cfg + l, cap - l, "'%s',", lan_info[i]); if (o < 0 || (size_t)o >= cap - l - 3) break; l += (size_t)o; }
    /* internet server browser (wzmnet.c): net_p2p, net_games, net_join, ... */
    { extern void wzmnet_cfg(char *, size_t); static char net[6144]; wzmnet_cfg(net, sizeof net);
      if (net[0] && strlen(net) + 5 < cap - l) { o = snprintf(cfg + l, cap - l, "},%s}", net); if (o > 0 && (size_t)o < cap - l) return; } }
    snprintf(cfg + l, cap - l, "}}");
}
/* ---- [lobby] (2026-12-05, wzmGraphics.lua G.lobby*): the lobby host's match settings for its guests, and a note of the Lua
 * kept across Lua resets. Channel = the game's own LAN answer: the host appends \wzm\<settings> to the text of its
 * "inforesponse" (getinfo handler 0x14c6670 -> NET_OutOfBandPrint 0x24491cc(sock, adr, text)); a guest in a lobby
 * searches every ~2 s (lan:search) and its inforesponse handler 0x14c6de4 reads the info string (its first
 * Info_ValueForKey 0x13c6444(info, "rejected" 0x4dd356)). Hooks: tools/hooks.txt 24491cc + 13c6444, rt.c rt_fn_hook.
 * The same on Android (tools/android/wzm_android.js [lobby]), so PC and phone hosts / guests mix, on the LAN path and
 * over internet play (the search goes through the virtual LAN there). Lua -> native: lan:lobby_set=<payload> ('' = off),
 * lan:lobby_mem=<note>. Native -> Lua: cfg lobby_infos={'<age s>|<hostname>|<payload>',..}, lobby_mem='<note>'. */
#define LOBBY_MAX 6
static char lobby_set[400], lobby_mem[300], lobby_ready[120];
/* [channel] (2026-12-23, Luka: "beta players should not be able to play with non beta players and warzone, multiplayer and dmz
 * lobby should only be visible in the corresponding gamemode") every search answer of ours ("inforesponse") starts with
 * \wzv\<proto>.<channel>[.<side>], every search request ("getinfo") carries \wzv\<proto>.<channel>: 4.beta.mp, 4.stable.dmz.
 * The channel is wzmnet.c wzm_channel() (beta / stable), the side the Lua's lan:lobby_sec=<wz|mp|dmz> (what we host).
 * wzmGraphics.lua hides found games of another version or side, refuses joining them (also JOIN BY IP and internet play,
 * which go through the same search), and as the host removes lobby members whose search had another tag or none (builds
 * before this one). [w452] with the BO6 guns installed the channel word gets the set's letters (4.betaxabcd.mp, lab_w452_tag). The same on Android (wzm_android.js [channel]). */
#define WZV_PROTO "4"   /* 4: [hiddenops] operator rows (2026-12-23): a 3 build lacks them, so the two must not meet */
static char lobby_sec[8];
static struct { char who[48]; char v[24]; uint64_t at; } lobby_ver[18];   /* the host: the tag of each player's last search */
static void lobby_wzv(char *out, size_t n, int side) {
    extern const char *wzm_channel(void);
    snprintf(out, n, WZV_PROTO ".%s%s%s%s", wzm_channel(), lab_w452_tag(), side && lobby_sec[0] ? "." : "", side ? lobby_sec : "");
}
static volatile int lobby_hosting;   /* [lobbykeep] lan:lobby_hosting (wzmGraphics.lua G.lanHost / G.lanStop) */
int rt_lobby_hosting(void) { return lobby_hosting; }   /* shims_vulkan.c: a minimized host must not stand still, also with an empty lobby */
static volatile int lobby_drops = 0, lobby_drop_why = 0;   /* party left with an error / lobby error (rt.c hooks): count, last reason */
void lab_lobby_drop(int kind, int reason) {
    lan_join_at = 0;   /* [rejoin] the join failed or the lobby is gone: free for the next one */
    lobby_drop_why = kind * 1000 + (reason & 0x3ff); __atomic_add_fetch(&lobby_drops, 1, __ATOMIC_SEQ_CST);
    fprintf(stderr, "[lobby] dropped from the party (kind %d, reason %d)\n", kind, reason); fflush(stderr);
}
static struct { char host[48]; char pay[400]; uint64_t at; } lobby_inf[LOBBY_MAX];
static volatile int lobby_lk = 0;
static void lobby_lock(void) { while (__atomic_exchange_n(&lobby_lk, 1, __ATOMIC_ACQUIRE)) { } }
static void lobby_unlock(void) { __atomic_store_n(&lobby_lk, 0, __ATOMIC_RELEASE); }
static void lobby_clean(char *d, size_t cap, const char *p, size_t n) {   /* printable ASCII, no quote / backslash */
    size_t k = 0;
    for (size_t i = 0; i < n && p[i] && k + 1 < cap; i++) { unsigned char ch = (unsigned char)p[i]; d[k++] = (ch < 32 || ch > 126 || ch == '\'' || ch == '\\' || ch == '"') ? ' ' : (char)ch; }
    d[k] = 0;
}
void lab_lobby_cmd_x(const char *cmd) {
    if (!strncmp(cmd, "lobby_set=", 10)) {
        char t[sizeof lobby_set]; lobby_clean(t, sizeof t, cmd + 10, strlen(cmd + 10));
        lobby_lock(); int ch = strcmp(t, lobby_set) != 0; if (ch) snprintf(lobby_set, sizeof lobby_set, "%s", t); lobby_unlock();
        static int nl = 0; if (ch && nl++ < 200) { fprintf(stderr, "[lobby] host settings %s%s\n", t[0] ? "for the guests: " : "off", t); fflush(stderr); }
    } else if (!strncmp(cmd, "lobby_ready=", 12)) {   /* [ready] */
        char t[sizeof lobby_ready]; lobby_clean(t, sizeof t, cmd + 12, strlen(cmd + 12));
        dmz_my_note(t);   /* [guestxp] */
        lobby_lock(); int ch = strcmp(t, lobby_ready) != 0; if (ch) snprintf(lobby_ready, sizeof lobby_ready, "%s", t); lobby_unlock();
        static int nl = 0; if (ch && nl++ < 60) { fprintf(stderr, "[lobby] ready note for the host: %s\n", t[0] ? t : "(none)"); fflush(stderr); }
    } else if (!strncmp(cmd, "lobby_mem=", 10)) {
        lobby_lock(); lobby_clean(lobby_mem, sizeof lobby_mem, cmd + 10, strlen(cmd + 10)); lobby_unlock();
    } else if (!strncmp(cmd, "lobby_sec=", 10)) {   /* [channel] the side of the game we host: wz / mp / dmz ('' = none) */
        const char *v = cmd + 10; char t[8] = "";
        if (!strcmp(v, "wz") || !strcmp(v, "mp") || !strcmp(v, "dmz")) snprintf(t, sizeof t, "%s", v);
        lobby_lock(); int ch = strcmp(t, lobby_sec) != 0; if (ch) snprintf(lobby_sec, sizeof lobby_sec, "%s", t); lobby_unlock();
        static int nl = 0; if (ch && nl++ < 60) { char w[40]; lobby_wzv(w, sizeof w, 1); fprintf(stderr, "[lobby] our search answers say version %s\n", w); fflush(stderr); }
    } else if (!strncmp(cmd, "lobby_hosting=", 14)) {   /* [lobbykeep] "we host": kept across the Lua state of each match */
        int h = cmd[14] == '1';
        if (h != lobby_hosting) { fprintf(stderr, "[lobby] hosting %s\n", h ? "on" : "off"); fflush(stderr); }
        lobby_hosting = h;
    } else if (!strncmp(cmd, "lobby_move=", 11)) {   /* [omni] the host's movement rule for a guest (-1 = not a guest) */
        extern volatile int rt_omni_guest; rt_omni_guest = atoi(cmd + 11);
    } else if (!strncmp(cmd, "lobby_tpp=", 10)) {   /* [tpp] the host's third-person rule for a guest (-1 = not a guest) */
        extern volatile int rt_tpp_guest; rt_tpp_guest = atoi(cmd + 10);
    } else if (!strncmp(cmd, "lobby_night=", 12)) {   /* [rain] the host's time and weather on Rebirth (-1 = not a guest) */
        rt_rain_guest = atoi(cmd + 12);
    } else if (!strncmp(cmd, "lobby_guest_stats=", 18)) {
        /* [gueststats] (2026-12-10) a guest keeps its own operator, skins and loadouts in the host's match. The stats source
         * (0x1ffdcc0: per-controller override at [img+0xbacf760 + c*16 + 0x180] flag / +0x184 value, else onlinegame 1 ->
         * 0 online, else systemlink & 1) went to 0 = the online profile when joining, never loaded offline: no player data
         * in the match, and the host's server got the defaults. As a guest: override = 1 (offline) for controller 0. */
        extern uint64_t rt_img_base; int on = cmd[18] == '1'; static int mine;
        if (rt_img_base) {
            volatile uint8_t *f = (volatile uint8_t *)(uintptr_t)(rt_img_base + 0xbacf760 + 0x180);
            volatile int32_t *v = (volatile int32_t *)(uintptr_t)(rt_img_base + 0xbacf760 + 0x184);
            if (on) { *v = 1; *f = 1; mine = 1; } else if (mine) { *f = 0; mine = 0; }
            fprintf(stderr, "[lobby] stats source: %s\n", on ? "offline profile kept (guest)" : "normal"); fflush(stderr);
        }
    }
}
/* [ready] (2026-12-18, DMZ's ready screen) guest -> host: the guest's search request ("getinfo", 0x14c6b14, every 2 s while it
 * is in a lobby) is an info string with its gamertag; the note of the Lua (lan:lobby_ready=<id>:<round>:<0/1>) goes in as
 * \\wzr\\<note>. rt_fn_hook 0x13c685c: Info_SetValueForKey(info, key, value), key "gamertag" (0x5610e0, the last one set).
 * The host's getinfo handler 0x14c6670 asks "hostname" (0x4e3335) first: lab_lobby_info_hook reads the note there.
 * -> Lua: cfg lobby_guests={'<age s>|<gamertag>|<note>',..}. */
static struct { char who[48]; char note[120]; uint64_t at; } lobby_gst[18];
int lab_lobby_set_hook(Ctx *c) {
    if (c->x[1] != IMG(0x5610e0) || !c->x[0]) return 0;
    char *s = (char *)HP(c->x[0]);
    if (strncmp(s, "getinfo", 7)) return 0;
    size_t l = strlen(s); if (l && s[l - 1] == '\n') return 0;
    if (!strstr(s, "\\wzv\\") && l + 40 < 1000) {   /* [channel] our version, for the host */
        char w[40]; lobby_wzv(w, sizeof w, 0); snprintf(s + l, 1024 - l, "\\wzv\\%s", w); l = strlen(s);
        static int nv = 0; if (nv++ < 3) { fprintf(stderr, "[lobby] search request with version %s\n", w); fflush(stderr); }
    }
    { char q[64]; int m; if (!strstr(s, "\\wzq\\") && (m = dmz_xp_ask(q, sizeof q)) > 0) {   /* [guestxp] in a raid as a guest (after the version: the host removes who has none) */
        if (l + (size_t)m + 90 < 1000) memcpy(s + l, q, (size_t)m + 1); return 0; } }
    if (!lobby_ready[0] || strstr(s, "\\wzr\\")) return 0;
    char n[sizeof lobby_ready]; lobby_lock(); memcpy(n, lobby_ready, sizeof n); lobby_unlock();
    if (l + strlen(n) + 90 > 1000) return 0;
    snprintf(s + l, 1024 - l, "\\wzr\\%s", n);
    dmz_lo_send(s);   /* [dmzguest] */
    return 0;
}
/* rt_fn_hook 0x24491cc: NET_OutOfBandPrint(sock w0, adr x1, text x2): the host's inforesponse gets \wzv\<version> first
 * ([channel], at the front so the found-games list, cut at 320 characters, always has it) and \wzm\<settings> at the end.
 * 1 = the packet is not sent ([sololist]) */
static size_t lobby_real_clients(char *s, size_t n) {   /* [fewbots] after a match its bots are still lobby members: the lists count people */
    char *a = strstr(s, "\\clients\\"); if (!a || !(strstr(s, "\\isLobby\\1") || strstr(s, "\\islobby\\1"))) return n;   /* the game writes isLobby, its list of found games islobby */
    a += 9; char *e = a; while (*e >= '0' && *e <= '9') e++;
    int now = rt_lobby_people(); if (now < 1 || now >= atoi(a)) return n;
    char d[12]; size_t k = (size_t)snprintf(d, sizeof d, "%d", now), o = (size_t)(e - a); if (k > o) return n;
    memcpy(a, d, k); memmove(a + k, e, strlen(e) + 1); return n - (o - k);
}
int lab_lobby_oob_hook(Ctx *c) {
    const char *t = (const char *)HP(c->x[2]);
    if (!t || strncmp(t, "inforesponse\n", 13)) return 0;
    /* [sololist] (2026-12-23, online round) the game answers searches whenever its lobby party is up and ours, so also in a match
     * played alone: other devices listed it, and JOIN ended in DEV ERROR 6144. No lobby opened (HOST) = no answer. A hosted
     * lobby keeps lobby_hosting while its match runs and stays in the lists. */
    if (!lobby_hosting) { static int ns = 0; if (ns++ < 5) { fprintf(stderr, "[lobby] a search is not answered: we host no lobby\n"); fflush(stderr); } return 1; }
    char p[sizeof lobby_set], w[40]; lobby_lock(); memcpy(p, lobby_set, sizeof p); lobby_wzv(w, sizeof w, 1); lobby_unlock();
    static __thread char buf[2048];
    size_t n = strlen(t), m = strlen(p), wl = strlen(w);
    char k[80]; size_t kn = dmz_xp_answer(k, sizeof k);   /* [guestxp] only to a guest that asked in the raid: it needs no settings then */
    static int nl = 0;
    if (n + wl + 6 > 1000) return 0;
    if (t[13] == '\\') { memcpy(buf, t, 13); memcpy(buf + 13, "\\wzv\\", 5); memcpy(buf + 18, w, wl); memcpy(buf + 18 + wl, t + 13, n - 13 + 1); }
    else { memcpy(buf, t, n); memcpy(buf + n, "\\wzv\\", 5); memcpy(buf + n + 5, w, wl + 1); }   /* (not an info string at the front: at the end) */
    n = lobby_real_clients(buf, n + wl + 5);
    if (kn && n + kn < 1000) { memcpy(buf + n, k, kn + 1); c->x[2] = (uint64_t)(uintptr_t)buf; return 0; }
    if (m && n + m + 8 > 1000) { if (nl++ < 5) { fprintf(stderr, "[lobby] inforesponse too long for the settings (%zu + %zu)\n", n, m); fflush(stderr); } m = 0; }
    { unsigned a = dmz_lo_ack(); if (a && n + m + 5 + 13 < 1000) n += (size_t)snprintf(buf + n, sizeof buf - n, "\\wzk\\%08x", a); }   /* [loack] */
    if (m) { memcpy(buf + n, "\\wzm\\", 5); memcpy(buf + n + 5, p, m + 1); n += m + 5; }
    c->x[2] = (uint64_t)(uintptr_t)buf;
    if (m && nl++ < 20) { fprintf(stderr, "[lobby] inforesponse with the host settings (%zu bytes, version %s)\n", n, w); fflush(stderr); }
    return 0;
}
static const char *lobby_val(const char *info, const char *key, size_t *len) {   /* Info string "\k\v\k\v": value of key */
    size_t kl = strlen(key);
    for (const char *p = info; (p = strchr(p, '\\')) != NULL; ) {
        p++; const char *e = strchr(p, '\\'); if (!e) return NULL;
        if ((size_t)(e - p) == kl && !strncmp(p, key, kl)) { const char *v = e + 1, *ve = strchr(v, '\\'); *len = ve ? (size_t)(ve - v) : strlen(v); return v; }
        p = strchr(e + 1, '\\'); if (!p) return NULL;
    }
    return NULL;
}
/* rt_fn_hook 0x13c6444: Info_ValueForKey(info x0, key x1); key "rejected" (0x4dd356) = the client's inforesponse handler */
static void lobby_guest_note(const char *info) {
    dmz_lo_req(NULL); size_t nl = 0, gl = 0; const char *nv = lobby_val(info, "wzr", &nl); if (!nv || !nl) return;
    const char *gv = lobby_val(info, "gamertag", &gl);
    char who[48], note[120]; lobby_clean(who, sizeof who, gv ? gv : "", gv ? gl : 0); lobby_clean(note, sizeof note, nv, nl);
    for (char *p = who; *p; p++) if (*p == '|') *p = ' ';
    for (char *p = note; *p; p++) if (*p == '|') *p = ' ';
    { size_t vl = 0; const char *lo = lobby_val(info, "wzl", &vl), *q = strchr(note, ':'); if (lo && vl && q) dmz_lo_got(note, (size_t)(q - note), lo, vl); dmz_lo_note(note); dmz_lo_req(note); }   /* [dmzguest] [loack] */
    const char *sc = strchr(note, ':'); size_t kl = sc ? (size_t)(sc - note) + 1 : strlen(note);   /* one entry per xuid */
    int slot = -1, old = 0; lobby_lock();
    for (int i = 0; i < 18; i++) if (lobby_gst[i].at && !strncmp(lobby_gst[i].note, note, kl)) { slot = i; break; }
    if (slot < 0) { for (int i = 1; i < 18; i++) if (lobby_gst[i].at < lobby_gst[old].at) old = i; slot = old; }
    int ch = strcmp(lobby_gst[slot].note, note) != 0;
    snprintf(lobby_gst[slot].who, sizeof lobby_gst[slot].who, "%s", who); snprintf(lobby_gst[slot].note, sizeof lobby_gst[slot].note, "%s", note); lobby_gst[slot].at = lab_now_ms();
    lobby_unlock();
    static int n = 0; if (ch && n++ < 100) { fprintf(stderr, "[lobby] ready note from '%s': %s\n", who, note); fflush(stderr); }
}
/* [channel] the host: which version each player's search request had (none = a build before this one) */
static void lobby_guest_ver(const char *info) {
    size_t gl = 0, vl = 0; const char *gv = lobby_val(info, "gamertag", &gl), *vv = lobby_val(info, "wzv", &vl);
    if (!gv || !gl) return;
    char who[48], v[24]; lobby_clean(who, sizeof who, gv, gl); lobby_clean(v, sizeof v, vv ? vv : "", vv ? vl : 0);
    for (char *p = who; *p; p++) if (*p == '|') *p = ' ';
    for (char *p = v; *p; p++) if (*p == '|') *p = ' ';
    int slot = -1, old = 0; lobby_lock();
    for (int i = 0; i < 18; i++) if (lobby_ver[i].at && !strcmp(lobby_ver[i].who, who)) { slot = i; break; }
    if (slot < 0) { for (int i = 1; i < 18; i++) if (lobby_ver[i].at < lobby_ver[old].at) old = i; slot = old; }
    int ch = strcmp(lobby_ver[slot].who, who) || strcmp(lobby_ver[slot].v, v);
    snprintf(lobby_ver[slot].who, sizeof lobby_ver[slot].who, "%s", who); snprintf(lobby_ver[slot].v, sizeof lobby_ver[slot].v, "%s", v); lobby_ver[slot].at = lab_now_ms();
    lobby_unlock();
    static int n = 0; if (ch && n++ < 100) { fprintf(stderr, "[lobby] search from '%s': version %s\n", who, v[0] ? v : "(none: an older build)"); fflush(stderr); }
}
int lab_lobby_info_hook(Ctx *c) {
    if (c->x[1] == IMG(0x4e3335) && c->x[0]) { const char *info = (const char *)HP(c->x[0]); size_t ql = 0; const char *qv = lobby_val(info, "wzq", &ql); dmz_xp_asked(qv, ql);   /* [guestxp] */
        if (lobby_set[0]) { lobby_guest_ver(info); lobby_guest_note(info); } else dmz_lo_req(NULL); return 0; }   /* [channel] [ready] (we host) */
    if (c->x[1] != IMG(0x4dd356) || !c->x[0]) return 0;
    const char *info = (const char *)HP(c->x[0]);
    lan_wzv_put(info);   /* [channel] every answer: its tag for the found-games list */
    { size_t kl = 0; const char *kv = lobby_val(info, "wzk", &kl); if (kv) dmz_lo_acked(kv, kl); }   /* [loack] */
    { size_t kl = 0; const char *kv = lobby_val(info, "wzx", &kl); if (kv && kl) dmz_xp_got(kv, kl); }   /* [guestxp] */
    size_t pl = 0, hl = 0; const char *pv = lobby_val(info, "wzm", &pl);
    if (!pv || !pl) return 0;
    const char *hv = lobby_val(info, "hostname", &hl);
    char host[48], pay[400]; lobby_clean(host, sizeof host, hv ? hv : "", hv ? hl : 0); lobby_clean(pay, sizeof pay, pv, pl);
    uint64_t now = lab_now_ms(); int slot = -1, old = 0;
    lobby_lock();
    for (int i = 0; i < LOBBY_MAX; i++) if (!strcmp(lobby_inf[i].host, host)) { slot = i; break; }
    if (slot < 0) { for (int i = 1; i < LOBBY_MAX; i++) if (lobby_inf[i].at < lobby_inf[old].at) old = i; slot = old; }   /* else the oldest (or an empty) slot */
    int ch = strcmp(lobby_inf[slot].pay, pay) != 0;
    snprintf(lobby_inf[slot].host, sizeof lobby_inf[slot].host, "%s", host); snprintf(lobby_inf[slot].pay, sizeof lobby_inf[slot].pay, "%s", pay); lobby_inf[slot].at = now;
    lobby_unlock();
    static int nl = 0; if (ch && nl++ < 200) { fprintf(stderr, "[lobby] host settings from '%s': %s\n", host, pay); fflush(stderr); }
    return 0;
}
/* appends lobby_infos={..},lobby_mem='..' before the closing brace of the cfg table */
static void lab_lobby_cfg(char *cfg, size_t cap) {
    size_t l = strlen(cfg); if (!l || cfg[l - 1] != '}') return;
    l--;
    uint64_t now = lab_now_ms();
    lobby_lock();
    int lp = -1, pp = -1, lh = -1;   /* lobby party active / the private party (*[img+0x5657960] + 8) active: LEAVE LOBBY / STOP HOSTING */
    { uint64_t P = IMG(0x5da2db8); lp = *(uint8_t *)HP(P + 0x51ec9); lh = *(uint8_t *)HP(P + 0x51ec8);
      uint64_t q = *(uint64_t *)HP(IMG(0x5657960)); if (q) pp = *(uint8_t *)HP(q + 8 + 0x51ec9); }
    int o = snprintf(cfg + l, cap - l, "%slobby_drops=%d,lobby_drop_why=%d,lobby_act=%d,lobby_priv=%d,lobby_host=%d,lobby_hosting=%d,lobby_mem='%s',lobby_infos={", (l > 1 && cfg[l - 1] != '{' && cfg[l - 1] != ',') ? "," : "",
                     lobby_drops, lobby_drop_why, lp, pp, lh, lobby_hosting, lobby_mem);
    if (o < 0 || (size_t)o >= cap - l - 4) { lobby_unlock(); cfg[l] = '}'; cfg[l + 1] = 0; return; }
    l += (size_t)o;
    for (int i = 0; i < LOBBY_MAX; i++) if (lobby_inf[i].at && now - lobby_inf[i].at < 60000) {
        o = snprintf(cfg + l, cap - l, "'%u|%s|%s',", (unsigned)((now - lobby_inf[i].at) / 1000), lobby_inf[i].host, lobby_inf[i].pay);
        if (o < 0 || (size_t)o >= cap - l - 4) break; l += (size_t)o;
    }
    if (cap - l > 80) { char w[40]; lobby_wzv(w, sizeof w, 1); l += (size_t)snprintf(cfg + l, cap - l, "},lobby_wzv='%s',lobby_vers={", w); }   /* [channel] */
    for (int i = 0; i < 18; i++) if (lobby_ver[i].at && now - lobby_ver[i].at < 30000) {
        o = snprintf(cfg + l, cap - l, "'%u|%s|%s',", (unsigned)((now - lobby_ver[i].at) / 1000), lobby_ver[i].who, lobby_ver[i].v);
        if (o < 0 || (size_t)o >= cap - l - 4) break; l += (size_t)o;
    }
    if (cap - l > 24) l += (size_t)snprintf(cfg + l, cap - l, "},lobby_guests={");
    for (int i = 0; i < 18; i++) if (lobby_gst[i].at && now - lobby_gst[i].at < 30000) {   /* [ready] */
        o = snprintf(cfg + l, cap - l, "'%u|%s|%s',", (unsigned)((now - lobby_gst[i].at) / 1000), lobby_gst[i].who, lobby_gst[i].note);
        if (o < 0 || (size_t)o >= cap - l - 4) break; l += (size_t)o;
    }
    lobby_unlock();
    snprintf(cfg + l, cap - l, "}}");
}
#if WZM_OLDMAPS
/* [nktown] Nuketown is Hardhat with another map zone, and the game loads a map's zones as soon as the map is picked in
 * the lobby (the lobby map dvar 3ef237da69bb64ef6), long before the start line. So the pick is watched here, on the main
 * thread every 200 ms, in the front end only: when the Lab's selected map changes between NUKETOWN and anything else,
 * lab_nk_live follows and the lobby map is cleared and set again 0.8 s later, which makes the game load the map's zones
 * afresh (tested 2026-12-13: an empty or unknown name and then the map again -> a second "[zone] load"). */
/* [nkguest] when the game last opened the Hardhat map zone (or Nuketown in its place), and its shader zone, the last one of a map load:
 * loading = until 3 s after the shader zone (a load that was broken off never gets there: 30 s) */
static volatile uint64_t nk_load_at, nk_shader_at;
static volatile int nk_as = -1;   /* [nkreload] what the Hardhat map zone in memory really is (0 Hardhat, 1 Nuketown, 2 winter), -1 = not known / another map */
void lab_nk_loading(int shaders) { if (shaders) nk_shader_at = lab_now_ms(); else { nk_shader_at = 0; nk_load_at = lab_now_ms(); nk_as = lab_nk_live; } }
static int nk_loading(void) { uint64_t n = lab_now_ms(), s = nk_shader_at, m = nk_load_at; return m && (s ? n - s < 3000 : n - m < 30000); }
static void lab_nk_tick(Ctx *c, uint64_t L) {
    static int have = -1; if (have < 0) have = strstr(oldmaps_prefix(), "\"mp_mgl_nuketown\"") != NULL;
    if (!have) return;
    static int phase; static uint64_t t_back; char res[128];
    static const char setmap[] =
        "local l=rawget(_G,'ProjectWZMLocalCustomization') local r=rawget(_G,'ProjectWZMRealMap') "
        "local p=l and l.selectedMap local h=rawget(_G,'ProjectWZMGfx') if type(h)=='table' and h.guestNow and h.guestNow() then p=h.guestMap and h.guestMap() or '-' if p=='-' then p='mp_mgl_hardhat' end end "   /* [nkguest] a guest: the host's map; only Hardhat is ever cleared, so that when it is not known now */
        "local v=(p and r) and (r(p)) or nil if type(v)~='string' then return 'none' end "
        "for k,f in pairs(Dvar) do if tostring(k):find('e3cb005036e0c0f',1,true) then f('#x3ef237da69bb64ef6',v) end end return v";
    if (phase == 1) {
        if (lab_now_ms() < t_back) return;
        phase = 0; res[0] = 0; lab_run_chunk(c, L, setmap, res, sizeof res);
        fprintf(stderr, "[nktown] lobby map set again: %s\n", res); fflush(stderr); return;
    }
    static const char q[] =   /* [guestmap] '-' for a guest: the host's map stays */
        "local h=rawget(_G,'ProjectWZMGfx') if type(h)=='table' and h.guestNow and h.guestNow() then return h.guestMap and h.guestMap()..'|g' or '-' end "   /* [nkguest] a guest: the host's pick */
        "local l=rawget(_G,'ProjectWZMLocalCustomization') local m=rawget(_G,'ProjectWZMMatchStart') local g=rawget(_G,'CONDITIONS') "
        "if not l or type(l.selectedMap)~='string' or not m or m.phase~='idle' or not g or not g.InGame or g.InGame() then return '-' end "
        "return l.selectedMap";
    res[0] = 0;
    if (lab_run_chunk(c, L, q, res, sizeof res) != 0 || !res[0] || res[0] == '-') return;
    char *gst = strchr(res, '|'); int guest = gst != NULL; if (gst) *gst = 0;
    int want = !strcmp(res, "mp_mgl_nuketown") ? 1 : !strcmp(res, "mp_mgl_nuketown_winter") ? 2 : 0;
    if (want == 2 && !strstr(oldmaps_prefix(), "\"mp_mgl_nuketown_winter\"")) want = 1;   /* [nkguest] a guest without the winter edition: the same map without snow */
    /* [nkreload] (2026-12-24, seen on the Retroid) a join sets the switch at once (lobby_area). With Nuketown picked here and Hardhat at
     * the host (or the other way round) the lobby map keeps its name, so the game kept the wrong zone and the map was missing: compare
     * with the loaded one too. Same in wzm_android.js. */
    if (!want && strcmp(res, "mp_mgl_hardhat")) nk_as = -1;
    int other = nk_as >= 0 && nk_as != want;
    if (want == lab_nk_live && !other) return;
    if (guest && nk_loading()) return;   /* that map is loading right now: a switch in the middle leaves the map without parts (sky, ground), so after it */
    if (guest && !want && strcmp(res, "mp_mgl_hardhat")) { lab_nk_live = 0; return; }   /* the host went on to another map: that one stays, nothing to load again */
    lab_nk_live = want;
    lab_run_chunk(c, L, "for k,f in pairs(Dvar) do if tostring(k):find('e3cb005036e0c0f',1,true) then f('#x3ef237da69bb64ef6','') end end return 'cleared'", res, sizeof res);
    phase = 1; t_back = lab_now_ms() + 800; nk_as = -1;
    fprintf(stderr, "[nktown] map pick: %s; lobby map cleared for a fresh load\n", want == 2 ? "winter Nuketown (the Hardhat map zone will be mp_mgl_nuketown_winter)" : want ? "Nuketown (the Hardhat map zone will be mp_mgl_nuketown)" : "not Nuketown (stock Hardhat zone)"); fflush(stderr);
}
#endif /* WZM_OLDMAPS */
static void lab_gfx_tick(Ctx *c, uint64_t L) {
    br_circle_tick(c);   /* BR bot director: the safe circle */
    rain_night_tick(c, L);   /* [rain] night Rebirth */
    winter_snow_tick(c);     /* [winter] */
    winter_maps_tick(c, L); winter_light_tick(c); winter_fall_tick(c);   /* [wintermaps] */
    lab_exec_file(c, L);
    extern int rt_gfx_cfg_lua(char *, size_t); extern void rt_gfx_command(const char *); extern volatile int rt_gfx_toggle_request;
    static int on = -1; if (on < 0) { const char *e = getenv("WZM_GFX_MENU"); on = !(e && !strcmp(e, "0")); }
    if (!on) return;
    dmz_guest_tick(c);   /* [dmzguest] */
    static char cfg[28672]; rt_gfx_cfg_lua(cfg, sizeof cfg);
    { static int lan_poll = 0; if (lan_poll) lab_lan_poll(c); lab_lan_cfg(cfg, sizeof cfg); lab_surv_cfg(cfg, sizeof cfg); lab_zr_cfg(cfg, sizeof cfg);   /* [survival] [zrounds] */
      lab_lobby_cfg(cfg, sizeof cfg);   /* [lobby] */
      lab_w452_cfg(cfg, sizeof cfg);    /* [w452] UI reload state */
      brr_cfg(cfg, sizeof cfg);         /* [botrarity] */
      dmz_exfil_cfg(cfg, sizeof cfg);   /* [moremodes] DMZ exfil HUD line */
      clip_cfg(cfg, sizeof cfg);   /* [buildcode] */
      dmz_stash_cfg(cfg, sizeof cfg);   /* [moremodes] DMZ stash box in the lobby */
      dop_cfg(cfg, sizeof cfg);   /* [dmzop] operator slots */
      extern volatile int rt_lan_poll_want; lan_poll = rt_lan_poll_want; }
    int toggle = __atomic_exchange_n(&rt_gfx_toggle_request, 0, __ATOMIC_SEQ_CST) ? 1 : 0;
    static char *src; static size_t cap;
    size_t need = wzm_gfx_lua_len + sizeof cfg + 128;
    if (cap < need) { free(src); src = malloc(need); cap = need; }
    static char res[32768];
    static int probe = -1; if (probe < 0) { const char *e = getenv("WZM_GFX_PROBE"); probe = e && !strcmp(e, "1"); }
    snprintf(src, cap, "local G=rawget(_G,'ProjectWZMGfx') if not G or G.v~=2 then return '\001reload' end return G.tick(%s,%d,%d)", cfg, toggle, probe);
    struct timespec gt0, gt1; clock_gettime(CLOCK_MONOTONIC, &gt0);
    int st = lab_run_chunk(c, L, src, res, sizeof res);
    clock_gettime(CLOCK_MONOTONIC, &gt1);
    {   /* [hitch] the menu Lua's tick runs on the game's main thread every 200 ms: a slow one is a visible hitch */
        double ms = (gt1.tv_sec - gt0.tv_sec) * 1e3 + (gt1.tv_nsec - gt0.tv_nsec) / 1e6;
        static int nslow; static double sum, mx; static long long n; static time_t last;
        n++; sum += ms; if (ms > mx) mx = ms;
        if (ms >= 8 && nslow < 400) { nslow++; fprintf(stderr, "[gfxtick] %.1f ms (chunk %zu bytes)\n", ms, strlen(src)); fflush(stderr); }
        time_t now = time(NULL); if (!last) last = now;
        if (now - last >= 60) { fprintf(stderr, "[gfxtick] last 60 s: %lld ticks, avg %.2f ms, max %.1f ms\n", n, n ? sum / n : 0, mx); fflush(stderr); n = 0; sum = mx = 0; last = now; }
    }
    if (st == 0 && !strcmp(res, "\001reload")) {
        /* [survival] a new Lua state: wzmSurvival.lua, then wzmShop.lua (if built in), before wzmGraphics.lua. The
         * native side is switched off: only the new state's Lua switches it on again (a Survival match) */
        sv_off("new lua state");
        lab_w452_ui_newstate();   /* [w452] */
        { extern void rt_kbm_command(const char *, const char *); rt_kbm_command("touch_block", "0"); }   /* the shop of the old state is gone */
        static const char *const surv_src[3] = { (const char *)wzm_surv_lua, (const char *)wzm_shop_lua, (const char *)wzm_zr_lua };   /* [zrounds] */
        for (int k = 0; k < 3; k++) if (surv_src[k][0]) {
            char sres[512]; int ss = lab_run_chunk(c, L, surv_src[k], sres, sizeof sres);
            fprintf(stderr, "[surv] %s loaded: %s%s\n", k == 2 ? "wzmZombies.lua" : k ? "wzmShop.lua" : "wzmSurvival.lua", ss ? "ERROR " : "", sres); fflush(stderr);
        }
        snprintf(src, cap, "local WZM_CFG=%s local WZM_TOGGLE=%d local WZM_PROBE=%d %s", cfg, toggle, probe, (const char *)wzm_gfx_lua);
        st = lab_run_chunk(c, L, src, res, sizeof res);
    }
    if (st != 0) { static int n = 0; if (n++ < 20) { fprintf(stderr, "[gfx] menu lua error: %s\n", res); fflush(stderr); } return; }
    for (char *p = res; *p; ) {
        char *e = strchr(p, '\n'); if (e) *e = 0;
        if (!strncmp(p, "set:", 4)) rt_gfx_command(p + 4);
        else if (!strncmp(p, "lan:", 4)) { extern volatile int rt_lan_poll_want; if (!strcmp(p + 4, "poll=1")) rt_lan_poll_want = 1; else if (!strcmp(p + 4, "poll=0")) rt_lan_poll_want = 0; else lab_lan_cmd(c, p + 4); }
        else if (!strncmp(p, "surv:", 5)) surv_cmd(p + 5);   /* [survival] */
        else if (!strncmp(p, "zr:", 3)) zr_cmd(p + 3);       /* [zrounds] */
        else if (!strncmp(p, "bots:", 5)) brr_cmd(c, p + 5);    /* [botrarity] */
        else if (!strcmp(p, "w452:uireload")) lab_w452_ui_request(c);   /* [w452] */
        else if (!strcmp(p, "w452:told")) w452_told = 1;
        else if (!strcmp(p, "w452:noagain")) { if (w452_again == 0 || w452_again == -1) { w452_again = 9; fprintf(stderr, "[w452] again: left out, a lobby or a match came first\n"); fflush(stderr); } }   /* [bo6again] */
        else if (!strcmp(p, "w452:retry")) { lab_w452_guard(0); if (w452_why == 2) w452_why = 0; }   /* [bo6safe] BO6 GUNS switched on again by hand */
        else if (!strcmp(p, "app:restart")) { extern void rt_app_restart(void); rt_app_restart(); }   /* [bo6onoff] */
        else if (!strncmp(p, "bitparty:", 9)) { extern void rt_bitparty_set(int); rt_bitparty_set(atoi(p + 9)); }   /* [bitparty] */
        else if (!strncmp(p, "havoc:", 6)) { extern void rt_havoc_set(int); rt_havoc_set(atoi(p + 6)); }   /* [havoc] */
        else if (!strncmp(p, "dmzi:", 5)) dmz_insured_cmd(p + 5);   /* [moremodes] DMZ insured gun */
        else if (!strncmp(p, "dmzn:", 5)) dmz_names_cmd(p + 5);   /* [moremodes] DMZ stash names */
        else if (!strncmp(p, "dmzc:", 5)) dmz_cash_cmd(p + 5);   /* [dbase] cash in the pocket */
        else if (!strncmp(p, "dmzx:", 5)) dmz_trade_cmd(p + 5);
        else if (!strncmp(p, "dmzo:", 5)) dop_cmd(p + 5);   /* [dmzop] operator slots */   /* [dbase] bank, crafting, upgrades */
        else if (!strncmp(p, "dmzr:", 5)) dmz_back_cmd(p + 5);   /* [gunmod] */
        else if (!strncmp(p, "clip:", 5)) clip_cmd(p + 5);   /* [buildcode] */
        else if (!strncmp(p, "dmzl:", 5)) dmz_loadout_cmd(p + 5);   /* [moremodes] DMZ stash page */
        else if (!strncmp(p, "dmzv:", 5)) dmz_plates_cmd(p + 5);   /* [moremodes] DMZ plates in the raid */
        else if (!strncmp(p, "dmzs:", 5)) dmz_squads_cmd(p + 5);   /* [dmzguest] */
        else if (!strcmp(p, "dmzq")) dmz_quit_cmd();   /* [dmzguest] */
        else if (!strncmp(p, "dmzb:", 5)) dmz_bag_cmd(p + 5);   /* [moremodes] DMZ backpack in the raid */
        else if (!strncmp(p, "modesw:", 7)) { extern void rt_mode_switch(const char *); rt_mode_switch(p + 7); }   /* [moremodes] */
        else if (!strncmp(p, "log:", 4)) { fprintf(stderr, "[gfx] %s\n", p + 4); fflush(stderr);
            if (strstr(p, "menu=MainMenuMobile")) { extern void rt_prefetch_boot_done(void); rt_prefetch_boot_done(); } }
        else if (!strncmp(p, "dump:", 5)) {   /* WZM_GFX_PROBE=1: what the game's settings menus are made of */
            static FILE *pf; if (!pf) pf = fopen("gfx_probe.txt", "wb");
            if (pf) { fputs(p + 5, pf); fputc('\n', pf); fflush(pf); }
        }
        if (!e) break; p = e + 1;
    }
}

#include "w452_zones.inc"   /* forced zones, BO6 guns */
void lab_w452_ncs_hook(Ctx *c) { if (lab_w452_tag()[0]) lab_w452_ncs_drop(c); }   /* [bo6safe] rt.c case 0x144ff28 */

/* rt_fn_hook(c, 0x47ded18): the lua_pcall post-hook. Returns 1 when we handled the call. */
int lab_lua_bridge(Ctx *c) {
    /* An engine error inside the real pcall below ("error drop", e.g. leaving a match) longjmps past this frame and
     * left lab_in_bridge set for good: the Lab handler, our menus (PC main menu, LAN PLAY, F10) and the dev console
     * then stopped until a restart. Our own nested pcalls finish within a frame, so a flag older than 2 s is stale. */
    if (lab_in_bridge && lab_now_ms() - lab_bridge_since > 2000) {
        lab_in_bridge = 0; fprintf(stderr, "[lab] Lua bridge re-armed (an engine error had left it busy)\n"); fflush(stderr);
    }
    if (lab_in_bridge) return 0;                       /* our own nested pcalls run the real function */
    static int on = -1;
    if (on < 0) { const char *e = getenv("WZM_LAB_OFFLINE"); on = !(e && !strcmp(e, "0")); }
    if (!on) return 0;

    uint64_t L = c->x[0];
    uint64_t globalL = ld64(IMG(LAB_GLOBAL_STATE));
    if (!globalL || L != globalL) return 0;            /* only the engine's global state */

    static uint64_t next_ms = 0, next_gfx = 0;
    uint64_t now = lab_now_ms();
    if (now < next_ms && now < next_gfx) return 0;      /* ~1.5 s between injections, 0.2 s for the graphics menu */

    lab_in_bridge = 1; lab_bridge_since = lab_now_ms();
    rt_call(c, IMG(LUA_PCALL));                          /* run the engine's real pcall first (onLeave) */
    uint64_t ret0 = c->x[0];
    if (now >= next_gfx) { lab_gfx_tick(c, L);
#if WZM_OLDMAPS
        lab_nk_tick(c, L);   /* [nktown] */
#endif
        next_gfx = lab_now_ms() + 200; }
    if (now < next_ms) { lab_in_bridge = 0; c->x[0] = ret0; return 1; }
    { struct timespec it0, it1; clock_gettime(CLOCK_MONOTONIC, &it0);
      lab_inject(c, L);
      clock_gettime(CLOCK_MONOTONIC, &it1);
      double ms = (it1.tv_sec - it0.tv_sec) * 1e3 + (it1.tv_nsec - it0.tv_nsec) / 1e6;
      static int nslow; if (ms >= 8 && nslow < 200) { nslow++; fprintf(stderr, "[gfxtick] Lab script injection %.1f ms\n", ms); fflush(stderr); } }
    lab_force_zones(c);
    if (getenv("WZM_SHARD_LOG")) {   /* async-read pool diagnostics (0x159b87c): free request objects, ring index, active workers, in-flight */
        static char lastd[160];
        char d[160];
        {   /* shard FS instance (0xc028bf8): 256 read slots of 0x48 at +0x8008 (state byte: 0 free, 1 busy, 2 submitted),
             * pause flags at +0xc80d/+0xc80e */
            uint64_t fsb = IMG(0xc028bf8); int st[4] = {0};
            for (int i = 0; i < 256; i++) { uint8_t v = *(volatile uint8_t *)HP(fsb + 0x8008 + i * 0x48); st[v < 3 ? v : 3]++; }
            static char lasts[128]; char sd[128];
            snprintf(sd, sizeof sd, "shardfs slots free=%d busy=%d submitted=%d other=%d pause=%d/%d", st[0], st[1], st[2], st[3],
                     *(volatile uint8_t *)HP(fsb + 0xc80d), *(volatile uint8_t *)HP(fsb + 0xc80e));
            if (strcmp(sd, lasts)) { strcpy(lasts, sd); fprintf(stderr, "[lab] %s\n", sd); fflush(stderr); }
        }
        snprintf(d, sizeof d, "aio state=%d free=%d ring=%d active=%d inflight=%d",
                 (int)*(int16_t *)HP(IMG(0x6c183b0)), (int)*(int16_t *)HP(IMG(0x6c16bb0 + 0x1800)),
                 (int)*(int16_t *)HP(IMG(0x6c183f0 + 0x810)), (int)*(int16_t *)HP(IMG(0x6c19748)),
                 (int)*(uint16_t *)HP(IMG(0x5688460)));
        if (strcmp(d, lastd)) { strcpy(lastd, d); fprintf(stderr, "[lab] %s\n", d); fflush(stderr); }
    }
    if (lab_nzones) {                                    /* log the forced zones' status whenever it changes */
        static int last[128]; static int init = 0; int changed = !init;   /* one per forced zone (up to 128; was 16: 17+ zones wrote past it) */
        for (int i = 0; i < lab_nzones; i++) {
            int st = (int)lab_call(c, DB_ZONE_STATUS, (uint64_t)(uintptr_t)lab_zone_names[i], 0, 0, 0);
            if (st != last[i]) { last[i] = st; changed = 1; }
        }
        init = 1;
        if (changed) lab_zone_status(c, "changed");
    }
    next_ms = lab_now_ms() + 1500;
    lab_in_bridge = 0;

    c->x[0] = ret0;                                     /* return the engine's own result */
    return 1;
}

/* ---- diagnostics: why a match does not start (party start 0x145ef18 asks 0x1f58c8c(map name) "is the map ready") ----
 * Logs each sub-check of 0x1f58c8c and its result whenever they change. */
int lab_mapready_diag(Ctx *c) {
    static __thread int inside; if (inside) return 0;
    static char last[400];
    uint64_t map = c->x[0], lr = c->x[30];
    Ctx *sv = malloc(sizeof *sv); if (!sv) return 0; *sv = *c;
    inside = 1;
    static const uint64_t sets[5] = { 0xb8d7d28, 0xb8d7ed0, 0xb8d8078, 0xb8d8220, 0xb8d83c8 };
    int r[5]; for (int i = 0; i < 5; i++) r[i] = (int)(lab_call(c, 0x2b794a4, IMG(sets[i]), 0, 0, 0) & 1);
    int inset = (int)(lab_call(c, 0x2b7808c, IMG(0xb8d83c8), map, 0, 0) & 1);
    int zone = (int)(lab_call(c, 0xfc3508, map, 0, 0, 0) & 1);
    int r2054 = (int)(lab_call(c, 0x2054164, 0, 0, 0, 0) & 1);
    *c = *sv;
    rt_call(c, IMG(0x1f58c8c));
    uint64_t res = c->x[0];
    /* Base / high device tier: the map's zones are loaded under the tier's name ("mp_mgl_verdansk_base", built by
     * 0x2a340e8(tier, name, out, size) as the preload 0x1f57ebc does), but this check is asked with the plain map name
     * and never passed: the match stayed in "loading" for ever. Ask again with the tier's name. */
    static char var[64]; int used_var = 0, vzone = -1, vres = -1;
    if (!(res & 1) && map && *(const char *)HP(map)) {
        *c = *sv; uint64_t tier = lab_call(c, 0x2a340a4, 0, 0, 0, 0) & 0xffffffffu;
        if (tier >= 1 && tier <= 2) {
            *c = *sv; var[0] = 0;
            if (lab_call(c, 0x2a340e8, tier, map, (uint64_t)(uintptr_t)var, sizeof var) & 1) {
                *c = *sv; vzone = (int)(lab_call(c, 0xfc3508, (uint64_t)(uintptr_t)var, 0, 0, 0) & 1);
                *c = *sv; c->x[0] = (uint64_t)(uintptr_t)var; rt_call(c, IMG(0x1f58c8c));
                vres = (int)(c->x[0] & 1);
                if (c->x[0] & 1) { res = c->x[0]; used_var = 1; }
            }
        }
    }
    *c = *sv; c->x[0] = res; c->x[30] = lr;
    inside = 0; free(sv);
    char d[400]; unsigned char st[5][2];
    for (int i = 0; i < 5; i++) { st[i][0] = *(volatile unsigned char *)HP(IMG(sets[i]) + 0x1c); st[i][1] = *(volatile unsigned char *)HP(IMG(sets[i]) + 0x1d); }
    snprintf(d, sizeof d, "caller %#llx tier name: zone loaded %d result %d; map '%.40s'%s: result %d; zone sets ready %d%d%d%d%d (state/flag %u/%u %u/%u %u/%u %u/%u %u/%u), map in set5 %d, zone loaded %d, check 0x2054164 %d, byte c91 %u",
             (unsigned long long)(lr - rt_img_base), vzone, vres, map ? (const char *)HP(map) : "(null)", used_var ? " (ready under the tier's zone name)" : "", (int)(res & 1), r[0], r[1], r[2], r[3], r[4],
             st[0][0], st[0][1], st[1][0], st[1][1], st[2][0], st[2][1], st[3][0], st[3][1], st[4][0], st[4][1], inset, zone, r2054,
             *(volatile unsigned char *)HP(IMG(0xba11c91)));
    {   /* one line per caller whenever its picture changes */
        static uint64_t who[16]; static char lastc[16][400]; static int nw; int k = 0;
        for (; k < nw; k++) if (who[k] == lr) break;
        if (k == nw && nw < 16) { who[nw++] = lr; lastc[k][0] = 0; }
        if (k < nw && strcmp(d, lastc[k])) { snprintf(lastc[k], sizeof lastc[k], "%s", d); fprintf(stderr, "[mapready] %s\n", d); fflush(stderr); }
    }
    (void)last;
    return 1;
}
#if WZM_OLDMAPS

/* ---- maps added from older game versions (2.11.3 zones converted for 3.10, _side_work/oldver) ----
 * 0x1580c00(path, need_installed) looks a file ("zone/<map>.ff") up in the CDN manifest's file list. The map preload
 * 0x1f57f80 (bl at 0x1f58288) asks it for the selected map and, with no entry, loads nothing: the match start stays in
 * "loading" for ever. A converted map has its zones in files/zone but no file entry in the 3.10 manifest. For that one
 * caller only: when the manifest has no entry and the file is in files/zone, answer with an entry of our own (name,
 * installed flag +0x50 = 1). The zone loader opens such files from files/zone by itself. WZM_LOCAL_MAP_ENTRY=0 off. */
int lab_local_map_entry(Ctx *c) {
    static __thread int inside; if (inside) return 0;
    static int on = -1; if (on < 0) { const char *e = getenv("WZM_LOCAL_MAP_ENTRY"); on = !(e && !strcmp(e, "0")); }
    if (!on || !c->x[0]) return 0;
    /* zone aliases for every caller: a converted map's techsets zone is a copy of a 3.10 map's (crash2), so it is
     * answered with that zone's manifest entry (checksum, shader set index, shards). Without an entry the zone loads
     * from files/zone but its shaders are never streamed and the in-game PSO compile stops at 536/835 (the client
     * waits at load state 3 for ever). WZM_ZONE_ALIAS="from=to,..." (zone names without zone/ and .ff) adds more. */
    {
        static char als[16][2][72]; static int nal = -1;
        if (nal < 0) {
            nal = 0; char buf[1024];
            const char *e = getenv("WZM_ZONE_ALIAS");
            snprintf(buf, sizeof buf, "%s", e ? e : "");   /* (the Shipment techsets alias did not help: off by default) */
            for (char *tok = strtok(buf, ","); tok && nal < 16; tok = strtok(NULL, ",")) {
                char *eq = strchr(tok, '='); if (!eq) continue; *eq = 0;
                snprintf(als[nal][0], 72, "zone/%s.ff", tok); snprintf(als[nal][1], 72, "zone/%s.ff", eq + 1); nal++;
            }
        }
        const char *nm0 = (const char *)HP(c->x[0]);
        for (int i = 0; i < nal; i++) if (!strcmp(nm0, als[i][0])) {
            static volatile long n = 0;
            if (InterlockedIncrement(&n) <= 10) { fprintf(stderr, "[oldmap] manifest entry of %s answered with %s's (caller %#llx)\n", als[i][0], als[i][1], (unsigned long long)(c->x[30] - rt_img_base)); fflush(stderr); }
            c->x[0] = (uint64_t)(uintptr_t)als[i][1];
            return 0;   /* the original runs with the alias name */
        }
    }
    if (c->x[30] != IMG(0x1f5828c)) return 0;
    {   /* the map preload asks for the match's map: is it a converted one? (main.c turns Umbra culling off for those) */
        extern volatile int rt_oldmap_live;
        static const char *conv[] = { "mp_mgl_catedral", "mp_mgl_luxury", "mp_scrapyard_mobile", "mp_mgl_shipment_iw9", "mp_shoothouse2_mobile", "mp_mgl_favela_alt" };
        const char *nm = (const char *)HP(c->x[0]); int live = 0;
        for (size_t i = 0; i < sizeof conv / sizeof *conv; i++) { char z[96]; snprintf(z, sizeof z, "zone/%s.ff", conv[i]); if (!strcmp(nm, z)) live = 1; }
        {   /* development (Nuketown converter tests): WZM_OLDMAP_EXTRA="name,name" = more zone names handled as converted maps */
            static char ex[8][72]; static int nex = -1;
            if (nex < 0) { nex = 0; char eb[600]; const char *e = getenv("WZM_OLDMAP_EXTRA"); snprintf(eb, sizeof eb, "%s", e ? e : "");
                for (char *tok = strtok(eb, ","); tok && nex < 8; tok = strtok(NULL, ",")) snprintf(ex[nex++], 72, "zone/%s.ff", tok); }
            for (int i = 0; i < nex; i++) if (!strcmp(nm, ex[i])) live = 1;
        }
        { extern volatile int lab_nk_live; if (lab_nk_live && !strcmp(nm, "zone/mp_mgl_hardhat.ff")) live = 1; }   /* [nktown] */
        if (live != rt_oldmap_live) { rt_oldmap_live = live; fprintf(stderr, "[oldmap] map preload %s: %s\n", nm, live ? "converted map" : "stock map"); fflush(stderr); }
    }
    uint64_t name = c->x[0], lr = c->x[30];
    Ctx *sv = malloc(sizeof *sv); if (!sv) return 0; *sv = *c;
    inside = 1; rt_call(c, IMG(0x1580c00)); inside = 0;
    uint64_t res = c->x[0];
    *c = *sv; free(sv); c->x[30] = lr;
    if (!res) {
        const char *nm = (const char *)HP(name);
        size_t len = strnlen(nm, 0x50);
        if (!strncmp(nm, "zone/", 5) && len > 8 && len < 0x50 && !strstr(nm, "..")) {
            extern const char *rt_host_path(const char *g, char *out, size_t n);
            char g[256], hp[2048];
            snprintf(g, sizeof g, "/storage/emulated/0/Android/data/com.activision.callofduty.wzm310x/files/%s", nm);
            rt_host_path(g, hp, sizeof hp);
            FILE *f = fopen(hp, "rb");
            if (f) {
                fclose(f);
                static uint8_t ents[32][0x80]; static int nents;
                int k = 0;
                for (; k < nents; k++) if (!strcmp((const char *)ents[k], nm)) break;
                if (k == nents && nents < 32) {
                    memset(ents[k], 0, sizeof ents[k]); memcpy(ents[k], nm, len); ents[k][0x50] = 1; nents++;
                    char b[300]; snprintf(b, sizeof b, "%s: not in the 3.10 manifest, found in files/zone -> loaded from there (map from an older version)", nm);
                    fprintf(stderr, "[oldmap] %s\n", b); fflush(stderr);
                }
                if (k < nents) res = (uint64_t)(uintptr_t)ents[k];
            }
        }
    }
    c->x[0] = res; return 1;
}

/* 0x194c58c(asset): decalvolumematerial post-load. It reads the six image pointers at +0x08..+0x30 and their +0x10
 * (image index) without a check. A decal volume of a converted older-version map (2.11.3 Shipment) came with one of them
 * null and the Database thread crashed while the map loaded. Log such an asset once and fill the null pointer with
 * another image of the same decal (or skip the post-load if it has none), so the map loads. WZM_DECAL_GUARD=0 off. */
int lab_decalvol_guard(Ctx *c) {
    static int on = -1; if (on < 0) { const char *e = getenv("WZM_DECAL_GUARD"); on = !(e && !strcmp(e, "0")); }
    uint64_t a = c->x[0]; if (!on || !a) return 0;
    uint64_t *f = (uint64_t *)HP(a + 8), good = 0; int bad = 0;
    for (int i = 0; i < 6; i++) { if (f[i]) { if (!good) good = f[i]; } else bad |= 1 << i; }
    if (!bad) return 0;
    static volatile long n = 0;
    if (InterlockedIncrement(&n) <= 40) {
        char b[400]; snprintf(b, sizeof b, "decal volume material %016llx (asset %#llx): null image field(s) mask %#x; fields %llx %llx %llx %llx %llx %llx -> %s",
            (unsigned long long)*(uint64_t *)HP(a), (unsigned long long)a, bad, (unsigned long long)f[0], (unsigned long long)f[1], (unsigned long long)f[2],
            (unsigned long long)f[3], (unsigned long long)f[4], (unsigned long long)f[5], good ? "filled with the decal's first image" : "post-load skipped");
        fprintf(stderr, "[oldmap] %s\n", b); fflush(stderr);
    }
    if (!good) { c->x[0] = 0; return 1; }
    for (int i = 0; i < 6; i++) if (bad & (1 << i)) f[i] = good;
    return 0;
}

/* 0xfc1420(material): its index in the material pool ((ptr - pool base) / element size). On the converted 2.11.3
 * Shipment a worker thread (model streaming, 0x10951c0) passed a pointer that is no material and the index read far
 * outside its tables (crash). A pointer outside the pool, or not on an element boundary, is logged (with the caller's
 * object) and answered with index 0. WZM_MATIDX_GUARD=0 off. */
int lab_matidx_guard(Ctx *c) {
    static int on = -1; if (on < 0) { const char *e = getenv("WZM_MATIDX_GUARD"); on = !(e && !strcmp(e, "0")); }
    if (!on) return 0;
    uint64_t m = c->x[0], d = IMG(0xbee2f00 + 0xc0 * 10);
    uint64_t base = *(volatile uint64_t *)HP(d); uint32_t sz = *(volatile uint32_t *)HP(d + 0x14);
    if (!base || !sz) return 0;
    if (m >= base && (m - base) % sz == 0 && (m - base) / sz < 65536) return 0;
    static volatile long n = 0;
    if (InterlockedIncrement(&n) <= 30) {
        uint64_t o = c->x[19]; char b[700]; int k = snprintf(b, sizeof b, "material index of %#llx (not a pooled material; pool %#llx, size %u) from %#llx, caller object %#llx:",
            (unsigned long long)m, (unsigned long long)base, sz, (unsigned long long)(c->x[30] - rt_img_base), (unsigned long long)o);
        if (o > 0x10000 && !IsBadReadPtr((void *)(uintptr_t)o, 0x48)) for (int i = 0; i < 9 && k < (int)sizeof b - 20; i++) k += snprintf(b + k, sizeof b - k, " %llx", (unsigned long long)((uint64_t *)HP(o))[i]);
        if (m > 0x10000 && !IsBadReadPtr((void *)(uintptr_t)m, 16)) k += snprintf(b + k, sizeof b - k, "; pointer holds %llx %llx", (unsigned long long)((uint64_t *)HP(m))[0], (unsigned long long)((uint64_t *)HP(m))[1]);
        fprintf(stderr, "[oldmap] %s\n", b); fflush(stderr);
    }
    c->x[0] = 0; return 1;
}
#endif /* WZM_OLDMAPS */

/* 0x2a34214(name): "does <name>.ff exist" for a device-tier zone name. The port's content is in shards, the plain file
 * check says no, and callers then fall back to the low-tier name while the content code loads the base one. */
int lab_variant_exists(Ctx *c) {
    extern int rt_setting_int(const char *, const char *, int);
    const char *nm = c->x[0] ? (const char *)HP(c->x[0]) : "";
    int force = rt_setting_int("debug", "variant_exists", 0) && strstr(nm, "mp_mgl_verdansk_base") != NULL;
    static char seen[16][64]; static int ns; int k = 0;
    for (; k < ns; k++) if (!strcmp(seen[k], nm)) break;
    if (k == ns && ns < 16) { snprintf(seen[ns++], 64, "%s", nm);
        fprintf(stderr, "[variant] exists? '%s' (caller %#llx)%s\n", nm, (unsigned long long)(c->x[30] - rt_img_base), force ? " -> yes (forced)" : ""); fflush(stderr); }
    /* [tiermap] a phone hosts Verdansk under its plain name. A guest on this PC (tier 1) asks here for its own name of the map: in the
     * host's "go" (0x124ce00) and in the server state (0x1f85ea8). Yes, or the match stays in "loading" under the plain name. */
    uint64_t from = c->x[30] - rt_img_base;
    if ((from == 0x124ce04 || from == 0x1f85eac) && (!strcmp(nm, "mp_mgl_verdansk_base") || !strcmp(nm, "mp_mgl_verdansk_high"))) force = 1;
    if (force) { c->x[0] = 1; return 1; }
    return 0;
}
