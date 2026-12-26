/* [zrounds] ZOMBIE ROUNDS, native half on Android (Frida CModule, compiled on the phone; loaded by tools/android/wzm_android.js
 * from bundle.zrc). The wave logic is recomp_lab/wzmZombies.lua; the PC has the same code in runtime/lab_offline.c [zrounds].
 *
 * The match is Zombie Royale on Rebirth (BR sub-mode "zxp", zombie players on: a dead player comes back as a zombie). Bots
 * can not be added in a running match, so all of them are there from the start:
 *   - one bot squad (the "reserve") stays human and is held under the map for the whole match: Zombie Royale ends when
 *     only one squad of humans is left, and the player's squad must not be that one while zombies are around;
 *   - every other bot is killed once shortly after it landed (the game's own suicide builtin), so the game brings it back
 *     as a zombie; a new zombie is held under the map ("parked") at once;
 *   - a round releases up to `cap` parked zombies near a human player (path node 1200..2600 units away) and walks them to
 *     the nearest human; a zombie a human would kill is parked again instead (counted as a kill, full health back), so the
 *     same zombies come back in later rounds; no zombie dies for good;
 *   - damage: zombies only take damage from humans (scaled by mul_z %), humans only from zombies (scaled by mul_pl %) and
 *     from themselves; no gas or fall damage for humans; a hit that would kill a human costs one of the team's lives
 *     instead (health back, 2 s without zombie damage) while lives are left.
 * Hooks (the same addresses as the PC recompilation):
 *   zr_client  per client, each server frame (0x40789c0, also the bot director's hook)
 *   zr_damage  G_Damage(targ x0, inflictor x1, attacker x2, dir x3, point x4, damage w5, ...) 0x40a4a90; attached at
 *              0x40a4ab0 (the Lab replaced the function's first instructions): x0..x7 are still the arguments there and w5
 *              is stored only after it. damage < 1 on a client returns at once (0x40a4b90).
 * The JS prepends:  #define IMG(x) ((unsigned char *)(<libgame base>UL + (x)))
 * Symbols from JS:  zr_st (state block, zeroed, zr_state_size() bytes at least), memset.
 * PC: runtime/lab_offline.c defines ZR_PC and includes this file (zr_frame / zr_dmg from its hooks). */
typedef unsigned long long zu64;
#define ZRD64(a) (*(volatile zu64 *)(a))
#define ZI32(a) (*(volatile int *)(a))
#define ZU8(a) (*(volatile unsigned char *)(a))
#define ZU16(a) (*(volatile unsigned short *)(a))
#define ZF32(a) (*(volatile float *)(a))
#ifdef ZR_PC   /* runtime/lab_offline.c includes this file: guest functions are called through lab_call */
typedef Ctx *ZrCx;
#define ZR_TELE_NOW(c, ent, p, ang) br_teleport((c), (ent), (p), (ang))
#define ZR_GOAL_NOW(c, bs, p, r, t) goalq_set((c), (bs), (p), (r), (t))
#define ZR_CLEAR_NOW(c, bs) lab_call((c), 0x21e9e14, (zu64)(bs), 0, 0, 0)
static void zr_hit_now(Ctx *c, zu64 targ, zu64 att, float *dir, float *pt, int dmg, int mod, zu64 weapon, zu64 zero8) {
    /* the damage function 0x40a4a90: x0..x7 = target, inflictor, attacker, dir, point, damage, flags, means of death;
     * 9 stack slots: weapon, alternate (byte), 6 zeros, a pointer to 8 zero bytes (as the radius damage call 0x40a6b90 passes them) */
    uint64_t sp0 = c->sp; c->sp -= 0x50; uint64_t *st = (uint64_t *)(uintptr_t)c->sp;
    for (int i = 0; i < 10; i++) st[i] = 0; st[0] = weapon; st[8] = zero8;
    c->x[0] = targ; c->x[1] = att; c->x[2] = att; c->x[3] = (zu64)(uintptr_t)dir; c->x[4] = (zu64)(uintptr_t)pt;
    c->x[5] = (zu64)(unsigned)dmg; c->x[6] = 0; c->x[7] = (zu64)(unsigned)mod; c->x[30] = 0;
    rt_call(c, IMG(0x40a4a90)); c->sp = sp0;
}
#define ZR_C1(c, off, a) lab_call((c), (off), (zu64)(a), 0, 0, 0)
#define ZR_C2(c, off, a, b) lab_call((c), (off), (zu64)(a), (zu64)(b), 0, 0)
#define ZR_C3(c, off, a, b, d) lab_call((c), (off), (zu64)(a), (zu64)(b), (zu64)(d), 0)
static zu64 zr_cp3(Ctx *c, zu64 fn, zu64 a, zu64 b, zu64 d) { c->x[0] = a; c->x[1] = b; c->x[2] = d; c->x[30] = 0; rt_call(c, fn); return c->x[0]; }
#define ZR_CP3(c, fn, a, b, d) zr_cp3((c), (fn), (zu64)(a), (zu64)(b), (zu64)(d))
#define ZR_HIT_NOW(c, targ, att, dir, pt, dmg, mod, w, z8) zr_hit_now((c), (targ), (att), (dir), (pt), (dmg), (mod), (w), (z8))
#define ZR_SUICIDE(c, id) lab_call((c), 0x4096aa4, 0, (zu64)(unsigned)(id), 0, 0)
#define ZR_WCLASS(c, w) ((int)lab_call((c), 0x46c5720, (zu64)(w), 0, 0, 0))
#define ZR_WMAP(c) lab_call((c), 0x3f97164, 0, 0, 0, 0)
#define ZR_TAKE(c, ps, w) lab_call((c), 0x40aafe4, (zu64)(ps), (zu64)(w), 0, 0)
#define ZR_RESOLVE(c, name, w) ((int)lab_call((c), 0x3cf84c4, (zu64)(uintptr_t)(name), (zu64)(w), ZRD64(IMG(0x566a038)), 0))
#define ZR_GRANT(c, ps, w) ((int)lab_call6((c), 0x40ee7c0, (zu64)(ps), 0, (zu64)(w), 0, 0, 0))
#define ZR_SLOT(c, map, ps, w) ((int)lab_call((c), 0x45a3d08, (map), (zu64)(ps), (zu64)(w), 0))
#define ZR_AMMO(c, ps, w) lab_call((c), 0x40ab14c, (zu64)(ps), (zu64)(w), 0, 0)
#define ZR_EQUIP(c, map, ps, w) lab_call((c), 0x45a4bfc, (map), (zu64)(ps), (zu64)(w), lab_call((c), 0x3ee98fc, 0, 0, 0, 0))
#else
#include <gum/guminterceptor.h>
extern void *memset(void *, int, unsigned long);
typedef void *ZrCx;
typedef void (*zr_teleport_fn)(void *, void *, float *, float *);
typedef int (*zr_goal_fn)(void *bot, float *origin, float radius, int type, void *yaw, float s1, int w4);
typedef void (*zr_clear_fn)(void *bot);
typedef void (*zr_suicide_fn)(void *scr, zu64 entref);
#define ZR_TELE_NOW(c, ent, p, ang) ((zr_teleport_fn)IMG(0x407ff18))(0, (void *)(ent), (p), (ang))
#define ZR_GOAL_NOW(c, bs, p, r, t) (((zr_goal_fn)IMG(0x2210f9c))((void *)(bs), (p), (r), (t), 0, -1.f, 0) & 1)
#define ZR_CLEAR_NOW(c, bs) ((zr_clear_fn)IMG(0x21e9e14))((void *)(bs))
typedef int (*zr_hit_fn)(zu64, zu64, zu64, float *, float *, zu64, zu64, zu64, zu64, zu64, zu64, zu64, zu64, zu64, zu64, zu64, zu64);
/* the damage function 0x40a4a90: target, inflictor, attacker, dir, point, damage, flags, means of death, then on the stack:
 * weapon, alternate (byte), 6 zeros, a pointer to 8 zero bytes (as the radius damage call 0x40a6b90 passes them) */
#define ZR_C1(c, off, a) ((zr_f2)IMG(off))((zu64)(a), 0)
#define ZR_C2(c, off, a, b) ((zr_f2)IMG(off))((zu64)(a), (zu64)(b))
#define ZR_C3(c, off, a, b, d) ((zr_f3)IMG(off))((zu64)(a), (zu64)(b), (zu64)(d))
#define ZR_CP3(c, fn, a, b, d) ((zr_f3)(fn))((zu64)(a), (zu64)(b), (zu64)(d))
#define ZR_HIT_NOW(c, targ, att, dir, pt, dmg, mod, w, z8) ((zr_hit_fn)IMG(0x40a4a90))((targ), (att), (att), (dir), (pt), (zu64)(unsigned)(dmg), 0, (zu64)(unsigned)(mod), (w), 0, 0, 0, 0, 0, 0, 0, (z8))
#define ZR_SUICIDE(c, id) ((zr_suicide_fn)IMG(0x4096aa4))(0, (zu64)(unsigned)(id))
typedef int (*zr_wclass_fn)(void *w, int k);
#define ZR_WCLASS(c, w) (((zr_wclass_fn)IMG(0x46c5720))((void *)(w), 0))
typedef zu64 (*zr_f0)(void); typedef zu64 (*zr_f2)(zu64, zu64); typedef zu64 (*zr_f3)(zu64, zu64, zu64); typedef zu64 (*zr_f4)(zu64, zu64, zu64, zu64);
typedef zu64 (*zr_f6)(zu64, zu64, zu64, zu64, zu64, zu64);
#define ZR_WMAP(c) ((zr_f0)IMG(0x3f97164))()
#define ZR_TAKE(c, ps, w) ((zr_f2)IMG(0x40aafe4))((zu64)(ps), (zu64)(w))
#define ZR_RESOLVE(c, name, w) ((int)((zr_f3)IMG(0x3cf84c4))((zu64)(name), (zu64)(w), ZRD64(IMG(0x566a038))))
#define ZR_GRANT(c, ps, w) ((int)((zr_f6)IMG(0x40ee7c0))((zu64)(ps), 0, (zu64)(w), 0, 0, 0))
#define ZR_SLOT(c, map, ps, w) ((int)((zr_f3)IMG(0x45a3d08))((map), (zu64)(ps), (zu64)(w)))
#define ZR_AMMO(c, ps, w) ((zr_f2)IMG(0x40ab14c))((zu64)(ps), (zu64)(w))
#define ZR_EQUIP(c, map, ps, w) ((zr_f4)IMG(0x45a4bfc))((map), (zu64)(ps), (zu64)(w), ((zr_f0)IMG(0x3ee98fc))())
#endif

