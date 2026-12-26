/* [omni] 4.0.0 movement clips in the running game (2026-12-16). Included by main.c after omni.inc, called from the 0.5 s loop.
 * omni_clips.bin (made from the user's own 4.0.0 files, never in git or in a build; without it the rule works with 3.10's clips) holds clips
 * in 3.10's one-piece layout. 3.10's decoders (0x161c5a4 ...) take the piece's address straight from the piece list when bit 0
 * of the clip's flags (+0xc0) is off, so no pack and no stream entry is needed.
 * Asset table: bucket = (low 32 bits of the name hash ^ type << 8) & 0x7ffff in *(img+0x5a316c0) (u32), entries at
 * *(img+0x5a31610) with the size *(img+0x5a31624): +0 asset, +8 next, +0x11 type. Type 7 = XAnimParts, +0 name hash, +8 name.
 * Development builds: clip_swap.txt next to wzm.exe, lines "<3.10 clip> <4.0.0 clip>", gives the first the second's
 * motion; a line that is gone puts the clip back. clip_list.flag writes the names of all loaded clips to clip_list.txt. */
enum { OC_HDR = 0xd0, OC_MAX = 400, OC_SWAPS = 600 };
static struct { uint64_t hash; uint8_t h[OC_HDR]; } *oc_clip; static int oc_n;
static uint64_t oc_fnv(const char *s) { uint64_t h = 0x47F5817A5EF961BAull; for (; *s; s++) h = (h ^ (uint8_t)(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s)) * 0x100000001B3ull; return h & ~(1ull << 63); }
static uint64_t oc_asset(uint64_t hash, uint32_t type) {
    extern uint64_t rt_img_base; uint64_t b = *(volatile uint64_t *)(uintptr_t)(rt_img_base + 0x5a316c0), e = *(volatile uint64_t *)(uintptr_t)(rt_img_base + 0x5a31610);
    uint32_t sz = *(volatile uint32_t *)(uintptr_t)(rt_img_base + 0x5a31624); if (!b || !e || !sz) return 0;
    uint32_t i = *(volatile uint32_t *)(uintptr_t)(b + 4ull * (((uint32_t)hash ^ type << 8) & 0x7ffff));
    for (int n = 0; i && n < 4096; n++) {
        uint64_t x = e + (uint64_t)sz * i; if (IsBadReadPtr((void *)(uintptr_t)x, 0x18)) return 0;
        if (*(volatile uint8_t *)(uintptr_t)(x + 0x11) == type) { uint64_t a = *(volatile uint64_t *)(uintptr_t)x; if (a && !IsBadReadPtr((void *)(uintptr_t)a, type == 7 ? OC_HDR : 8) && ((*(volatile uint64_t *)(uintptr_t)a ^ hash) & ~(1ull << 63)) == 0) return a; }
        i = *(volatile uint32_t *)(uintptr_t)(x + 8);
    }
    return 0;
}
static uint64_t oc_find(uint64_t hash) { return oc_asset(hash, 7); }
static long oc_build(const uint8_t *d, long p, long sz, uint64_t *hash, uint8_t *h) {   /* one OMC2 entry at d + p -> a clip header h (0xd0) whose data stays; its size, 0 = bad */
    struct { uint64_t hash; uint32_t total, bones, size; int32_t off8, off16; uint32_t path; } r; if (p + 0x20 + OC_HDR > sz) return 0; memcpy(&r, d + p, 0x20);
    long bo = p + 0x20 + OC_HDR, da = bo + (((long)r.bones * 4 + 15) & ~15L); if (!r.total || r.total > (uint32_t)(sz - p) || da + (long)r.size + (long)r.path > p + (long)r.total) return 0;
    uint8_t *x = VirtualAlloc(NULL, r.size + 4 * r.bones + r.path + 320, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!x) return 0;   /* page aligned, zero tail */
    uint64_t *list = (uint64_t *)(x + ((r.size + 63) & ~63u)); int32_t *o16 = (int32_t *)(list + 2), *o8 = o16 + 4; uint32_t *bn = (uint32_t *)(o8 + 4);
    memcpy(x, d + da, r.size); memcpy(bn, d + bo, 4ull * r.bones); list[0] = (uint64_t)(uintptr_t)x; list[1] = r.size; o16[0] = r.off16; o8[0] = r.off8;
    memcpy(h, d + p + 0x20, OC_HDR); *hash = r.hash;
    *(uint64_t *)(h + 0x10) = (uint64_t)(uintptr_t)bn; *(uint64_t *)(h + 0x98) = (uint64_t)(uintptr_t)o16; *(uint64_t *)(h + 0xa0) = (uint64_t)(uintptr_t)o8; *(uint64_t *)(h + 0xc8) = (uint64_t)(uintptr_t)list;
    if (r.path >= 0x30) {   /* body path: {trans, quat2, quat}, trans keys at +0x20, quat2 keys at +8 (readers 0x161b2ac, 0x161bc08) */
        uint8_t *w = (uint8_t *)(((uintptr_t)(bn + r.bones) + 15) & ~(uintptr_t)15); memcpy(w, d + da + r.size, r.path); int32_t of[4]; memcpy(of, w, 16); int bad = 0;
        for (int k = 0; k < 4; k++) bad |= of[k] >= 0 && (uint32_t)of[k] + 0x10 > r.path;
        #define OC_P(k) (!bad && of[k] >= 0 ? (uint64_t)(uintptr_t)(w + of[k]) : 0)
        uint64_t *q = (uint64_t *)(w + 0x10); q[0] = OC_P(0); q[1] = OC_P(2); q[2] = 0; if (q[0] && OC_P(1)) *(uint64_t *)(uintptr_t)(q[0] + 0x20) = OC_P(1); if (q[1] && OC_P(3)) *(uint64_t *)(uintptr_t)(q[1] + 8) = OC_P(3);
        #undef OC_P
        *(uint64_t *)(h + 0x28) = (uint64_t)(uintptr_t)q;
    } else h[0x64] &= (uint8_t)~6;   /* no path: the game must not look for one */
    return (long)r.total;
}
static void oc_load(void) {
    static const char zone[] = "fs/storage/emulated/0/Android/data/com.activision.callofduty.wzm310x/files/zone/omni_clips.bin";   /* put there by the launcher's CLASSIC MAPS page (recipe omni_clips) */
    FILE *f = fopen("omni_clips.bin", "rb"); if (!f) f = fopen(zone, "rb");
    if (!f) { fprintf(stderr, "[omni] no omni_clips.bin: the movement rule keeps 3.10's animations\n"); fflush(stderr); return; }
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = sz > 8 ? VirtualAlloc(NULL, (size_t)sz + 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE) : NULL;   /* kept as before */
    uint32_t n = 0; if (d && fread(d, 1, (size_t)sz, f) == (size_t)sz && !memcmp(d, "OMC2", 4)) memcpy(&n, d + 4, 4);
    fclose(f); if (!n || n > OC_MAX) return;
    oc_clip = calloc(n, sizeof *oc_clip); long p = 8;
    for (uint32_t i = 0; oc_clip && i < n; i++) { long t = oc_build(d, p, sz, &oc_clip[oc_n].hash, oc_clip[oc_n].h); if (!t) break; oc_n++; p += t; }
    fprintf(stderr, "[omni] %d movement clips from omni_clips.bin\n", oc_n); fflush(stderr);
}
#if WZM_DEV
static void oc_list(void) {
    extern uint64_t rt_img_base; if (remove("clip_list.flag")) return;
    uint64_t b = *(volatile uint64_t *)(uintptr_t)(rt_img_base + 0x5a316c0), e = *(volatile uint64_t *)(uintptr_t)(rt_img_base + 0x5a31610); uint32_t sz = *(volatile uint32_t *)(uintptr_t)(rt_img_base + 0x5a31624);
    FILE *f = fopen("clip_list.txt", "wb"); if (!f) return; int n = 0;
    if (b && e && sz) for (uint32_t k = 0; k <= 0x7ffff; k++) for (uint32_t i = *(volatile uint32_t *)(uintptr_t)(b + 4ull * k), g = 0; i && g < 4096; g++) {
        uint64_t x = e + (uint64_t)sz * i; if (IsBadReadPtr((void *)(uintptr_t)x, 0x18)) break;
        if (*(volatile uint8_t *)(uintptr_t)(x + 0x11) == 7) { uint64_t a = *(volatile uint64_t *)(uintptr_t)x, s = a && !IsBadReadPtr((void *)(uintptr_t)a, OC_HDR) ? *(volatile uint64_t *)(uintptr_t)(a + 8) : 0;
            if (a) { char t[96] = "?"; if (s && !IsBadReadPtr((void *)(uintptr_t)s, 95)) { memcpy(t, (void *)(uintptr_t)s, 95); t[95] = 0; } uint64_t bp = a && !IsBadReadPtr((void *)(uintptr_t)a, OC_HDR) ? *(volatile uint64_t *)(uintptr_t)(a + 0x10) : 0;
                fprintf(f, "%s bones %d first %08x flags %08x\n", t, *(uint8_t *)(uintptr_t)(a + 0x6e), bp && !IsBadReadPtr((void *)(uintptr_t)bp, 4) ? *(uint32_t *)(uintptr_t)bp : 0, *(uint32_t *)(uintptr_t)(a + 0xc0)); n++; } }
        i = *(volatile uint32_t *)(uintptr_t)(x + 8);
    }
    fclose(f); fprintf(stderr, "[omni] clip_list.txt: %d clips loaded\n", n); fflush(stderr);
}
#endif
/* Which clips a player shows. The state machine plays nodes of the blend tree "player" (number a): a state's entry (player set =
 * asset type 105, hash 4bb2595e0c16a636: +0x18 states 0x78 each, +8 aliases 0x68 each, +0x10 how many; alias +8 entries 0x20 each,
 * +0x10 how many; entry +0x10 = number << 16 | node; the number depends on the mode) is a clip or a blend of child nodes. Two copies of the tree (server, client):
 * header *(img+0x6e3f758), *(img+0x6e3f148): +0 number of nodes, +0x18 parameter table, +0x52 always 0xa here (not the number in the entries), +0x58 nodes, 16 bytes:
 *   u8 type (1 clip, 7 blend along one value, 8 along two), u8 5, u16 children, u16 parent (0xe = top), u16 first parameter, then
 *   the clip's address, or u16 flags (1 loops in step, 2 plays once, 4 top), u16 4 if a child is a clip, u16 first child, u16 kind.
 * Parameter, 24 bytes: u16 source (0 = live value, 1 = constant), u16 node, u16 field, u16 size, value: field 0 = range, 8 = wrap,
 * 0xc = place of the children on the range (text number, differs per start), 0x18 = live value (0x2b = movement direction, -180..180, right negative).
 * 3.10 blends slide and sprint over front right / front / front left only and has one dive. oc_tree gives the slide, every
 * sprint and the dive nine children (back, back right, right, front right, front, front left, left, back left, back). Room for them:
 * the run-up blends (the run-up shows the sprint itself), the slides of binoculars / laser marker / airdrop marker (they show the
 * ordinary slide) and the sprints of juggernaut and laser marker. The old sprint blend stays as the front child. */
/* A slot and its clip must both loop or both play once (bit 0 of clip +0x64): the game checks that for every blend while it loads a
 * map (0x163a46c) and stops the load with DEV ERROR 374 / 376 otherwise. Slide and run-up slots play once, sprint slots loop. */
