/* [botrarity] (2026-12-15, Luka: "bots with higher difficulty use more rare / higher rarity blueprints and skins in
 * warzone as well as multiplayer"). Included by lab_offline.c (after the BR starter-gun list, before br_arm).
 *
 * Level of a bot (0..4): multiplayer, the menu's difficulty of the bot's side (from the Lua, "bots:lv"; your side = the
 * host's team, client 0), RECRUIT..VETERAN = 0..3, REALISTIC = 4; Battle Royale, brd_diff (ELITE = 4). Without the
 * Lua's levels: the game's per-bot difficulty at bot + 0x6758 (botgetdifficulty 0x221b250; it read 0 for every bot in
 * the 2026-12-15 tests, so it is only a fallback) and 4 for a REALISTIC team (hb_real).
 *
 * Data (from wzmGraphics.lua [botrarity], once per game session, "bots:" lines; the Lua has the loot APIs):
 *   - blueprints with a known loot rarity (LOOT.GetItemQualityWithID: 0 common .. 4 legendary), and for guns that
 *     have none of those the console blueprints without a rarity ('u': only HARDENED and up, BRR_UCHANCE), as full
 *     weapon names for the weapon-name resolver 0x3cf84c4:
 *     "<root>_mp+<attachment>|<variation>+...+loot<variantID>" ("loot" = the blueprint variant byte at desc+0x41,
 *     "|" = the attachment variation; parser tokens decoded 2026-12-15);
 *   - operator skins: per row of operatorskins.csv the faction (allies / axis / none) and one '0'/'1' flag string per
 *     level for column 20. That column is the game's "bot may wear this skin" flag: scripts/mp/teams.gsc builds the
 *     per-operator bot skin lists from it (level._id_B113F6FE0E7C93BF, once per match, at the first bot operator
 *     lookup) and botpickskinid() picks one of them at random.
 *
 * Weapons: multiplayer bots get the game's bot loadouts (botloadout script bundles, camo "none"); about 0.6 s after
 * each spawn the primary may be swapped for a blueprint of the SAME weapon (take 0x40aafe4, grant 0x40ee7c0 + slot +
 * ammo, switch), from the bot think hook 0x4070928 (the server thread where new weapon handles are allowed; the
 * per-client frame 0x40789c0 runs on the weapon-map workers). Battle Royale: the starter gun and the upgrade gun
 * (br_arm / br_upgrade) become a blueprint of the picked weapon the same way. Chance and rarity by level (BRR_*).
 *
 * Skins: column 20 of operatorskins.csv is rewritten in memory (per row, the value index into the column's value
 * array). The scripts build the bot skin lists once per match, at the first bot operator lookup, which comes before the
 * bots think, and a bot takes its operator from either team's list (seen 2026-12-15: both teams wore operators of both
 * superfactions), so the flags cannot differ per team: they follow ONE level, sent by the Lua ("bots:lv=<n>") whenever
 * the menu's choice changes and written at once, so the table is ready before the match loads. Multiplayer: the higher
 * of the two teams' levels; Battle Royale: the BR level. Level 0 = the game's own flags.
 * The bot operators themselves need script dvar 98c5cadf936aeb15 = "mgl" (the project list; online the playlist
 * sets it, offline only "shared_iw9_t10" matched no operator and every bot wore the default fireteam body):
 * registered by runtime/main.c script_dvar_botops().
 *
 * [game] bot_rarity = 1 (default) / 0 off (the table is put back, no swaps). Logs: [bots]. */