/* Both platforms: the per-client frame (0x40789c0) runs on several server job threads at once. Moving a zombie or setting
 * its AI goal from there can run game scripts (trigger touches) on two threads at once, which broke the script VM on MP
 * maps (2026-12-17, crash in Rust's callout_area trigger script). They are queued and done by zr_flush on one thread. */
#define ZR_TELE(c, ent, p, ang) zr_q_tele((zu64)(ent), (p), (ang))
#define ZR_GOAL(c, bs, p, r, t) zr_q_goal((zu64)(bs), (p), (r), (t))
#define ZR_CLEAR(c, bs) zr_q_clear((zu64)(bs))
#define MAXC 64
#define EVN 64
/* kind: 0 not seen, 1 human player, 2 bot (human, not infected yet), 3 bot dead (waits for the game to bring it back),
 *       4 zombie, 5 reserve (human bot held under the map for the match) */
typedef struct {
    int disarmed, dis_t, close_t, kind, parked, maxhp, land_t, goal_t, rel_t, vd, vd_att, team, seen_t, inv_until, restore, killed_t, near_t, landed;
    int pts, alive_was, wall_t, inok, punch_t, skin_t, skin_idx;
    float park[3], inpos[3], stand[3]; int stand_t;   /* where the zombie stood when it last moved, and when */
    /* What happened in a client frame, for zr_count: the frames run on several job threads, and a shared "kills++" there loses one
     * when two zombies fall in the same frame (the round then never ends). Each of these has one writer and only grows;
     * the *_c are what zr_count has already counted. No atomics: the phone's compiler has none. */
    int dn, dn_att, dn_c, back, back_c, gone, gone_c;   /* downs (by dn_att), deaths that were no down (own frame), kicked bots (host's frame) */
    int lost, lost_hp, lost_nd, lost_by, life_t;   /* a player's lethal hit: one flag, so two hits at once cost one life */
} ZrCl;
typedef struct {
    int on, armed, phase, cap, budget, mul_pl, mul_z, lives, infect;   /* set by the Lua (zr_set) */
    int kills, kills_host, downs, last_clock, reserve_team, human_team, humans_alive, nhum, want_reset;
    int n_bots, n_zomb, n_park, n_act, n_inf, n_wait, n_res, host_hp, host_dead, released, next_kill_t, kill_mode, autokill;
    int arena_r, arena_set, host_pts; float arena[3];
    unsigned char wbuf[3][0x60];   /* weapon descriptors for zr_disarm (no function statics: the Android CModule faulted on one) */
    int mp, nofists, disarm_log, push_until, fists_ok, fists_n, dmg_log, arena_nodes, far_r, bad_n;  float last_sp[4][3]; int last_spi; unsigned char fists[0x60]; zu64 hent[MAXC], pq_z[MAXC], pq_t[MAXC]; int pq_on[MAXC], pq_d[MAXC], punches; zu64 zero8; int in_hit, dq_n, show, lh_t, lh_tid, lh_aid, lh_nd; int rq_on[MAXC]; zu64 rq_ent[MAXC], rq_ps[MAXC]; zu64 sk_ent[MAXC]; int sk_on[MAXC], skins, noskin; float pq_dir[MAXC][3], pq_pt[MAXC][3]; int tid[4][4], tidn[4][4], melee_n, press_seen, dbg_n, dbg_min; unsigned dbg_t;
    /* moves and AI goals wait here for one thread (zr_flush) */
    int q_tele[MAXC], q_goal[MAXC], q_clear[MAXC], q_type[MAXC], q_busy, q_n; float q_tp[MAXC][3], q_gp[MAXC][3], q_r[MAXC]; zu64 q_ent[MAXC], q_ang[MAXC], q_bs[MAXC];   /* a fists weapon descriptor, taken from a bot's own command */   /* the arena: a circle of arena_r units around where the host first stood */
    float hpos[MAXC][3]; int hok[MAXC];
    ZrCl c[MAXC];
    float good[8][3], good_h[8][3]; int good_n, good_t[8], own_goal, kept; zu64 ent_base;   /* the entity array the queues were filled from */
    float bad[32][3];   /* spawn spots where a zombie died at once (water, a kill trigger) or had no way to the player (bad_n) */   /* spots a zombie came in at and reached the player from, and where the player was */
    int ev[EVN][8]; int ev_head, ev_tail;
    zu64 rng;
} ZrState;
#ifdef ZR_PC
static ZrState zr_st;
#else
extern ZrState zr_st;
#endif
#define ZS zr_st

static int zr_q_slot(zu64 key, zu64 *arr) {
    for (int i = 0; i < MAXC; i++) if (arr[i] == key) return i;
    for (int i = 0; i < MAXC; i++) if (!arr[i]) { arr[i] = key; return i; }
    return -1;
}
static void zr_q_tele(zu64 ent, float *p, float *ang) {
    int i = zr_q_slot(ent, ZS.q_ent); if (i < 0) return;
    ZS.q_tp[i][0] = p[0]; ZS.q_tp[i][1] = p[1]; ZS.q_tp[i][2] = p[2]; ZS.q_ang[i] = (zu64)ang; ZS.q_tele[i] = 1;
}
static int zr_q_goal(zu64 bs, float *p, float r, int t) {
    int i = zr_q_slot(bs, ZS.q_bs); if (i < 0) return 1;
    ZS.q_gp[i][0] = p[0]; ZS.q_gp[i][1] = p[1]; ZS.q_gp[i][2] = p[2]; ZS.q_r[i] = r; ZS.q_type[i] = t; ZS.q_goal[i] = 1; ZS.q_clear[i] = 0;
    return 1;
}
static void zr_q_clear(zu64 bs) { int i = zr_q_slot(bs, ZS.q_bs); if (i >= 0) { ZS.q_clear[i] = 1; ZS.q_goal[i] = 0; } }
static void zr_evt(int k, int a, int b, int c, int d, int e, int f, int g);
static int zr_dmg1(zu64 targ, zu64 att, int dmg, int tid, int aid); static int zr_ent_id(zu64 ent);
static void zr_stop(zu64 ps); static void zr_set_hp(zu64 ent, zu64 ps, int hp); static int zr_spawn_point(float *out); static int zr_now(void);
/* the script's "self setmodel(name)" (builtin 0x47683b4, method hash 0x8528db9a6333be14, found 2026-12-22) without the
 * script: name check 0x4526a28, 0x3f09308(type, ent), then 0x3fc954c(ent, type, name) or 0x3fb2e58(ent, name) (model index
 * at ent+0x498), the entity update (vtable +0xc0 of **(img+0x5658050), (obj, ent, 1)) and 0x3fc710c for type 11 */
/* the script's "self detachall()" (builtin 0x4764ea4, method hash 0x97d1f666cb21be05): Zombie Royale's zombie script calls it
 * right before setmodel("fullbody_zombie_a_br"); without it the operator's head stays on the zombie body (PC 2026-12-22) */
static void zr_detachall(ZrCx cx, zu64 ent) {
    if (ZR_C1(cx, 0x3fcb48c, ent) & 1) { zu64 a = ZRD64(ent + 0x180); if (a) { ZI32(a + 0x24) &= ~0x100; ZI32(a + 0xf7f4) = 0; } }
    zu64 p = ZRD64(ent + 0x168); if (p) { ZI32(p + 0x24) &= ~0x100; ZI32(p + 0x8838) = 0; }
    zu64 g = ZRD64(IMG(0x5658050)), o = g ? ZRD64(g) : 0;
    if (o) ZR_CP3(cx, ZRD64(ZRD64(o) + 0x20), o, ent, 0);
}
static int zr_setmodel(ZrCx cx, zu64 ent, const char *name) {
    int pre = (int)(ZR_C1(cx, 0x4526a28, name) & 1); unsigned et = ZU16(ent + 8);
    ZR_C2(cx, 0x3f09308, et, ent);
    if (pre) ZR_C3(cx, 0x3fc954c, ent, et, name); else ZR_C2(cx, 0x3fb2e58, ent, name);
    zu64 g = ZRD64(IMG(0x5658050)), o = g ? ZRD64(g) : 0;
    if (o) ZR_CP3(cx, ZRD64(ZRD64(o) + 0xc0), o, ent, 1);
    if (ZU16(ent + 8) == 0xb) ZR_C1(cx, 0x3fc710c, ent);
    return ZU16(ent + 0x498);
}
/* the match's totals, added up on zr_flush's one thread (the only place that changes kills, downs, points for a kill, the
 * lives and, besides the Lua's zr_set, the budget) */