static const struct { const char *slot, *clip; } oc_new[] = {
    { "sdr_mp_strafe_slide_ks_binoculars_7", "t10_mp_slide_1" }, { "sdr_mp_strafe_slide_ks_binoculars_8", "t10_mp_slide_2" }, { "sdr_mp_strafe_slide_ks_binoculars_9", "t10_mp_slide_3" },
    { "sdr_mp_strafe_slide_ks_greenbeam_7", "t10_mp_slide_4" }, { "sdr_mp_strafe_slide_ks_greenbeam_9", "t10_mp_slide_6" }, { "sdr_mp_strafe_sprint_start_jug_7", "t10_mp_dive_out_2" },
    { "sdr_mp_strafe_sprint_start_jug_8", "t10_mp_dive_out_4" }, { "sdr_mp_strafe_sprint_start_jug_9", "t10_mp_dive_out_6" }, { "sdr_mp_strafe_sprint_start_greenbeam_7", "t10_mp_dive_out_7" },
    { "sdr_mp_strafe_sprint_start_greenbeam_9", "t10_mp_dive_out_9" },
    { "sdr_mp_strafe_sprint_jug_7", "t10_mp_sprint_pistol_1" }, { "sdr_mp_strafe_sprint_jug_8", "t10_mp_sprint_pistol_2" }, { "sdr_mp_strafe_sprint_jug_9", "t10_mp_sprint_pistol_3" },
    { "sdr_mp_strafe_supersprint_jug_7", "t10_mp_sprint_pistol_4" }, { "sdr_mp_strafe_supersprint_jug_8", "t10_mp_sprint_pistol_6" }, { "sdr_mp_strafe_supersprint_jug_9", "t10_mp_akimbo_dive_loop_1" },
    { "sdr_mp_strafe_sprint_greenbeam_7", "t10_mp_akimbo_dive_loop_2" }, { "sdr_mp_strafe_sprint_greenbeam_8", "t10_mp_akimbo_dive_loop_3" }, { "sdr_mp_strafe_sprint_greenbeam_9", "t10_mp_akimbo_dive_loop_4" },
    { "sdr_mp_strafe_supersprint_greenbeam_7", "t10_mp_akimbo_dive_loop_6" }, { "sdr_mp_strafe_supersprint_greenbeam_8", "t10_mp_akimbo_dive_loop_7" }, { "sdr_mp_strafe_supersprint_greenbeam_9", "t10_mp_akimbo_dive_loop_9" },
};
enum { OC_NEW = (int)(sizeof oc_new / sizeof oc_new[0]), OC_NODES = 65535 /* room; the tree's own count (header +0) differs per device: 26257 on the S21 FE, 26203 on the Retroid Pocket 4 Pro, same nodes where this code works (oc_sig) */, OC_SLIDE = 0x2c9, OC_DIVE = 0x2d5, OC_REF = 0x2b7 };
static const char *const oc_dirs[5][10] = {   /* clip per direction (numpad); 0 slide, 1 sprint, 2 dive start, 3 in the air, 4 landing */
    { 0, "t10_mp_slide_1", "t10_mp_slide_2", "t10_mp_slide_3", "t10_mp_slide_4", 0, "t10_mp_slide_6", "sdr_mp_strafe_slide_7", "sdr_mp_strafe_slide_8", "sdr_mp_strafe_slide_9" },
    { 0, "t10_mp_sprint_pistol_1", "t10_mp_sprint_pistol_2", "t10_mp_sprint_pistol_3", "t10_mp_sprint_pistol_4", 0, "t10_mp_sprint_pistol_6", 0, 0, 0 },
    { 0, "t10_mp_akimbo_dive_loop_1", "t10_mp_akimbo_dive_loop_2", "t10_mp_akimbo_dive_loop_3", "t10_mp_akimbo_dive_loop_4", 0, "t10_mp_akimbo_dive_loop_6", "t10_mp_akimbo_dive_loop_7", "iw9_mp_strafe_dive_2_prone_in", "t10_mp_akimbo_dive_loop_9" },
    { 0, "t10_mp_akimbo_dive_loop_1", "t10_mp_akimbo_dive_loop_2", "t10_mp_akimbo_dive_loop_3", "t10_mp_akimbo_dive_loop_4", 0, "t10_mp_akimbo_dive_loop_6", "t10_mp_akimbo_dive_loop_7", "iw9_mp_strafe_dive_2_prone_loop", "t10_mp_akimbo_dive_loop_9" },
    { 0, "t10_mp_dive_out_4", "t10_mp_dive_out_2", "t10_mp_dive_out_6", "t10_mp_dive_out_4", 0, "t10_mp_dive_out_6", "t10_mp_dive_out_7", "iw9_mp_strafe_dive_2_prone_out", "t10_mp_dive_out_9" },
};
static const uint16_t oc_gun[][3] = {   /* run-up, sprint, tactical sprint: melee, AR, akimbo, pistol, SMG, LMG, shotgun, sniper, launcher */
    { 0x23e, 0x23d, 0x257 }, { 0x241, 0x240, 0x258 }, { 0x243, 0x242, 0x259 }, { 0x245, 0x244, 0x25b }, { 0x248, 0x247, 0x25d }, { 0x24b, 0x24a, 0x25f }, { 0x24e, 0x24d, 0x262 }, { 0x251, 0x250, 0x264 }, { 0x253, 0x252, 0x260 } };
enum { OC_GUNS = (int)(sizeof oc_gun / sizeof oc_gun[0]) };
static const uint8_t oc_ord[9] = { 2, 3, 6, 9, 8, 7, 4, 1, 2 };
enum { OM_PRONE = 2, OM_LIVE = 0x65 /* live value of a pet's face: free on players */, OM_CIRCLE = 0x15 };
typedef struct { uint8_t type, five; uint16_t n, parent, par; union { uint64_t clip; struct { uint16_t flags, leaf, first, kind; } b; } u; } OcNode;
typedef struct { uint16_t live, node, field, size; uint32_t v[2]; uint64_t z; } OcPar;
_Static_assert(sizeof(OcNode) == 16 && sizeof(OcPar) == 24, "blend tree layout");
typedef struct { OcNode *nd; OcPar *ex; uint32_t nex, nn; uint64_t dir[5][10]; uint16_t blk[64], fex[64]; int nblk, nfex; uint32_t places; const char *bad; } OcPlan;
static struct { uint64_t hdr; OcNode *nd0, *nd1; OcPar *ex0, *ex1; uint32_t nex, nn; } oc_tr[2];
static struct { uint64_t at; uint32_t was, now; } oc_ent[256]; static int oc_nent; static uint64_t oc_ent_set;
#ifndef OC_UNTAG
#define OC_UNTAG(p) (p)   /* Android: heap pointers carry a tag in the top byte */
#endif
static int oc_ok(uint64_t p, size_t n) { p = OC_UNTAG(p); return p > 0x10000 && p < 1ull << 47 && !IsBadReadPtr((void *)(uintptr_t)p, n); }
static int oc_child(OcPlan *p, const OcNode *a) { if (a->u.b.first + a->n > (int)p->nn) { p->bad = "child out of range"; return 0; } return 1; }
static OcNode oc_leaf(int parent, uint64_t clip) { OcNode l = { 1, 5, 0, (uint16_t)parent, 0xffff, { clip } }; return l; }
static OcPar oc_par(int live, int node, int field, int size, uint32_t a, uint32_t b) { OcPar e = { (uint16_t)live, (uint16_t)node, (uint16_t)field, (uint16_t)size, { a, b }, 0 }; return e; }
static void oc_places(OcPlan *p, int node) {   /* nine children from -180 to 180 */
    for (uint32_t j = p->nd[node].par; j < p->nd[node].par + 4u && j < p->nex; j++) if (p->ex[j].node == node && p->ex[j].field == 0xc) { p->ex[j].v[0] = p->places; return; }
    p->bad = "no place parameter";
}
static void oc_sprint(OcPlan *p, int m) {
    OcNode o = p->nd[m]; if (o.type != 8 || o.n < 3 || !oc_child(p, &o)) { p->bad = "sprint blend"; return; }
    int first = o.u.b.first, b = -1; for (int i = 0; i < p->nblk; i++) if (p->blk[i] + 9 <= first && (b < 0 || p->blk[i] > p->blk[b])) b = i;   /* children stand behind their parent */
    if (b < 0 || !p->nfex) { p->bad = "no room"; return; }
    int at = p->blk[b], f = at + 4; p->blk[b] = p->blk[--p->nblk]; int src = first;
    if (p->nd[first].type == 8) { if (!oc_child(p, &p->nd[first + 1])) return; src = p->nd[first + 1].u.b.first; }
    if (p->nd[src + 1].type != 1 || p->nd[src + 2].type != 1) { p->bad = "sprint clips"; return; }
    uint64_t fr = p->nd[src + 1].u.clip, fl = p->nd[src + 2].u.clip;
    for (int q = 0; q < o.n; q++) p->nd[first + q].parent = (uint16_t)f;
    for (int j = 0; j < 7; j++) { if (p->ex[o.par + j].node != m) { p->bad = "sprint parameters"; return; } p->ex[o.par + j].node = (uint16_t)f; }
    for (int i = 0; i < 9; i++) if (i != 4) p->nd[at + i] = oc_leaf(m, oc_ord[i] == 9 ? fr : oc_ord[i] == 7 ? fl : p->dir[1][oc_ord[i]]);
    p->nd[f] = o; p->nd[f].parent = (uint16_t)m;
    int x = p->fex[--p->nfex]; OcPar e[7] = { oc_par(0, m, 0x18, 4, 0, 0x2b), oc_par(1, m, 8, 4, 0, 0), oc_par(1, m, 0, 8, 0xc3340000u, 0x43340000u), oc_par(1, m, 0xc, 4, p->places, 0) };
    for (int j = 4; j < 7; j++) e[j] = oc_par(0, 0xffff, 0, 0, 0, 0);
    memcpy(&p->ex[x], e, sizeof e);
    OcNode *z = &p->nd[m]; z->type = 7; z->n = 9; z->par = (uint16_t)x; z->u.b.flags = 5; z->u.b.leaf = 4; z->u.b.first = (uint16_t)at; z->u.b.kind = 1;
}
static void oc_plan(OcPlan *p) {
    /* The list of the children's places is a text number (script string) that is new in every game start: take it from the game's own
     * blend with the same nine directions over -180..180 (fast crouch to fast prone). */
    int good = 0; if (p->nd[OC_REF].type == 7 && p->nd[OC_REF].n == 9) for (uint32_t j = p->nd[OC_REF].par; j < p->nd[OC_REF].par + 4u && j < p->nex; j++) {
        const OcPar *e = &p->ex[j]; if (e->node != OC_REF) continue;
        if (e->field == 0xc) { p->places = e->v[0]; good |= 1; } else if (e->field == 0) good |= e->v[0] == 0xc3340000u && e->v[1] == 0x43340000u ? 2 : 0; else if (e->field == 0x18) good |= !e->live && e->v[1] == 0x2b ? 4 : 0; }
    if (good != 7 || !p->places) { p->bad = "no nine direction blend to copy from"; return; }
    for (int b = 0xf37; b + 8 <= 0xf47; b += 9) p->blk[p->nblk++] = (uint16_t)b;   /* laser marker + juggernaut */
    static const uint16_t old[3] = { 0x238, 0x239, 0x254 }; uint64_t oldc[3] = { 0 };   /* juggernaut and laser marker: one clip of each, their children are the two blocks above */
    for (int k = 0; k < 3; k++) {
        OcNode a = p->nd[old[k]]; if ((a.type != 7 && a.type != 8) || a.u.b.first + a.n > (int)p->nn) continue;
        for (int q = 0; q < a.n && !oldc[k]; q++) { const OcNode *c = &p->nd[a.u.b.first + q]; if (c->type == 8 && c->u.b.first < p->nn) c = &p->nd[c->u.b.first]; if (c->type == 1) oldc[k] = c->u.clip; }
    }
    uint64_t run[OC_GUNS] = { 0 };                                                 /* a clip of each run-up, the one for straight ahead if it is where the sprints have it */
    for (int g = 0; g < OC_GUNS; g++) {                                            /* the run-up of every weapon */
        OcNode a = p->nd[oc_gun[g][0]]; if (a.type != 8 || !oc_child(p, &a)) { p->bad = "run-up blend"; return; }
        int lo = a.u.b.first, hi = lo + a.n - 1; p->fex[p->nfex++] = a.par;
        int mid = p->nd[lo].type == 8 && a.n > 1 && p->nd[lo + 1].type == 8 ? p->nd[lo + 1].u.b.first : lo; if (mid < (int)p->nn && p->nd[mid].type == 1) run[g] = p->nd[mid].u.clip;
        if (p->nd[lo].type == 8) for (int q = 0; q < a.n; q++) { OcNode *c = &p->nd[lo + q]; if (c->type != 8 || !oc_child(p, c)) { p->bad = "run-up children"; return; } if (c->u.b.first + c->n - 1 > hi) hi = c->u.b.first + c->n - 1; p->fex[p->nfex++] = c->par; }
        for (int b = lo; b <= hi && !run[g]; b++) if (p->nd[b].type == 1) run[g] = p->nd[b].u.clip;
        for (int b = lo; b + 8 <= hi && p->nblk < 64; b += 9) p->blk[p->nblk++] = (uint16_t)b;
    }
    for (int i = 0; i < p->nfex; i++) if (p->fex[i] + 7u > p->nex) { p->bad = "parameter table"; return; }
    int circle = 0; if (p->nd[OM_CIRCLE].type == 19) for (uint32_t j = p->nd[OM_CIRCLE].par; j < p->nd[OM_CIRCLE].par + 4u && j < p->nex; j++) if (p->ex[j].node == OM_CIRCLE && p->ex[j].field == 0xc && !p->ex[j].live) { p->ex[j].v[1] = OM_LIVE; circle = 1; }
    if (!circle) { p->bad = "no pose for aiming all the way round"; return; }
    for (int i = 0; i < 9; i++) p->nd[0x1ed2 + i] = oc_leaf(OC_SLIDE, p->dir[0][oc_ord[i]]);
    oc_places(p, OC_SLIDE); p->nd[OC_SLIDE].n = 9; p->nd[OC_SLIDE].u.b.first = 0x1ed2;
    for (int g = 0; g < OC_GUNS && !p->bad; g++) { oc_sprint(p, oc_gun[g][1]); if (!p->bad) oc_sprint(p, oc_gun[g][2]); }
    for (int k = 0; k < 3 && !p->bad; k++) {   /* dive: start, in the air, landing */
        int node = OC_DIVE + k; if (!p->nblk) { p->bad = "no room for the dive"; return; }
        int at = p->blk[--p->nblk]; oc_places(p, node); OcNode *z = &p->nd[node];
        for (int i = 0; i < 9; i++) p->nd[at + i] = oc_leaf(node, p->dir[2 + k][oc_ord[i]]);
        z->type = 7; z->n = 9; z->u.b.flags = k == 1 ? 5 : 6; z->u.b.leaf = 4; z->u.b.first = (uint16_t)at; z->u.b.kind = k == 1 ? 1 : 6;
    }
    /* The run-ups gave away their children and parameters. An entry that still plays one crashed the server: a blend of type 8 without its
     * parameters has no list of places (0x25badec reads address 0; S21 FE, Resurgence, node 0x251 = sniper, 2026-12-22). One clip needs neither. */
    for (int g = 0; g < OC_GUNS && !p->bad; g++) if (run[g]) p->nd[oc_gun[g][0]] = oc_leaf(p->nd[oc_gun[g][0]].parent, run[g]);
    for (int k = 0; k < 3 && !p->bad; k++) if (oldc[k]) p->nd[old[k]] = oc_leaf(p->nd[old[k]].parent, oldc[k]);
}
/* Lying on the back and sides. 3.10 has it in full, switched off: choices of the states idle, crawl, start and stop with the
 * condition "stance 2 and stance 0", which is never true, and a pose for aiming all the way round (node 0x15, one frame per degree
 * between the aim and the body: 0 belly, 90 right side, 180 back, 270 left side) that gets the wrong live value (the ring angle of the
 * small aim corrections, 0..1). All of these clips are made around the aim: the model faces the view, the clip turns the body.
 * omni_lie keeps the direction of every player's body (head) from what each machine sees of them: a dive sets it to the
 * direction of the dive, it stays while the player lies still and turns with the view while they crawl. */