#define BRR_MAXBP 2400
static struct { char name[320]; uint8_t q; uint8_t ok; uint16_t root; uint8_t desc[0x60]; } brr_bp[BRR_MAXBP];
static int brr_nbp, brr_bp_done, brr_bp_resolved;
static char brr_fac[1024]; static char brr_flag[5][1024]; static int brr_nrows;   /* skins (from the Lua) */
static uint16_t brr_orig[1024]; static int brr_orig_n = -1;                        /* column 20 as the game had it */
static int brr_skins_match = -1;                                                    /* match clock when applied */
static int brr_lv = -1, brr_lv_written = -2;                                         /* the skin level from the Lua */
static int brr_side[2] = { -1, -1 };                     /* multiplayer levels from the Lua: the host's side, the other side */
static void brr_skins_write(Ctx *c, int lv_allies, int lv_axis, const char *why);
static int32_t brr_last_clock = -1;
static int brr_dmz_skins_off(void) { static int v = -1; if (v < 0) { const char *e = getenv("WZM_DMZ_SKINS_OFF"); v = e && atoi(e) == 1; } return v; }   /* test: the normal bot skins in DMZ */
static int brr_dmz;   /* [moremodes] a DMZ match: Shadow Company skins and operators only (bots:dmz=1) */
static void brr_ops_write(Ctx *c);
static struct { uint8_t alive, done, seen; int32_t t, last; } brr_life[BR_MAXC];
static int brr_on(void) { extern int rt_setting_int(const char *, const char *, int); static int on = -1; static int gen = -1;
    extern int rt_settings_gen(void); int g = rt_settings_gen(); if (g != gen) { gen = g; on = rt_setting_int("game", "bot_rarity", 1) != 0; } return on; }
/* chance (percent) that a bot's gun is a blueprint, and the rarity weights common..legendary, per level */
static const int BRR_CHANCE[5] = { 30, 50, 70, 90, 100 };
/* guns without any rarity-rated blueprint: a blueprint without a rarity (the console ones), only for the harder bots */
static const int BRR_UCHANCE[5] = { 0, 0, 35, 70, 100 };
static const int BRR_W[5][5] = { { 50, 35, 15, 0, 0 }, { 25, 35, 30, 10, 0 }, { 5, 20, 40, 25, 10 }, { 0, 5, 25, 40, 30 }, { 0, 0, 10, 40, 50 } };

/* "bots:" lines from wzmGraphics.lua (main thread) */
static void brr_cmd(Ctx *c, const char *s) {
    if (!strncmp(s, "lv=", 3)) { int v = atoi(s + 3); brr_lv = v < 0 ? 0 : v > 4 ? 4 : v;
        { const char *q = strchr(s + 3, ':'); if (q) { int a = atoi(q + 1); const char *r = strchr(q + 1, ':');
            brr_side[0] = a < 0 ? 0 : a > 4 ? 4 : a; if (r) { int o = atoi(r + 1); brr_side[1] = o < 0 ? 0 : o > 4 ? 4 : o; } } }
        if (brr_nrows > 0 && brr_lv != brr_lv_written) { brr_skins_write(c, brr_lv, brr_lv, "menu choice"); brr_lv_written = brr_lv; } return; }
    if (!strncmp(s, "dmz=", 4)) { int v = atoi(s + 4) != 0; if (v != brr_dmz) { brr_dmz = v;
            brr_skins_write(c, brr_lv < 0 ? 0 : brr_lv, brr_lv < 0 ? 0 : brr_lv, v ? "DMZ: Shadow Company" : "DMZ over"); brr_lv_written = v ? -3 : (brr_lv < 0 ? -2 : brr_lv);
            brr_ops_write(c); } return; }
    if (!strncmp(s, "bp0", 3)) { brr_nbp = 0; brr_bp_done = 0; brr_bp_resolved = 0; return; }
    if (!strncmp(s, "bpok", 4)) { brr_bp_done = 1; fprintf(stderr, "[bots] %d blueprints received\n", brr_nbp); fflush(stderr); return; }
    if (!strncmp(s, "bp=", 3)) {   /* q<name>;q<name>;... */
        for (const char *p = s + 3; *p && brr_nbp < BRR_MAXBP; ) {
            const char *e = strchr(p, ';'); size_t n = e ? (size_t)(e - p) : strlen(p);
            if (n > 2 && n < sizeof brr_bp[0].name && ((p[0] >= '0' && p[0] <= '4') || p[0] == 'u')) {
                memset(&brr_bp[brr_nbp], 0, sizeof brr_bp[0]); brr_bp[brr_nbp].q = (uint8_t)(p[0] == 'u' ? 5 : p[0] - '0');
                memcpy(brr_bp[brr_nbp].name, p + 1, n - 1); brr_bp[brr_nbp].name[n - 1] = 0; brr_nbp++; }
            if (!e) break; p = e + 1; }
        return;
    }
    if (!strncmp(s, "sk=", 3)) {   /* <n>:<faction string>:<level 0 flags>:...:<level 4 flags> */
        int n = atoi(s + 3); const char *p = strchr(s + 3, ':');
        if (n <= 0 || n > 1023 || !p) return;
        for (int k = -1; k < 5 && p; k++) {
            const char *e = strchr(p + 1, ':'); size_t l = e ? (size_t)(e - p - 1) : strlen(p + 1);
            if ((int)l != n) { fprintf(stderr, "[bots] skin data: field %d has %d of %d rows, ignored\n", k + 1, (int)l, n); fflush(stderr); return; }
            char *dst = k < 0 ? brr_fac : brr_flag[k]; memcpy(dst, p + 1, l); dst[l] = 0; p = e; }
        brr_nrows = n; brr_lv_written = -2;
        if (brr_lv >= 0) { brr_skins_write(c, brr_lv, brr_lv, "menu choice"); brr_lv_written = brr_lv; }
        int na = 0, nx = 0, f[5] = { 0 };
        for (int i = 0; i < n; i++) { na += brr_fac[i] == 'a'; nx += brr_fac[i] == 'x'; for (int k = 0; k < 5; k++) f[k] += brr_flag[k][i] == '1'; }
        fprintf(stderr, "[bots] skin data: %d rows (%d allies, %d axis bot operators), bot skins per level %d / %d / %d / %d / %d\n",
                n, na, nx, f[0], f[1], f[2], f[3], f[4]); fflush(stderr);
    }
}
/* cfg field for the Lua: what the native side already has (so the Lua sends the lists once per game session) */
static void brr_cfg(char *cfg, size_t cap) {
    size_t l = strlen(cfg); if (!l || cfg[l - 1] != '}') return;
    l--;
    snprintf(cfg + l, cap - l, "%sbots_have={bp=%d,sk=%d}}", (l > 1 && cfg[l - 1] != '{' && cfg[l - 1] != ',') ? "," : "", brr_bp_done ? brr_nbp : -1, brr_nrows);
}