static void zr_count(void) {
    for (int i = 0; i < MAXC; i++) {
        ZrCl *c = &ZS.c[i];
        int d = c->dn - c->dn_c; if (d > 0) { c->dn_c += d; ZS.kills += d; int a = c->dn_att; if (a == 0) ZS.kills_host += d;
            if (a >= 0 && a < MAXC && ZS.c[a].kind == 1) ZS.c[a].pts += 60 * d; }   /* classic: 60 a kill, 10 a hit */
        int b = c->back - c->back_c, g = c->gone - c->gone_c; c->back_c += b; c->gone_c += g;
        if (b + g > 0 && ZS.phase == 0) ZS.budget += b + g;
        if (c->lost) { c->lost = 0; int now = zr_now(); if (!c->life_t || (unsigned)(now - c->life_t) > 3000u) { c->life_t = now; if (ZS.lives > 0) ZS.lives--; ZS.downs++;
            zr_evt(9, i, c->lost_hp, c->lost_nd, ZS.lives, c->lost_by, 0, 0); } }
    }
}
static zu64 zr_ent_base(void) { zu64 p = ZRD64(IMG(0x56579d0)); return p ? ZRD64(p) : 0; }
static zu64 zr_bot_of(int i);
static int zr_maxc(void);
/* is this AI state still the one of a bot in the match? A bot can leave between the client frame that queued its goal and the
 * flush; its state is empty then and the goal function read entity 0 (+0x1c0), crash in 0x2210f9c (PC Rebirth, 2026-12-22) */
static int zr_bs_ok(zu64 bs) {
    if (bs) for (int i = 0, n = zr_maxc(); i < n; i++) if (zr_bot_of(i) == bs) return ZRD64(bs) != 0;
    return 0;
}
static void zr_flush(ZrCx cx) {   /* one thread: Android inside the game's script lock (entry of the script runner 0x2e83114), PC with the [goalq] flush (0x2e7ee64 from the server frame) */
    if (ZS.q_busy) return;
    if (ZS.want_reset || zr_ent_base() != ZS.ent_base) {   /* still the match before: its entities are gone. A move left in the queue crashed the next match
                                                            * right at its start (Retroid 2026-12-22: Rebirth, then Rust; 0x407ff28) */
        for (int i = 0; i < MAXC; i++) { ZS.q_tele[i] = ZS.q_goal[i] = ZS.q_clear[i] = ZS.sk_on[i] = ZS.rq_on[i] = ZS.pq_on[i] = 0; ZS.q_ent[i] = ZS.q_bs[i] = 0; }
        return;
    }
    if (ZS.on) zr_count();
    ZS.q_busy = 1; ZS.own_goal = 1;
    for (int i = 0; i < MAXC; i++) {
        if (ZS.q_tele[i]) { ZS.q_tele[i] = 0; float p[3] = {ZS.q_tp[i][0], ZS.q_tp[i][1], ZS.q_tp[i][2]}; if (ZRD64(ZS.q_ent[i] + 0x168)) { ZR_TELE_NOW(cx, ZS.q_ent[i], p, (float *)ZS.q_ang[i]); ZS.q_n++; } }
        if ((ZS.q_clear[i] || ZS.q_goal[i]) && !zr_bs_ok(ZS.q_bs[i])) { ZS.q_clear[i] = ZS.q_goal[i] = 0; zr_evt(25, i, 0, 0, 0, 0, 0, 0); }   /* that bot has left */
        if (ZS.q_clear[i]) { ZS.q_clear[i] = 0; ZR_CLEAR_NOW(cx, ZS.q_bs[i]); }
        if (ZS.q_goal[i]) { ZS.q_goal[i] = 0; float p[3] = {ZS.q_gp[i][0], ZS.q_gp[i][1], ZS.q_gp[i][2]};
            if (!ZR_GOAL_NOW(cx, ZS.q_bs[i], p, ZS.q_r[i], ZS.q_type[i])) { ZR_CLEAR_NOW(cx, ZS.q_bs[i]); ZR_GOAL_NOW(cx, ZS.q_bs[i], p, ZS.q_r[i], ZS.q_type[i]); } }
    }
    ZS.q_busy = 0; ZS.own_goal = 0;
    for (int i = 0; i < MAXC; i++) if (ZS.sk_on[i]) {   /* Rebirth zombie skin (Luka 2026-12-22: only the skin, not Zombie Royale's zombie change) */
        ZS.sk_on[i] = 0; if (!ZS.on || ZS.c[i].kind != 4 || ZI32(ZS.sk_ent[i] + 0x1d0) <= 0) continue;
        zr_detachall(cx, ZS.sk_ent[i]); int mi = zr_setmodel(cx, ZS.sk_ent[i], "fullbody_zombie_a_br"); ZS.c[i].skin_idx = mi ? mi : 1;
        if (++ZS.skins <= 4) zr_evt(21, i, mi, ZS.skins, 0, 0, 0, 0);
        if (!mi) { ZS.noskin = 1; zr_evt(21, i, 0, -1, 0, 0, 0, 0); }   /* no model index: the model is not there, stop trying */
    }
    for (int i = 0; i < MAXC; i++) if (ZS.rq_on[i]) {   /* releases, decided here on one thread: from the client frames (job threads) 5 came out at once with 3 allowed and the count went below 0 (PC Rust 2026-12-22) */
        ZS.rq_on[i] = 0; ZrCl *c = &ZS.c[i]; zu64 ent = ZS.rq_ent[i], ps = ZS.rq_ps[i];
        if (!ZS.on || ZS.phase != 0 || ZS.budget <= 0 || ZS.n_act >= ZS.cap || c->kind != 4 || !c->parked || ZI32(ent + 0x1d0) <= 0 || ZRD64(ent + 0x168) != ps) continue;
        float p[3]; if (!zr_spawn_point(p)) continue;
        int now = zr_now();
        c->parked = 0; ZS.budget--; ZS.n_act++; ZS.n_park--; ZS.released++; c->rel_t = now; c->goal_t = 0;
        zr_set_hp(ent, ps, c->maxhp);
        ZR_TELE_NOW(cx, ent, p, (float *)(ps + 0x2cc)); zr_stop(ps); for (int j = 0; j < 3; j++) c->park[j] = p[j];   /* (the spot, for the bad and good lists; parking sets park again) */
        zr_evt(3, i, (int)p[0], (int)p[1], (int)p[2], ZS.budget, 0, 0);
    }
    for (int i = 0; i < MAXC; i++) if (ZS.pq_on[i]) {   /* zombie punches (MP maps: the bots raise their fists but never swing) */
        ZS.pq_on[i] = 0; if (!ZS.on || ZS.phase != 0 || !ZS.fists_ok) continue;
        int tid = zr_ent_id(ZS.pq_t[i]); if (tid < 0 || ZI32(ZS.pq_t[i] + 0x1d0) <= 0) continue;
        int nd = zr_dmg1(ZS.pq_t[i], ZS.pq_z[i], ZS.pq_d[i], tid, i); if (nd <= 0) continue;   /* round scaling, safe time, lives */
        ZS.in_hit = 1; ZR_HIT_NOW(cx, ZS.pq_t[i], ZS.pq_z[i], ZS.pq_dir[i], ZS.pq_pt[i], nd, 8, (zu64)ZS.fists, (zu64)&ZS.zero8); ZS.in_hit = 0;
        if (++ZS.punches <= 3) zr_evt(20, i, ZS.pq_d[i], ZS.punches, 0, 0, 0, 0);
    }
}
int zr_zombie(int id) { return ZS.armed && ZS.on && id >= 0 && id < MAXC && ZS.c[id].kind == 4; }   /* the BR bot director asks: leave this bot alone */
/* Rebirth: the Battle Royale bot script clears every bot's goal ten times a second (0x21e9e14 from the script VM) and the game gives it
 * goals of its own (0x2210f9c, type 6: loot, places to stand): zombies stopped halfway and stood around (Retroid 2026-12-22).
 * 1 = not for this bot: a released zombie keeps the goal zr_flush gave it. */
static int zr_goal_keep(zu64 bs) {
    if (!ZS.armed || !ZS.on || ZS.mp || ZS.own_goal || ZS.want_reset || !bs) return 0;
    zu64 ent = ZRD64(bs); if (!ent) return 0;
    int id = *(short *)ent; if (id < 0 || id >= MAXC || ZS.c[id].kind != 4 || ZS.c[id].parked) return 0;
    ZS.kept++; return 1;
}
/* 0x21f1528(bot): the bot brain picks its enemy (bot + 8 = sentient, its team at + 0x10, the enemy at + 0x4c). On Rebirth every squad is a
 * side of its own: zombies stopped to fight each other and stood still when they saw the player (Retroid 2026-12-22). For the length of
 * this call a zombie is on the players' side, so it finds nobody and drops the enemy it had. (For good, not only here, the scripts took
 * the zombies into the player's squad.) They walk by their goal and hit by zr_botpress. Returns the team byte's address, 0 = leave it. */
