/* [dmzop] DMZ operator slots (Luka 2026-12-21: "you start with 3 slots, you select an operator that stays in that slot with
 * their loadout saved, when they die you have to buy them back like mw4, each time the price gets higher. it caps at 50.000
 * you can upgrade that to get that lowered by a percentage, you can dismiss an operator anytime ... anything held by that
 * operator will be discarded aswell. during a raid you earn experience, after the raid you can choose between perks").
 *
 * Kept in wzm_dmz_stash.txt with the stash (read by dmz_load, written by dmz_save, so every change is saved with the items):
 *   A <slot>                                              the active slot: its loadout is the loadout of the stash (l = 1)
 *   O <slot> <state> <xp> <buy-backs> <picks> <skin|-> <perk|perk|..|-> <name>
 *        state 0 empty, 1 ready, 2 in a raid, 3 killed in action; picks = level-ups whose perk is not chosen yet
 *   o<slot> <item line>                                   the loadout a slot keeps while another slot is active (G/N/V/B/S/W)
 * A file without O lines (older stash) gets slot 1 ready with the loadout it has, slots 2 and 3 empty.
 *
 * Raid: dmz_stash's grant puts the active operator "in a raid" (2). Extracting (dmz_home_save) brings it back as ready with
 * the raid's XP; a raid that ends any other way (dmz_stash_cfg, 5 s out of a raid) leaves it killed in action (3) with the
 * XP of what it did. Buying back: $5,000 doubling with every buy-back of that operator, at most $50,000, minus the
 * operator recovery upgrade (dmz_base.up[3]: 15 / 30 / 45 %). XP: grunt 150, player 500, crate 25, valuable 50, extract 1,000;
 * level L needs 1,000 x L more XP for L + 1 (max 10); perk places open at levels 1, 3, 4 and 5, each with a pick.
 * The perks are names the Lua offers: game perks ("specialty_...", put into the raid by the Lua) and DMZ perks done here:
 * dmz_scavenger (+15 % cash brought home), dmz_fastlearner (+25 % XP), dmz_plated (the vest starts with one more plate).
 * "dmzo:<nonce>;<op>" (wzmGraphics.lua): a<s> make active (the loadouts swap), r<s>*<skin>*<name> recruit into an empty slot,
 * s<s>*<skin>*<name> the operator of a slot that has none (older stash), d<s> dismiss (everything it holds is thrown away), b<s> buy back, p<s>*<perk>*<place or -1> take a perk, c a crate was opened. */
#define DOP_N 3
#define DOP_KEEP 24
#define DOP_MAXLV 10
typedef struct { int st, xp, bb, pick, np, nk; char name[24], skin[64], perk[4][40]; DmzItem keep[DOP_KEEP]; } DmzOp;
static struct { int act, have; DmzOp op[DOP_N]; } dop;
static struct { volatile int gen, grunts, players, crates; int16_t att[BR_MAXC]; int att_t[BR_MAXC]; uint8_t alive[BR_MAXC]; } dop_r = { .gen = -1 };
static struct { int k, ok, s, g, p, c, v, x, l0, l1; } dop_last;   /* the last raid, for the result page */

static int dop_level(int xp) { int L = 1; while (L < DOP_MAXLV && xp >= 500 * (L + 1) * L) L++; return L; }   /* level L from 500 L (L-1) XP on */
static int dop_places(int L) { return (L >= 1) + (L >= 3) + (L >= 4) + (L >= 5); }
static int dop_picks(const DmzOp *o) { int k = o->st ? dop_places(dop_level(o->xp)) - o->np : 0; return k > 0 ? k : 0; }   /* open places without a perk */
static int dop_has(const DmzOp *o, const char *perk) { for (int i = 0; i < o->np; i++) if (!strcmp(o->perk[i], perk)) return 1; return 0; }
static long dop_price(const DmzOp *o) {
    static const int off[4] = { 0, 15, 30, 45 }; long p = 5000; for (int i = 0; i < o->bb && p < 50000; i++) p *= 2; if (p > 50000) p = 50000;
    p = p * (100 - off[dmz_base.up[3] & 3]) / 100; return (p + 50) / 100 * 100;
}
static void dop_word(char *d, const char *v, size_t n, size_t cap) { size_t j = 0; for (size_t i = 0; i < n && v[i] && j < cap - 1; i++) { unsigned char ch = (unsigned char)v[i]; if (isalnum(ch) || ch == '_') d[j++] = (char)ch; } d[j] = 0; }