/* the level of bot `id` (0..4), -1 = not a bot */
static int brr_level(int id) {
    uint64_t bs = brd_bot(id); if (!bs) return -1;
    int d = (int)*(volatile uint32_t *)(uintptr_t)(bs + 0x6758); if (d < 0) d = 0; if (d > 3) d = 3;
    { static int named; if (!named) { named = 1; char b[200]; int k = 0; uint64_t tab = IMG(0xbec94b8);
        for (int i = 0; i < 5 && k < 180; i++) { uint64_t sp = BR_RD64(tab + 8ull * i); if (sp > 0x10000 && !IsBadReadPtr((void *)(uintptr_t)sp, 12)) k += snprintf(b + k, sizeof b - k, "%d=%.12s ", i, (const char *)(uintptr_t)sp); }
        fprintf(stderr, "[bots] bot difficulty names: %s\n", b); fflush(stderr); } }
    if (br_cfg[0]) { if (brd_elite()) d = 4; return d; }
    uint64_t ent = brd_ent(id), ps = ent ? BR_RD64(ent + 0x168) : 0;
    if (ps && brr_side[1] >= 0) {   /* the menu's levels by side: on the host's (client 0) team = your side, else the other side */
        uint64_t e0 = brd_ent(0), p0 = e0 ? BR_RD64(e0 + 0x168) : 0; int ht = p0 ? *(uint8_t *)(uintptr_t)(p0 + 0x7bfc) : -1, tm = *(uint8_t *)(uintptr_t)(ps + 0x7bfc);
        return (tm != 0 && tm == ht && brr_side[0] >= 0) ? brr_side[0] : brr_side[1]; }
    if (ps && hb_real[*(uint8_t *)(uintptr_t)(ps + 0x7bfc) == 2]) d = 4;
    return d;
}