static zu64 zr_pick_side(zu64 bs, int *old) {
    if (!ZS.armed || !ZS.on || ZS.mp || ZS.want_reset || ZS.human_team <= 0 || !bs) return 0;
    zu64 ent = ZRD64(bs), se = ZRD64(bs + 8); if (!ent || !se) return 0;
    int id = *(short *)ent; if (id < 0 || id >= MAXC || ZS.c[id].kind != 4) return 0;
    *old = ZU8(se + 0x10); ZU8(se + 0x10) = (unsigned char)ZS.human_team; return se + 0x10;
}
#ifndef ZR_PC
extern zu64 zr_goal_orig, zr_clear_orig, zr_pick_orig;
zu64 zr_pick_rep(void *bot) {
    int old = 0; zu64 t = zr_pick_side((zu64)bot, &old), r = ((zu64 (*)(void *))zr_pick_orig)(bot);
    if (t) ZU8(t) = (unsigned char)old;
    return r;
}
int zr_goal_rep(void *bot, float *origin, float radius, int type, void *yaw, float s1, int w4) {
    if (zr_goal_keep((zu64)bot)) return 1;
    return ((zr_goal_fn)zr_goal_orig)(bot, origin, radius, type, yaw, s1, w4);
}
void zr_clear_rep(void *bot) { if (!zr_goal_keep((zu64)bot)) ((zr_clear_fn)zr_clear_orig)(bot); }
#endif
int zr_state_size(void) { return (int)sizeof(ZrState); }
static void zr_evt(int k, int a, int b, int c, int d, int e, int f, int g) {
    int h = ZS.ev_head, n = (h + 1) % EVN; if (n == ZS.ev_tail) return;
    int *v = ZS.ev[h]; v[0] = k; v[1] = a; v[2] = b; v[3] = c; v[4] = d; v[5] = e; v[6] = f; v[7] = g; ZS.ev_head = n;
}
int zr_pop(int *out) { if (ZS.ev_tail == ZS.ev_head) return 0; for (int i = 0; i < 8; i++) out[i] = ZS.ev[ZS.ev_tail][i]; ZS.ev_tail = (ZS.ev_tail + 1) % EVN; return 1; }
static unsigned zr_rnd(void) { ZS.rng ^= ZS.rng << 13; ZS.rng ^= ZS.rng >> 7; ZS.rng ^= ZS.rng << 17; return (unsigned)(ZS.rng >> 11); }
static void zr_clear(void) {
    int on = ZS.on, armed = ZS.armed, cap = ZS.cap, mp = ZS.mul_pl, mz = ZS.mul_z, lv = ZS.lives, inf = ZS.infect, km = ZS.kill_mode, ak = ZS.autokill, ar = ZS.arena_r, onmp = ZS.mp, sh = ZS.show; zu64 r = ZS.rng;
    int eh = ZS.ev_head, et = ZS.ev_tail;
    memset(&ZS.kills, 0, (unsigned long)((unsigned char *)&ZS.ev - (unsigned char *)&ZS.kills));
    ZS.on = on; ZS.armed = armed; ZS.cap = cap; ZS.mul_pl = mp; ZS.mul_z = mz; ZS.lives = lv; ZS.infect = inf; ZS.kill_mode = km; ZS.autokill = ak; ZS.arena_r = ar; ZS.mp = onmp; ZS.show = sh; ZS.rng = r ? r : 0x9e3779b97f4a7c15ULL;
    ZS.ev_head = eh; ZS.ev_tail = et; ZS.reserve_team = -1; ZS.last_clock = -1;
}
void zr_reset(void) { ZS.want_reset = 1; }
/* settings from the Lua ("zr:<key>=<value>" lines, wzm_android.js zrCmd) */
void zr_set(int key, int v) {
    switch (key) {
    case 0: ZS.on = v; if (!v) { ZS.phase = 1; ZS.budget = 0; } break;
    case 1: ZS.armed = v; break;
    case 2: ZS.phase = v; break;
    case 3: ZS.cap = v; break;
    case 4: ZS.budget = v; break;
    case 5: ZS.mul_pl = v; break;
    case 6: ZS.mul_z = v; break;
    case 7: ZS.lives = v; break;
    case 8: ZS.infect = v; break;
    case 9: ZS.want_reset = 1; break;
    case 10: ZS.kill_mode = v; break;
    case 11: ZS.autokill = v; break;   /* dev test: a zombie that stays next to a human (within 250; a value over 1 = the distance) for 4 s goes down (credited to that human) */
    case 12: ZS.arena_r = v; break;    /* arena radius (0 = the whole map; MP maps: only for the spawn spots, no wall) */
    case 14: ZS.nofists = v; break;    /* dev test: MP zombies keep their guns (no fists in their commands) */
    case 13: ZS.mp = v; break;
    case 15: ZS.show = v; break;       /* dev test: parked zombies stand around the host (skin check on screen) */         /* a multiplayer map: zombies' guns are taken and fists given (zr_disarm) */
    }
}
/* counters for the Lua (cfg zr={...}) */
int zr_get(int *o) {
    int i = 0;
    o[i++] = ZS.on; o[i++] = ZS.armed; o[i++] = ZS.kills; o[i++] = ZS.kills_host; o[i++] = ZS.downs; o[i++] = ZS.lives;
    o[i++] = ZS.n_bots; o[i++] = ZS.n_zomb; o[i++] = ZS.n_park; o[i++] = ZS.n_act; o[i++] = ZS.n_inf; o[i++] = ZS.n_wait;
    o[i++] = ZS.n_res; o[i++] = ZS.host_hp; o[i++] = ZS.host_dead; o[i++] = ZS.budget; o[i++] = ZS.phase; o[i++] = ZS.released;
    o[i++] = ZS.humans_alive; o[i++] = ZS.host_pts; o[i++] = ZS.arena_set; o[i++] = ZS.mp;
    return i;
}

static int zr_now(void) { zu64 lv = ZRD64(IMG(0x5657e08)); return lv ? ZI32(lv + 0x74) : 0; }
static int zr_maxc(void) { zu64 p = ZRD64(IMG(0x5657ea0)); int n = p ? ZI32(p) : 64; return n < 1 ? 1 : n > MAXC ? MAXC : n; }
static int zr_ent_id(zu64 e) {   /* entity -> client number, or -1 */
    zu64 p = ZRD64(IMG(0x56579d0)); zu64 all = p ? ZRD64(p) : 0; if (!all || e < all) return -1;
    zu64 d = e - all; if (d % 0x6d8) return -1; d /= 0x6d8; return d < (zu64)zr_maxc() ? (int)d : -1;
}
static zu64 zr_bot_of(int i) {
    zu64 cl = ZRD64(IMG(0x5657e70)); if (!cl) return 0;
    zu64 client = ZRD64(cl + (zu64)i * 8); if (!client) return 0;
    if (ZI32(client + 0xb360) != 2) return 0;
    return ZRD64(client + 0x6b0);
}
static int zr_is_bot(int i) {
    zu64 cl = ZRD64(IMG(0x5657e70)); if (!cl) return 0;
    zu64 client = ZRD64(cl + (zu64)i * 8); return client && ZI32(client + 0xb360) == 2;
}
static void zr_stop(zu64 ps) { for (int j = 0; j < 3; j++) ZF32(ps + 0x4c + 4 * j) = 0.f; }
static void zr_set_hp(zu64 ent, zu64 ps, int hp) { ZI32(ent + 0x1d0) = hp; ZI32(ps + 0x380) = hp; }
static zu64 zr_nodes(int *n) {
    zu64 g = ZRD64(IMG(0x5657f30)); if (!g) { *n = 0; return 0; }
    int k = ZI32(g + 8); zu64 a = ZRD64(g + 0x10);
    if (!a || k <= 0 || k > 20000) { *n = 0; return 0; }
    *n = k; return a;
}
static float *zr_node(zu64 a, int i) { return (float *)(a + (zu64)i * 0xc8 + 0x20); }
/* empty nodes at 0 0 0, and on Rebirth one at 16 24 -16 under the ground (zombies fell out of the map there) */
static int zr_junk(const float *q) { return (q[0] == 0.f && q[1] == 0.f) || (!ZS.mp && q[0] > -64.f && q[0] < 64.f && q[1] > -64.f && q[1] < 64.f && q[2] < 32.f); }
static float zr_d2(const float *a, const float *b) { float x = a[0] - b[0], y = a[1] - b[1], z = a[2] - b[2]; return x * x + y * y + z * z; }
static float zr_atan2d(float y, float x) {   /* degrees, about 0.3 degrees off at worst (no libm in the phone's CModule) */
    float ax = x < 0 ? -x : x, ay = y < 0 ? -y : y; if (ax < 1e-6f && ay < 1e-6f) return 0.f;
    float t = ax > ay ? ay / ax : ax / ay, t2 = t * t;
    float r = ((-0.0464964749f * t2 + 0.15931422f) * t2 - 0.327622764f) * t2 * t + t;
    if (ay > ax) r = 1.57079637f - r; if (x < 0) r = 3.14159274f - r; if (y < 0) r = -r;
    return r * 57.2957795f;
}
static int zr_enc(float a) {   /* user command angle: sign bit 19, 19-bit magnitude over 180 degrees ([humanbots] hb_enc) */
    while (a > 180.f) a -= 360.f; while (a < -180.f) a += 360.f;
    int neg = a < 0.f; float m = neg ? -a : a; int q = (int)(m * (524287.f / 180.f) + 0.5f); if (q > 524287) q = 524287;
    return (neg << 19) | q;
}
/* the nearest living human to p, -1 = none */
static int zr_near_human(const float *p, float *dist2) {
    int best = -1; float bd = 3.4e38f;
    for (int i = 0; i < MAXC; i++) if (ZS.hok[i]) { float d = zr_d2(p, ZS.hpos[i]); if (d < bd) { bd = d; best = i; } }
    if (dist2) *dist2 = bd; return best;
}
/* spawn spots that did not work: the same place = within 250 and on the same floor (Rebirth's prison: nodes on four floors above each other,
 * none with a way out) */
