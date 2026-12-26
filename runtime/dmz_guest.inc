/* [dmzguest] DMZ with friends (2026-12-19). Part of lab_offline.c; the same on Android: wzm_android.js [dmzguest].
 *
 * Who does what. The host's server decides what a player has in the raid, the stash file is on each player's own device:
 * 1. READY screen: the guest's device puts its loadout (vest, backpack, what is in it, two guns) into its search request, next to the
 *    ready note: \wzl\<sum>:<part>:<parts>:<text>, one part per request (every 2 s). Text: "1~<plates>~<places>~<item>*<n>,..~<gun>~<gun>".
 *    The host counts a guest as ready only when the whole text has arrived.
 * 2. The host's scripts read a vest, a backpack, its items and a squad per client number (main.c script_dvar_dmz_guests): they come from
 *    that text. Client number -> guest: the place in the lobby (= client number; checked with the name) has the id the guest sends.
 *    [loack] (2026-12-23) Its answer to that guest says so: \wzk\<sum>. Only then is the guest ready, and only with it (or with one of its
 *    guns seen in the raid) does the loadout leave the guest's stash file: a raid the host has no loadout for costs nothing.
 * 3. 5 s after landing the host takes the guest's spawn guns and gives the two from the text (dmz_guest_guns).
 * 4. The guest's device follows its own player in the client's copy of the player state (dmz_guest_tick): exfil line, dead drops, what goes
 *    out of the stash file (only guns that really arrived) and what comes home at the exfil (dmz_stash, as on the host).
 * 5. Who stands in an exfil zone is measured on the host for every human (dmz_zone_run).
 * 6. [guestxp] Raid XP: only the host sees who killed whom. It counts per guest (dop_client). The guest asks every 3 s in the raid with
 *    the lobby's search request, \wzq\<id>, and the host's answer to it carries \wzx\<id>:<grunts>:<players>. A host with an older build
 *    (or a phone) does not answer that key: no XP for kills then, as before. */
enum { DMZ_GST = 18, DMZ_LO_PART = 340, DMZ_LO_MAX = 8 };
typedef struct { char id[40]; unsigned sum; int n; unsigned got; int acked; char part[DMZ_LO_MAX][DMZ_LO_PART + 1]; int ok, squad, seen;   /* seen: in the host's squad list */
    int vest, pack, cur; char bag[2][600], gun[2][DMZ_WPN]; int kgen, kg, kp; } DmzGst;   /* [guestxp] kgen: the raid the kills are from */
static DmzGst dmz_gst[DMZ_GST]; static volatile int dmz_gst_lk;
static void dmz_gst_lock(void) { while (__atomic_exchange_n(&dmz_gst_lk, 1, __ATOMIC_ACQUIRE)) { } }
static void dmz_gst_unlock(void) { __sync_lock_release(&dmz_gst_lk); }
static unsigned dmz_sum(const char *t) { unsigned h = 2166136261u; for (; *t; t++) h = (h ^ (uint8_t)*t) * 16777619u; return h; }
static void dmz_id_clean(char *d, size_t cap, const char *v, size_t n) { size_t j = 0; for (size_t i = 0; i < n && v[i] && j < cap - 1; i++) if (isalnum((unsigned char)v[i])) d[j++] = v[i]; d[j] = 0; }
/* the entry of an id; with add the oldest place that is not in the squad list is used for a new one (locked by the caller) */
static DmzGst *dmz_gst_of(const char *id, int add) {
    static int next; if (!id[0]) return NULL;
    for (int i = 0; i < DMZ_GST; i++) if (!strcmp(dmz_gst[i].id, id)) return &dmz_gst[i];
    if (!add) return NULL;
    for (int k = 0; k < DMZ_GST; k++) { DmzGst *g = &dmz_gst[next]; next = (next + 1) % DMZ_GST; if (g->seen) continue;
        memset(g, 0, sizeof *g); snprintf(g->id, sizeof g->id, "%s", id); g->pack = 6; g->squad = -1; return g; }
    return NULL;
}

/* ---- 1. the loadout as a text, guest side ---- */
static char dmz_lo[DMZ_LO_PART * DMZ_LO_MAX + 1]; static volatile unsigned dmz_lo_sum;
static void dmz_lo_build(const DmzItem *it, int n) {   /* from dmz_stash_cfg, when the file was read */
    static char t[sizeof dmz_lo]; int vest = 0, pk = dmz_pack(it, n), g = 0, b = 0; size_t l = 0;
    for (int i = 0; i < n; i++) if (it[i].t == 'V' && it[i].l == 1) vest = it[i].plates; vest = dop_vest(vest);   /* [dmzop] PLATED counts for a guest too */
    l = (size_t)snprintf(t, sizeof t, "1~%d~%d~", vest, pk);
    uint8_t take[DMZ_ITEMS]; dmz_carry(it, n, take);   /* [bagstack] */
    for (int i = 0; i < n && b < pk; i++) if (take[i]) l += (size_t)snprintf(t + l, sizeof t - l, "%s%s*%d", b++ ? "," : "", it[i].ref, take[i]);
    for (int i = 0; i < n && g < DMZ_LOAD_GUNS; i++) if (it[i].t == 'G' && it[i].l == 1) { g++; l += (size_t)snprintf(t + l, sizeof t - l, "~%s", it[i].wpn[0] ? it[i].wpn : "-"); }
    for (; g < 2; g++) l += (size_t)snprintf(t + l, sizeof t - l, "~-");
    if (l >= sizeof t || !strcmp(t, dmz_lo)) return;
    dmz_gst_lock(); memcpy(dmz_lo, t, l + 1); dmz_lo_sum = dmz_sum(t); dmz_gst_unlock();
}
/* lab_lobby_set_hook: s = the search request with the ready note in it */
static void dmz_lo_send(char *s) {
    static int k, nl; size_t l = strlen(s);
    dmz_gst_lock(); int tot = (int)strlen(dmz_lo), n = (tot + DMZ_LO_PART - 1) / DMZ_LO_PART;
    if (n && l + DMZ_LO_PART + 40 + 80 < 1000) { k %= n; snprintf(s + l, 1024 - l, "\\wzl\\%08x:%d:%d:%.*s", dmz_lo_sum, k, n, DMZ_LO_PART, dmz_lo + k * DMZ_LO_PART); k++; }
    else if (n) n = -1;
    dmz_gst_unlock();
    if (nl++ < 6) { fprintf(stderr, "[dmzguest] loadout for the host: %d characters, %d part(s), request of %zu\n", tot, n, l); fflush(stderr); }
}