/* resolve the blueprint names (once per weapon definition table, on the server thread) */
static void brr_resolve(Ctx *c) {
    if (brr_bp_resolved || !brr_bp_done) return;
    uint64_t resolver = BR_RD64(IMG(0x566a038)); if (!resolver) return;
    static uint8_t w[0x60]; int ok = 0, bad = 0;
    for (int i = 0; i < brr_nbp; i++) {
        memset(w, 0, sizeof w);
        if (!(lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)brr_bp[i].name, (uint64_t)(uintptr_t)w, resolver, 0) & 0xffffffffu) || !*(uint16_t *)w || !br_firearm(c, (uint64_t)(uintptr_t)w)) {
            if (bad++ < 6) { fprintf(stderr, "[bots] blueprint not resolved: %s\n", brr_bp[i].name); fflush(stderr); } continue; }
        memcpy(brr_bp[i].desc, w, 0x5e); brr_bp[i].root = *(uint16_t *)w; brr_bp[i].ok = 1; ok++;
        if (ok <= 3) { char hx[0x5e * 2 + 1]; for (int k = 0; k < 0x5e; k++) sprintf(hx + 2 * k, "%02x", w[k]);
            fprintf(stderr, "[bots] blueprint %s -> weapon %u, variant %u, desc %s\n", brr_bp[i].name, (unsigned)*(uint16_t *)w, (unsigned)w[0x41], hx); fflush(stderr); }
    }
    brr_bp_resolved = 1;
    fprintf(stderr, "[bots] blueprints resolved: %d of %d (%d not)\n", ok, brr_nbp, bad); fflush(stderr);
}
/* a blueprint of weapon `wid` for a bot of level `lv` into out (0x60 bytes); 0 = keep the plain gun */
static const char *brr_why = "";
static int brr_pick(Ctx *c, uint16_t wid, int lv, uint8_t *out, const char **name, int *qout) {
    brr_why = "off"; if (!brr_on() || lv < 0 || !wid) return 0;
    brr_resolve(c); brr_why = "no blueprint data"; if (!brr_bp_resolved) return 0;
    if (lv > 4) lv = 4;
    int have[6] = { 0 }, any = 0;
    for (int i = 0; i < brr_nbp; i++) if (brr_bp[i].ok && brr_bp[i].root == wid) { have[brr_bp[i].q]++; if (brr_bp[i].q < 5) any++; }
    if (!any) {   /* no rated blueprint for this gun: an unrated one, for the harder bots only */
        brr_why = "no blueprint for this gun"; if (!have[5]) return 0;
        brr_why = "chance (unrated)"; if ((int)(rand() % 100) >= BRR_UCHANCE[lv]) return 0;
        int k = (int)(rand() % have[5]);
        for (int i = 0; i < brr_nbp; i++) if (brr_bp[i].ok && brr_bp[i].root == wid && brr_bp[i].q == 5 && k-- == 0) {
            memset(out, 0, 0x60); memcpy(out, brr_bp[i].desc, 0x5e); if (name) *name = brr_bp[i].name; if (qout) *qout = -1; return 1; }
        return 0;
    }
    brr_why = "chance"; if ((int)(rand() % 100) >= BRR_CHANCE[lv]) return 0;
    int tot = 0, r, q = 0; for (int k = 0; k < 5; k++) tot += BRR_W[lv][k];
    r = (int)(rand() % (tot ? tot : 1)); for (q = 0; q < 4 && r >= BRR_W[lv][q]; q++) r -= BRR_W[lv][q];
    if (!have[q]) {   /* nearest rarity this weapon has: upwards first for the harder bots, downwards for the easier */
        int up = lv >= 2, best = -1;
        for (int d = 1; d < 5 && best < 0; d++) { int a = up ? q + d : q - d, b = up ? q - d : q + d;
            if (a >= 0 && a < 5 && have[a]) best = a; else if (b >= 0 && b < 5 && have[b]) best = b; }
        if (best < 0) return 0; q = best;
    }
    int k = (int)(rand() % have[q]);
    for (int i = 0; i < brr_nbp; i++) if (brr_bp[i].ok && brr_bp[i].root == wid && brr_bp[i].q == q && k-- == 0) {
        memset(out, 0, 0x60); memcpy(out, brr_bp[i].desc, 0x5e); if (name) *name = brr_bp[i].name; if (qout) *qout = q; return 1; }
    return 0;
}