static int zr_bad(const float *q) {
    for (int j = 0; j < 32 && j < ZS.bad_n; j++) { float x = q[0] - ZS.bad[j][0], y = q[1] - ZS.bad[j][1], z = q[2] - ZS.bad[j][2]; if (x * x + y * y < 250.f * 250.f && z < 130.f && z > -130.f) return 1; }
    return 0;
}
static void zr_bad_add(const float *q) {
    for (int j = 0; j < 32 && j < ZS.bad_n; j++) if (zr_d2(q, ZS.bad[j]) < 40.f * 40.f) return;
    for (int j = 0; j < 3; j++) ZS.bad[ZS.bad_n & 31][j] = q[j]; ZS.bad_n++;
}
/* a spawn point for a released zombie: a path node 1200..2600 units from a random living human, at about its height */
static int zr_spawn_point(float *out) {
    int hs[MAXC], nh = 0; for (int i = 0; i < MAXC; i++) if (ZS.hok[i]) hs[nh++] = i;
    if (!nh) return 0;
    float *h = ZS.hpos[hs[zr_rnd() % nh]];
    int n; zu64 a = zr_nodes(&n); if (!a) return 0;
    int best = -1; float bscore = 3.4e38f;
    if (ZS.arena_set && zr_rnd() % 100 < 75) {   /* mostly a spot another zombie already reached this player from (Rebirth: many nodes have no way to the player) */
        int gb = -1, gs = 0, now = zr_now();
        for (int j = 0; j < 8 && j < ZS.good_n; j++) {
            if (zr_d2(h, ZS.good_h[j]) > 1200.f * 1200.f || (unsigned)(now - ZS.good_t[j]) < 2500u) continue;
            int nearh = 0; for (int i = 0; i < MAXC && !nearh; i++) if (ZS.hok[i]) { float x = ZS.good[j][0] - ZS.hpos[i][0], y = ZS.good[j][1] - ZS.hpos[i][1]; nearh = x * x + y * y < 800.f * 800.f; }
            if (nearh) continue;
            gs++; if (zr_rnd() % (unsigned)gs == 0) gb = j;
        }
        if (gb >= 0) { ZS.good_t[gb] = now; for (int j = 0; j < 3; j++) out[j] = ZS.good[gb][j]; return 1; }
    }
    if (ZS.arena_set) {   /* every node of the arena: a random one of those not next to a player, not where the last ones came in,
                           * at about a player's height; nodes near the edge count twice */
        unsigned seen = 0; float ar = (float)ZS.arena_r * 0.95f;
        for (int k = 0; k < n; k++) {
            float *q = zr_node(a, k); if (zr_junk(q)) continue;
            float ax = q[0] - ZS.arena[0], ay = q[1] - ZS.arena[1], ad = ax * ax + ay * ay; if (ad > ar * ar) continue;
            float dz = q[2] - h[2]; if (dz > 500.f || dz < -500.f) continue;
            int bad = 0;
            for (int i = 0; i < MAXC && !bad; i++) if (ZS.hok[i]) { float hx = q[0] - ZS.hpos[i][0], hy = q[1] - ZS.hpos[i][1]; bad = hx * hx + hy * hy < 800.f * 800.f; }
            for (int j = 0; j < 4 && !bad; j++) { float sx = q[0] - ZS.last_sp[j][0], sy = q[1] - ZS.last_sp[j][1]; bad = sx * sx + sy * sy < 350.f * 350.f; }
            if (!bad) bad = zr_bad(q);
            if (bad) continue;
            int w = ad > ar * ar * 0.36f ? 2 : 1;
            for (int t = 0; t < w; t++) { seen++; if (zr_rnd() % seen == 0) best = k; }
        }
        if (best < 0) for (int k = 0; k < n; k++) {   /* nothing at that height: any arena node away from the players */
            float *q = zr_node(a, k); if (zr_junk(q)) continue;
            float ax = q[0] - ZS.arena[0], ay = q[1] - ZS.arena[1]; if (ax * ax + ay * ay > ar * ar) continue;
            float hx = q[0] - h[0], hy = q[1] - h[1]; if (hx * hx + hy * hy < 600.f * 600.f) continue;
            int bad = zr_d2(q, ZS.last_sp[(ZS.last_spi + 3) & 3]) < 150.f * 150.f;   /* (two at once on one spot stood in each other) */
            if (!bad) bad = zr_bad(q);
            if (bad) continue;
            seen++; if (zr_rnd() % seen == 0) best = k;
        }
        if (best < 0) {   /* Rebirth has only 312 path nodes, none in some places (lighthouse: no zombie ever came out, 2026-12-22): one of the
                           * 8 nodes closest to the player that are not next to one, outside the arena too; the zombies walk in from there */
            int nk[8], m = 0; float nd[8];
            for (int t = 0; t < 2 && !m; t++) for (int k = 0; k < n; k++) {   /* (second time: the bad spots too, better than nobody) */
                float *q = zr_node(a, k); if (zr_junk(q)) continue;
                float hx = q[0] - h[0], hy = q[1] - h[1], hd = hx * hx + hy * hy; if (hd < 800.f * 800.f) continue;
                int bad = 0;
                for (int i = 0; i < MAXC && !bad; i++) if (ZS.hok[i]) { float ox = q[0] - ZS.hpos[i][0], oy = q[1] - ZS.hpos[i][1]; bad = ox * ox + oy * oy < 800.f * 800.f; }
                for (int j = 0; !t && j < 3 && !bad; j++) bad = zr_d2(q, ZS.last_sp[(ZS.last_spi + 3 - j) & 3]) < 150.f * 150.f;
                if (!t && !bad) bad = zr_bad(q);
                for (int j = 0; j < m && !bad; j++) {   /* eight different places, not eight nodes of one room */
                    float *o = zr_node(a, nk[j]), ox = q[0] - o[0], oy = q[1] - o[1], oz = q[2] - o[2];
                    if (ox * ox + oy * oy > 300.f * 300.f || oz > 130.f || oz < -130.f) continue;
                    if (nd[j] <= hd) bad = 1; else { for (int i = j; i < m - 1; i++) { nd[i] = nd[i + 1]; nk[i] = nk[i + 1]; } m--; j--; }
                }
                if (bad || (m == 8 && hd >= nd[7])) continue;
                int j = m < 8 ? m++ : 7; for (; j > 0 && nd[j - 1] > hd; j--) { nd[j] = nd[j - 1]; nk[j] = nk[j - 1]; }
                nd[j] = hd; nk[j] = k;
            }
            if (m) { best = nk[zr_rnd() % (unsigned)m]; float *q = zr_node(a, best), ax = q[0] - ZS.arena[0], ay = q[1] - ZS.arena[1], ad = ax * ax + ay * ay;
                while ((float)ZS.far_r * (float)ZS.far_r < ad) ZS.far_r += 250; }   /* (not "lost" on the way in) */
        }
        if (best >= 0) { float *q = zr_node(a, best); out[0] = q[0]; out[1] = q[1]; out[2] = q[2] + 8.f;
            for (int j = 0; j < 3; j++) ZS.last_sp[ZS.last_spi & 3][j] = out[j]; ZS.last_spi++; ZS.arena_nodes = (int)seen; return 1; }
    }
    for (int t = 0; t < 400; t++) {
        int k = (int)(zr_rnd() % (unsigned)n); float *q = zr_node(a, k);
        if (zr_junk(q)) continue;
        float dx = q[0] - h[0], dy = q[1] - h[1], dz = q[2] - h[2]; float dd = dx * dx + dy * dy;
        if (dz > 600.f || dz < -600.f) continue;
        if (ZS.arena_set) { float ax = q[0] - ZS.arena[0], ay = q[1] - ZS.arena[1], ar = (float)ZS.arena_r * 0.92f;
            if (ax * ax + ay * ay > ar * ar) continue;
            int nearh = 0; for (int i = 0; i < MAXC && !nearh; i++) if (ZS.hok[i]) { float hx = q[0] - ZS.hpos[i][0], hy = q[1] - ZS.hpos[i][1]; nearh = hx * hx + hy * hy < 800.f * 800.f; }
            if (nearh) continue;
            int dup = 0; for (int j = 0; j < 4 && !dup; j++) { float sx = q[0] - ZS.last_sp[j][0], sy = q[1] - ZS.last_sp[j][1]; dup = sx * sx + sy * sy < 350.f * 350.f; }
            if (dup) continue;
            best = k; if (dd >= 1100.f * 1100.f) break; continue; }   /* in the arena: not next to a player, not where the last ones came in */   /* in the arena: anywhere not next to a player, farther is better */
        float closest; zr_near_human(q, &closest);
        if (closest < 1000.f * 1000.f) continue;   /* not on top of any player */
        if (dd >= 1200.f * 1200.f && dd <= 2600.f * 2600.f) { best = k; break; }
        float s = dd < 1200.f * 1200.f ? 1200.f * 1200.f - dd : dd - 2600.f * 2600.f; if (s < bscore) { bscore = s; best = k; }
    }
    if (best < 0) return 0;
    float *q = zr_node(a, best); out[0] = q[0]; out[1] = q[1]; out[2] = q[2] + 8.f;
    for (int j = 0; j < 3; j++) ZS.last_sp[ZS.last_spi & 3][j] = out[j]; ZS.last_spi++;
    return 1;
}
static void zr_park_now(ZrCx cx, int id, zu64 ent, zu64 ps, const float *pos) {
    ZrCl *c = &ZS.c[id];
    c->park[0] = pos[0]; c->park[1] = pos[1]; c->park[2] = -9000.f;   /* far under Rebirth (its staging area is at -1500) */
    c->parked = 1; c->vd = 0;
    zu64 bs = zr_bot_of(id); if (bs) ZR_CLEAR(cx, bs);
    ZR_TELE(cx, ent, c->park, (float *)(ps + 0x2cc)); zr_stop(ps);
}

