/* ---- [brpolish] Warzone polish (2026-12-17, Luka: "restore the original Warzone / Rebirth experience") ----
 * Included by lab_offline.c after the BR director helpers (brd_*), before brd_client.
 *
 * The original bot brain: WZM's own bot Battle Royale is the BR sub-mode "aladdin" (dvar 7611a2790a0bf7fe, set by the
 * match start in defaultLua.lua; ingame_br scripts 24b31fe025ef8ed3 / 40e63dd222434655 / 26ccbfe3954cacf4, decompiled
 * with gsc-tool). With it the game's own bot think runs: bots jump from the plane themselves (squad leader first, the rest
 * follow), get their loadouts, loot, use the shop and killstreaks and keep to the circle, and bots far from every human
 * are turned into "UI bots" (counted in the player counter, simulated as numbers only) so a full lobby costs little.
 * Without it (every other sub-mode) the game gives bots no BR think at all: nobody jumps and the plane ejects everyone
 * at the end of its path. So:
 *   - brp_aladdin(): the sub-mode is "aladdin" (read from the dvar, cached for 2 s): the director keeps out of the bots'
 *     goals and drops, and a bot that leaves the plane over the map is left alone (no teleport to a node);
 *   - other sub-modes (Resurgence on Rebirth / Verdansk): brp_cmd() presses jump (+gostand, which the infil script
 *     listens to for bots too) for each bot while it rides the aircraft, near a drop spot picked per squad along the
 *     flight line (squad mates together, a human's bot squad mates jump with the human), so bots skydive in like the
 *     player instead of appearing on the ground. [debug] br_bot_jump = 0 turns it off. */
extern int brd_rumble;
static int brp_aladdin(void) {
    static uint64_t t; static int v;
    uint64_t now = lab_now_ms();
    if (t && now - t < 2000) return v;
    t = now; v = 0;
    const uint64_t h = 0x7611a2790a0bf7feull;
    uint64_t p = ((const volatile uint64_t *)(uintptr_t)IMG(0x626ccd8))[h % 0x36fc];
    for (int g = 0; p && g < 256; g++) {
        if (*(const volatile uint64_t *)(uintptr_t)p == h) {
            if (*(const volatile uint8_t *)(uintptr_t)(p + 0x15) != 0x0a) { static int nt; if (!nt++) { fprintf(stderr, "[brpolish] BR sub-mode dvar has type %u, not a string\n", *(const volatile uint8_t *)(uintptr_t)(p + 0x15)); fflush(stderr); } break; }
            const char *s = *(const char *const volatile *)(uintptr_t)(p + 0x28);
            v = s && !IsBadReadPtr(s, 8) && !strcmp(s, "aladdin");
            { static int last = -1; if (v != last) { last = v; fprintf(stderr, "[brpolish] BR sub-mode \"%s\": original bot BR (aladdin) %s\n", s && !IsBadReadPtr(s, 8) ? s : "?", v ? "on" : "off"); fflush(stderr); } }
            break;
        }
        p = *(const volatile uint64_t *)(uintptr_t)(p + 8);
    }
    return v;
}
static int brp_jump_on(void) { if (rt_dmz_exfil_n) return 0;   /* DMZ places its grunts itself */
    static int on = -1; if (on < 0) { extern const char *rt_setting(const char *, const char *, const char *); const char *v = rt_setting("debug", "br_bot_jump", "1"); on = !(v && atoi(v) == 0); } return on; }