/* dmz_load: NULL = a new read starts; else 1 when the line was an operator line */
static int dop_line(const char *line) {
    if (!line) { memset(&dop, 0, sizeof dop); return 0; }
    if (line[0] == 'A' && line[1] == ' ') { int a = atoi(line + 2); dop.act = a >= 0 && a < DOP_N ? a : 0; return 1; }
    if (line[0] == 'O' && line[1] == ' ') {
        int s = -1, st = 0, xp = 0, bb = 0, pk = 0, off = 0; char sk[64] = "", pr[200] = "";
        if (sscanf(line, "O %d %d %d %d %d %63s %199s %n", &s, &st, &xp, &bb, &pk, sk, pr, &off) < 7 || s < 0 || s >= DOP_N) return 1;
        DmzOp *o = &dop.op[s]; int nk = o->nk;
        o->st = st >= 0 && st <= 3 ? st : 0; o->xp = xp < 0 ? 0 : xp; o->bb = bb < 0 || bb > 99 ? 0 : bb; o->pick = pk < 0 || pk > 20 ? 0 : pk; o->nk = nk;
        if (strcmp(sk, "-")) dop_word(o->skin, sk, strlen(sk), sizeof o->skin); else o->skin[0] = 0;
        o->np = 0; if (strcmp(pr, "-")) for (char *q = pr; *q && o->np < 4; ) { char *e = strchr(q, '|'); size_t m = e ? (size_t)(e - q) : strlen(q);
            dop_word(o->perk[o->np], q, m, sizeof o->perk[0]); if (o->perk[o->np][0]) o->np++; if (!e) break; q = e + 1; }
        o->pick = dop_picks(o);   /* files from before 2026-12-22 can hold picks no perk is left for */
        if (off) dmz_clean(o->name, line + off, sizeof o->name);
        dop.have = 1; return 1; }
    if (line[0] == 'o' && line[1] >= '0' && line[1] < '0' + DOP_N && line[2] == ' ') {
        DmzOp *o = &dop.op[line[1] - '0'];
        if (o->nk < DOP_KEEP) { DmzItem *prev = o->nk ? &o->keep[o->nk - 1] : NULL; if (dmz_item_line(line + 3, &o->keep[o->nk], prev, NULL)) { o->keep[o->nk].l = 1; o->nk++; } }
        return 1; }
    return 0;
}
static void dop_loaded(void) {
    for (int s = 0; s < DOP_N; s++) dmz_set_fit(dop.op[s].keep, dop.op[s].nk);   /* [bo6onoff] */
    if (!dop.have) { dop.act = 0; dop.op[0].st = 1; dop.op[0].pick = 1; }   /* an older stash: its loadout belongs to slot 1 */
    dop.have = 1;
}
static void dop_put(FILE *f) {
    fprintf(f, "A %d\n", dop.act);
    for (int s = 0; s < DOP_N; s++) { const DmzOp *o = &dop.op[s]; char pr[200] = ""; size_t m = 0;
        for (int i = 0; i < o->np; i++) m += (size_t)snprintf(pr + m, sizeof pr - m, "%s%s", i ? "|" : "", o->perk[i]);
        fprintf(f, "O %d %d %d %d %d %s %s %s\n", s, o->st, o->xp, o->bb, o->pick, o->skin[0] ? o->skin : "-", m ? pr : "-", o->name[0] ? o->name : "OPERATOR");
        char pre[8]; snprintf(pre, sizeof pre, "o%d ", s); for (int i = 0; i < o->nk; i++) dmz_item_put(f, pre, &o->keep[i]); }
}