/* ---- the host gets it ---- */
static void dmz_lo_parse(DmzGst *g) {   /* every part is here (locked by the caller) */
    static char t[sizeof dmz_lo]; t[0] = 0; size_t l = 0; for (int i = 0; i < g->n; i++) l += (size_t)snprintf(t + l, sizeof t - l, "%s", g->part[i]);
    if (dmz_sum(t) != g->sum || strncmp(t, "1~", 2)) { g->got = 0; return; }
    char *f[6]; int n = 0; for (char *p = t; p && n < 6; n++) { f[n] = p; p = strchr(p, '~'); if (p) *p++ = 0; }
    if (n < 6) { g->got = 0; return; }
    g->vest = atoi(f[1]); if (g->vest < 0 || g->vest > 3) g->vest = 0; g->pack = atoi(f[2]); g->pack = g->pack >= 11 ? 12 : g->pack == 9 || g->pack == 7 ? 9 : 6;   /* [dmzop] sizes 6 / 9 / 12 (11 in one build); 7 = medium of an older build */
    int c = !g->cur, items = 0; size_t o = 0; g->bag[c][0] = 0;
    for (char *p = f[3]; p && *p && items < g->pack; items++) { char *e = strchr(p, ','); if (e) *e++ = 0; char *q = strchr(p, '*'); int k = q ? atoi(q + 1) : 1; if (q) *q = 0;
        char ref[48]; dmz_word(ref, p, strlen(p), sizeof ref); if (strncmp(ref, "brloot_", 7)) k = 0;
        if (k > 10) k = 10;   /* a guest with an older build: its stack was refused as a whole */
        for (; k > 0 && o + strlen(ref) + 2 < sizeof g->bag[0]; k--) o += (size_t)snprintf(g->bag[c] + o, sizeof g->bag[0] - o, "%s%s", o ? "," : "", ref);
        p = e; }
    g->cur = c; for (int i = 0; i < 2; i++) dmz_wpn_word(g->gun[i], f[4 + i], strlen(f[4 + i]), DMZ_WPN);
    g->ok = 1;
    fprintf(stderr, "[dmzguest] loadout of %s: %d plates, %d places, bag %s, guns %.60s | %.60s\n", g->id, g->vest, g->pack, g->bag[c][0] ? g->bag[c] : "empty", g->gun[0], g->gun[1]); fflush(stderr);
}
static void dmz_lo_got(const char *idv, size_t idl, const char *v, size_t vl) {   /* idv: the ready note up to its ':' */
    char id[40]; dmz_id_clean(id, sizeof id, idv, idl); unsigned sum = 0; int k = -1, n = 0, off = 0; char b[DMZ_LO_PART + 64]; if (vl >= sizeof b) return; memcpy(b, v, vl); b[vl] = 0;
    if (sscanf(b, "%8x:%d:%d:%n", &sum, &k, &n, &off) < 3 || !off || n < 1 || n > DMZ_LO_MAX || k < 0 || k >= n) return;
    dmz_gst_lock(); DmzGst *g = dmz_gst_of(id, 1);
    if (g) { if (g->sum != sum || g->n != n) { g->sum = sum; g->n = n; g->got = 0; g->ok = 0; g->acked = 0; }
        if (!g->ok) { snprintf(g->part[k], sizeof g->part[k], "%s", b + off); g->got |= 1u << k; if (g->got == (1u << n) - 1) dmz_lo_parse(g); } }
    dmz_gst_unlock();
}
/* a ready note "<id>:<round>:<squad * 2 + ready>" for the host's Lua: not ready before the loadout is here */
static void dmz_lo_note(char *note) {
    const char *sc = strchr(note, ':'); size_t l = strlen(note); if (!sc || l < 2 || note[l - 2] != ':' || !((note[l - 1] - '0') & 1)) return;
    char id[40]; dmz_id_clean(id, sizeof id, note, (size_t)(sc - note)); dmz_gst_lock(); DmzGst *g = dmz_gst_of(id, 0); int ok = g && g->ok && g->acked; dmz_gst_unlock();
    if (!ok) note[l - 1]--;
}
/* [loack] host: whose request is being answered (its handler reads the note, then prints the answer, on one thread); the sum of the
 * loadout we have from that guest, 0 = none yet */