/* operatorskins.csv column 20 */
static uint64_t brr_table(Ctx *c) {
    static uint64_t t; if (t) return t;
    uint64_t out = 0; static const char nm[] = "operatorskins.csv";
    if (!(lab_call(c, 0xf28f20, (uint64_t)(uintptr_t)nm, (uint64_t)(uintptr_t)&out, 0, 0) & 1) || !out) return 0;
    t = out; return t;
}
static void brr_skins_write(Ctx *c, int lv_allies, int lv_axis, const char *why) {
    uint64_t t = brr_table(c); if (!t) { static int n; if (n++ < 3) { fprintf(stderr, "[bots] operatorskins.csv not found\n"); fflush(stderr); } return; }
    int ncol = BR_RD32(t + 8), nrow = BR_RD32(t + 0xc); if (ncol <= 20 || nrow <= 0 || nrow > 1023) return;
    uint64_t col = BR_RD64(t + 0x18) + 20ull * 0x28; uint8_t type = *(volatile uint8_t *)(uintptr_t)col;
    uint64_t idxp = BR_RD64(col + 0x10), vals = BR_RD64(col + 0x20); if (!idxp || !vals) return;
    if (brr_orig_n < 0) {
        for (int i = 0; i < nrow; i++) brr_orig[i] = BR_RDU16(idxp + 2ull * i);
        brr_orig_n = nrow;
    }
    /* the value index for "1" and for "0" in this column (0xf27640: type 3 / 8 = 32-bit, 4 = byte, the others 64-bit;
     * the CSV's column 20 is type 1, a pointer to the cell's text) */
    int i1 = -1, i0 = -1;
    for (int i = 0; i < brr_orig_n && (i1 < 0 || i0 < 0); i++) { uint16_t vi = brr_orig[i]; long v;
        if (type == 3) v = (int32_t)BR_RD32(vals + 4ull * vi); else if (type == 4) v = *(volatile uint8_t *)(uintptr_t)(vals + vi);
        else if (type == 1) { uint64_t sp = BR_RD64(vals + 8ull * vi); if (sp < 0x10000 || IsBadReadPtr((void *)(uintptr_t)sp, 2)) continue;
            const char *t = (const char *)(uintptr_t)sp; if (!t[0]) v = 0; else if ((t[0] == '0' || t[0] == '1') && !t[1]) v = t[0] - '0'; else continue; }
        else break;
        if (v == 1 && i1 < 0) i1 = vi; else if (v == 0 && i0 < 0) i0 = vi; }
    { static int nl; if (nl++ < 2) { fprintf(stderr, "[bots] operatorskins.csv: %d rows, %d columns, column 20 type %u, value index 1 = %d, 0 = %d\n", nrow, ncol, type, i1, i0); fflush(stderr); } }
    if (i1 < 0 || i0 < 0) return;
    int restore = !brr_on() || brr_nrows != nrow;
    int set = 0;
    if (brr_dmz && brr_on() && !brr_dmz_skins_off()) {   /* [moremodes] DMZ: only the Shadow Company skins of the two milsim bot operators */
        uint64_t rc = BR_RD64(t + 0x18) + 1ull * 0x28; uint8_t rt = *(volatile uint8_t *)(uintptr_t)rc; uint64_t ri = BR_RD64(rc + 0x10), rv = BR_RD64(rc + 0x20);
        if (rt != 1 || !ri || !rv) { fprintf(stderr, "[bots] DMZ skins: column 1 type %u, left as it is\n", rt); fflush(stderr); return; }
        char names[400]; int nl = 0; names[0] = 0;
        for (int i = 0; i < nrow; i++) { uint64_t sp = BR_RD64(rv + 8ull * BR_RDU16(ri + 2ull * i)); const char *nm = sp > 0x10000 && !IsBadReadPtr((void *)(uintptr_t)sp, 8) ? (const char *)(uintptr_t)sp : "";
            static const char *only; static int oi; if (!oi) { oi = 1; only = getenv("WZM_DMZ_SKIN"); }   /* test: one skin only */
            /* [dgtorso] only the hooded Shadow Company skin: with milsim_sc_armored_ar_1 the grunts were floating heads and guns up close
             * (body not drawn; Luka 2026-12-20, test raids 2026-12-21: the hooded skin alone has whole bodies) */
            /* [dgskin] Shadow Company skins dropped for now (Luka 2026-12-21: "maybe just switch that out"): even the hooded one is a
             * floating head on the PEAK render preset (whole at MEDIUM; the plain milsim skins are whole on PEAK). The grunts wear the
             * two milsim operators' own military skins instead */
            /* [dgvillain] (Luka 2026-12-21: "can we use more villain style operators?"): plus every KorTac (axis) bot operator skin */
            int sc = only && *only ? !strcmp(nm, only) : ((!strncmp(nm, "milsim_", 7) || (i < brr_nrows && brr_fac[i] == 'x')) && !strstr(nm, "shadow") && !strstr(nm, "_sc_") && strcmp(nm, "milsim_eastern_mgl_b"));   /* the last one: an added row [hiddenops], not for bots */
            *(volatile uint16_t *)(uintptr_t)(idxp + 2ull * i) = (uint16_t)(sc ? i1 : i0); set += sc;
            if (sc && nl < 380) nl += snprintf(names + nl, sizeof names - nl, "%s%s", nl ? ", " : "", nm); }
        fprintf(stderr, "[bots] bot skins (%s): %d skins flagged: %s\n", why, set, names); fflush(stderr);
        return;
    }
    for (int i = 0; i < nrow; i++) {
        uint16_t v = brr_orig[i];
        if (!restore) { int lv = brr_fac[i] == 'a' ? lv_allies : brr_fac[i] == 'x' ? lv_axis : -1;
            if (lv >= 0) v = (uint16_t)(brr_flag[lv][i] == '1' ? i1 : i0); }
        *(volatile uint16_t *)(uintptr_t)(idxp + 2ull * i) = v; set += v == (uint16_t)i1;
    }
    fprintf(stderr, "[bots] bot skins (%s): allies level %d, axis level %d -> %d skins flagged%s\n", why, lv_allies, lv_axis, set, restore ? " (game's own flags)" : ""); fflush(stderr);
}