/* per client, each server frame: ent = the client's entity */
static void zr_copy(unsigned char *d, const unsigned char *s, int n) { for (int i = 0; i < n; i++) d[i] = s[i]; }
/* [MP maps] bots there carry their loadout and never ask for fists, but every MP player has fists (weapon class 15) in
 * the kit: their descriptor is copied from a zombie's own weapons, and zr_botcmd then makes every zombie hold them.
 * Nothing is taken: taking the guns (0x40aafe4) worked, but the MP bot scripts crashed in the next round (null object in
 * the script VM, bot thread, S21 FE 2026-12-17; also with allowfire(false) alone, ps+0x1c bit 10, so that is not set). Returns 1 once
 * the fists are known. */
static int zr_find_fists(ZrCx cx, int id, zu64 ps) {
    if (ZS.fists_ok) return 1;
    zu64 map = ZRD64(IMG(0xe503e28)), entries = map ? ZRD64(map + 8) : 0; if (!entries) return 0;   /* GWeaponMap itself (its getter gave nothing here) */
    unsigned lim = ZU16(ZRD64(IMG(0x5657ea8))); int n = 0;
    for (int i = 0; i < 15; i++) {
        unsigned h = ZU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
        zu64 o = entries + (zu64)h * 96 + 2; if (!ZU16(o)) continue; n++;
        if (ZR_WCLASS(cx, o) == 15) { zr_copy(ZS.fists, (unsigned char *)o, 0x5e); ZS.fists_ok = 2; zr_evt(15, id, ZU16(o), n, 0, 0, 0, 0); return 1; }
    }
    return 0;
}
static void zr_frame(ZrCx cx, zu64 ent) {
    if (!ZS.armed || !ent) return;
    int id = *(short *)ent; if (id < 0 || id >= MAXC || id >= zr_maxc()) return;
    zu64 ps = ZRD64(ent + 0x168); if (!ps) return;
    int now = zr_now();
    if (ZS.want_reset || now + 5000 < ZS.last_clock) zr_clear();   /* asked for, or a new match (the level clock went back) */
    ZS.ent_base = zr_ent_base();
    if (now > ZS.last_clock) ZS.last_clock = now;
    if (!ZS.on) return;
    ZrCl *c = &ZS.c[id];
    int hp = ZI32(ent + 0x1d0), pm = ZI32(ps + 0x10), team = ZU8(ps + 0x7bfc), bot = zr_is_bot(id);
    float *pos = (float *)(ps + 0x40);
    int alive = hp > 0 && pm == 0;
    int ground = alive && pos[2] < 3500.f && ZF32(ps + 0x54) > -400.f;   /* not in the plane (z 6600) or falling fast */
    c->team = team; c->seen_t = now;
    if (!c->kind) c->kind = bot ? 2 : 1;
    if (id == 0) {   /* once per frame: totals of the last frame, the host */
        int nb = 0, nz = 0, np = 0, na = 0, ni = 0, nw = 0, nr = 0, ha = 0;
        for (int i = 0; i < MAXC; i++) {
            ZrCl *q = &ZS.c[i];
            if (q->kind == 4 && now - q->seen_t > 3000) {   /* the game took this bot out of the match ("Player kicked", its far-bot saving): another zombie for the round, else it never ends */
                if (!q->parked && ZS.phase == 0) q->gone++;
                q->kind = 0; q->parked = 0;
            }
            if (!q->kind || now - q->seen_t > 3000) { ZS.hok[i] = 0; continue; }
            if (q->kind == 1) { if (ZS.hok[i]) ha++; continue; }
            nb++;
            if (q->kind == 2) ni++; else if (q->kind == 3) nw++; else if (q->kind == 5) nr++;
            else if (q->kind == 4) { nz++; if (q->parked) np++; else na++; }
        }
        ZS.n_bots = nb; ZS.n_zomb = nz; ZS.n_park = np; ZS.n_act = na; ZS.n_inf = ni; ZS.n_wait = nw; ZS.n_res = nr; ZS.humans_alive = ha;
        ZS.host_hp = hp; ZS.human_team = team;
        if (hp <= 0 && c->kind == 1 && ZS.lives <= 0 && pm != 1) ZS.host_dead = 1;
    }
    if (c->kind == 1) {   /* a human player */
        if (alive) { for (int j = 0; j < 3; j++) ZS.hpos[id][j] = pos[j]; ZS.hok[id] = 1; ZS.hent[id] = ent; if (hp > c->maxhp) c->maxhp = hp; }
        else ZS.hok[id] = 0;
        if (c->restore && hp > 0) { zr_set_hp(ent, ps, c->maxhp > 0 ? c->maxhp : 100); c->restore = 0; }
        {   /* state changes, for the log: health, movement type, downed */
            int st = (hp > 0) | (pm << 1) | ((ZI32(ps + 0x8824) != 0) << 6);
            if (st != c->alive_was) { zr_evt(11, id, hp, pm, ZI32(ps + 0x8824), ZS.lives, (int)pos[0], (int)pos[1]); c->alive_was = st; }
        }
        if (id == 0) ZS.host_pts = c->pts;
        if (ZS.arena_r > 0 && !ZS.arena_set && id == 0 && ZS.phase == 0 && hp > 0) {   /* the rounds began and the host never stood on
                                                                                  * ground (in the sea): the arena forms at the path node nearest to them */
            int n; zu64 a = zr_nodes(&n); int best = -1; float bd = 3.4e38f;
            for (int k = 0; a && k < n; k++) { float *q = zr_node(a, k); if (zr_junk(q)) continue;
                float dx = q[0] - pos[0], dy = q[1] - pos[1], dz = q[2] - pos[2], d = dx * dx + dy * dy + dz * dz; if (d < bd) { bd = d; best = k; } }
            if (best >= 0) { float *q = zr_node(a, best); for (int j = 0; j < 3; j++) ZS.arena[j] = q[j]; ZS.arena[2] += 8.f; ZS.arena_set = 1;
                zr_evt(10, (int)ZS.arena[0], (int)ZS.arena[1], (int)ZS.arena[2], ZS.arena_r, 1, 0, 0); }
        }
        if (ZS.arena_r > 0 && ground && pm == 0) {
            if (!ZS.arena_set && id == 0) {   /* the arena forms where the host stands first */
                for (int j = 0; j < 3; j++) ZS.arena[j] = pos[j]; ZS.arena_set = 1;
                zr_evt(10, (int)pos[0], (int)pos[1], (int)pos[2], ZS.arena_r, 0, 0, 0);
            }
        }
        if (ZS.arena_r > 0 && ZS.arena_set && !ZS.mp && pm == 0 && hp > 0 && (ground || ZS.phase == 0)) {   /* (in the sea too once the rounds run) */
            {
                float ax = pos[0] - ZS.arena[0], ay = pos[1] - ZS.arena[1], r = (float)ZS.arena_r;
                if (ax * ax + ay * ay > r * r) {   /* the arena's wall: back to the last place inside */
                    if (c->inok) { ZR_TELE(cx, ent, c->inpos, (float *)(ps + 0x2cc)); zr_stop(ps); }
                    else { ZR_TELE(cx, ent, ZS.arena, (float *)(ps + 0x2cc)); zr_stop(ps); }
                    if (now - c->wall_t > 3000) { c->wall_t = now; zr_evt(12, id, (int)pos[0], (int)pos[1], 0, 0, 0, 0); }
                } else if (ax * ax + ay * ay < (r - 60.f) * (r - 60.f)) { for (int j = 0; j < 3; j++) c->inpos[j] = pos[j]; c->inok = 1; }
            }
        }
        return;
    }
    /* the reserve squad: the first bot squad that is not the host's */
    if (ZS.infect && ZS.reserve_team < 0 && ZS.human_team > 0 && team > 0 && team != ZS.human_team) { ZS.reserve_team = team; zr_evt(6, team, id, 0, 0, 0, 0, 0); }
    if (team > 0 && team == ZS.reserve_team && c->kind == 2) { c->kind = 5; c->parked = 0; }
    if (c->kind == 5) {   /* held under the map, human, full health */
        if (hp <= 0) return;
        if (!c->parked) { if (!ground) return; zr_park_now(cx, id, ent, ps, pos); if (c->maxhp < hp) c->maxhp = hp; zr_evt(7, id, (int)pos[0], (int)pos[1], (int)pos[2], 0, 0, 0); return; }
        ZR_TELE(cx, ent, c->park, (float *)(ps + 0x2cc)); zr_stop(ps); if (c->maxhp > 0 && hp < c->maxhp) zr_set_hp(ent, ps, c->maxhp);
        return;
    }
    if (c->kind == 2) {   /* a bot that is not a zombie yet */
        if (hp <= 0) { if (c->landed) { c->kind = 3; c->killed_t = now; } return; }   /* (before the first landing: the start, not a death) */
        if (!ZS.infect) {   /* plain match: out of the plane (ground or parachute) = a zombie, held under the map */
            if (hp <= 0 || pm > 1 || pos[2] > 6000.f || pos[2] < -1000.f) return;   /* move type 1 = falling / parachute, 0 = on foot */
            if (!c->landed) { c->landed = 1; c->land_t = now + 500 + (int)(zr_rnd() % 1500); return; }
        } else if (!ground) return;
        if (!c->landed) { c->landed = 1; c->land_t = now + 1500 + (int)(zr_rnd() % 2000); return; }
        if (!ZS.infect && now >= c->land_t && ZS.human_team > 0 && team != ZS.human_team) {   /* plain match: a bot on the ground is a zombie now */
            c->kind = 4; c->maxhp = hp; zr_park_now(cx, id, ent, ps, pos);
            zr_evt(2, id, hp, 0, (int)pos[0], (int)pos[1], (int)pos[2], 0);
            return;
        }
        if (ZS.infect && now >= c->land_t && now >= ZS.next_kill_t && ZS.human_team > 0) {
            ZS.next_kill_t = now + 150;
            {   /* GWeaponMap (*(img+0xe503e28)) is locked (+0x70) during the server frame; the zxp death script gives the new
                 * zombie its weapon, which needs a new weapon handle the first time ("Trying to acquire weapon handle while
                 * processing weapon map workers" = fatal error). Unlocked only for this call. */
                zu64 wm = ZRD64(IMG(0xe503e28)); unsigned char lk = wm ? ZU8(wm + 0x70) : 0;
                if (lk) ZU8(wm + 0x70) = 0;
                ZR_SUICIDE(cx, id);
                if (lk) ZU8(wm + 0x70) = lk;
            }
            zr_evt(1, id, team, ZI32(ent + 0x1d0), 0, 0, 0, 0);
            c->kind = 3; c->killed_t = now;
        }
        return;
    }
    if (c->kind == 3) {   /* dead: back as a zombie? */
        if (hp > 0 && pm == 0 && now - c->killed_t > 500) { c->kind = 4; c->maxhp = hp; zr_park_now(cx, id, ent, ps, pos); zr_evt(2, id, hp, (now - c->killed_t) / 100, (int)pos[0], (int)pos[1], (int)pos[2], 0); }
        return;
    }
    /* a zombie */
    ZI32(ps + 0xcc4) |= 0x80000;   /* disableweaponpickup */
    if (ZS.mp && hp > 0 && !ZS.fists_ok && now - c->dis_t >= 1000) { c->dis_t = now; zr_find_fists(cx, id, ps); }   /* MP: fists from the bots' own kit */
    if (hp <= 0) { c->disarmed = 0; if (!c->parked) { c->kind = 3; c->killed_t = now; if (ZS.phase == 0) c->back++;   /* not counted as a kill: another one for the round */
        zr_evt(5, id, c->vd_att, (now - c->rel_t) / 100, 0, 0, 0, 0);
        if (now - c->rel_t < 5000) { zr_bad_add(c->park); } } return; }   /* really died after all: wait for the game to bring it back */
    if (c->maxhp < hp) c->maxhp = hp;
    if (!ZS.mp && !ZS.noskin && !ZS.sk_on[id] && (!c->skin_idx || ZU16(ent + 0x498) != c->skin_idx) && (unsigned)(now - c->skin_t) > 1000u) {
        c->skin_t = now; ZS.sk_ent[id] = ent; ZS.sk_on[id] = 1;   /* Rebirth: the zombie skin, set again whenever the game changed the model */
    }
    if (c->parked) {
        if (ZS.phase == 0 && ZS.budget > 0 && ZS.n_act < ZS.cap && pm == 0 && !ZS.rq_on[id]) { ZS.rq_ent[id] = ent; ZS.rq_ps[id] = ps; ZS.rq_on[id] = 1; }   /* released in zr_flush */
        if (ZS.show && ZS.hok[0] && ZS.phase != 0 && ZS.hpos[0][2] < 3000.f) {   /* dev test: before the round, parked zombies stand around the host (skin check) */
            int q = id & 3; float sp[3]; sp[0] = ZS.hpos[0][0] + (q == 0 ? 120.f : q == 1 ? -120.f : 0.f); sp[1] = ZS.hpos[0][1] + (q == 2 ? 120.f : q == 3 ? -120.f : 0.f);
            sp[2] = ZS.hpos[0][2] + 10.f; ZR_TELE(cx, ent, sp, (float *)(ps + 0x2cc)); zr_stop(ps); if (++ZS.dbg_n % 200 == 1) zr_evt(23, id, (int)sp[0], (int)sp[1], (int)sp[2], 0, 0, 0); return; }
        ZR_TELE(cx, ent, c->park, (float *)(ps + 0x2cc)); zr_stop(ps); if (hp < c->maxhp) zr_set_hp(ent, ps, c->maxhp);
        return;
    }
    if (c->vd) {   /* "killed" by a human: back under the map, counted */
        c->dn_att = c->vd_att; c->dn++;   /* zr_count adds it up */
        zr_evt(4, id, c->vd_att, (now - c->rel_t) / 100, 0, 0, 0, 0);
        zr_park_now(cx, id, ent, ps, pos); zr_set_hp(ent, ps, c->maxhp);
        return;
    }
    if (ZS.phase != 0) { zr_park_now(cx, id, ent, ps, pos); return; }   /* between rounds nobody is out */
    if (pm != 0) return;
    if (ZS.autokill) {
        float dd; int h = zr_near_human(pos, &dd);
        float kr = ZS.autokill > 1 ? (float)ZS.autokill : 250.f; if (h >= 0 && dd < kr * kr) { if (!c->near_t) c->near_t = now; else if (now - c->near_t > 4000) { c->vd = 1; c->vd_att = h; c->near_t = 0; return; } }
        else c->near_t = 0;
    }
    if (now < ZS.push_until && now - c->rel_t > 1500) {   /* a player just lost a life: zombies right next to them go back to the edge */
        float dd; int h = zr_near_human(pos, &dd); float p[3];
        if (h >= 0 && dd < 450.f * 450.f && zr_spawn_point(p)) { ZR_TELE(cx, ent, p, (float *)(ps + 0x2cc)); zr_stop(ps); c->rel_t = now; for (int j = 0; j < 3; j++) c->park[j] = p[j]; c->goal_t = now + 2500; zr_evt(8, id, (int)p[0], (int)p[1], (int)p[2], 1, 0, 0); return; }
    }
    if (now >= c->goal_t) {   /* walk to the nearest human */
        c->goal_t = now + 1500;
        float dd; int h = zr_near_human(pos, &dd);
        zu64 bs = zr_bot_of(id);
        if (h >= 0 && bs) {
            int out = 0; if (ZS.arena_set) { float ax = pos[0] - ZS.arena[0], ay = pos[1] - ZS.arena[1], r = (float)(ZS.far_r > ZS.arena_r ? ZS.far_r : ZS.arena_r) + 1500.f; out = ax * ax + ay * ay > r * r; }
            if (dd < 900.f * 900.f || c->close_t < c->rel_t) c->close_t = now;
            /* a zombie that is close (under 900) but cannot get to the player stood there for the rest of the match, and the round
             * never ended (Rust, 2026-12-22: "zombies left 1" for 4 minutes): not moved for 20 s and out of reach = stuck */
            if (zr_d2(pos, c->stand) > 60.f * 60.f || c->stand_t < c->rel_t) { for (int k = 0; k < 3; k++) c->stand[k] = pos[k]; c->stand_t = now; }
            int still = now - c->stand_t > 20000 && (dd > 100.f * 100.f || now - c->punch_t > 20000);
            if (now - c->stand_t > 8000 && dd > 300.f * 300.f && (!ZS.mp || ZI32(bs + 0x2d4) == 0)) {   /* no way from here to the player: not from this spot again */
                still = 1; zr_bad_add(c->park);
            }
            if (dd < 150.f * 150.f && !ZS.mp && c->park[2] > -8000.f && now - c->rel_t > 2000) {   /* it got here: a good spot to come in at */
                int j = 0; for (; j < 8 && j < ZS.good_n; j++) if (zr_d2(c->park, ZS.good[j]) < 100.f * 100.f) break;
                if (j >= 8 || j >= ZS.good_n) { j = ZS.good_n & 7; ZS.good_n++; ZS.good_t[j] = 0; }
                for (int k = 0; k < 3; k++) { ZS.good[j][k] = c->park[k]; ZS.good_h[j][k] = ZS.hpos[h][k]; }
            }
            if (still) zr_evt(24, id, (int)pos[0], (int)pos[1], (int)pos[2], (int)(dd / 1000.f), 0, 0);
            if (still || ((out || dd > 4500.f * 4500.f || now - c->close_t > 35000) && now - c->rel_t > (out ? 8000 : 30000))) {   /* lost (or stuck: not near a player for 35 s): back in */
                float p[3]; if (zr_spawn_point(p)) { ZR_TELE(cx, ent, p, (float *)(ps + 0x2cc)); zr_stop(ps); c->rel_t = now; for (int j = 0; j < 3; j++) c->park[j] = p[j]; zr_evt(8, id, (int)p[0], (int)p[1], (int)p[2], 0, 0, 0); return; }
            }
            if (!ZR_GOAL(cx, bs, ZS.hpos[h], 64.f, 4)) {
                ZR_CLEAR(cx, bs);
                ZR_GOAL(cx, bs, ZS.hpos[h], 64.f, 4);
            }
        }
    }
}