static __thread char dmz_req[40];
static void dmz_lo_req(const char *note) { const char *sc = note ? strchr(note, ':') : NULL; dmz_req[0] = 0; if (sc) dmz_id_clean(dmz_req, sizeof dmz_req, note, (size_t)(sc - note)); }
static unsigned dmz_lo_ack(void) {
    if (!dmz_req[0]) return 0; dmz_gst_lock(); DmzGst *g = dmz_gst_of(dmz_req, 0); unsigned s = 0; if (g && g->ok) { s = g->sum; g->acked = 1; } dmz_gst_unlock(); dmz_req[0] = 0; return s;
}
static volatile unsigned dmz_ack;   /* guest: the sum the host confirmed last; used up by the raid, gone with a new join */
static void dmz_lo_acked(const char *v, size_t l) {
    char t[9]; if (l != 8) return; memcpy(t, v, 8); t[8] = 0; unsigned s = (unsigned)strtoul(t, NULL, 16);
    if (s && s != dmz_ack) { dmz_ack = s; fprintf(stderr, "[dmzguest] the host has our loadout %08x%s\n", s, s == dmz_lo_sum ? "" : " (an older one)"); fflush(stderr); }
}
/* "dmzs:<id>*<squad>;..." from the host's READY screen: everybody in the lobby but the host, squad 0 = the host's */
static void dmz_squads_cmd(const char *v) {
    char t[900]; snprintf(t, sizeof t, "%s", v); dmz_gst_lock(); for (int i = 0; i < DMZ_GST; i++) { dmz_gst[i].seen = 0; dmz_gst[i].squad = -1; }
    for (char *p = strtok(t, ";"); p; p = strtok(NULL, ";")) { char *q = strchr(p, '*'); if (!q) continue; char id[40]; dmz_id_clean(id, sizeof id, p, (size_t)(q - p)); DmzGst *g = dmz_gst_of(id, 1); int sq = atoi(q + 1);
        if (g) { g->seen = 1; g->squad = sq >= 0 && sq < 6 ? sq : 0; } }
    dmz_gst_unlock(); fprintf(stderr, "[dmzguest] squads: %s\n", v[0] ? v : "the host alone"); fflush(stderr);
}

/* ---- 2. per client number, host ---- */
static int dmz_client_slot(int i) {   /* the lobby place (1..17) of the person with client number i; 0 = no hosted lobby or a bot */
    if (i < 1 || i >= DMZ_GST) return 0;
    uint64_t P = IMG(0x5da2db8); if (!*(volatile uint8_t *)HP(P + 0x51ec9) || !*(volatile uint8_t *)HP(P + 0x51ec8)) return 0;
    uint64_t cl = BR_RD64(IMG(0x5657e70)), k = cl ? BR_RD64(cl + (uint64_t)i * 8) : 0; char nm[40] = "";
    if (k) { if (BR_RD32(k + 0xb360) == 2) return 0; memcpy(nm, (const void *)(uintptr_t)(k + 0x68c), 39); nm[39] = 0; }
    size_t nl = strlen(nm);
    if (nl) for (int q = 0; q < DMZ_GST; q++) { int s = (i + q) % DMZ_GST; const char *r = (const char *)HP(P + (uint64_t)s * 0x240 + 0x20f8);   /* before the player is here the place alone has to do */
            if (s) for (int o = 0; o + nl < 0x240; o++) if (r[o] == nm[0] && !memcmp(r + o, nm, nl + 1)) return s; }
    return i;
}
static int dmz_client_gst(int i, DmzGst **out) {   /* locked by the caller */
    *out = NULL; int slot = dmz_client_slot(i); if (!slot) return 0;
    uint64_t P = IMG(0x5da2db8);
    uint64_t x = BR_RD64(P + (uint64_t)slot * 0x240 + 0x22f8); if (!x) return 0;
    char a[48], id[40]; snprintf(a, sizeof a, "%.17g", (double)x); dmz_id_clean(id, sizeof id, a, sizeof a); *out = dmz_gst_of(id, 0); return *out != NULL;
}
int rt_dmz_bot_squad(void) { int m = 0; dmz_gst_lock(); for (int i = 0; i < DMZ_GST; i++) if (dmz_gst[i].seen && dmz_gst[i].squad > m) m = dmz_gst[i].squad; dmz_gst_unlock(); return m + 1; }
static int dmz_guests_want(void) { int n = 0; dmz_gst_lock(); for (int i = 0; i < DMZ_GST; i++) n += dmz_gst[i].seen != 0; dmz_gst_unlock(); return n; }   /* [dmzhold] the guests of the READY screen */
int rt_dmz_client_vest(int i) { DmzGst *g; if (!i) return rt_dmz_vest_plates(); { extern int rt_dmz_grunt_plates(int); int gp = rt_dmz_grunt_plates(i); if (gp >= 0) return gp; }   /* [dgplates] */
    dmz_gst_lock(); int v = dmz_client_gst(i, &g) && g->ok ? g->vest : 0; dmz_gst_unlock(); return v; }
int rt_dmz_client_pack(int i) { DmzGst *g; if (!i) return rt_dmz_pack(); dmz_gst_lock(); int v = dmz_client_gst(i, &g) && g->ok ? g->pack : 6; dmz_gst_unlock(); return v; }
const char *rt_dmz_client_bag(int i) { DmzGst *g; dmz_gst_lock(); const char *v = dmz_client_gst(i, &g) && g->ok ? g->bag[g->cur] : ""; dmz_gst_unlock(); return v; }
int rt_dmz_client_squad(int i) { DmzGst *g; if (!i) return 0; int r = rt_dmz_bot_squad(); dmz_gst_lock(); if (dmz_client_gst(i, &g) && g->squad >= 0) r = g->squad; dmz_gst_unlock(); return r; }

/* ---- 5b. [wzsquad] Warzone from a hosted lobby: the friends are one squad ----
 * A LAN lobby gives every player a team of their own, so friends landed in different squads. With squads of 2 to 4 (not Rumble's two
 * big teams) the start of the match writes down who goes where: the people in the order of their lobby places fill squad 1, then squad 2
 * and so on; the lowest bot numbers take the places left in the last of these squads, the other bots start behind them. The match
 * script reads it from the same dvars as DMZ (main.c dmz_teams, dmz_lobby_team), so a guest who loads slowly still finds the place free. */