static void brr_dbg(int id, int lv, unsigned wid, unsigned var, const char *why) {
    static int n; if (n++ < 120) { fprintf(stderr, "[bots] client %d (level %d): gun %u (variant %u) kept: %s\n", id, lv, wid, var, why); fflush(stderr); } }
/* the skins, once per match, as early as possible: teams.gsc builds the bot skin lists at the first bot operator lookup
 * (a bot's connect / first spawn), before the bots think. Called from the per-client frame 0x40789c0 (also runs for
 * clients that have not spawned yet) and from the bot think as a fallback. Multiplayer: the level of each team's bots
 * (team 2 = "allies" in the scripts, team 1 = "axis"); waits up to 3 s for every bot to have a team. */
static int32_t brr_skin_clock = -1, brr_skin_wait = -1;
static volatile long brr_skin_lock;
static void brr_skins_do(Ctx *c, int force);
static void brr_skins(Ctx *c, int force) {   /* the per-client frame runs on several worker threads: one at a time */
    if (brr_nrows <= 0 || !__sync_bool_compare_and_swap(&brr_skin_lock, 0, 1)) return;
    brr_skins_do(c, force);
    __sync_synchronize(); brr_skin_lock = 0;
}
static void brr_skins_do(Ctx *c, int force) {
    int32_t now = (int32_t)br_now();
    if (now < brr_skin_clock) { brr_skins_match = -1; brr_skin_wait = -1; }   /* a new map */
    brr_skin_clock = now;
    if (brr_skins_match >= 0) return;
    int lv[3] = { -1, -1, -1 }, bots = 0, noteam = 0;
    if (br_cfg[0]) { lv[1] = lv[2] = brd_elite() ? 4 : (brd_diff > 3 ? 3 : brd_diff < 0 ? 0 : brd_diff); bots = 1; }
    else if (brr_lv >= 0) { lv[1] = lv[2] = brr_lv; bots = 1; }   /* the menu's level (already written before the match) */
    else for (int j = 1, mc = brd_maxc(); j < mc; j++) { int l = brr_level(j); if (l < 0) continue; bots++;
        uint64_t e = brd_ent(j), ps = e ? BR_RD64(e + 0x168) : 0; int tm = ps ? *(uint8_t *)(uintptr_t)(ps + 0x7bfc) : 0;
        if (tm == 1 || tm == 2) { if (l > lv[tm]) lv[tm] = l; } else noteam++; }
    if (!bots) return;
    if (noteam && !force) { if (brr_skin_wait < 0) brr_skin_wait = now; if (now - brr_skin_wait < 3000) return; }
    if (lv[1] < 0) lv[1] = lv[2] < 0 ? 0 : lv[2]; if (lv[2] < 0) lv[2] = lv[1];
    if (lv[1] != lv[2]) lv[1] = lv[2] = lv[1] > lv[2] ? lv[1] : lv[2];   /* one list for both teams: the higher level */
    brr_skins_match = 1;
    if (lv[1] == brr_lv_written) return;   /* the table already holds this level */
    brr_lv_written = lv[1];
}
/* bot think 0x4070928 (server thread), every bot: new-match reset, skins (fallback), multiplayer gun swap */
static void brr_think(Ctx *c, int id) {
    if (id < 1 || id >= BR_MAXC || id >= brd_maxc()) return;
    int32_t now = (int32_t)br_now();
    if (now < brr_last_clock) memset(brr_life, 0, sizeof brr_life);   /* a new map */
    brr_last_clock = now;
    brr_skins(c, 1);
    if (br_cfg[0] || !brr_on() || !brr_bp_done) return;   /* the Battle Royale guns: br_arm / br_upgrade */
    uint64_t ent = brd_ent(id), ps = ent ? BR_RD64(ent + 0x168) : 0; if (!ps) return;
    int alive = BR_RD32(ent + 0x1d0) > 0 && BR_RD32(ps + 0x10) == 0;
    /* a new life: seen dead, or no think for 1.5 s (the bot think does not run while a bot is dead / waiting to spawn) */
    int gap = brr_life[id].last && now - brr_life[id].last > 1500; brr_life[id].last = now;
    if (!alive) { brr_life[id].alive = 0; return; }
    if (!brr_life[id].alive || gap) { brr_life[id].alive = 1; brr_life[id].done = 0; brr_life[id].t = now; }
    if (brr_life[id].done || now - brr_life[id].t < 600) return;
    brr_life[id].done = 1;
    int lv = brr_level(id); if (lv < 0) return;
    uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0), entries = map ? BR_RD64(map + 8) : 0; if (!entries) return;
    uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8)));
    /* the primary: the first firearm that is not a pistol (class 6), plain (no blueprint variant yet) */
    uint64_t old = 0;
    for (int i = 0; i < 15 && !old; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue;
        uint64_t o = br_inv(entries, h); int k = br_weapon_class(c, o); if (k < 1 || k > 5) continue;
        if (*(volatile uint8_t *)(uintptr_t)(o + 0x41)) { brr_dbg(id, lv, BR_RDU16(o), *(volatile uint8_t *)(uintptr_t)(o + 0x41), "already a blueprint"); return; }
        old = o; }
    if (!old) { brr_dbg(id, lv, 0, 0, "no primary"); return; }
    static uint8_t ow[0x60], nw[0x60]; const char *nm = NULL; int q = -1;
    memset(ow, 0, sizeof ow); memcpy(ow, (void *)(uintptr_t)old, 0x5e);
    if (!brr_pick(c, *(uint16_t *)ow, lv, nw, &nm, &q)) { brr_dbg(id, lv, *(uint16_t *)ow, ow[0x41], brr_why); return; }
    lab_call(c, 0x40aafe4, ps, (uint64_t)(uintptr_t)ow, 0, 0);   /* take the plain gun */
    uint64_t wp = (uint64_t)(uintptr_t)nw; int ok = 1;
    if (!(lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) || (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) < 0) {
        ok = 0; wp = (uint64_t)(uintptr_t)ow;   /* give the plain one back */
        if (!(lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) || (int32_t)lab_call(c, 0x45a3d08, map, ps, wp, 0) < 0) wp = 0;
    }
    if (wp) { lab_call(c, 0x40ab14c, ps, wp, 0, 0); uint64_t handler = lab_call(c, 0x3ee98fc, 0, 0, 0, 0); lab_call(c, 0x45a4bfc, map, ps, wp, handler); }
    static int nl; if (nl++ < 80) { fprintf(stderr, "[bots] client %d (level %d, team %d): %s %s (rarity %d)\n", id, lv, *(uint8_t *)(uintptr_t)(ps + 0x7bfc),
        ok ? "blueprint" : (wp ? "blueprint rejected, plain gun back:" : "blueprint rejected, NO GUN:"), nm ? nm : "?", q); fflush(stderr); }
}