static struct { volatile uint64_t ci; double body, yaw; uint64_t t, dive; int lying; } om_lie[1024];
static const struct { uint16_t state, choice; int8_t side; } om_side[] = {   /* side: quarter turns of the aim against the body, -1 = every */
    { 187, 17, -1 }, { 263, 16, 0 }, { 263, 17, 2 }, { 263, 18, 3 }, { 263, 19, 1 }, { 367, 29, 0 }, { 367, 30, 2 }, { 367, 31, 4 }, { 367, 32, 3 }, { 367, 33, 4 }, { 367, 34, 1 }, { 370, 22, 0 }, { 370, 23, 2 } };
static struct { uint64_t at; int16_t state; int8_t side; } om_ch[256]; static volatile int om_nch;
static struct { uint32_t *at, bit; } om_bit[64]; static int om_nbit;
static uint32_t om_field(uint64_t ci, int f) {   /* what the conditions read: character info +0x12d35 + offset of the field */
    extern uint64_t rt_img_base; if (!*(volatile uint8_t *)(uintptr_t)(rt_img_base + 0xec57868)) return 0;
    uint32_t v; memcpy(&v, (void *)(uintptr_t)(ci + 0x12d35 + *(int32_t *)(uintptr_t)(rt_img_base + 0xec57868 + 0xb88 + 4 * f)), 4); return v;
}
static double om_turn(double a) { return a - 360.0 * __builtin_floor(a / 360.0 + 0.5); }   /* -180..180 */
static int omni_lie(uint64_t ci, double *angle, int start) {   /* start: the game picks a dive animation now. 1 = lying; angle = view against body, 0..360, + = the view is left of the head */
    int i = (int)((uint32_t)(ci >> 4) * 0x9e3779b1u >> 22), n = 0;
    for (; om_lie[i].ci != ci; i = (i + 1) & 1023) { if (!om_lie[i].ci && __sync_bool_compare_and_swap(&om_lie[i].ci, 0, ci)) break; if (++n == 1024) return 0; }
    uint64_t t = GetTickCount64(); double yaw = *(float *)(uintptr_t)(ci + 0x1352c), dt = (double)(t - om_lie[i].t) / 1000.0; om_lie[i].t = t; if (dt > 0.5) dt = 0.5;
    int prone = om_field(ci, 5) == OM_PRONE, dive = om_lie[i].dive && t - om_lie[i].dive < 2000; double b = om_lie[i].body;
    if (start && (!dive || start == 2)) { om_lie[i].dive = t; dive = 1; b = yaw + *(float *)(uintptr_t)(ci + 0x12a60); }   /* at the landing the direction is gone already */
    else if (dive && !prone) ;                            /* in the air: as it is */
    else if (!prone || !om_lie[i].lying) b = yaw;
    else if (*(int32_t *)(uintptr_t)(ci + 0x30c) > 0) {   /* crawling: the body goes with the view, on the nearest of the four sides */
        double a = om_turn(om_lie[i].yaw - b), w = 90.0 * __builtin_floor(a / 90.0 + 0.5) - a, m = 180.0 * dt; b = yaw - (a + (w > m ? m : w < -m ? -m : w)); }
    if (prone && !start) om_lie[i].dive = 0;
    om_lie[i].lying = prone || dive; om_lie[i].yaw = yaw; om_lie[i].body = b; *angle = om_turn(yaw - b); if (*angle < 0) *angle += 360.0;
    return om_lie[i].lying;
}
#if WZM_DEV
static void om_note(const char *what, uint64_t ci, int state, int side, double a) {   /* development: what the two hooks below decide */
    static volatile int nl; if (nl < 600 && __sync_fetch_and_add(&nl, 1) < 600) { fprintf(stderr, "[omni-lie] %llu %s ci %llx state %d side %d angle %.0f stance %u dive %u moving %d dir %.0f\n", (unsigned long long)GetTickCount64(), what, (unsigned long long)ci, state, side, a,
        om_field(ci, 5), om_field(ci, 0x63), *(int32_t *)(uintptr_t)(ci + 0x30c), *(float *)(uintptr_t)(ci + 0x12a60)); fflush(stderr); }
}
#else
#define om_note(...) ((void)0)
#endif
#if WZM_DEV
static void om_seen(int w, uint64_t ci) { static uint64_t l[2][64]; for (int i = 0; i < 64; i++) { if (l[w][i] == ci) return; if (!l[w][i]) { l[w][i] = ci; fprintf(stderr, "[omni-lie] %s runs for character info %llx\n", w ? "choice" : "aim", (unsigned long long)ci); fflush(stderr); return; } } }
#endif
/* rt_fn_hook 0x443db2c(pitch s0, yaw s1, body yaw s2, body pitch s3, out x0, x1): angles for the small aim corrections, called twice per
 * player and frame by the animation update (x25 = character info + 0x128e0, x26 = the player's blend tree). While lying the pose does the sideways part. */