static struct { volatile int on; int people, size, first; signed char sq[DMZ_GST]; } wzs;
static int wzs_person(uint64_t P, int s) { return !s || BR_RD64(P + (uint64_t)s * 0x240 + 0x22f8) > 0xffffffffull; }   /* lobby place s is a person: bots have 32-bit ids */
static int rt_lobby_people(void) { uint64_t P = IMG(0x5da2db8); int n = 0; for (int s = 0; s < DMZ_GST; s++) n += wzs_person(P, s); return n; }
/* [fewbots] (2026-12-23) max = host + bots in whole squads, there is always a bot. No more places than one squad: the bots stay out of the
 * friends' squad, or nobody would be left to fight. Before, the friends were split then (TRIOS with 2 bots: the guest was alone). */
static void wzs_start(int size, int max) {   /* host, at the start of the match; size 0 = off */
    wzs.on = 0; if (size < 2 || size > 4) return;
    uint64_t P = IMG(0x5da2db8); if (!*(volatile uint8_t *)HP(P + 0x51ec9) || !*(volatile uint8_t *)HP(P + 0x51ec8)) return;
    int n = 0; for (int s = 0; s < DMZ_GST; s++) wzs.sq[s] = wzs_person(P, s) ? (signed char)(n++ / size) : -1;
    if (n < 2) return;
    wzs.people = n; wzs.size = size; wzs.first = (n + size - 1) / size;
    for (int s = 1, left = max > size ? wzs.first * size - n : 0; s < DMZ_GST && left; s++) if (wzs.sq[s] < 0) { wzs.sq[s] = (signed char)(wzs.first - 1); left--; }
    wzs.on = 1;
}
int rt_wzs_first(void) { return wzs.on ? wzs.first : 0; }   /* 0 = off, else the first squad without people */
int rt_wzs_client_squad(int i) { int s = i ? dmz_client_slot(i) : 0; if (!s) s = i; return s >= 0 && s < DMZ_GST && wzs.sq[s] >= 0 ? wzs.sq[s] : wzs.first; }

/* ---- 6. [guestxp] kills of the guests for their raid XP ---- */
static void dmz_gst_kill(int client, int grunt) {   /* host, server thread */
    DmzGst *g; dmz_gst_lock();
    if (dmz_client_gst(client, &g)) { if (g->kgen != rt_dmz_exfil_gen) { g->kgen = rt_dmz_exfil_gen; g->kg = g->kp = 0; } if (grunt) g->kg++; else g->kp++; }
    dmz_gst_unlock();
}
static __thread char dmz_xp_who[40];   /* host: the guest whose search request is being answered (the handler reads it and answers in one call) */
static void dmz_xp_asked(const char *id, size_t n) { dmz_id_clean(dmz_xp_who, sizeof dmz_xp_who, id ? id : "", id ? n : 0); }
static size_t dmz_xp_answer(char *d, size_t cap) {   /* host: "\wzx\.." for that guest, 0 = nothing to say */
    char id[40]; memcpy(id, dmz_xp_who, sizeof id); dmz_xp_who[0] = 0; if (!id[0] || !rt_dmz_exfil_n) return 0;
    dmz_gst_lock(); DmzGst *g = dmz_gst_of(id, 0); int ok = g && g->kgen == rt_dmz_exfil_gen, a = ok ? g->kg : 0, b = ok ? g->kp : 0; dmz_gst_unlock();
    if (!g) return 0;
    int m = snprintf(d, cap, "\\wzx\\%s:%d:%d", id, a, b); return m > 0 && (size_t)m < cap ? (size_t)m : 0;
}

/* ---- 3. + 5. every human, host's server (the per-client frame, several threads: everything is per client number) ---- */
extern void rt_dmz_exfil_set(int, int);
static int dmz_in_zone(float (*pt)[3], int n, const float *p) {   /* 300 units on the flat, not more than 150 below the point: an exfil can be on a roof */
    for (int i = 0; i < n; i++) { float x = pt[i][0] - p[0], y = pt[i][1] - p[1]; if (x * x + y * y < 300.f * 300.f && p[2] > pt[i][2] - 150.f) return 1; } return 0; }