/* [moremodes] operators.csv column 8 (the bot operator flag): in a DMZ match only milsim_eastern_1 and milsim_western_1,
 * the two operators with Shadow Company skins (probe 2026-12-18: 21 bot operators, these two have the only Shadow Company
 * skins that come with the "mgl" project); the game's own flags back afterwards */
static uint16_t brr_ops_orig[256]; static int brr_ops_n = -1;
static void brr_ops_write(Ctx *c) {
    static uint64_t t; if (!t) { uint64_t out = 0; static const char nm[] = "operators.csv";
        if (!(lab_call(c, 0xf28f20, (uint64_t)(uintptr_t)nm, (uint64_t)(uintptr_t)&out, 0, 0) & 1) || !out) { fprintf(stderr, "[bots] operators.csv not found\n"); fflush(stderr); return; }
        t = out; }
    int ncol = BR_RD32(t + 8), nrow = BR_RD32(t + 0xc); if (ncol <= 8 || nrow <= 0 || nrow > 256) return;
    uint64_t col = BR_RD64(t + 0x18) + 8ull * 0x28, rc = BR_RD64(t + 0x18) + 1ull * 0x28;
    uint8_t type = *(volatile uint8_t *)(uintptr_t)col, rt = *(volatile uint8_t *)(uintptr_t)rc;
    uint64_t idxp = BR_RD64(col + 0x10), vals = BR_RD64(col + 0x20), ri = BR_RD64(rc + 0x10), rv = BR_RD64(rc + 0x20);
    if (!idxp || !vals || !ri || !rv || rt != 1) { fprintf(stderr, "[bots] operators.csv: column 8 type %u, column 1 type %u, left as it is\n", type, rt); fflush(stderr); return; }
    if (brr_ops_n < 0) { for (int i = 0; i < nrow; i++) brr_ops_orig[i] = BR_RDU16(idxp + 2ull * i); brr_ops_n = nrow; }
    if (brr_ops_n != nrow) return;
    int i1 = -1, i0 = -1;
    for (int i = 0; i < nrow && (i1 < 0 || i0 < 0); i++) { uint16_t vi = brr_ops_orig[i]; long v;
        if (type == 3) v = (int32_t)BR_RD32(vals + 4ull * vi); else if (type == 4) v = *(volatile uint8_t *)(uintptr_t)(vals + vi);
        else if (type == 1) { uint64_t sp = BR_RD64(vals + 8ull * vi); if (sp < 0x10000 || IsBadReadPtr((void *)(uintptr_t)sp, 2)) continue;
            const char *q = (const char *)(uintptr_t)sp; if (!q[0]) v = 0; else if ((q[0] == '0' || q[0] == '1') && !q[1]) v = q[0] - '0'; else continue; }
        else break;
        if (v == 1 && i1 < 0) i1 = vi; else if (v == 0 && i0 < 0) i0 = vi; }
    if (i1 < 0 || i0 < 0) { fprintf(stderr, "[bots] operators.csv: no 1 / 0 value in column 8 (type %u)\n", type); fflush(stderr); return; }
    int set = 0;
    for (int i = 0; i < nrow; i++) { uint16_t v = brr_ops_orig[i];
        if (brr_dmz && !brr_dmz_skins_off() && getenv("WZM_DMZ_OP")) { uint64_t sp = BR_RD64(rv + 8ull * BR_RDU16(ri + 2ull * i)); const char *nm = sp > 0x10000 && !IsBadReadPtr((void *)(uintptr_t)sp, 8) ? (const char *)(uintptr_t)sp : "";
            { static const char *only; static int oi; if (!oi) { oi = 1; only = getenv("WZM_DMZ_OP"); }   /* test: one operator only */
              int ok = only && *only ? !strcmp(nm, only) : (!strcmp(nm, "milsim_eastern_1") || !strcmp(nm, "milsim_western_1"));
              v = (uint16_t)(v == (uint16_t)i1 && ok ? i1 : i0); } }
        *(volatile uint16_t *)(uintptr_t)(idxp + 2ull * i) = v; set += v == (uint16_t)i1; }
    fprintf(stderr, "[bots] bot operators: %d flagged%s\n", set, brr_dmz && getenv("WZM_DMZ_OP") ? " (DMZ: test operator)" : " (the game's own flags)"); fflush(stderr);
}