int omni_aim_hook(Ctx *c) {
    OMNI_INSIDE; extern uint64_t rt_img_base; uint64_t lr = c->x[30], sv[31]; double a;
    if (inside || !omni_on || !omni_lying || (lr != rt_img_base + 0x44366d8 && lr != rt_img_base + 0x44366f4)) return 0;
    uint64_t ci = c->x[25] - 0x128e0;
#if WZM_DEV
    om_seen(0, ci);
#endif
    if (!omni_lie(ci, &a, 0)) return 0;
#if WZM_DEV
    { static uint64_t t0; if (GetTickCount64() - t0 > 700) { t0 = GetTickCount64(); om_note("aim", ci, 0, 0, a); } }
#endif
    memcpy(sv, c->x, sizeof sv); c->v[1].f[0] = c->v[2].f[0];
    inside = 1; rt_call(c, rt_img_base + 0x443db2c); memcpy(c->x, sv, sizeof sv);
    if (lr == rt_img_base + 0x44366f4) { c->x[0] = c->x[26]; c->x[1] = OM_LIVE; c->v[0].q = 0; c->v[0].f[0] = (float)a; rt_call(c, rt_img_base + 0x163413c); memcpy(c->x, sv, sizeof sv); }
    inside = 0; return 1;
}
/* rt_fn_hook 0x443a62c(x2 = character info, x3 = choice): do the conditions of this choice hold? 1 in x0 = take it. The choices are tried in order. */
int omni_choice_hook(Ctx *c) {
    int n = om_nch; if (!omni_on || !omni_lying || !n) return 0;
    uint64_t ch = c->x[3], ci = c->x[2]; int k = 0;
#if WZM_DEV
    om_seen(1, ci);
#endif
     while (k < n && om_ch[k].at != ch) k++;
    double a; if (k == n) return 0;
    if (om_ch[k].side == -4) { omni_lie(ci, &a, om_ch[k].state == 149 ? 2 : 1); om_note("dive", ci, om_ch[k].state, -4, a); return 0; }
    if (!omni_lie(ci, &a, 0) || om_field(ci, 5) != OM_PRONE) return 0;
    int q = (int)(a / 90.0 + 0.5) & 3, s = om_ch[k].side;
    if (s == -1 || s == q) om_note("choice", ci, om_ch[k].state, s, a);
    if (s == -1) { c->x[0] = 1; return 1; }                      /* the round pose fits every angle */
    if (s == -2) { if (om_ch[k].state == 187 || q) { c->x[0] = 0; return 1; } return 0; }   /* an ordinary prone choice: only on the belly */
    if (!q) return 0;                                             /* on the belly 3.10's own crawl for the weapon */
    c->x[0] = s == q || (s == 2 && om_ch[k].state == 370); return 1;   /* no stop for the sides: the one for the back */
}
static void om_choices(uint64_t set, int on) {   /* let the game look at the switched off choices: bits in the list for "stance 2" */
    if (!on) { omni_lying = 0; om_nch = 0; for (int i = 0; i < om_nbit; i++) if (oc_ok((uint64_t)(uintptr_t)om_bit[i].at, 4)) *om_bit[i].at &= ~om_bit[i].bit; om_nbit = 0; return; }
    uint64_t s0 = *(uint64_t *)(uintptr_t)(set + 0x18); int n = 0; om_nbit = 0;
    static const uint16_t st[] = { 187, 263, 367, 370 };
    for (int k = 0; k < 4; k++) {
        uint64_t q = s0 + 0x78ull * st[k], al = *(uint64_t *)(uintptr_t)(q + 8), sel = *(uint64_t *)(uintptr_t)(q + 0x70); uint32_t na = *(uint32_t *)(uintptr_t)(q + 0x10); if (na > 200 || !oc_ok(al, 0x68ull * na) || !oc_ok(sel, 0x30)) return;
        int nf = *(uint8_t *)(uintptr_t)(sel + 0x25); uint64_t tb = *(uint64_t *)(uintptr_t)(sel + 0x28); uint32_t *bits = NULL; if (!oc_ok(tb, 16ull * nf)) return;
        for (int i = 0; i < nf; i++) if (*(uint16_t *)(uintptr_t)(tb + 16ull * i + 0xa) == 5) { uint64_t l = *(uint64_t *)(uintptr_t)(tb + 16ull * i); if (oc_ok(l, 48)) bits = (uint32_t *)(uintptr_t)*(uint64_t *)(uintptr_t)(l + 16 * OM_PRONE); }
        if (!oc_ok((uint64_t)(uintptr_t)bits, (na + 31) / 32 * 4)) return;
        for (uint32_t i = 0; i < na && n < 256; i++) {
            int side = -3; for (int j = 0; j < (int)(sizeof om_side / sizeof om_side[0]); j++) if (om_side[j].state == st[k] && om_side[j].choice == i) side = om_side[j].side;
            uint32_t b = 1u << (31 - i % 32); if (side == -3 && (bits[i / 32] & b)) side = st[k] == 187 && i == 10 ? -3 : -2;   /* 10 = something in the other hand */
            if (side == -3) continue;
            if ((!(bits[i / 32] & b) || side >= -1) && om_nbit < 64) { om_bit[om_nbit].at = &bits[i / 32]; om_bit[om_nbit++].bit = b; bits[i / 32] |= b; }   /* side >= -1: off in 3.10, so a set bit is ours from the match before */
            om_ch[n].at = al + 0x68ull * i; om_ch[n].state = (int16_t)st[k]; om_ch[n++].side = (int8_t)side;
        }
    }
    for (int k = 149; k <= 151; k++) {                           /* dive: start, in the air, landing */
        uint64_t q = s0 + 0x78ull * k, al = *(uint64_t *)(uintptr_t)(q + 8); uint32_t na = *(uint32_t *)(uintptr_t)(q + 0x10);
        for (uint32_t i = 0; i < na && n < 256; i++) { om_ch[n].at = al + 0x68ull * i; om_ch[n].state = (int16_t)k; om_ch[n++].side = -4; }
    }
    om_nch = n; omni_lying = 1; fprintf(stderr, "[omni] lying on the back and sides: %d choices, %d switched on\n", n, om_nbit); fflush(stderr);
}
static uint64_t oc_sig(const OcNode *n) {   /* the parts of the tree this code knows, without addresses */
    static const uint16_t r[2][2] = { { 0x238, 0x2d8 }, { 0xf37, 0x163b } }; uint64_t h = 0xcbf29ce484222325ull;
    for (int k = 0; k < 2; k++) for (int i = r[k][0]; i < r[k][1]; i++) { const uint8_t *q = (const uint8_t *)&n[i]; int l = n[i].type == 7 || n[i].type == 8 ? 16 : 8; for (int j = 0; j < l; j++) h = (h ^ q[j]) * 0x100000001b3ull; }
    return h;
}
static uint64_t oc_header(int t) {
    extern uint64_t rt_img_base; uint64_t h = *(volatile uint64_t *)(uintptr_t)(rt_img_base + (t ? 0x6e3f148 : 0x6e3f758));
    if (!oc_ok(h, 0x58) || *(uint16_t *)(uintptr_t)(h + 0x52) != 0xa) return 0;
    uint32_t nn = *(uint32_t *)(uintptr_t)h; if (nn < 0x1ed2 + 9 || nn > OC_NODES || !oc_ok(h + 0x58, 16ull * nn)) return 0;
    return h;
}
static int oc_tree_is(int t, uint64_t h) { return oc_tr[t].hdr == h && !memcmp((void *)(uintptr_t)(h + 0x58 + 16ull * OC_SLIDE), &oc_tr[t].nd1[OC_SLIDE], 16); }
static void oc_tree_put(int t, int back) {   /* write the difference between the old and the new tree */
    uint64_t h = oc_tr[t].hdr; OcNode *n = (OcNode *)(uintptr_t)(h + 0x58); OcPar *x = (OcPar *)(uintptr_t)*(uint64_t *)(uintptr_t)(h + 0x18);
    const OcNode *from = back ? oc_tr[t].nd1 : oc_tr[t].nd0, *to = back ? oc_tr[t].nd0 : oc_tr[t].nd1; const OcPar *xf = back ? oc_tr[t].ex1 : oc_tr[t].ex0, *xt = back ? oc_tr[t].ex0 : oc_tr[t].ex1; int a = 0, b = 0;
    for (uint32_t i = 0; i < oc_tr[t].nex; i++) if (memcmp(&xf[i], &xt[i], sizeof *xt)) { x[i] = xt[i]; b++; }
    for (int i = (int)oc_tr[t].nn - 1; i >= 0; i--) if (memcmp(&from[i], &to[i], sizeof *to)) { n[i] = to[i]; a++; }   /* children before their parents */
    fprintf(stderr, "[omni] player animations %s, %s: %d nodes, %d parameters\n", t ? "(second tree)" : "(first tree)", back ? "put back" : "now cover every direction", a, b); fflush(stderr);
}
static int oc_tree_make(int t, uint64_t h) {   /* 1 = the new tree is worked out (nd1, ex1), nothing is written yet */
    static uint64_t said; uint64_t xa = *(uint64_t *)(uintptr_t)(h + 0x18), xe = *(uint64_t *)(uintptr_t)(h + 0x20); uint32_t nex = xe > xa && xe - xa < 1 << 22 ? (uint32_t)((xe - xa) / 24) : 0;
    const OcNode *n = (const OcNode *)(uintptr_t)(h + 0x58); uint64_t sig = oc_sig(n);
    uint32_t nn = *(uint32_t *)(uintptr_t)h; static uint64_t seen[2]; static int bad[2];   /* a tree that is still being loaded: wait, take it only when it was complete 0.5 s ago too */
    if (sig != 0x550d631e9a984fb1ull || nex < 5000 || !oc_ok(xa, 24ull * nex)) {
        extern int rt_in_frontend(void); seen[t] = 0; if (++bad[t] >= 20 && said != h && !rt_in_frontend() /* the menu has a smaller tree */) { said = h; fprintf(stderr, "[omni] unknown animation tree (%016llx, %u parameters): the rule keeps 3.10's animations\n", (unsigned long long)sig, nex); fflush(stderr); }
        return 0;
    }
    bad[t] = 0; if (seen[t] != h) { seen[t] = h; return 0; }
    if (!oc_tr[t].nd0) { oc_tr[t].nd0 = malloc(16ull * OC_NODES); oc_tr[t].nd1 = malloc(16ull * OC_NODES); oc_tr[t].ex0 = malloc(24ull * 200000); oc_tr[t].ex1 = malloc(24ull * 200000); }
    if (!oc_tr[t].nd0 || !oc_tr[t].nd1 || !oc_tr[t].ex0 || !oc_tr[t].ex1 || nex > 200000) return 0;
    memcpy(oc_tr[t].nd0, n, 16ull * nn); memcpy(oc_tr[t].nd1, n, 16ull * nn); memcpy(oc_tr[t].ex0, (void *)(uintptr_t)xa, 24ull * nex); memcpy(oc_tr[t].ex1, (void *)(uintptr_t)xa, 24ull * nex);
    static OcPlan p; memset(&p, 0, sizeof p); p.nd = oc_tr[t].nd1; p.ex = oc_tr[t].ex1; p.nex = nex; p.nn = nn;
    for (int k = 0; k < 5; k++) for (int d = 1; d < 10; d++) if (oc_dirs[k][d]) {
        const char *c = oc_dirs[k][d]; for (int i = 0; i < OC_NEW; i++) if (!strcmp(oc_new[i].clip, c)) { c = oc_new[i].slot; break; }
        if (!(p.dir[k][d] = oc_find(oc_fnv(c)))) return 0;   /* not loaded (yet) */
    }
    oc_plan(&p); if (p.bad) { if (said != h) { said = h; fprintf(stderr, "[omni] animation tree: %s\n", p.bad); fflush(stderr); } return 0; }
    oc_tr[t].hdr = h; oc_tr[t].nex = nex; oc_tr[t].nn = nn; return 1;   /* oc_blend writes it */
}
static uint32_t oc_set_id, oc_set_n;   /* for the log: upper half of the entries found and how many. 0xa in multiplayer, 0xc in Resurgence, the same nodes in both */
static int oc_collect(uint64_t set) {   /* the states' entries: run-up, markers, juggernaut and dives to the blends above. Only the list, 0 = this set has none */
    static const uint16_t st[] = { 149, 150, 151, 358, 361, 362, 367 }; uint64_t s0 = *(uint64_t *)(uintptr_t)(set + 0x18); int mixed = 0; oc_nent = 0; oc_ent_set = set; oc_set_id = oc_set_n = 0;
    if (*(uint32_t *)(uintptr_t)(set + 0x20) != 453 || !oc_ok(s0, 453 * 0x78)) return 0;
    for (int k = 0; k < 7; k++) {
        uint64_t q = s0 + 0x78ull * st[k], al = *(uint64_t *)(uintptr_t)(q + 8); uint32_t na = *(uint32_t *)(uintptr_t)(q + 0x10); if (na > 200 || !oc_ok(al, 0x68ull * na)) continue;
        for (uint32_t i = 0; i < na; i++) {
            uint64_t e = *(uint64_t *)(uintptr_t)(al + 0x68ull * i + 8); uint32_t c = *(uint32_t *)(uintptr_t)(al + 0x68ull * i + 0x10); if (c > 200 || !c || !oc_ok(e, 0x20ull * c)) continue;
            for (uint32_t j = 0; j < c; j++) {
                uint32_t v = *(uint32_t *)(uintptr_t)(e + 0x20ull * j + 0x10), m = v & 0xffff, w = 0;
                if (st[k] == 149 && m >= 0x2f3c && m <= 0x2f3f) w = OC_DIVE;                /* not the melee and sword dives */
                else if (st[k] == 150 && m >= 0x2f37 && m <= 0x2f39) w = OC_DIVE + 1;
                else if (st[k] == 151 && m >= 0x2f32 && m <= 0x2f34) w = OC_DIVE + 2;
                else if (st[k] == 358 && m >= OC_DIVE && m <= OC_DIVE + 2) w = OC_SLIDE;
                else if (st[k] > 358) { if (m == 0x238 || m == 0x239) w = 0x240; else if (m == 0x254) w = 0x258; else for (int g = 0; g < OC_GUNS; g++) if (m == oc_gun[g][0]) w = oc_gun[g][1]; }
                if (w && !oc_nent) oc_set_id = v >> 16; else if (w && v >> 16 != oc_set_id) mixed = 1;
                if (w && oc_nent < 256) { oc_ent[oc_nent].at = e + 0x20ull * j + 0x10; oc_ent[oc_nent].was = v; oc_ent[oc_nent].now = (v & 0xffff0000) | w; oc_nent++; }
            }
        }
    }
    oc_set_n = oc_nent; if (mixed || oc_nent != 63) oc_nent = 0;   /* not the set this code knows: change nothing */
    return oc_nent;
}
static int oc_redirect(uint64_t set) {   /* 0 = the set was unloaded or filled again since oc_collect: nothing is written, the next tick starts over */
    int ok = oc_nent && oc_ent_set == set && oc_asset(0x4bb2595e0c16a636ull, 105) == set;
    for (int i = 0; ok && i < oc_nent; i++) ok = oc_ok(oc_ent[i].at, 4) && *(volatile uint32_t *)(uintptr_t)oc_ent[i].at == oc_ent[i].was;
    if (!ok) { fprintf(stderr, "[omni] the animation set at %llx changed meanwhile, trying again\n", (unsigned long long)set); fflush(stderr); oc_nent = 0; return 0; }
    for (int i = 0; i < oc_nent; i++) *(volatile uint32_t *)(uintptr_t)oc_ent[i].at = oc_ent[i].now;
    fprintf(stderr, "[omni] %d animation entries point to them (number %x, set at %llx)\n", oc_nent, oc_set_id, (unsigned long long)set); fflush(stderr); return 1;
}
static int oc_redirected(uint64_t set) { return oc_nent && oc_ent_set == set && oc_ok(oc_ent[0].at, 4) && *(uint32_t *)(uintptr_t)oc_ent[0].at == oc_ent[0].now; }
static void oc_blend(int on) {   /* on = the rule is on and every new clip is in place; off = in the menu with the rule off */
    uint64_t set = oc_asset(0x4bb2595e0c16a636ull, 105), h[2] = { oc_header(0), oc_header(1) }; if (set && !oc_ok(set, 0x28)) set = 0;
    if (on) {
        /* All or nothing, in one go: both trees ready and the set's entries found, then the entries, then the trees. With new trees and old
         * entries the players keep starting run-ups that are not there any more. */
        int n = 0, ok = 0, put[2] = { 0, 0 }, red; if (!set) return;
        if (!(red = oc_redirected(set)) && !oc_collect(set)) {
            extern int rt_in_frontend(void); static uint64_t said; if (said != set && !rt_in_frontend()) { said = set; fprintf(stderr, "[omni] unknown animation set (%u states, %u entries, number %x): the rule keeps 3.10's animations\n", *(uint32_t *)(uintptr_t)(set + 0x20), oc_set_n, oc_set_id); fflush(stderr); }
            return;
        }
        for (int t = 0; t < 2; t++) if (h[t]) { n++; if (oc_tree_is(t, h[t])) ok++; else if (oc_tree_make(t, h[t])) { ok++; put[t] = 1; } }
        if (n && n == ok) {
            if (!red) { if (!oc_redirect(set)) return; omni_lying = 0; om_nch = om_nbit = 0; }
            for (int t = 0; t < 2; t++) if (put[t]) oc_tree_put(t, 0);
            if (!red) om_choices(set, 1);
        }
        static int wait; if (n && n == ok) wait = 0; else if (++wait == 60) { fprintf(stderr, "[omni] the new directions are not in use yet: %d animation trees, %d ready\n", n, ok); fflush(stderr); }
        return;
    }
    if (omni_lying) { if (!set || !oc_redirected(set)) om_nbit = 0; om_choices(set, 0); }
    if (oc_nent) { if (set && oc_redirected(set)) for (int i = 0; i < oc_nent; i++) *(volatile uint32_t *)(uintptr_t)oc_ent[i].at = oc_ent[i].was; oc_nent = 0; }
    for (int t = 0; t < 2; t++) if (oc_tr[t].hdr) { if (h[t] && oc_tree_is(t, h[t])) oc_tree_put(t, 1); oc_tr[t].hdr = 0; }
}
/* [w452] BO6 weapon animations (2026-12-19). w452_anims.bin (OMC2 as above, made by tools/weapons452/anim452.py from Luka's 4.5.2
 * files; never in git or in a build) and w452_anims.txt, lines "<weapon> <3.10 clip> <BO6 clip>" grouped by weapon, next to wzm.exe
 * or in files/zone. A listed weapon (asset type 60) gets its own copy of its animation package (WeaponDef +0xb0, type 97: 0x6a8 bytes, clip
 * tables at +8 / +0x10 / +0x18 of 0x18d8 / 0x1268 / 0x10c0 bytes) in which each listed 3.10 clip is replaced by a new header with
 * the BO6 motion (name, notifies and kind of clip stay the 3.10 clip's); the 3.10 guns that share the package keep their clips.
 * Checked every 0.5 s, so a weapon that is loaded again is done again.
 * Hand markers (2026-12-20): ik_out / ik_in / fingers_out / fingers_in say when a hand lets go of the gun and takes it again. With the
 * 3.10 clip's own ones the hand stayed on the gun while BO6's motion reloads (AMR Mod 4, empty: the magazine moved by itself). The file's
 * "W4N1" block (animnotes.py) has BO6's, they replace the 3.10 clip's hand markers; sounds and the rest stay. WZM_W452_HANDS=0: off.
 * Times (2026-12-20): the package's table at +0x20 (328 times in ms, u16: reload, magazine in, draw, sprint out ...) was the MWII
 * template's, so BO6's clips ran at its speed. w452_times.txt (w4times.py), lines "<weapon> <list 0/1> <slot>=<ms> ...", has BO6's;
 * they go into the weapon's own copy. WZM_W452_TIMES=0: off.
 * Stages and sounds (2026-12-20): a "W4N2" block also has BO6's reload checkpoints, full magazine, swim and camera shake markers (names
 * 16 to 22). 3.10's sounds stay (BO6's are not in 3.10) but move to the times of BO6's sounds: lines "@<3.10 clip> <BO6 clip>
 * <how many markers> <marker>=<1/10000> ..." of w452_times.txt. WZM_W452_SOUNDS=0: off.
 * BO6's own sounds (2026-12-20): with the sound zone wzm_bo6_snd (sndconv.py) and w452_sounds.bin the clips start BO6's sounds at BO6's times
 * instead. A sound marker is the text "ps_<sound>"; its number comes from the zone's clips wzm_bo6_snd_NN, whose markers are these texts
 * (name i = marker i % per of clip i / per). Without the zone the lines above stay in use. WZM_W452_OWNSND=0: off.
 * Slots and attachments (2026-12-20): w452_lists.bin (w4lists.py) has slots by number where the clip names gave the wrong one, and BO6's
 * table "with this attachment use that list" (WeaponDef +0x2b50 count, +0x2b58 rows of 48 bytes: extended and small magazines, grips,
 * stocks); BO6 guns had the MWII template's, whose rows fit its own attachments. WZM_W452_LISTS=0: none, WZM_W452_ROWS=0: no attachments.
 * Dual weapons (2026-12-20): katanas, sais, nunchaku and Keene's weapon have a list per hand (+0xb8 right, +0xc0 left, +0xd0 / +0xd8 the same
 * for the second list; rows +0x20 left, +0x28 right). These come whole from w452_lists.bin ("W4L2"), never by clip name: both hands
 * have the same 3.10 clips in places but not the same BO6 ones. WZM_W452_DUAL=0: off. */