static struct { int gen, in, alive, drop, dropped, out, gone, at; volatile int granted, want, gset; int gn; uint16_t guard[2]; } dmz_hum[DMZ_GST];   /* guard [nospawngun]: the guns the guest was given (gset: they are known) */
static int dmz_left(void) { int n = 0, t = (int)lab_now_ms(); for (int i = 1; i < DMZ_GST; i++) if (dmz_hum[i].gen == rt_dmz_exfil_gen && dmz_hum[i].at && t - dmz_hum[i].at < 2000 && !dmz_hum[i].gone) n++; return n; }   /* guests that are still in the raid */
/* guns to a player whose own ones go: returns a bit for each one that arrived */
static int dmz_give_guns(Ctx *c, uint64_t ps, uint8_t (*d)[0x60], int nd, const char *who) {
    uint16_t keepw[15]; int t = sv_take_guns(c, ps, keepw, 0), got = 0, g = 0;
    for (int i = 0; i < nd; i++) {
        uint64_t m2 = lab_call(c, 0x3f97164, 0, 0, 0, 0); if (!m2) break; uint64_t wp = (uint64_t)(uintptr_t)d[i];
        if (!(lab_call6(c, 0x40ee7c0, ps, 0, wp, 0, 0, 0) & 0xffffffffu) || (int32_t)lab_call(c, 0x45a3d08, m2, ps, wp, 0) < 0) { fprintf(stderr, "[moremodes] DMZ stash: weapon %u rejected\n", (unsigned)*(uint16_t *)d[i]); continue; }
        lab_call(c, 0x40ab14c, ps, wp, 0, 0); got |= 1 << i; g++;
        fprintf(stderr, "[moremodes] DMZ stash: brought in weapon %u\n", (unsigned)*(uint16_t *)d[i]);
    }
    sv_switch_any(c, ps);
    fprintf(stderr, "[moremodes] DMZ stash: %d spawn guns taken, %d of %d stashed guns brought in%s\n", t, g, nd, who); fflush(stderr); return got;
}
static int dmz_gun_by_name(Ctx *c, const char *name, uint8_t *d) {   /* its descriptor on this map */
    uint64_t rs = BR_RD64(IMG(0x566a038)); memset(d, 0, 0x60); if (!rs || !name[0] || name[0] == '-') return 0;
    if (!(lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)name, (uint64_t)(uintptr_t)d, rs, 0) & 0xffffffffu) || !*(uint16_t *)d || !sv_gun_class(br_weapon_class(c, (uint64_t)(uintptr_t)d)) || !brdd_model(*(uint16_t *)d)) return 0;
    wpn_std_parts(d); return 1;
}
static void dmz_guest_guns(Ctx *c, uint64_t ps, int id) {
    static volatile int busy; if (__sync_lock_test_and_set(&busy, 1)) return;
    static uint8_t d[2][0x60]; static char nm[2][DMZ_WPN]; DmzGst *g; int nd = 0, ok;
    dmz_gst_lock(); ok = dmz_client_gst(id, &g) && g->ok; if (ok) memcpy(nm, g->gun, sizeof nm); dmz_gst_unlock();
    dmz_hum[id].granted = 1; dmz_hum[id].want = 0;
    dmz_hum[id].gn = 0;
    if (!ok) { fprintf(stderr, "[dmzguest] player %d: no loadout came, the spawn guns stay\n", id); fflush(stderr); }
    else { int named = 0; for (int i = 0; i < 2; i++) { if (!nm[i][0] || nm[i][0] == '-') continue; named++; if (!dmz_gun_by_name(c, nm[i], d[nd])) { fprintf(stderr, "[dmzguest] player %d: %.60s is not on this map\n", id, nm[i]); continue; }
            if (nd && !memcmp(d[0], d[1], 0x5e)) continue;   /* granted, the second one would merge into the first */
            nd++; }
        char who[40]; snprintf(who, sizeof who, " (player %d)", id); if (nd) { int got = dmz_give_guns(c, ps, d, nd, who); for (int i = 0; i < nd; i++) if (got >> i & 1) dmz_hum[id].guard[dmz_hum[id].gn++] = *(uint16_t *)d[i]; dmz_hum[id].gset = 1; }
        else if (!named) { int t = sv_take_guns(c, ps, NULL, 0); fprintf(stderr, "[dmzguest] player %d: no gun in the loadout, %d spawn gun(s) taken: fists\n", id, t); sv_switch_fists(c, ps); dmz_hum[id].gset = 1; } }   /* [fists] */
    __sync_lock_release(&busy);
}
static void dmz_human_run(Ctx *c, uint64_t ent, int id) {   /* host and guests, from dmz_exfil_track */
    if (id >= DMZ_GST) return;
    { uint64_t cl = BR_RD64(IMG(0x5657e70)), k = cl ? BR_RD64(cl + (uint64_t)id * 8) : 0; if (!k || BR_RD32(k + 0xb360) == 2) return; }   /* a bot */
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return; int now = br_now(), hp = BR_RD32(ent + 0x1d0), up = hp > 0 && BR_RD32(ps + 0x10) == 0; const float *p = (const float *)(uintptr_t)(ps + 0x40);
    if (dmz_hum[id].gen != rt_dmz_exfil_gen) { memset(&dmz_hum[id], 0, sizeof dmz_hum[id]); dmz_hum[id].gen = rt_dmz_exfil_gen; dmz_hum[id].in = dmz_hum[id].alive = dmz_hum[id].drop = -1; rt_dmz_exfil_set(id, 0); }
    if (BR_RD32(ps + 0x2c0) != id) { dmz_hum[id].in = dmz_hum[id].alive = dmz_hum[id].drop = -1; dmz_hum[id].want = 0; return; }   /* dead or out: this is the copy of the player they are watching */
    if (hp > 0) dmz_hum[id].at = (int)lab_now_ms();
    if (hp > 0 && dmz_in_zone(rt_dmz_exfil_pts, rt_dmz_exfil_n, p)) { if (dmz_hum[id].in < 0 || now < dmz_hum[id].in) dmz_hum[id].in = now; } else dmz_hum[id].in = -1;
    int go = dmz_hum[id].in >= 0 && now - dmz_hum[id].in >= 10000;
    if (go != dmz_hum[id].out) { dmz_hum[id].out = go; rt_dmz_exfil_set(id, go); if (go) { dmz_hum[id].gone = 1; fprintf(stderr, "[moremodes] DMZ: player %d extracts\n", id); fflush(stderr); } }
    if (!id) return;   /* the host's own things: dmz_stash */
    { static int hg[DMZ_GST]; if (hg[id] != dmz_hold_end_gen) { hg[id] = dmz_hold_end_gen; dmz_hum[id].alive = -1; } }   /* [dmzhold] as for the host (dmz_exfil_core) */
    if (up) { if (dmz_hum[id].alive < 0 || now < dmz_hum[id].alive) dmz_hum[id].alive = now; } else { dmz_hum[id].alive = -1; dmz_hum[id].want = 0; }
    if (!dmz_hum[id].granted && dmz_hum[id].alive >= 0 && now - dmz_hum[id].alive >= 1000) {   /* [nospawngun] */
        uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0); if (map && *(volatile uint8_t *)(uintptr_t)(map + 0x70)) dmz_hum[id].want = 1; else if (map) dmz_guest_guns(c, ps, id); }   /* want: see dmz_stash, weapon-map workers */
    if (dmz_hum[id].gset && dmz_hum[id].alive >= 0 && now - dmz_hum[id].alive < 9000) {   /* [nospawngun] as for the host (dmz_stash): the mode hands its spawn gun out again */
        int t = sv_take_guns(c, ps, dmz_hum[id].guard, dmz_hum[id].gn);
        if (t) { fprintf(stderr, "[dmzguest] player %d: the spawn gun came back, %d taken again\n", id, t); fflush(stderr); if (!dmz_hum[id].gn) sv_switch_fists(c, ps); } }
    int at = 0; for (int i = 0; i < 3; i++) { float x = dmz_drop_pts[i][0] - p[0], y = dmz_drop_pts[i][1] - p[1], z = dmz_drop_pts[i][2] - p[2]; if (x * x + y * y + z * z < 150.f * 150.f) at = 1; }
    if (!at || !up) { dmz_hum[id].drop = -1; dmz_hum[id].dropped = 0; }
    else if (dmz_hum[id].drop < 0 || now < dmz_hum[id].drop) dmz_hum[id].drop = now;
    else if (!dmz_hum[id].dropped && now - dmz_hum[id].drop >= 5500) {   /* a dead drop: the guest's device has noted the guns by now (dmz_guest_drop), here they go */
        dmz_hum[id].dropped = 1; uint64_t map = lab_call(c, 0x3f97164, 0, 0, 0, 0), en = map ? BR_RD64(map + 8) : 0; uint16_t lim = BR_RDU16(BR_RD64(IMG(0x5657ea8))), keep[1] = { 0 };
        for (int i = 0; i < 15 && en && !keep[0]; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue; uint64_t o = br_inv(en, h); if (BR_RDU16(o) && sv_gun_class(br_weapon_class(c, o))) keep[0] = BR_RDU16(o); }
        int t = keep[0] ? sv_take_guns(c, ps, keep, 1) : 0; if (t) sv_switch_any(c, ps); fprintf(stderr, "[dmzguest] dead drop of player %d: %d gun(s) taken\n", id, t); fflush(stderr); }
}
static void dmz_guest_think(Ctx *c) {   /* 0x4070928: outside the weapon-map workers */
    for (int id = 1; id < DMZ_GST; id++) if (dmz_hum[id].want && dmz_hum[id].gen == rt_dmz_exfil_gen) { uint64_t e = brd_ent(id), ps = e ? BR_RD64(e + 0x168) : 0; dmz_hum[id].want = 0; if (ps && BR_RD32(e + 0x1d0) > 0) dmz_guest_guns(c, ps, id); }
}