/* raid XP: who hit whom (damage 0x40a4a90: victim x0, attacker ent x2) and who died, per client on the server thread */
static void dop_new_raid(void) {
    if (dop_r.gen == rt_dmz_exfil_gen) return;
    memset((void *)dop_r.att, 0xff, sizeof dop_r.att); memset(dop_r.alive, 0, sizeof dop_r.alive);
    dop_r.grunts = dop_r.players = dop_r.crates = 0; dop_r.gen = rt_dmz_exfil_gen;
}
static void dop_hit(Ctx *c) {
    if (!c->x[0] || !c->x[2]) return; dop_new_raid();
    int v = *(int16_t *)(uintptr_t)c->x[0], a = *(int16_t *)(uintptr_t)c->x[2];
    if (v < 0 || v >= BR_MAXC || a < 0 || a >= BR_MAXC || a == v) return;
    dop_r.att[v] = (int16_t)a; dop_r.att_t[v] = br_now();
}
static void dop_client(uint64_t ent, int id) {
    if (id < 0 || id >= BR_MAXC) return; dop_new_raid();
    int alive = (int)BR_RD32(ent + 0x1d0) > 0;
    if (dop_r.alive[id] && !alive && dop_r.att[id] >= 0 && br_now() - dop_r.att_t[id] < 5000) {
        int a = dop_r.att[id], grunt = rt_dmz_grunt_role(id) != 0;
        if (a) { if (a < DMZ_GST) dmz_gst_kill(a, grunt); }   /* [guestxp] a guest's kill: it asks for the number (a bot has no entry) */
        else if (grunt) __atomic_fetch_add(&dop_r.grunts, 1, __ATOMIC_RELAXED); else __atomic_fetch_add(&dop_r.players, 1, __ATOMIC_RELAXED);
        dop_r.att[id] = -1; }
    dop_r.alive[id] = (uint8_t)alive;
}
static void dop_guest_kills(int grunts, int players) {   /* [guestxp] the host's count for this device's player (never down: an answer can be old) */
    dop_new_raid(); int ch = 0;
    if (grunts > dop_r.grunts) { dop_r.grunts = grunts; ch = 1; } if (players > dop_r.players) { dop_r.players = players; ch = 1; }
    if (ch) { fprintf(stderr, "[guestxp] the host counts %d grunts, %d players\n", grunts, players); fflush(stderr); }
}
static int dop_in(void) { for (int s = 0; s < DOP_N; s++) if (dop.op[s].st == 2) return s; return -1; }
static void dop_raid_start(void) {   /* dmz_stash: the loadout goes into the raid, saved right after */
    DmzOp *o = &dop.op[dop.act]; if (o->st != 1) { fprintf(stderr, "[dmzop] raid without an operator (slot %d is %s)\n", dop.act + 1, o->st == 3 ? "killed in action" : "empty"); fflush(stderr); return; }
    o->st = 2; fprintf(stderr, "[dmzop] slot %d (%s, level %d) goes into the raid\n", dop.act + 1, o->name, dop_level(o->xp)); fflush(stderr);
}
/* the raid's XP into the operator of slot s; ok = extracted */
static void dop_xp(int s, int ok, int nv) {
    DmzOp *o = &dop.op[s]; int g = dop_r.gen == rt_dmz_exfil_gen, x;
    int gr = g ? dop_r.grunts : 0, pl = g ? dop_r.players : 0, cr = g ? dop_r.crates : 0;
    x = gr * 150 + pl * 500 + cr * 25 + nv * 50 + (ok ? 1000 : 0); if (dop_has(o, "dmz_fastlearner")) x = x * 125 / 100;
    int l0 = dop_level(o->xp); o->xp += x; if (o->xp > 99999999) o->xp = 99999999; int l1 = dop_level(o->xp); o->pick = dop_picks(o);   /* a level that opens a perk place (3, 4, 5) gives a pick; there are four DMZ perks, so past 5 there is nothing left to offer */
    dop_last.k++; dop_last.ok = ok; dop_last.s = s; dop_last.g = gr; dop_last.p = pl; dop_last.c = cr; dop_last.v = nv; dop_last.x = x; dop_last.l0 = l0; dop_last.l1 = l1;
    fprintf(stderr, "[dmzop] slot %d %s: %d grunts, %d players, %d crates, %d valuables -> %d XP, level %d -> %d\n", s + 1, ok ? "extracted" : "killed in action", gr, pl, cr, nv, x, l0, l1); fflush(stderr);
}
static long dop_home(long cash, int nv) {   /* dmz_home_save, between its load and its save */
    int s = dop_in(); if (s < 0) return cash;
    DmzOp *o = &dop.op[s]; dop_xp(s, 1, nv); o->st = 1;
    if (dop_has(o, "dmz_scavenger")) { long b = cash * 15 / 100; cash += b; fprintf(stderr, "[dmzop] scavenger pay: +$%ld\n", b); fflush(stderr); }
    return cash;
}
static int dop_lost(void) {   /* dmz_stash_cfg, out of a raid for 5 s: an operator still "in a raid" did not come home */
    int s = dop_in(); if (s < 0) return 0;
    dop_xp(s, 0, 0); dop.op[s].st = 3; return 1;
}
static void dop_back(void) { int s = dop_in(); if (s >= 0) dop.op[s].st = 1; }   /* a guest's raid broke off: as if it never went in */
static int dop_vest(int v) { const DmzOp *o = &dop.op[dop.act]; return o->st >= 1 && o->st <= 2 && v > 0 && v < 3 && dop_has(o, "dmz_plated") ? v + 1 : v; }