/* a bot's command (0x4070b64 entry: ent, command; the weapon it asks for = command + 0x38, 0x5e bytes): zombies only punch.
 * The fists descriptor is taken from the first bot command that asks for fists (weapon class 15: bots in the plane and
 * just after landing have nothing else). Runs after the Lab's own listener, which turns a fists request into the bot's gun. */
static void zr_botcmd(ZrCx cx, zu64 ent, zu64 cmd) {
    if (!ZS.armed || !ent || !cmd) return;
    int id = *(short *)ent; if (id < 0 || id >= MAXC) return;
    unsigned char *w = (unsigned char *)(cmd + 0x38);
    if (!ZS.fists_ok) {
        if (*(unsigned short *)w && ZR_WCLASS(cx, w) == 15) { zr_copy(ZS.fists, w, 0x5e); ZS.fists_ok = 1; zr_evt(13, id, *(unsigned short *)w, 0, 0, 0, 0, 0); }
        return;
    }
    if (!ZS.on || ZS.c[id].kind != 4 || (ZS.mp && ZS.nofists)) return;
    zr_copy(w, ZS.fists, 0x5e);
    ZS.fists_n++;

}

static void zr_botpress(zu64 ent, zu64 cmd) {   /* after the game built the bot's command (it clears the buttons at the start) */
    if (!ZS.on || ZS.nofists || !ent || !cmd) return;   /* Rebirth too: zombies stood next to the player for seconds and never swung (Retroid 2026-12-22) */
    int id = *(short *)ent; if (id < 0 || id >= MAXC || ZS.c[id].kind != 4) return;
    {
        zu64 ps = ZRD64(ent + 0x168); if (!ps) return;
        float *p = (float *)(ps + 0x40), bd = 1e18f;
        int bi = -1; for (int i = 0; i < MAXC; i++) if (ZS.hok[i]) { float d = zr_d2(p, ZS.hpos[i]); if (d < bd) { bd = d; bi = i; } }
        if (bi >= 0 && bd < 75.f * 75.f) {   /* in reach: a punch about every second (MP bots raise their fists but never swing,
                                               * and pressing melee / attack in their command did nothing): done by zr_flush on one thread */
            float dx = ZS.hpos[bi][0] - p[0], dy = ZS.hpos[bi][1] - p[1];
            float h = dx * dx + dy * dy, hd = h > 1.f ? h : 1.f, hs = 100.f;   /* sqrt by Newton (h is 1..5625): 8 steps from 100 */
            for (int k = 0; k < 8; k++) hs = 0.5f * (hs + hd / hs);
            ZrCl *zc = &ZS.c[id]; int now = zr_now(), adz = (int)(ZS.hpos[bi][2] - p[2]); if (adz < 0) adz = -adz;
            if (hs < 56.f && adz < 50 && ZS.hent[bi] && !zc->parked && ZS.phase == 0 && !ZS.pq_on[id] && (unsigned)(now - zc->punch_t) > 1000u) {
                zc->punch_t = now;
                ZS.pq_z[id] = ent; ZS.pq_t[id] = ZS.hent[bi]; ZS.pq_d[id] = 75;
                ZS.pq_dir[id][0] = dx / hs; ZS.pq_dir[id][1] = dy / hs; ZS.pq_dir[id][2] = 0.f;
                for (int k = 0; k < 3; k++) ZS.pq_pt[id][k] = ZS.hpos[bi][k]; ZS.pq_pt[id][2] += 40.f;
                ZS.pq_on[id] = 1;
            }
        }
    }
}
/* the bot's user command (0x21efd58: server client, command) after the game filled it: client+0x6b0 = bot, bot[0] = entity */
static void zr_client_press(zu64 client, zu64 cmd) {
    if (!ZS.on || !client || !cmd) return;
    zu64 bot = ZRD64(client + 0x6b0); if (!bot) return;
    zr_botpress(ZRD64(bot), cmd);
}
/* G_Damage's arguments: the damage to use instead of dmg */
static int zr_dmg1(zu64 targ, zu64 att, int dmg, int tid, int aid);
static int zr_dmg(zu64 targ, zu64 att, int dmg) {
    if (!ZS.armed || !ZS.on) return dmg;
    int tid = targ ? zr_ent_id(targ) : -1; if (tid < 0 || !ZRD64(targ + 0x168)) return dmg;
    int aid = att ? zr_ent_id(att) : -1;
    if (dmg <= 0) return dmg;
    {   /* the damage function first queues a hit made on a worker (flag byte at *(img+0x5658120) + 0xc40c), then runs again
         * for it on the server: change it only then, or it is scaled twice (seen 2026-12-22 on Rust: 27 -> 12, then 12 -> 5) */
        if (ZS.in_hit) return dmg;   /* our own punch: already worked out by zr_dmg1 */
        zu64 dq = ZRD64(IMG(0x5658120)); if (dq && ZU8(dq + 0xc40c)) { if (++ZS.dq_n <= 3) zr_evt(22, tid, aid, dmg, 0, 0, 0, 0); return dmg; }
        /* the same hit once more (PC 2026-12-22, Rust: 28 -> 12, then 12 -> 5, the queue flag above not set): leave it */
        int now = zr_now();
        if (tid == ZS.lh_tid && aid == ZS.lh_aid && dmg == ZS.lh_nd && (unsigned)(now - ZS.lh_t) <= 100u) { ZS.lh_tid = -1; return dmg; }
        if (aid >= 0 && ZS.c[aid].kind == 4 && ZS.c[tid].kind == 1) {   /* a swing of the game's own: at most one hit a second together with ours */
            if ((unsigned)(now - ZS.c[aid].punch_t) < 900u) return 0;
            ZS.c[aid].punch_t = now;
        }
        int nd = zr_dmg1(targ, att, dmg, tid, aid);
        if (nd != dmg && nd > 0) { ZS.lh_t = now; ZS.lh_tid = tid; ZS.lh_aid = aid; ZS.lh_nd = nd; }
        return nd;
    }
}
static int zr_dmg1(zu64 targ, zu64 att, int dmg, int tid, int aid) {
    ZrCl *t = &ZS.c[tid], *a = aid >= 0 ? &ZS.c[aid] : 0;
    int ak = a ? a->kind : 0, nd = dmg;
    if (t->kind == 5 || (t->kind == 4 && t->parked)) nd = 0;
    else if (t->kind == 4) {   /* a zombie: only humans hurt it; a hit that would kill it parks it instead */
        if (ak != 1) nd = 0;
        else {
            nd = (int)((long)dmg * ZS.mul_z / 100); if (nd < 1) nd = 1;
            a->pts += 10;
            int hp = ZI32(targ + 0x1d0);
            if (nd >= hp) { if (!t->vd) { t->vd_att = aid; t->vd = 1; } nd = 0; }
        }
    } else if (t->kind == 1) {   /* a human player */
        int now = zr_now();
        if (ak == 4) { if (now < t->inv_until || ZS.phase != 0) nd = 0; else { nd = (int)((long)dmg * ZS.mul_pl / 100); if (nd < 1) nd = 1; } }
        else nd = 0;   /* only zombies hurt: no gas (its attacker is the player itself), no fall, no still-human bots */
        int hp = ZI32(targ + 0x1d0);
        if (ZS.dmg_log < 40) { ZS.dmg_log++; zr_evt(14, tid, aid, ak, dmg, nd, hp, ZS.lives); }
        if (nd > 0 && nd >= hp && ZS.lives > 0) {
            t->restore = 1; t->inv_until = now + 4000; ZS.push_until = now + 1000;
            t->lost_hp = hp; t->lost_nd = nd; t->lost_by = aid; t->lost = 1;   /* the life: zr_count */
            nd = hp > 1 ? hp - 1 : 0;
        }
    } else return dmg;   /* bots that are not zombies yet: as the game does it */
    return nd;
}
#ifndef ZR_PC
extern int f_gettid(void);
static void zr_tid(int k) {   /* DEBUG: which threads call what */
    int t = f_gettid();
    for (int i = 0; i < 4; i++) { if (ZS.tid[k][i] == t) { ZS.tidn[k][i]++; return; } if (!ZS.tid[k][i]) { ZS.tid[k][i] = t; zr_evt(16, k, t, ZS.tidn[k][0], 0, 0, 0, 0); return; } }
}
void zr_vmrun(GumInvocationContext *ic) { if (ZS.on) { zr_tid(3); zr_flush(0); } }
void zr_client(GumInvocationContext *ic) { if (ZS.on) zr_tid(0); zr_frame(0, (zu64)gum_invocation_context_get_nth_argument(ic, 0)); }
void zr_command(GumInvocationContext *ic) {
    zu64 ent = (zu64)gum_invocation_context_get_nth_argument(ic, 0), in = (zu64)gum_invocation_context_get_nth_argument(ic, 1);
    if (ZS.on) zr_tid(2);
    zr_botcmd(0, ent, in);
}
/* 0x21efd58 (server client, user command): the bot's per-frame command builder (an entry hook, so onLeave runs) */
void zr_ucmd_enter(GumInvocationContext *ic) {
    zu64 *d = (zu64 *)gum_invocation_context_get_listener_invocation_data(ic, 2 * sizeof(zu64));
    d[0] = (zu64)gum_invocation_context_get_nth_argument(ic, 0); d[1] = (zu64)gum_invocation_context_get_nth_argument(ic, 1);
}
void zr_ucmd_leave(GumInvocationContext *ic) {
    zu64 *d = (zu64 *)gum_invocation_context_get_listener_invocation_data(ic, 2 * sizeof(zu64));
    zr_client_press(d[0], d[1]);
}
void zr_damage(GumInvocationContext *ic) {
    if (ZS.on) zr_tid(1);
    int dmg = (int)(long)gum_invocation_context_get_nth_argument(ic, 5);
    int nd = zr_dmg((zu64)gum_invocation_context_get_nth_argument(ic, 0), (zu64)gum_invocation_context_get_nth_argument(ic, 2), dmg);
    if (nd != dmg) gum_invocation_context_replace_nth_argument(ic, 5, (gpointer)(long)nd);
}
#endif