/* ---- 4. the guest's own device (main thread, from the menu tick, every 0.2 s) ---- */
static struct { int on, alive, taken, saved, over, quit, off, nsnap, drop, conf; } dmz_me;   /* conf [loack]: the host has the loadout */
static struct { uint16_t wid; int have, seen; char hex[0x5e * 2 + 1]; } dmz_mg[DMZ_LOAD_GUNS];
static DmzItem dmz_snap[3];
int rt_dmz_guest_raid(void) { return dmz_me.on; }
/* [guestxp] the guest's side: its own id is the one of its last ready note (the note itself is empty in a match) */
static char dmz_my_id[40]; static int dop_in(void); static void dop_guest_kills(int grunts, int players);
static void dmz_my_note(const char *note) { const char *q = strchr(note, ':'); if (q && q > note) { dmz_gst_lock(); dmz_id_clean(dmz_my_id, sizeof dmz_my_id, note, (size_t)(q - note)); dmz_gst_unlock(); } }
static int dmz_xp_ask(char *d, size_t cap) {   /* for the search request; 0 = not in a raid as a guest */
    if (!dmz_me.on || !dmz_my_id[0]) return 0; char id[40]; dmz_gst_lock(); memcpy(id, dmz_my_id, sizeof id); dmz_gst_unlock();
    int m = snprintf(d, cap, "\\wzq\\%s", id); return m > 0 && (size_t)m < cap ? m : 0;
}
static void dmz_xp_got(const char *v, size_t n) {
    char t[80]; int off = 0, a = -1, b = -1; char id[40] = ""; if (!dmz_me.on || n >= sizeof t) return; memcpy(t, v, n); t[n] = 0;
    if (sscanf(t, "%39[A-Za-z0-9]:%d:%d%n", id, &a, &b, &off) < 3 || t[off] || strcmp(id, dmz_my_id) || a < 0 || a > 999 || b < 0 || b > 999) return;
    dop_guest_kills(a, b);
}
static void dmz_xp_poll(Ctx *c, int now) {   /* main thread, the menus' quiet search (lab_lan_cmd lobby_poll) */
    extern void rt_lab_lobby_poll(Ctx *); static int last; if (!dmz_my_id[0] || dop_in() < 0 || (now - last < 3000 && now >= last)) return; last = now; rt_lab_lobby_poll(c);
}
void dmz_quit_cmd(void) { if (dmz_me.on) dmz_me.quit = 1; dmz_rz_end("left"); }   /* "dmzq": the player leaves the raid on purpose */
typedef struct { uint64_t o; uint16_t wid; int k; } DmzInv;
static uint64_t dmz_cl_map(void) { uint64_t a = BR_RD64(IMG(0x5657a88)); return a ? BR_RD64(a) : 0; }   /* the weapon map of the client side (0x3f97164 is the server's, 0 on a guest) */
static int dmz_inv_guns(Ctx *c, uint64_t ps, DmzInv *v, int max) {
    uint64_t map = dmz_cl_map(), en = map ? BR_RD64(map + 8) : 0, lp = BR_RD64(IMG(0x5657ea8)); if (!en || !lp) return 0; uint16_t lim = BR_RDU16(lp); int n = 0;
    for (int i = 0; i < 15 && n < max; i++) { uint16_t h = BR_RDU16(ps + 0x964 + 2 * i); if (!h || h >= lim) continue; uint64_t o = br_inv(en, h); uint16_t w = BR_RDU16(o); int k = w ? br_weapon_class(c, o) : 0; if (w && sv_gun_class(k)) { v[n].o = o; v[n].wid = w; v[n++].k = k; } }
    return n;
}
static void dmz_hex(char *d, uint64_t o) { for (int b = 0; b < 0x5e; b++) snprintf(d + 2 * b, 3, "%02x", *(uint8_t *)(uintptr_t)(o + b)); }
/* the loadout goes out of the stash file: it is in the raid now. A gun the host could not give stays (all: no more waiting, it counts as lost) */
static void dmz_guest_out(int all) {
    int got = dmz_me.conf; for (int i = 0; i < DMZ_LOAD_GUNS; i++) got |= dmz_mg[i].seen;
    if (!got) {   /* [loack] nothing of ours is in this raid: the stash, the loadout and the operator stay as they are */
        dmz_me.taken = 1; dmz_nolo = 1; dmz_nbrought = 0; dmz_ntook = 0;
        fprintf(stderr, "[dmzguest] the host never had our loadout: everything stays in the stash\n"); fflush(stderr); return; }
    DMZ_LOCK(1); static DmzItem it[DMZ_ITEMS]; int n = dmz_load(it), keep = 0, g = 0, in = 0; dop_raid_start(); dmz_me.taken = 1; dmz_nbrought = 0; dmz_ntook = 0; dmz_base.did[0]++; uint8_t take[DMZ_ITEMS]; dmz_carry(it, n, take); dmz_rz_set(1);
    for (int i = 0; i < n; i++) {
        if (it[i].l != 1) { it[keep++] = it[i]; continue; }
        DmzItem rest; int st = dmz_stays(&rest, &it[i], take[i]); if (st) it[i].k = take[i];   /* [bagstack] */
        if (it[i].t != 'G' && (it[i].t != 'B' || it[i].k > 0)) dmz_bring(&it[i]);
        if (st) it[keep++] = rest;
        if (it[i].t != 'G') continue;
        int q = g++; if (q >= DMZ_LOAD_GUNS || (!dmz_mg[q].seen && !(all && dmz_mg[q].have))) { dmz_home(&it[i]); it[keep++] = it[i]; fprintf(stderr, "[dmzguest] %s did not get into the raid, stays in the stash\n", it[i].name); continue; }
        in++; if (dmz_mg[q].seen) { it[i].wid = dmz_mg[q].wid; memcpy(it[i].hex, dmz_mg[q].hex, sizeof it[i].hex); }
        dmz_bring(&it[i]);
        memcpy(dmz_took[dmz_ntook].hex, it[i].hex, sizeof it[i].hex); memcpy(dmz_took[dmz_ntook].wpn, it[i].wpn, DMZ_WPN); memcpy(dmz_took[dmz_ntook].name, it[i].name, 40); dmz_ntook++;
        if (it[i].ins) { it[i].l = 2; it[keep++] = it[i]; fprintf(stderr, "[moremodes] DMZ stash: insured %s comes into this raid\n", it[keep - 1].name); }
    }
    dmz_save(it, keep); dmz_file_gen++; fprintf(stderr, "[dmzguest] raid as a guest with a %d-plate vest and %d stashed guns\n", dmz_raid_vest, in); fflush(stderr);
}
static void dmz_guest_back(void) {   /* the connection broke while alive: what was brought in comes back */
    DMZ_LOCK(1); static DmzItem it[DMZ_ITEMS]; int n = dmz_load(it), k = 0; dop_back();   /* [dmzop] */
    n = dmz_back_items(it, n, &k); dmz_rz_set(0); dmz_save(it, n); dmz_file_gen++; fprintf(stderr, "[dmzguest] the raid broke off: %d things come back into the loadout\n", k); fflush(stderr);
}
static void dmz_guest_drop(Ctx *c, uint64_t ps, int in_ms) {   /* a dead drop: the host takes every gun but the first after 5.5 s; what is gone then is in the stash */
    DmzInv v[4]; if (in_ms < 0) { dmz_me.nsnap = 0; dmz_me.drop = 0; return; }
    if (in_ms < 5000) { if (in_ms < 3000) return; int n = dmz_inv_guns(c, ps, v, 3); dmz_me.nsnap = 0; char nm[4][40] = { "", "", "", "" }; int named = 0;
        { const char *q = dmz_cur_names; for (int j = 0; j < 4 && *q; j++) { const char *e = strchr(q, ','); size_t m = e ? (size_t)(e - q) : strlen(q); char t[40]; if (m > 39) m = 39; memcpy(t, q, m); t[m] = 0; dmz_clean(nm[j], t, 40); named = j + 1; if (!e) break; q = e + 1; } }
        for (int i = 1; i < n && (!named || i < named); i++) { DmzItem *x = &dmz_snap[dmz_me.nsnap++]; memset(x, 0, sizeof *x); x->t = 'G'; x->wid = v[i].wid; x->k = v[i].k; dmz_hex(x->hex, v[i].o); dmz_wpn_of(v[i].o, x->wpn, DMZ_WPN); snprintf(x->name, sizeof x->name, "%s", nm[i][0] ? nm[i] : "GUN"); }
        return; }
    if (dmz_me.drop || in_ms < 5500) return; if (!dmz_me.nsnap) { dmz_me.drop = 1; dd_n = 0; return; }
    int n = dmz_inv_guns(c, ps, v, 4), left = 0; for (int i = 1; i < n; i++) for (int j = 0; j < dmz_me.nsnap; j++) if (v[i].wid == dmz_snap[j].wid) left++;
    if (left) { if (in_ms > 12000) dmz_me.drop = 1; return; }
    DMZ_LOCK(1); static DmzItem it[DMZ_ITEMS]; int m = dmz_load(it); dmz_me.drop = 1; dd_n = 0;
    for (int j = 0; j < dmz_me.nsnap; j++) { int own = -1; for (int i = 0; i < m; i++) if (it[i].t == 'G' && it[i].l == 2 && !strcmp(it[i].hex, dmz_snap[j].hex)) own = i; dmz_unbring(dmz_snap[j].hex); if (own >= 0) dmz_home(&it[own]); else if (m < DMZ_ITEMS) it[m++] = dmz_snap[j]; else continue; dd_n++;
        fprintf(stderr, "[dmzguest] dead drop: %s is in the stash\n", dmz_snap[j].name); }
    dmz_save(it, m); dmz_file_gen++; fflush(stderr);
}
static void dmz_guest_tick(Ctx *c) {
    extern int rt_in_frontend(void), rt_dmz_is_on(void), rt_dmz_exfil_table(float (*)[3]); uint64_t P = IMG(0x5da2db8); int now = (int)lab_now_ms();
    int in = !rt_in_frontend() && rt_dmz_is_on() && *(volatile uint8_t *)HP(P + 0x51ec9) && !*(volatile uint8_t *)HP(P + 0x51ec8);
    if (!in) { if (!dmz_me.on) return;
        dmz_me.off++; if (!rt_in_frontend() && dmz_me.off < 15) return;   /* 3 s: a moment without the lobby is not the end */
        dmz_me.saved = dmz_guest_saved; if (dmz_me.taken && !dmz_me.saved && !dmz_me.over && !dmz_me.quit) dmz_guest_back();   /* [guestleave] left on purpose (quit): lost, as for the host (dmz_stash_cfg does the rest) */
        dmz_rz_end("left");
        fprintf(stderr, "[dmzguest] raid over (%s)\n", dmz_me.saved ? "extracted" : dmz_me.over ? "dead" : dmz_me.quit ? "left" : "broke off"); fflush(stderr);
        memset(&dmz_me, 0, sizeof dmz_me); dmz_nolo = 0; rt_dmz_exfil_n = 0; dx_at = now - 10000; return; }
    uint64_t cgs = BR_RD64(IMG(0x5657898)), cg = cgs ? BR_RD64(cgs) : 0; if (!cg) return; uint64_t ps = cg + 0x107a70; int pm = BR_RD32(ps + 0x10); const float *p = (const float *)(uintptr_t)(ps + 0x40);
    static int mine, down; int num = BR_RD32(ps + 0x2c0);
    dmz_me.off = 0;
    if (!dmz_me.on) { if (pm != 0 || num < 1 || (p[0] == 0 && p[1] == 0)) return;   /* [rejoin] 0 = no player state from the host yet: a guest is never number 0 */
        memset(&dmz_me, 0, sizeof dmz_me); memset(dmz_mg, 0, sizeof dmz_mg); dmz_guest_saved = 0; down = 0; dmz_me.on = 1; dmz_nolo = 0; dmz_me.conf = dmz_ack && dmz_ack == dmz_lo_sum; dmz_ack = 0; dmz_me.alive = now; mine = num;
        rt_dmz_exfil_n = rt_dmz_exfil_table(rt_dmz_exfil_pts); rt_dmz_exfil_gen++; fprintf(stderr, "[dmzguest] raid as a guest, player %d, loadout %s\n", num, dmz_me.conf ? "confirmed by the host" : "not confirmed"); fflush(stderr); }
    dmz_xp_poll(c, now);   /* [guestxp] also after the own death: the last kills */
    if (dmz_me.over) return;
    int living = num == mine && (pm < 4 || pm == 7), up = num == mine && pm == 0;   /* 1 = tied to something (vehicle, zipline), 5 / 6 = watching, 7 = last stand, 8 = dead */
    if (living) down = 0; else if (!down) down = now;
    if (!living && now - down > 1500) {   /* dead or extracted: the view is not the own player any more */
        if (!dmz_me.taken) dmz_guest_out(1);
        dmz_me.over = 1; dmz_me.saved = dmz_guest_saved; fprintf(stderr, "[dmzguest] not in the raid any more (%s)\n", dmz_me.saved ? "extracted" : "dead"); fflush(stderr); dmz_rz_end("dead"); return; }
    dmz_exfil_core(c, 0, ps, living, up, now);
    if (!dmz_me.taken && up && now - dmz_me.alive >= 5000) {
        static DmzItem it[DMZ_ITEMS]; static int tried; if (now - tried < 900) return; tried = now; DMZ_LOCK(1); int n = dmz_load(it), g = 0, miss = 0; DmzInv v[6]; int m = dmz_inv_guns(c, ps, v, 6);
        for (int i = 0; i < n && g < DMZ_LOAD_GUNS; i++) if (it[i].t == 'G' && it[i].l == 1) { static uint8_t d[0x60]; int q = g++; if (dmz_mg[q].seen) continue;
            if (!dmz_mg[q].have) { uint64_t rs = BR_RD64(IMG(0x566a038)); memset(d, 0, sizeof d); if (!it[i].wpn[0] || !rs || !(lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)it[i].wpn, (uint64_t)(uintptr_t)d, rs, 0) & 0xffffffffu) || !*(uint16_t *)d) continue; dmz_mg[q].wid = *(uint16_t *)d; dmz_mg[q].have = 1; }
            for (int j = 0; j < m; j++) if (v[j].wid == dmz_mg[q].wid) { dmz_mg[q].seen = 1; dmz_hex(dmz_mg[q].hex, v[j].o); } if (!dmz_mg[q].seen) miss++; }
        if (!miss || now - dmz_me.alive > 25000) dmz_guest_out(0);
    }
}