/* "dmzo:<nonce>;<op>" from the menus */
static void dop_cmd(const char *v) {
    static char last[24]; char b[300], why[60] = ""; snprintf(b, sizeof b, "%s", v);
    char *op = strchr(b, ';'); if (!op) return; *op++ = 0;
    if (*op == 'c') { if (dmz_in_raid()) { dop_new_raid(); __atomic_fetch_add(&dop_r.crates, 1, __ATOMIC_RELAXED); } return; }   /* in a raid: no file work */
    if (*op == 'x') { dmz_cr.k = 0; return; }   /* [raidcrash] the player was told */
    if (!strncmp(b, last, sizeof last - 1)) return; snprintf(last, sizeof last, "%s", b);
    if (dmz_in_raid()) return;
    DMZ_LOCK(1); static DmzItem it[DMZ_ITEMS]; int n = dmz_load(it), s = atoi(op + 1);
    if (s < 0 || s >= DOP_N) { fprintf(stderr, "[dmzop] refused (no such slot): %s\n", v); fflush(stderr); return; }
    DmzOp *o = &dop.op[s];
    if (*op == 'a') {
        if (s != dop.act) { DmzOp *c = &dop.op[dop.act]; int k = 0, m = 0;
            for (int i = 0; i < n; i++) if (it[i].l == 1) k++;
            if (k + c->nk > DOP_KEEP) snprintf(why, sizeof why, "the loadout is too big to keep");
            else if (n - k + o->nk > DMZ_ITEMS) snprintf(why, sizeof why, "the stash is full");
            else { for (int i = 0; i < n; i++) { if (it[i].l == 1) c->keep[c->nk++] = it[i]; else it[m++] = it[i]; }
                for (int i = 0; i < o->nk; i++) { it[m] = o->keep[i]; it[m++].l = 1; }
                o->nk = 0; n = m; dop.act = s; } } }
    else if (*op == 'r') { char *w = strchr(op, '*'), *nm = w ? strchr(w + 1, '*') : NULL;
        if (o->st != 0) snprintf(why, sizeof why, "the slot is not empty");
        else if (!nm) snprintf(why, sizeof why, "no operator");
        else { memset(o, 0, sizeof *o); o->st = 1; o->pick = 1; dop_word(o->skin, w + 1, (size_t)(nm - w - 1), sizeof o->skin); dmz_clean(o->name, nm + 1, sizeof o->name); } }
    else if (*op == 's') { char *w = strchr(op, '*'), *nm = w ? strchr(w + 1, '*') : NULL;   /* a slot from an older stash has no operator yet: the one played now */
        if (o->st != 1 || o->skin[0] || !nm) snprintf(why, sizeof why, "it has one");
        else { dop_word(o->skin, w + 1, (size_t)(nm - w - 1), sizeof o->skin); if (!o->name[0] || !strcmp(o->name, "OPERATOR")) dmz_clean(o->name, nm + 1, sizeof o->name); } }
    else if (*op == 'd') {
        if (o->st == 2) snprintf(why, sizeof why, "in a raid");
        else { int m = 0; if (s == dop.act) { for (int i = 0; i < n; i++) if (it[i].l != 1) it[m++] = it[i]; fprintf(stderr, "[dmzop] slot %d dismissed, %d loadout items thrown away\n", s + 1, n - m); n = m; }
            else fprintf(stderr, "[dmzop] slot %d dismissed, %d kept items thrown away\n", s + 1, o->nk);
            memset(o, 0, sizeof *o); } }
    else if (*op == 'b') { long p = dop_price(o);
        if (o->st != 3) snprintf(why, sizeof why, "not killed in action");
        else if (dmz_base.cash < p) snprintf(why, sizeof why, "not enough cash");
        else { dmz_base.cash -= p; o->bb++; o->st = 1; fprintf(stderr, "[dmzop] slot %d bought back for $%ld (buy-back %d)\n", s + 1, p, o->bb); } }
    else if (*op == 'p') { char pk[40] = ""; int at = -1; char *w = strchr(op, '*'); if (w) { char *e = strchr(w + 1, '*'); dop_word(pk, w + 1, e ? (size_t)(e - w - 1) : strlen(w + 1), sizeof pk); if (e) at = atoi(e + 1); }
        if (o->st != 1 || o->pick < 1) snprintf(why, sizeof why, "no perk to choose");
        else if (!pk[0] || dop_has(o, pk)) snprintf(why, sizeof why, "bad perk");
        else if (o->np < dop_places(dop_level(o->xp)) && o->np < 4) { snprintf(o->perk[o->np++], sizeof o->perk[0], "%s", pk); o->pick--; }
        else if (at >= 0 && at < o->np) { snprintf(o->perk[at], sizeof o->perk[0], "%s", pk); o->pick--; }
        else snprintf(why, sizeof why, "no free perk place"); }
    else snprintf(why, sizeof why, "unknown");
    if (why[0]) { fprintf(stderr, "[dmzop] refused (%s): %s\n", why, v); fflush(stderr); dmz_load(it); dmz_file_gen++; return; }
    dmz_save(it, n); dmz_file_gen++;
    fprintf(stderr, "[dmzop] %s done; active slot %d\n", op, dop.act + 1); fflush(stderr);
}