/* per squad (team byte): the chosen spot under the flight line, the closest the aircraft came so far, the jump time */
typedef struct { float spot[2]; float best; int32_t jump_t, plan_t; uint8_t have; } BrpSquad;
static BrpSquad brp_sq[256];
static int32_t brp_bot_t[BR_MAXC];   /* when this bot presses jump (0 = not yet planned); reset each match */
static int32_t brp_reset_t;
static void brp_reset(void) { memset(brp_sq, 0, sizeof brp_sq); memset(brp_bot_t, 0, sizeof brp_bot_t); }
/* a spot for a squad: a node inside the circle within 2500 of the flight line, spread from the other squads' spots */
static int brp_pick(unsigned team, float *out) {
    int n; uint64_t a = brd_nodes(&n); if (!a || brd_path_n < 2) return 0;
    int cand[512], nc = 0;
    for (int pass = 0; pass < 3 && !nc; pass++)
        for (int i = 0; i < n && nc < 512; i++) {
            float *q = brd_node(a, i); if (q[0] == 0.f && q[1] == 0.f) continue;
            if (brd_path_d2(q) > (pass ? 4500.f * 4500.f : 2500.f * 2500.f)) continue;
            if (pass < 2 && !brd_inside(q, 0.8f)) continue;
            int close_by = 0;
            if (pass == 0) for (int s = 0; s < 256; s++) if (brp_sq[s].have && s != (int)team) {
                float dx = brp_sq[s].spot[0] - q[0], dy = brp_sq[s].spot[1] - q[1];
                if (dx * dx + dy * dy < 1800.f * 1800.f) { close_by = 1; break; } }
            if (!close_by) cand[nc++] = i;
        }
    if (!nc) return 0;
    float *q = brd_node(a, cand[brd_rand() % nc]); out[0] = q[0]; out[1] = q[1];
    return 1;
}
/* bot user command (lab_hb_hook): press jump while riding the aircraft at the squad's spot */
static void brp_cmd(Ctx *c, uint64_t client, uint8_t *cmd) {
    (void)c;
    if (!br_cfg[0] || brd_rumble || !brp_jump_on() || brp_aladdin()) return;
    uint64_t bot = BR_RD64(client + 0x6b0); if (!bot) return;
    uint64_t ent = BR_RD64(bot); if (!ent) return;
    int id = *(int16_t *)(uintptr_t)ent; if (id < 0 || id >= BR_MAXC) return;
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return;
    if (BR_RD32(ps + 0x10) != 1 || BR_RD32(ent + 0x1d0) <= 0) return;   /* only while riding the aircraft (pm 1) */
    BrBot *b = &brb[id]; if (b->jumped) return;   /* the first ride only: a Resurgence redeploy is the game's */
    int now = br_now();
    if (now + 5000 < brp_reset_t) brp_reset();
    brp_reset_t = now;
    if (brd_path_n < 2) return;   /* the flight line is not known yet */
    float *pos = (float *)(uintptr_t)(ps + 0x40);
    unsigned team = *(uint8_t *)(uintptr_t)(ps + 0x7bfc);
    if (!brp_bot_t[id]) {
        /* a human of this squad who has jumped: follow 0.3 .. 1.5 s later */
        for (int j = 0, mc = brd_maxc(); j < mc; j++) {
            if (j == id || brd_is_bot(j) || !brb[j].jumped) continue;
            uint64_t e = brd_ent(j); if (!e) continue; uint64_t p2 = BR_RD64(e + 0x168); if (!p2) continue;
            if (*(uint8_t *)(uintptr_t)(p2 + 0x7bfc) != team) continue;
            brp_bot_t[id] = now + 300 + (int)(brd_rand() % 1200);
            static int nf; if (nf++ < 40) { fprintf(stderr, "[brpolish] bot %d follows its squad's human %d out of the aircraft\n", id, j); fflush(stderr); }
            break;
        }
    }
    if (!brp_bot_t[id]) {
        int human_mate = 0;   /* a human in the squad who is still riding: wait for him */
        for (int j = 0, mc = brd_maxc(); j < mc; j++) {
            if (j == id || brd_is_bot(j) || brb[j].jumped) continue;
            uint64_t e = brd_ent(j); if (!e) continue; uint64_t p2 = BR_RD64(e + 0x168); if (!p2) continue;
            if (*(uint8_t *)(uintptr_t)(p2 + 0x7bfc) == team && BR_RD32(p2 + 0x10) == 1) { human_mate = 1; break; }
        }
        if (human_mate) return;
        BrpSquad *s = &brp_sq[team & 255];
        if (!s->have) {
            brd_lock();
            if (!s->have && brp_pick(team, s->spot)) { s->have = 1; s->best = 3.4e38f; s->plan_t = now; }
            brd_unlock();
            if (!s->have) return;
            static int np; if (np++ < 64) { fprintf(stderr, "[brpolish] squad %u will jump over %.0f %.0f\n", team, s->spot[0], s->spot[1]); fflush(stderr); }
        }
        float dx = pos[0] - s->spot[0], dy = pos[1] - s->spot[1], d2 = dx * dx + dy * dy;
        if (d2 < s->best) s->best = d2;
        /* above the spot (within ~1800 x / y), or the aircraft is moving away from it again: the squad jumps */
        if (!s->jump_t && (d2 < 1800.f * 1800.f || (s->best < 6000.f * 6000.f && d2 > s->best + 1500.f * 1500.f))) s->jump_t = now;
        if (!s->jump_t) return;
        brp_bot_t[id] = s->jump_t + (int)(brd_rand() % 900);   /* squad mates a moment apart, like players */
    }
    if (now < brp_bot_t[id]) return;
    *(uint64_t *)cmd |= 1ULL << HB_JUMP;   /* +gostand: halo_jump_c130 / halo_jump_solo_c130 */
    static int nj; if (nj++ < 120 && (now - brp_bot_t[id]) < 60) { fprintf(stderr, "[brpolish] bot %d (squad %u) presses jump in the aircraft at %.0f %.0f %.0f\n", id, team, pos[0], pos[1], pos[2]); fflush(stderr); }
}
/* a bot the aircraft dropped past the map edge (Rebirth: the game drops its bots one by one while the heli is still over
 * the sea) is put 4500 above its squad's drop node and skydives in like a player, instead of standing on the node.
 * [debug] br_bot_sky = 0: the old ground placement. */
static int brp_sky_on(void) { if (rt_dmz_exfil_n) return 0;   /* DMZ places its grunts itself */
    static int on = -1; if (on < 0) { extern const char *rt_setting(const char *, const char *, const char *); const char *v = rt_setting("debug", "br_bot_sky", "1"); on = !(v && atoi(v) == 0); } return on; }