#if !defined(WZM_OMNI_NATIVE) || defined(W4A_OPEN)
#define W4A_ON 1
#else
#define W4A_ON 0   /* the phone library without the guns leaves all of it out */
#endif
#if W4A_ON
enum { W4A_MAX = 16384, W4A_GUNS = 256, W4A_HANDS = 16, W4A_NAMES = 23, W4A_TIMES = 328 };
/* The packages of a WeaponDef that get BO6's clips (2026-12-20): +0xb0 the gun's own, +0xc8 the second one (the M4's base clips:
 * idle, walk, sprint, draw; BO6 guns showed the MWII idle and walk of it). WZM_W452_PKG2=0: only the first. */
enum { W4A_PKGS = 6 };
static const uint32_t w4a_pkgs[W4A_PKGS] = { 0xb0, 0xc8, 0xb8, 0xc0, 0xd0, 0xd8 };   /* from 2 on: one hand of a dual weapon */
static struct { uint64_t hash; uint8_t h[OC_HDR]; uint32_t nt, nn; } *w4a_clip; static int w4a_n;   /* nt = first hand marker + 1 (0 = not known), nn = how many */
static struct { uint32_t name; float t; } *w4a_note; static uint32_t w4a_nnote;
static struct { uint64_t clip; uint8_t name, at; } *w4a_ref; static uint32_t w4a_nref;   /* 3.10 clips whose marker number `at` is hand marker `name` */
static struct { uint64_t gun, from; int clip, snd; } *w4a_map; static int w4a_nm;
static struct { uint64_t gun, def, pkg; int used, tries; } w4a_done[W4A_PKGS][W4A_GUNS]; static int w4a_nd[W4A_PKGS];
static struct { uint64_t gun; int second; uint16_t ms[W4A_TIMES]; } *w4a_time; static int w4a_nt;   /* ms 0 = the template's stays */
static struct { uint64_t from, clip; uint32_t at; int n0, n; } *w4a_snd; static int w4a_ns;   /* marker times of a 3.10 clip that shows a BO6 clip */
static struct { uint8_t i; float t; } *w4a_st; static uint32_t w4a_nst;
static const uint8_t *w4a_lb, **w4a_list; static uint32_t w4a_nl; static struct { uint64_t gun; const uint8_t *d; } w4a_row[W4A_GUNS]; static int w4a_nr;
static void *w4a_mem(size_t n) {   /* small pieces that stay for good: VirtualAlloc gives whole pages */
    static uint8_t *b; static size_t left; n = (n + 15) & ~(size_t)15;
    if (n > left) { size_t w = n > 1 << 20 ? n : 1 << 20; uint8_t *m = VirtualAlloc(NULL, w, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!m) return NULL; b = m; left = w; }
    uint8_t *r = b; b += n; left -= n; return r;
}
#ifndef W4A_OPEN
static FILE *w4a_open(const char *n) {
    FILE *f = fopen(n, "rb"); char z[300];
    if (!f) { snprintf(z, sizeof z, "fs/storage/emulated/0/Android/data/com.activision.callofduty.wzm310x/files/zone/%s", n); f = fopen(z, "rb"); }
    return f;
}
#else
#define w4a_open W4A_OPEN
#endif
static void w4a_hands(const uint8_t *d, long p, long sz) {   /* the W4N1 / W4N2 block at d + p */
    const char *off = getenv("WZM_W452_HANDS"); uint32_t n, m, k; if ((off && *off == '0') || p + 8 > sz || (memcmp(d + p, "W4N1", 4) && memcmp(d + p, "W4N2", 4))) return;
    memcpy(&n, d + p + 4, 4); p += 8; if (n > 4096 || p + 16 * (long)n + 4 > sz || !(w4a_ref = calloc(n + 1, sizeof *w4a_ref))) return;
    for (uint32_t i = 0; i < n; i++, p += 16) if (d[p + 8] < W4A_NAMES) { memcpy(&w4a_ref[w4a_nref].clip, d + p, 8); w4a_ref[w4a_nref].name = d[p + 8]; w4a_ref[w4a_nref++].at = d[p + 9]; }
    memcpy(&m, d + p, 4); p += 4; if (!(w4a_note = malloc((size_t)(sz - p) + 8))) return;
    int c = 0; for (uint32_t i = 0; i < m && p + 12 <= sz; i++) {
        uint64_t h; memcpy(&h, d + p, 8); memcpy(&k, d + p + 8, 4); p += 12; if (k > 64 || p + 8 * (long)k > sz) break;
        int j = 0; while (j < w4a_n && (w4a_clip[j].hash & ~(1ull << 63)) != (h & ~(1ull << 63))) j++;
        if (j < w4a_n) { w4a_clip[j].nt = w4a_nnote + 1; w4a_clip[j].nn = k; memcpy(w4a_note + w4a_nnote, d + p, 8 * k); w4a_nnote += k; c++; }
        p += 8 * (long)k;
    }
    fprintf(stderr, "[w452] hand markers: %d BO6 clips, %u markers\n", c, w4a_nnote); fflush(stderr);
}
static int w4a_mark(uint8_t *h, int clip) {   /* h = new header that points at the 3.10 clip's markers (+0x20, 32 bytes each, +0x6f how many): gives it a list with BO6's hand markers; 1 = done */
    static uint32_t id[W4A_NAMES]; static int have; if (!w4a_clip[clip].nt || !w4a_nref) return 0;
    if (have < W4A_NAMES) {   /* script string ids of the names; they are loaded with the clips and stay for the match */
        for (uint32_t i = 0; i < w4a_nref; i++) {
            if (id[w4a_ref[i].name]) continue;
            uint64_t a = oc_find(w4a_ref[i].clip); if (!a || *(volatile uint8_t *)(uintptr_t)(a + 0x6f) <= w4a_ref[i].at) continue;
            uint64_t l = *(volatile uint64_t *)(uintptr_t)(a + 0x20) + 32ull * w4a_ref[i].at; if (!oc_ok(l, 4)) continue;
            if ((id[w4a_ref[i].name] = *(volatile uint32_t *)(uintptr_t)l)) have++;
        }
        for (int k = 0; k < W4A_HANDS; k++) if (!id[k]) return 0;   /* a missing stage name only leaves that 3.10 marker as it is */
    }
    uint64_t l; memcpy(&l, h + 0x20, 8); int n0 = h[0x6f], n = 0; uint32_t nn = w4a_clip[clip].nn, j = 0; const uint8_t *o = (const uint8_t *)(uintptr_t)l;
    if (n0 && !oc_ok(l, 32u * n0)) return 0;
    if (n0 + nn > 255 || !(n0 + nn)) return 0;
    uint8_t *q = w4a_mem(32 * (n0 + nn) + 32); if (!q) return 0;
    for (int i = 0; i <= n0; i++) {   /* both lists are in order of time; the last one ("end", 1.0) stays last */
        uint32_t s = 0; float t = 2; if (i < n0) { memcpy(&s, o + 32 * i, 4); memcpy(&t, o + 32 * i + 4, 4); }
        for (; j < nn && w4a_note[w4a_clip[clip].nt - 1 + j].t <= t; j++) { uint32_t v = w4a_note[w4a_clip[clip].nt - 1 + j].name; if (v >= W4A_NAMES || !id[v]) continue; memcpy(q + 32 * n, &id[v], 4); memcpy(q + 32 * n++ + 4, &w4a_note[w4a_clip[clip].nt - 1 + j].t, 4); }
        int hand = 0; if (s) for (int k = 0; k < W4A_NAMES; k++) hand |= s == id[k];
        if (i < n0 && !hand) memcpy(q + 32 * n++, o + 32 * i, 32);
    }
    l = (uint64_t)(uintptr_t)q; memcpy(h + 0x20, &l, 8); h[0x6f] = (uint8_t)n; return 1;
}
static int w4a_sound(uint8_t *h, int snd) {   /* h points at the 3.10 clip's markers: gives it a copy with the sounds at BO6's times, in order again; 1 = done */
    uint64_t l; memcpy(&l, h + 0x20, 8); int n = h[0x6f]; if (n != w4a_snd[snd].n0 || !n || !oc_ok(l, 32u * n)) return 0;
    uint8_t *q = w4a_mem(32 * n), r[32]; if (!q) return 0;
    memcpy(q, (void *)(uintptr_t)l, 32 * n);
    for (int i = 0; i < w4a_snd[snd].n; i++) { uint8_t k = w4a_st[w4a_snd[snd].at + i].i; if (k < n) memcpy(q + 32 * k + 4, &w4a_st[w4a_snd[snd].at + i].t, 4); }
    for (int i = 1; i < n; i++) {
        float t, u; memcpy(r, q + 32 * i, 32); memcpy(&t, r + 4, 4); int j = i;
        for (; j; j--) { memcpy(&u, q + 32 * (j - 1) + 4, 4); if (u <= t) break; memcpy(q + 32 * j, q + 32 * (j - 1), 32); }
        memcpy(q + 32 * j, r, 32);
    }
    l = (uint64_t)(uintptr_t)q; memcpy(h + 0x20, &l, 8); return 1;
}
static struct { uint32_t at, n; } *w4a_own;   /* per BO6 clip: its sounds in w4a_os */
static struct { uint32_t name; float t; } *w4a_os; static uint32_t w4a_osn, w4a_osper;   /* how many names, names per carrier clip */
static uint32_t w4a_osid(uint32_t name) {   /* script string number of a sound marker's text, 0 = its zone is not loaded */
    char c[32]; snprintf(c, sizeof c, "wzm_bo6_snd_%02u", name / w4a_osper); uint64_t a = oc_find(oc_fnv(c)); uint32_t k = name % w4a_osper;
    if (!a || !oc_ok(a, OC_HDR) || *(volatile uint8_t *)(uintptr_t)(a + 0x6f) <= k) return 0;
    uint64_t l = *(volatile uint64_t *)(uintptr_t)(a + 0x20) + 32ull * k; return oc_ok(l, 4) ? *(volatile uint32_t *)(uintptr_t)l : 0;
}
static int w4a_ours(uint8_t *h, int clip, int snd) {   /* h points at the 3.10 clip's markers: its sounds (the markers line snd moves, -1 = none) go, BO6's come in; 1 = done */
    if (!w4a_own || !w4a_own[clip].n) return 0;
    uint64_t l; memcpy(&l, h + 0x20, 8); int n0 = h[0x6f], n = 0, put = 0, nn = (int)w4a_own[clip].n; const uint8_t *o = (const uint8_t *)(uintptr_t)l;
    if ((n0 && !oc_ok(l, 32u * n0)) || (snd >= 0 && w4a_snd[snd].n0 != n0) || n0 + nn > 255) return 0;
    uint8_t drop[256] = { 0 }; if (snd >= 0) for (int i = 0; i < w4a_snd[snd].n; i++) drop[w4a_st[w4a_snd[snd].at + i].i] = 1;
    uint8_t *q = w4a_mem(32 * (n0 + nn) + 32); if (!q) return 0;
    for (int i = 0, j = 0; i <= n0; i++) {   /* both lists are in order of time; "end" (1.0) stays last */
        float t = 2; if (i < n0) memcpy(&t, o + 32 * i + 4, 4);
        for (; j < nn && w4a_os[w4a_own[clip].at + j].t <= t; j++) {
            uint32_t v = w4a_osid(w4a_os[w4a_own[clip].at + j].name); if (!v) return 0;
            memset(q + 32 * n, 0, 32); memcpy(q + 32 * n, &v, 4); memcpy(q + 32 * n++ + 4, &w4a_os[w4a_own[clip].at + j].t, 4); put++;
        }
        if (i < n0 && !drop[i]) memcpy(q + 32 * n++, o + 32 * i, 32);
    }
    if (!put) return 0;
    l = (uint64_t)(uintptr_t)q; memcpy(h + 0x20, &l, 8); h[0x6f] = (uint8_t)n; return 1;
}
static uint64_t w4a_name(const char *s) { return s[0] == '#' ? strtoull(s + 1, NULL, 16) : oc_fnv(s); }   /* #hash = a clip whose name is not known */
static void w4a_times(void) {
    enum { SND = 8192, ST = 65536 }; const char *so = getenv("WZM_W452_SOUNDS"); int sounds = !(so && *so == '0');
    const char *e = getenv("WZM_W452_TIMES"); if (e && *e == '0') return;
    FILE *f = w4a_open("w452_times.txt"); if (!f) return;
    enum { LINE = 8192 }; char *l = malloc(LINE), a[120], b[120]; int n = 0; if (l) w4a_time = calloc(2 * W4A_GUNS, sizeof *w4a_time);
    if (sounds) { w4a_snd = calloc(SND, sizeof *w4a_snd); w4a_st = calloc(ST, sizeof *w4a_st); }
    if (w4a_time) while (w4a_nt < 2 * W4A_GUNS && fgets(l, LINE, f)) {
        int sec, at = 0;
        if (l[0] == '@') {
            int n0; if (!w4a_snd || !w4a_st || w4a_ns == SND || sscanf(l + 1, "%119s %119s %d%n", a, b, &n0, &at) < 3 || !at) continue;
            w4a_snd[w4a_ns].from = w4a_name(a); w4a_snd[w4a_ns].clip = w4a_name(b); w4a_snd[w4a_ns].n0 = n0; w4a_snd[w4a_ns].at = w4a_nst;
            for (char *p = l + 1 + at, *q; *p && w4a_nst < ST; p = q) {
                long i = strtol(p, &q, 10); if (q == p || *q != '=') break;
                p = q + 1; long t = strtol(p, &q, 10); if (q == p) break;
                if (i >= 0 && i < 256 && t >= 0 && t < 10000) { w4a_st[w4a_nst].i = (uint8_t)i; w4a_st[w4a_nst++].t = (float)t / 10000; w4a_snd[w4a_ns].n++; }
            }
            w4a_ns++; continue;
        }
 if (l[0] == '#' || sscanf(l, "%119s %d%n", a, &sec, &at) < 2 || !at || (unsigned)sec > 1) continue;
        w4a_time[w4a_nt].gun = oc_fnv(a); w4a_time[w4a_nt].second = sec;
        for (char *p = l + at; *p;) {
            char *q; long s = strtol(p, &q, 10); if (q == p || *q != '=') break;
            p = q + 1; long ms = strtol(p, &q, 10); if (q == p) break;
            p = q; if (s >= 0 && s < W4A_TIMES && ms > 0 && ms < 60000) { w4a_time[w4a_nt].ms[s] = (uint16_t)ms; n++; }
        }
        w4a_nt++;
    }
    free(l); fclose(f); fprintf(stderr, "[w452] times: %d values for %d lists, sounds of %d clips\n", n, w4a_nt, w4a_ns); fflush(stderr);
}
static void w4a_lists(void) {
    const char *e = getenv("WZM_W452_LISTS"); if (e && *e == '0') return;
    FILE *f = w4a_open("w452_lists.bin"); if (!f) return;
    fseek(f, 0, SEEK_END); long sz = ftell(f), p = 8; fseek(f, 0, SEEK_SET); uint8_t *d = sz > 12 ? malloc((size_t)sz) : NULL; uint32_t n, m; uint16_t a, b;
    int ok = d && fread(d, 1, (size_t)sz, f) == (size_t)sz && !memcmp(d, "W4L2", 4); fclose(f); if (!ok) { free(d); return; }
    memcpy(&n, d + 4, 4); if (n > 8192 || !(w4a_list = calloc(n + 1, sizeof *w4a_list))) { free(d); return; }
    for (uint32_t i = 0; i < n; i++) { if (p + 12 > sz) goto bad; memcpy(&a, d + p + 8, 2); memcpy(&b, d + p + 10, 2); w4a_list[i] = d + p; p += 12 + 10L * a + 4L * b; }
    if (p + 4 > sz) goto bad;
    memcpy(&m, d + p, 4); p += 4;
    for (uint32_t i = 0; i < m && i < W4A_GUNS; i++) {
        if (p + 22 > sz) goto bad;   /* gun, a list per package (w4a_pkgs), rows */
        memcpy(&w4a_row[i].gun, d + p, 8); w4a_row[i].d = d + p + 8; memcpy(&a, d + p + 20, 2); p += 22;
        for (int r = 0; r < a; r++) { if (p + 10 > sz) goto bad; memcpy(&b, d + p + 8, 2); p += 10 + 20L * b; if (p > sz) goto bad; }
        w4a_nr = (int)i + 1;
    }
    w4a_lb = d; w4a_nl = n; fprintf(stderr, "[w452] lists: %u lists, %d weapons\n", n, w4a_nr); fflush(stderr); return;
bad: w4a_nr = 0; w4a_nl = 0; free(d); fprintf(stderr, "[w452] w452_lists.bin is broken, not used\n"); fflush(stderr);
}
static int *w4a_hash; enum { W4A_HB = 1 << 16 };   /* clip name hash -> clip number + 1 */
static int w4a_find(uint64_t h) {
    h &= ~(1ull << 63); if (!w4a_hash) return -1;
    for (uint32_t i = (uint32_t)(h ^ h >> 32) & (W4A_HB - 1); w4a_hash[i]; i = (i + 1) & (W4A_HB - 1)) if ((w4a_clip[w4a_hash[i] - 1].hash & ~(1ull << 63)) == h) return w4a_hash[i] - 1;
    return -1;
}
/* header of BO6 clip `clip` for a slot that holds the 3.10 clip at a: name, notifies and kind of clip stay the 3.10 clip's */
static uint8_t *w4a_head(uint64_t a, int clip, int snd, int *kind, int *hands, int *sounds) {
    const uint8_t *o = (const uint8_t *)(uintptr_t)a; uint8_t *h = w4a_mem(OC_HDR); if (!h) return NULL;
    memcpy(h, w4a_clip[clip].h, OC_HDR);
    if ((h[0x64] ^ o[0x64]) & 1) { ++*kind; h[0x64] ^= 1; }   /* the loop bit stays the 3.10 clip's (its walk / sprint loops have none, BO6's do) */
    memcpy(h, o, 0x10); memcpy(h + 0x20, o + 0x20, 8); h[0x6f] = o[0x6f]; memcpy(h + 0x70, o + 0x70, 4);
    if (snd < 0) { uint64_t f = *(const uint64_t *)o & ~(1ull << 63), c = w4a_clip[clip].hash & ~(1ull << 63); snd = 0; for (int k = 0; k < w4a_ns; k++) if (w4a_snd[k].from == f && w4a_snd[k].clip == c) { snd = k + 1; break; } }
    if (w4a_ours(h, clip, snd - 1)) ++*sounds; else if (snd) *sounds += w4a_sound(h, snd - 1);
    *hands += w4a_mark(h, clip); return h;
}
static void w4a_osload(void) {   /* w452_sounds.bin: "W4S1", names, names per carrier clip, clips, clips x {u64 BO6 clip, u32 k, k x {u32 name, f32 time}} */
    const char *e = getenv("WZM_W452_OWNSND"), *so = getenv("WZM_W452_SOUNDS"); if ((e && *e == '0') || (so && *so == '0') || !w4a_n) return;
    FILE *f = w4a_open("w452_sounds.bin"); if (!f) return;
    fseek(f, 0, SEEK_END); long sz = ftell(f), p = 16; fseek(f, 0, SEEK_SET); uint8_t *d = sz > 16 ? malloc((size_t)sz) : NULL; uint32_t m = 0, at = 0, k, c = 0;
    int ok = d && fread(d, 1, (size_t)sz, f) == (size_t)sz && !memcmp(d, "W4S1", 4); fclose(f);
    if (ok) { memcpy(&w4a_osn, d + 4, 4); memcpy(&w4a_osper, d + 8, 4); memcpy(&m, d + 12, 4); ok = w4a_osper && w4a_osper < 256 && (w4a_os = malloc((size_t)sz)) && (w4a_own = calloc((size_t)w4a_n, sizeof *w4a_own)); }
    for (uint32_t i = 0; ok && i < m && p + 12 <= sz; i++) {
        uint64_t h; memcpy(&h, d + p, 8); memcpy(&k, d + p + 8, 4); p += 12; if (k > 255 || p + 8 * (long)k > sz) break;
        int x = w4a_find(h), good = x >= 0; memcpy(w4a_os + at, d + p, 8 * k); p += 8 * (long)k;
        for (uint32_t j = 0; j < k; j++) good &= w4a_os[at + j].name < w4a_osn;
        if (good) { w4a_own[x].at = at; w4a_own[x].n = k; at += k; c++; }
    }
    free(d); fprintf(stderr, "[w452] BO6 sounds: %u clips, %u starts, %u names\n", c, at, w4a_osn); fflush(stderr);
}
static const uint32_t w4a_tab[3][2] = { { 8, 0x18d8 }, { 0x10, 0x1268 }, { 0x18, 0x10c0 } };   /* clip tables of a package: pointer, bytes */
/* list i's slots into the tables tb; ot = the tables with the 3.10 clips (names, notifies); number of slots set */
static int w4a_fill(uint32_t i, uint64_t *tb[3], const uint64_t *ot[3], int *kind, int *hands, int *sounds) {
    enum { CB = 4096 }; static struct { uint64_t a, h; int clip; } ch[CB]; memset(ch, 0, sizeof ch);   /* the same clip is in many slots; good for one call */
    const uint8_t *d = w4a_list[i]; uint16_t n; int put = 0; memcpy(&n, d + 8, 2);
    for (int j = 0; j < n; j++) {
        uint16_t s; uint64_t c; memcpy(&s, d + 12 + 10 * j, 2); memcpy(&c, d + 14 + 10 * j, 8); uint32_t x = s; int k = 0, clip = w4a_find(c);
        while (k < 3 && x >= w4a_tab[k][1] / 8) x -= w4a_tab[k++][1] / 8;
        if (k == 3 || clip < 0 || !tb[k] || !ot[k] || !ot[k][x] || !oc_ok(ot[k][x], OC_HDR)) continue;
        uint64_t a = OC_UNTAG(ot[k][x]); uint32_t q = (uint32_t)((a >> 4) ^ (uint32_t)clip * 2654435761u) & (CB - 1);
        if (ch[q].a != a || ch[q].clip != clip || !ch[q].h) { uint8_t *h = w4a_head(a, clip, -1, kind, hands, sounds); if (!h) break; ch[q].a = a; ch[q].clip = clip; ch[q].h = (uint64_t)(uintptr_t)h; }
        tb[k][x] = ch[q].h; put++;
    }
    return put;
}
/* BO6's attachment rows for the weapon at def; ot = its own package's 3.10 clips, pkg = that package */
static int w4a_rows(uint64_t gun, uint64_t def, uint64_t pkg, const uint64_t *ot[3], int *slots) {
    enum { ROOT = 0x6a8, ALL = 0x18d8 + 0x1268 + 0x10c0 }; static struct { uint64_t def, rows; uint32_t n; uint64_t ours; } was[W4A_GUNS];
    static int off = -1; if (off < 0) { const char *e = getenv("WZM_W452_ROWS"); off = e && *e == '0'; }
    int g = 0; while (g < w4a_nr && w4a_row[g].gun != gun) g++;
    if (off || g == w4a_nr || !oc_ok(def + 0x2b50, 16)) return -1;
    uint64_t r0 = *(volatile uint64_t *)(uintptr_t)(def + 0x2b58); uint32_t n0 = *(volatile uint32_t *)(uintptr_t)(def + 0x2b50);
    if (was[g].def == def && was[g].ours && was[g].ours == r0) { r0 = was[g].rows; n0 = was[g].n; }
    /* a list for an attachment is a package too: the rest of it (blend times ..) comes from one of the template's, a magazine's if there is one */
    uint64_t base = 0; if (n0 && n0 < 256 && oc_ok(r0, 48u * n0)) for (uint32_t i = 0; i < n0; i++) {
        uint64_t *r = (uint64_t *)(uintptr_t)(OC_UNTAG(r0) + 48 * i), c = 0; if (!oc_ok(r[2], ROOT)) continue;
        if (!oc_ok(*(uint64_t *)(uintptr_t)(OC_UNTAG(r[2]) + 0x20), 2 * W4A_TIMES)) continue;
        if (oc_ok(r[1], 24)) c = *(uint64_t *)(uintptr_t)(OC_UNTAG(r[1]) + 8);
        if (!base) base = OC_UNTAG(r[2]);
        if (c && oc_ok(c, 4) && *(uint32_t *)(uintptr_t)OC_UNTAG(c) == 3) { base = OC_UNTAG(r[2]); break; }
    }
    if (!base) base = OC_UNTAG(pkg);
    const uint8_t *d = w4a_row[g].d + 2 * W4A_PKGS; uint16_t n; memcpy(&n, d, 2); d += 2; if (n > 250) return -1;
    uint8_t *rows = w4a_mem(48 * (n + 1)); uint64_t *made = calloc(w4a_nl + 1, 8); if (!rows || !made) { free(made); return -1; }
    int kind = 0, hands = 0, sounds = 0; uint16_t done = 0;
    for (int i = 0; i < n; i++) {
        uint16_t id[4], nc; memcpy(id, d, 8); memcpy(&nc, d + 8, 2); const uint8_t *c = d + 10; d = c + 20 * nc; uint64_t pk[4] = { 0 };
        for (int s = 0; s < 4; s++) {
            if (id[s] >= w4a_nl) { if (s < 2) break; continue; }
            uint64_t from = base; const uint64_t *on[3] = { ot[0], ot[1], ot[2] };
            if (s > 1) {   /* left, right hand: the rest of the package and the 3.10 clips come from that hand's own */
                uint64_t hp = oc_ok(def + 0xb8, 16) ? *(volatile uint64_t *)(uintptr_t)(def + (s == 2 ? 0xc0 : 0xb8)) : 0; if (!oc_ok(hp, ROOT)) continue;
                from = OC_UNTAG(hp); for (int k = 0; k < 3; k++) { uint64_t t = *(uint64_t *)(uintptr_t)(from + w4a_tab[k][0]); on[k] = oc_ok(t, w4a_tab[k][1]) ? (const uint64_t *)(uintptr_t)OC_UNTAG(t) : NULL; }
            }
            if (!made[id[s]]) {
                uint8_t *np = w4a_mem(ROOT + ALL + 2 * W4A_TIMES + 16), *q = np + ROOT; if (!np) break;
                uint64_t *tb[3], h; uint16_t a, b; const uint8_t *l = w4a_list[id[s]]; memcpy(np, (void *)(uintptr_t)from, ROOT); memset(q, 0, ALL);
                memcpy(&h, l, 8); memcpy(&a, l + 8, 2); memcpy(&b, l + 10, 2); *(uint64_t *)np = (*(uint64_t *)np & 1ull << 63) | h;
                for (int k = 0; k < 3; k++) { tb[k] = (uint64_t *)q; *(uint64_t *)(np + w4a_tab[k][0]) = (uint64_t)(uintptr_t)q; q += w4a_tab[k][1]; }
                uint64_t tt = *(uint64_t *)(np + 0x20);
                if (oc_ok(tt, 2 * W4A_TIMES)) {
                    memcpy(q, (void *)(uintptr_t)OC_UNTAG(tt), 2 * W4A_TIMES); *(uint64_t *)(np + 0x20) = (uint64_t)(uintptr_t)q;
                    for (int j = 0; j < b; j++) { uint16_t x[2]; memcpy(x, l + 12 + 10 * a + 4 * j, 4); if (x[0] < W4A_TIMES) ((uint16_t *)q)[x[0]] = x[1]; }
                }
                *slots += w4a_fill(id[s], tb, on, &kind, &hands, &sounds); made[id[s]] = (uint64_t)(uintptr_t)np;
            }
            pk[s] = made[id[s]];
        }
        uint8_t *cn = w4a_mem(24 * nc + 8); if (!pk[0] || !pk[1] || !cn || !nc) continue;
        for (int j = 0; j < nc; j++) {
            uint8_t *m = w4a_mem(264); if (!m) { cn = NULL; break; }
            memset(m, 0, 264); memcpy(m, c + 20 * j, 20); uint64_t v[3] = { 1, (uint64_t)(uintptr_t)m, 0xffffffffu }; memcpy(cn + 24 * j, v, 24);
        }
        if (!cn) break;
        uint64_t v[6] = { nc, (uint64_t)(uintptr_t)cn, pk[0], pk[1], pk[2], pk[3] }; memcpy(rows + 48 * done++, v, 48);
    }
    free(made); uint32_t now = *(volatile uint32_t *)(uintptr_t)(def + 0x2b50);
    if (done < now) *(volatile uint32_t *)(uintptr_t)(def + 0x2b50) = done;
    *(volatile uint64_t *)(uintptr_t)(def + 0x2b58) = (uint64_t)(uintptr_t)rows; *(volatile uint32_t *)(uintptr_t)(def + 0x2b50) = done;
    was[g].def = def; was[g].rows = r0; was[g].n = n0; was[g].ours = (uint64_t)(uintptr_t)rows; return done;
}
static void w4a_load(void) {
    FILE *f = w4a_open("w452_anims.bin"); if (!f) return;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = sz > 8 ? malloc((size_t)sz) : NULL; uint32_t n = 0;
    if (d && fread(d, 1, (size_t)sz, f) == (size_t)sz && !memcmp(d, "OMC2", 4)) memcpy(&n, d + 4, 4);
    fclose(f); if (!n || n > W4A_MAX || !(w4a_clip = calloc(n, sizeof *w4a_clip))) { free(d); return; }
    long p = 8; for (uint32_t i = 0; i < n; i++) { long t = oc_build(d, p, sz, &w4a_clip[w4a_n].hash, w4a_clip[w4a_n].h); if (!t) break; w4a_n++; p += t; }
    if (w4a_n == (int)n) w4a_hands(d, p, sz);
    if ((w4a_hash = calloc(W4A_HB, sizeof *w4a_hash))) for (int k = 0; k < w4a_n; k++) {
        uint64_t h = w4a_clip[k].hash & ~(1ull << 63); uint32_t i = (uint32_t)(h ^ h >> 32) & (W4A_HB - 1); while (w4a_hash[i]) i = (i + 1) & (W4A_HB - 1); w4a_hash[i] = k + 1;
    }
    w4a_lists(); w4a_osload();
    free(d);   /* oc_build copied what the game reads */
    FILE *t = w4a_open("w452_anims.txt"); char l[400], a[120], b[120], c[120]; int miss = 0;
    if (t && (w4a_map = calloc(W4A_MAX, sizeof *w4a_map))) while (w4a_nm < W4A_MAX && fgets(l, sizeof l, t)) {
        if (sscanf(l, "%119s %119s %119s", a, b, c) != 3 || a[0] == '#') continue;
        int k = w4a_find(w4a_name(c)); if (k < 0) { miss++; continue; }
        w4a_map[w4a_nm].gun = oc_fnv(a); w4a_map[w4a_nm].from = oc_fnv(b); w4a_map[w4a_nm++].clip = k;
    }
    if (t) fclose(t);
    w4a_times();
    for (int i = 0; i < w4a_nm; i++) for (int k = 0; k < w4a_ns; k++)   /* 0 = none */
        if (w4a_snd[k].from == w4a_map[i].from && w4a_snd[k].clip == (w4a_clip[w4a_map[i].clip].hash & ~(1ull << 63))) { w4a_map[i].snd = k + 1; break; }
    fprintf(stderr, "[w452] animations: %d BO6 clips, %d replacements (%d with no clip)\n", w4a_n, w4a_nm, miss); fflush(stderr);
}
static void w4a_put(int second) {
    const uint32_t W4A_PKG = w4a_pkgs[second];
    static const uint32_t tab[3][2] = { { 8, 0x18d8 }, { 0x10, 0x1268 }, { 0x18, 0x10c0 } }; enum { ROOT = 0x6a8 };
    for (int i = 0; i < w4a_nm; i++) {
        if (i && w4a_map[i].gun == w4a_map[i - 1].gun) continue;   /* first line of each weapon */
        /* the view-model package is in the WeaponDef (weapon root +0x20) at +0xb0, a by-name reference resolved at load
         * (iw9_ar_akilo74_mp: animpkg 1b2d213464286622 of ingame_shared_mp, which has the vm_p04_ar_akilo74_* clips).
         * +0xc8 is another package (iw9_ar_akilo74_mp: the M4's base clips, no reloads). */
        uint64_t gun = w4a_map[i].gun, def = 0; uint16_t hand = 0xffff;
        if (second > 1) {   /* only dual weapons have these */
            int g = 0; while (g < w4a_nr && w4a_row[g].gun != gun) g++;
            if (g < w4a_nr) memcpy(&hand, w4a_row[g].d + 2 * second, 2);
            if (hand >= w4a_nl) continue;
        }
        uint64_t root = oc_asset(gun, 60);
        if (root && oc_ok(root + 0x20, 8)) def = *(volatile uint64_t *)(uintptr_t)(root + 0x20);
        if (!def || !oc_ok(def + W4A_PKG, 8)) {
            static uint64_t told[64]; int k = 0; while (k < 64 && told[k] && told[k] != gun) k++;
            if (k < 64 && !told[k]) { told[k] = gun; fprintf(stderr, "[w452] weapon %016llx: %s\n", (unsigned long long)gun, root ? "no WeaponDef yet" : "not loaded yet"); fflush(stderr); }
            continue;
        }
        uint64_t pkg = *(volatile uint64_t *)(uintptr_t)(def + W4A_PKG); int d = 0;
        while (d < w4a_nd[second] && w4a_done[second][d].gun != gun) d++;
        if (d < w4a_nd[second] && w4a_done[second][d].def == def && w4a_done[second][d].pkg == pkg) continue;   /* done, or nothing to do */
        /* a package that is still loading has empty or half filled tables (2026-12-19: 33 of 61 guns were read as "0 clips" and kept the
         * 3.10 clips for the whole match): wait until it has clips and their number is the same at two ticks in a row */
        int now = 0; if (oc_ok(pkg, ROOT)) for (int k = 0; k < 3; k++) {
            uint64_t t = *(volatile uint64_t *)(uintptr_t)(pkg + tab[k][0]);
            if (oc_ok(t, tab[k][1])) for (uint32_t s = 0; s < tab[k][1] / 8; s++) now += ((volatile uint64_t *)(uintptr_t)t)[s] != 0;
        }
        if (d == w4a_nd[second]) { if (w4a_nd[second] == W4A_GUNS) continue; w4a_nd[second]++; }
        int was = w4a_done[second][d].gun == gun && w4a_done[second][d].def == def ? w4a_done[second][d].used : -1;
        w4a_done[second][d].gun = gun; w4a_done[second][d].def = def; w4a_done[second][d].used = now;
        if (oc_ok(pkg, ROOT) && (!now || now != was)) { w4a_done[second][d].pkg = 0; continue; }
        w4a_done[second][d].pkg = pkg;
        if (!oc_ok(pkg, ROOT)) { fprintf(stderr, "[w452] weapon %016llx: animation package %llx not readable\n", (unsigned long long)gun, (unsigned long long)pkg); fflush(stderr); continue; }
        uint8_t *np = VirtualAlloc(NULL, ROOT + 0x18d8 + 0x1268 + 0x10c0 + 2 * W4A_TIMES + 64, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE); if (!np) continue;
        memcpy(np, (void *)(uintptr_t)pkg, ROOT); uint8_t *q = np + ROOT; uint64_t *tb[3] = { 0 };
        for (int k = 0; k < 3; k++) {
            uint64_t t = *(uint64_t *)(np + tab[k][0]);
            if (oc_ok(t, tab[k][1])) { memcpy(q, (void *)(uintptr_t)t, tab[k][1]); tb[k] = (uint64_t *)q; *(uint64_t *)(np + tab[k][0]) = (uint64_t)(uintptr_t)q; }
            q += tab[k][1];
        }
        int times = 0; uint64_t tt = *(uint64_t *)(np + 0x20);
        for (int k = 0; k < w4a_nt; k++) if (w4a_time[k].gun == gun && w4a_time[k].second == second && oc_ok(tt, 2 * W4A_TIMES)) {
            memcpy(q, (void *)(uintptr_t)tt, 2 * W4A_TIMES); *(uint64_t *)(np + 0x20) = (uint64_t)(uintptr_t)q;
            for (int s = 0; s < W4A_TIMES; s++) if (w4a_time[k].ms[s]) { ((uint16_t *)q)[s] = w4a_time[k].ms[s]; times++; }
            break;
        }
        if (second > 1 && oc_ok(tt, 2 * W4A_TIMES)) {
            memcpy(q, (void *)(uintptr_t)tt, 2 * W4A_TIMES); *(uint64_t *)(np + 0x20) = (uint64_t)(uintptr_t)q;
            const uint8_t *l = w4a_list[hand]; uint16_t a, b, x[2]; memcpy(&a, l + 8, 2); memcpy(&b, l + 10, 2);
            for (int j = 0; j < b; j++) { memcpy(x, l + 12 + 10 * a + 4 * j, 4); if (x[0] < W4A_TIMES) { ((uint16_t *)q)[x[0]] = x[1]; times++; } }
        }
        /* the slots' clip name hashes (+0), read once: a weapon has about 100 replacements for 1800 slots */
        static uint64_t sh[3][0x18d8 / 8]; memset(sh, 0, sizeof sh);
        for (int k = 0; k < 3; k++) if (tb[k]) for (uint32_t s = 0; s < tab[k][1] / 8; s++) if (tb[k][s] && oc_ok(tb[k][s], 8)) sh[k][s] = *(volatile uint64_t *)(uintptr_t)tb[k][s] & ~(1ull << 63);
        int put = 0, gone = 0, kind = 0, nofind = 0, hands = 0, sounds = 0;
        for (int j = i; second < 2 && j < w4a_nm && w4a_map[j].gun == gun; j++) {
            uint64_t a = oc_find(w4a_map[j].from); if (!a) { nofind++; continue; }
            uint8_t *h = w4a_head(a, w4a_map[j].clip, w4a_map[j].snd, &kind, &hands, &sounds); if (!h) break;
            /* by the clip's name hash (+0), not its address: the package may hold another copy of the same clip */
            int n = 0; for (int k = 0; k < 3; k++) if (tb[k]) for (uint32_t s = 0; s < tab[k][1] / 8; s++) {
                if (tb[k][s] && (tb[k][s] == a || sh[k][s] == w4a_map[j].from)) { tb[k][s] = (uint64_t)(uintptr_t)h; n++; }
            }
            if (n) put++; else gone++;
        }
        const uint64_t *ot[3]; for (int k = 0; k < 3; k++) { uint64_t t = *(uint64_t *)(uintptr_t)(OC_UNTAG(pkg) + tab[k][0]); ot[k] = oc_ok(t, tab[k][1]) ? (const uint64_t *)(uintptr_t)OC_UNTAG(t) : NULL; }
        int slots = 0, rows = -1, rslots = 0, g = 0; while (g < w4a_nr && w4a_row[g].gun != gun) g++;
        /* no clip by name: the 3.10 clips may still be loading (the menu), so wait 20 ticks before the slots by number alone count */
        if (put || !nofind || w4a_done[second][d].tries++ >= 20) if (g < w4a_nr) { uint16_t l; memcpy(&l, w4a_row[g].d + 2 * second, 2); if (l < w4a_nl) slots = w4a_fill(l, tb, ot, &kind, &hands, &sounds); put += slots; }
        if (second > 1 && !put) nofind = 1;   /* this hand's 3.10 clips are not loaded yet: again at the next tick */
        if (put && !second) rows = w4a_rows(gun, def, pkg, ot, &rslots);
        uint64_t ph = *(uint64_t *)np & ~(1ull << 63);   /* read before np may be freed below */
        int used = 0; for (int k = 0; k < 3; k++) if (tb[k]) for (uint32_t s = 0; s < tab[k][1] / 8; s++) used += tb[k][s] != 0;
        if (put) { *(volatile uint64_t *)(uintptr_t)(def + W4A_PKG) = (uint64_t)(uintptr_t)np; w4a_done[second][d].pkg = (uint64_t)(uintptr_t)np; }
        else {
            VirtualFree(np, 0, MEM_RELEASE);
            /* at the menu the 3.10 clips (ingame_shared_mp) are not loaded yet: try again at the next tick */
            if (nofind) { w4a_done[second][d].pkg = 0; continue; }
        }
        fprintf(stderr, "[w452] weapon %016llx: %d BO6 clips in its own %sanimation package %016llx (%d clips in it; %d 3.10 clips not in it, %d not loaded, %d with the 3.10 loop bit, %d with BO6's hand markers, %d with its sound times, %d times, %d slots by number, %d attachment rows with %d clips)\n",
                (unsigned long long)gun, put, (const char *[]){ "", "second ", "right hand ", "left hand ", "second right hand ", "second left hand " }[second], (unsigned long long)ph, used, gone, nofind, kind, hands, sounds, times, slots, rows, rslots); fflush(stderr);
    }
}
static void w4a_tick(void) {
    static int init, two = 1; if (!init) { init = 1; const char *e = getenv("WZM_W452_PKG2"); two = !(e && *e == '0'); w4a_load(); }
    w4a_put(0); if (two) w4a_put(1);
    static int dual = -1; if (dual < 0) { const char *e = getenv("WZM_W452_DUAL"); dual = !(e && *e == '0'); }
    if (dual) for (int k = 2; k < W4A_PKGS; k++) w4a_put(k);
}
#endif   /* W4A_ON */
static void ov_init(void);   /* first person, below */
static void omni_clips_tick(void) {
    extern uint64_t rt_img_base; extern int rt_in_frontend(void); static int init; static struct { uint64_t slot, a; int clip; uint8_t old[OC_HDR]; } sw[OC_SWAPS]; static int nsw;
    if (!rt_img_base) return;
    if (!init) { init = 1; oc_load(); ov_init(); }
#if W4A_ON
    w4a_tick();   /* [w452] */
#endif
#if WZM_DEV
    oc_list();
#endif
    if (!oc_n) return;
    int menu = rt_in_frontend(); if (!omni_on && menu) oc_blend(0);
    static struct { uint64_t slot; int clip; } want[OC_SWAPS]; int nw = 0;
#if WZM_DEV
    FILE *f = fopen("clip_swap.txt", "rb"); char l[256], s[100], t[100];
    if (f) { while (nw < OC_SWAPS - OC_NEW && fgets(l, sizeof l, f)) if (sscanf(l, "%99s %99s", s, t) == 2) { uint64_t h = oc_fnv(t); for (int i = 0; i < oc_n; i++) if ((oc_clip[i].hash & ~(1ull << 63)) == h) { want[nw].slot = oc_fnv(s); want[nw++].clip = i; break; } } fclose(f); }
#endif
    if (omni_on) for (int i = 0; i < OC_NEW; i++) { uint64_t h = oc_fnv(oc_new[i].clip); for (int k = 0; k < oc_n; k++) if ((oc_clip[k].hash & ~(1ull << 63)) == h) { want[nw].slot = oc_fnv(oc_new[i].slot); want[nw++].clip = k; break; } }
    if (!nw && !nsw) return;
    for (int i = 0; i < nsw; i++) {                       /* put back what is not wanted any more, only in the menu (a playing clip must stay as it is); forget clips that were unloaded */
        int keep = 0, live = oc_find(sw[i].slot) == sw[i].a && *(uint64_t *)(uintptr_t)(sw[i].a + 0xc8) == *(uint64_t *)(oc_clip[sw[i].clip].h + 0xc8);
        for (int k = 0; k < nw; k++) keep |= want[k].slot == sw[i].slot && want[k].clip == sw[i].clip;
        if (live && (keep || !menu)) continue;
        if (live) memcpy((void *)(uintptr_t)sw[i].a, sw[i].old, OC_HDR);
        fprintf(stderr, "[omni] clip %016llx %s\n", (unsigned long long)sw[i].slot, live ? "put back" : "was unloaded"); fflush(stderr); sw[i--] = sw[--nsw];
    }
    for (int k = 0; k < nw && nsw < OC_SWAPS; k++) {
        int have = 0; for (int i = 0; i < nsw; i++) have |= sw[i].slot == want[k].slot; if (have) continue;
        uint64_t a = oc_find(want[k].slot); if (!a) continue;
        uint8_t h[OC_HDR]; memcpy(h, oc_clip[want[k].clip].h, OC_HDR); memcpy(sw[nsw].old, (void *)(uintptr_t)a, OC_HDR); const uint8_t *o = sw[nsw].old;
        if ((h[0x64] ^ o[0x64]) & 1) {   /* would stop the next map load, see oc_new */
            static uint64_t said; if (said != want[k].slot) { said = want[k].slot; fprintf(stderr, "[omni] clip %016llx not changed: one loops, the other plays once\n", (unsigned long long)said); fflush(stderr); }
            continue;
        }
        memcpy(h, o, 0x10); memcpy(h + 0x20, o + 0x20, 8); h[0x6f] = o[0x6f]; memcpy(h + 0x70, o + 0x70, 4);   /* name, notifies, kind of clip stay */
        memcpy((void *)(uintptr_t)a, h, OC_HDR); sw[nsw].slot = want[k].slot; sw[nsw].a = a; sw[nsw++].clip = want[k].clip;
        fprintf(stderr, "[omni] clip %016llx now has the motion of %016llx (bones %d -> %d, first bone %08x -> %08x)\n", (unsigned long long)want[k].slot, (unsigned long long)oc_clip[want[k].clip].hash, o[0x6e], h[0x6e],
                *(uint64_t *)(o + 0x10) ? *(uint32_t *)(uintptr_t)*(uint64_t *)(o + 0x10) : 0, *(uint32_t *)(uintptr_t)*(uint64_t *)(h + 0x10)); fflush(stderr);
    }
    int live = 0;                                           /* use the new clips only once all of them are in place */
    if (omni_on) for (int i = 0; i < OC_NEW; i++) { uint64_t a = oc_fnv(oc_new[i].slot), h = oc_fnv(oc_new[i].clip); for (int k = 0; k < nsw; k++) if (sw[k].slot == a && (oc_clip[sw[k].clip].hash & ~(1ull << 63)) == h) { live++; break; } }
    if (live == OC_NEW) oc_blend(1);
}
/* ---- first person (2026-12-16, Luka: "the only thing that is missing are the first person animations").
 * Slides and dives play a "gesture" on the player's own arms and weapon; 3.10 only has forward ones. The weapon code picks it by
 * weapon (0x4502d68) and 0x423f5a0(client w0, ps x1, animation list x2, hand w3, ..) puts its clips into the list when it starts.
 * Gesture (table img+0xec5cc40, 0x50 per index): +0 name hash, +0x18 clip pointers. Player state: two gestures 0x2c each from
 * +0x6d0: +0 state, +4 index, +0x14 start time. When a slide or dive goes left, right or back, the hook lends the gesture the
 * 4.0.0 clips for that direction during this one call. The lengths the game rules use are stored apart (made when the gesture
 * is loaded), so nothing changes for the server or other players. Direction: once per gesture, by the movement against the view. */