/* dmz_ops={a=<active>,s={{st=,xp=,lv=,lo=,hi=,bb=,price=,pick=,places=,sk='',n='',pk={..},kp={..}},..},last={..}} after dmz_stash */
static void dop_cfg(char *cfg, size_t cap) {
    size_t l = strlen(cfg); if (!l || cfg[l - 1] != '}' || !strstr(cfg, "dmz_stash=")) return;
    static char b[6000]; size_t m = (size_t)snprintf(b, sizeof b, ",dmz_ops={a=%d,vp=%d,cr={k=%d,ok=%d,n=%d},s={", dop.act, dmz_vest_plus, dmz_cr.k, dmz_cr.ok, dmz_cr.n);
    for (int s = 0; s < DOP_N && m < sizeof b - 700; s++) { const DmzOp *o = &dop.op[s]; int L = dop_level(o->xp);
        m += (size_t)snprintf(b + m, sizeof b - m, "{st=%d,xp=%d,lv=%d,lo=%d,hi=%d,bb=%d,price=%ld,pick=%d,places=%d,sk='%s',n='%s',pk={", o->st, o->xp, L,
                              500 * L * (L - 1), L < DOP_MAXLV ? 500 * (L + 1) * L : 0, o->bb, dop_price(o), o->pick, dop_places(L), o->skin, o->name);
        for (int i = 0; i < o->np; i++) m += (size_t)snprintf(b + m, sizeof b - m, "'%s',", o->perk[i]);
        m += (size_t)snprintf(b + m, sizeof b - m, "},kp={");
        for (int i = 0; i < o->nk && m < sizeof b - 200; i++) { const DmzItem *x = &o->keep[i];
            m += (size_t)snprintf(b + m, sizeof b - m, "{t='%c',n='%s',q=%d,s=%d},", x->t, x->t == 'B' && dmz_valuable(x) ? x->ref + 16 : x->name, x->t == 'V' ? x->plates : x->k, x->ins); }
        m += (size_t)snprintf(b + m, sizeof b - m, "}},"); }
    m += (size_t)snprintf(b + m, sizeof b - m, "},last={k=%d,ok=%d,s=%d,g=%d,p=%d,c=%d,v=%d,x=%d,l0=%d,l1=%d}}", dop_last.k, dop_last.ok, dop_last.s, dop_last.g,
                          dop_last.p, dop_last.c, dop_last.v, dop_last.x, dop_last.l0, dop_last.l1);
    if (l + m + 2 > cap) return;
    snprintf(cfg + l - 1, cap - (l - 1), "%s}", b);
}