enum { OV_N = 9, OV_PART = 6 };
static const struct { const char *ges, *kind, *move; } ov_ges[OV_N] = {
    { "ges_iw9_slide", "", "slide" }, { "ges_iw9_slide_sm", "", "slide" }, { "ges_iw9_slide_pi", "_pi", "slide" },
    { "ges_iw8_slide", "", "slide" }, { "ges_iw8_slide_sm", "", "slide" }, { "ges_iw8_slide_pi", "_pi", "slide" }, { "ges_default_slide", "", "slide" },
    { "iw9_vm_ges_dive", "", "dive_to_prone" }, { "iw9_vm_ges_dive_pistol_1h", "_pi", "dive_to_prone" } };
static const struct { int at; const char *part, *side; } ov_part[OV_PART] = {   /* at: offset in the clip pointers */
    { 0x00, "loop", "" }, { 0x28, "loop", "_rhand" }, { 0x50, "in", "" }, { 0x58, "out", "" }, { 0x60, "in", "_rhand" }, { 0x68, "out", "_rhand" } };
static uint64_t ov_hash[OV_N]; static int16_t ov_clip[OV_N][3][OV_PART]; static volatile int ov_ready;
static void ov_init(void) {
    int sets = 0;
    for (int g = 0; g < OV_N; g++) {
        ov_hash[g] = oc_fnv(ov_ges[g].ges);
        for (int d = 0; d < 3; d++) {
            int all = 1;
            for (int p = 0; p < OV_PART; p++) {
                char s[100]; snprintf(s, sizeof s, "t10_vm_gesture%s_%s_%s_%c%s", ov_ges[g].kind, ov_ges[g].move, ov_part[p].part, "lrb"[d], ov_part[p].side);
                uint64_t h = oc_fnv(s); int k = 0; while (k < oc_n && (oc_clip[k].hash & ~(1ull << 63)) != h) k++;
                ov_clip[g][d][p] = (int16_t)(k < oc_n ? k : -1); all &= k < oc_n;
            }
            if (!all) ov_clip[g][d][0] = -1; else sets++;
        }
    }
    fprintf(stderr, "[omni] first person: %d of %d direction sets\n", sets, OV_N * 3); fflush(stderr); ov_ready = sets > 0;
}
/* rt_fn_hook 0x423f5a0 */
int omni_view_hook(Ctx *c) {
    OMNI_INSIDE;
    if (inside || !omni_on || !ov_ready) return 0;
    uint64_t ps = c->x[1]; uint32_t hand = (uint32_t)c->x[3] & 1; if (!ps) return 0;
    static struct { uint32_t idx; int t, dir; } seen[2][2];
    uint64_t at[2 * OV_PART], was[2 * OV_PART]; int n = 0;
    for (int s = 0; s < 2; s++) {
        uint64_t e = ps + 0x6d0 + 0x2c * s; uint32_t idx = *(uint32_t *)HP(e + 4); if (!*(uint32_t *)HP(e) || idx >= 0x1ff) continue;
        uint64_t ges = *(uint64_t *)HP(IMG(0xec5cc40) + 0x50ull * idx), pt; if (!ges || !(pt = *(uint64_t *)HP(ges + 0x18))) continue;
        uint64_t h = *(uint64_t *)HP(ges) & ~(1ull << 63); int g = 0; while (g < OV_N && ov_hash[g] != h) g++;
        if (g == OV_N) continue;
        int t = *(int32_t *)HP(e + 0x14);
        if (seen[hand][s].idx != idx || seen[hand][s].t != t) {
            const float *v = (const float *)HP(ps + 0x4c); double a = 0;
            if (v[0] * v[0] + v[1] * v[1] > 900.0f) a = __builtin_atan2(v[1], v[0]) * 57.29577951308232 - *(const float *)HP(ps + 0x2d0);
            a -= 360.0 * __builtin_floor(a / 360.0 + 0.5);   /* 0 forward, + left */
            int d = a > 135 || a < -135 ? 2 : a > 45 ? 0 : a < -45 ? 1 : -1; seen[hand][s].idx = idx; seen[hand][s].t = t; seen[hand][s].dir = d;
            static int said; if (said++ < 60) { fprintf(stderr, "[omni] first person: %s, %.0f degrees, %s\n", ov_ges[g].ges, a, d < 0 ? "forward, 3.10's clips" : d == 0 ? "left" : d == 1 ? "right" : "back"); fflush(stderr); }
        }
        int d = seen[hand][s].dir; if (d < 0 || ov_clip[g][d][0] < 0 || (n && at[0] == pt)) continue;
        for (int p = 0; p < OV_PART; p++) {
            uint64_t q = pt + ov_part[p].at, o = *(uint64_t *)HP(q); if (!o) continue;
            uint8_t *m = oc_clip[ov_clip[g][d][p]].h; const uint8_t *b = (const uint8_t *)HP(o); if ((m[0x64] ^ b[0x64]) & 1) continue;
            if (memcmp(m, b, 0x10) || memcmp(m + 0x20, b + 0x20, 8)) {   /* name, notifies and kind of clip stay 3.10's */
                memcpy(m, b, 0x10); memcpy(m + 0x20, b + 0x20, 8); m[0x6f] = b[0x6f]; memcpy(m + 0x70, b + 0x70, 4);
                float fm, fb; memcpy(&fm, m + 0x50, 4); memcpy(&fb, b + 0x50, 4); if (p == 3 || p == 5) if (fb > fm) memcpy(m + 0x50, &fb, 4);   /* getting up must end in 3.10's time */
            }
            at[n] = q; was[n++] = o; *(uint64_t *)HP(q) = (uint64_t)(uintptr_t)m;
        }
    }
    if (!n) return 0;
    uint64_t lr = c->x[30], sv[31]; memcpy(sv, c->x, sizeof sv);
    inside = 1; rt_call(c, IMG(0x423f5a0)); inside = 0;
    memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr;
    while (n--) *(uint64_t *)HP(at[n]) = was[n];
    return 1;
}
