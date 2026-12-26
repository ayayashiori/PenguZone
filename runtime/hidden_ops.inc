/* [hiddenops] (2026-12-15, Luka: unlock every operator of 3.10, also the ones no menu reaches)
 *
 * 3.10 ships complete character models that no row of operatorskins.csv names, so neither the menus nor the match scripts
 * know them (found by comparing the game's model list with the table, notes/progress/2026-12-15-hidden-operators.md), and
 * its player data still has save slots for removed operators (default_male_t10, default_female_t10,
 * jup_mp_shieldmaiden, infected_western) that have no row in operators.csv. Both tables get extra rows here, in memory: then the OPERATORS
 * page, the equipment store and the match's own scripts treat them like any other operator / skin.
 *
 * StringTable (asset type 0x49, 0xf28f20 finds it): +8 columns, +0xc rows, +0x18 column array of 0x28 bytes:
 *   +0 u8 type, +2 u16 unique values, +4 u32 rows, +8 u16[rows] hash of each cell (0xf28f98: h = h * 31 + lower(c)),
 *   +0x10 u16[rows] value index of each cell, +0x18 u16[rows] the rows sorted by hash (lookups are a binary search),
 *   +0x20 the unique values (8 bytes each: text pointer for types 1 and 10).
 * A new row is a copy of an existing one (`from`) with some cells replaced by text. The new column arrays are built
 * first and swapped in at the end; the old ones stay (other threads may still be reading them).
 * Left out: body_mp_infected_iw9_1_1 / 2_1 draw in the menu only; in a match the game puts body_mp_default there (tested in
 * Multiplayer and on Rebirth), because they are in none of the files a match loads.
 * The names shown come from wzmGraphics.lua (G.HIDOPS): a name cell is a localization key, and these have none. */
typedef struct { int col; const char *s; } HopCell;
typedef struct { const char *from; HopCell set[13]; } HopRow;

/* operatorskins.csv: 0 lootIndex, 1 ref, 2 operatorRef, 4 / 10 body, 5 / 11 head, 6 / 18 / 33 pictures, 20 bot skin flag */
#define HOP_SK(from, id, ref, op, body, head, ...) { from, { {0, id}, {1, ref}, {2, op}, {4, body}, {10, body}, {5, head}, {11, head}, {20, "0"}, __VA_ARGS__ {-1, 0} } }
#define HOP_IMG "icon_faction_jsof_large"   /* no picture of them in 3.10: the faction coin, not some other operator's face */
#define HOP_SKIN(from, id, ref, op, body, head) HOP_SK(from, id, ref, op, body, head, {6, HOP_IMG}, {18, HOP_IMG}, {33, HOP_IMG},)
#define SC_B "body_sp_opforce_shadow_company_armored_"
#define SC_H "head_sp_opforce_shadow_company_armored_"
static const HopRow hop_skins[] = {
    HOP_SKIN("milsim_western_a", "3001", "wzm_sas_1", "default_male_t10", "body_sp_ally_sas_ar_1_1", "head_sp_ally_sas_ar_1_1"),
    HOP_SKIN("milsim_western_a", "3002", "wzm_sas_2", "default_male_t10", "body_sp_ally_sas_ar_2_1", "head_sp_ally_sas_ar_2_1"),
    HOP_SKIN("milsim_western_a", "3003", "wzm_sas_3", "default_male_t10", "body_sp_ally_sas_cqc_1_1", "head_sp_ally_sas_cqc_1_1"),
    HOP_SKIN("milsim_western_a", "3004", "wzm_sas_4", "default_male_t10", "body_sp_ally_sas_cqc_2_1", "head_sp_ally_sas_cqc_2_1"),
    HOP_SKIN("milsim_eastern_a", "3011", "wzm_shadow_1", "default_female_t10", SC_B "ar_1_1", SC_H "ar_1_1"),
    HOP_SKIN("milsim_eastern_a", "3012", "wzm_shadow_2", "default_female_t10", SC_B "smg_1_1", SC_H "smg_1_1"),
    HOP_SKIN("milsim_eastern_a", "3013", "wzm_shadow_3", "default_female_t10", SC_B "lmg_1_1", SC_H "lmg_1_1"),
    HOP_SKIN("milsim_eastern_a", "3014", "wzm_shadow_4", "default_female_t10", SC_B "sg_1_1", SC_H "sg_1_1"),
    HOP_SKIN("milsim_eastern_a", "3015", "wzm_shadow_5", "default_female_t10", SC_B "dmr_1_1", SC_H "dmr_1_1"),
    HOP_SKIN("milsim_western_a", "3031", "wzm_soldier_1", "jup_mp_shieldmaiden", "body_mp_western_fireteam_west_smg_1_1_lod1", "head_mp_western_fireteam_west_smg_2_1"),
    HOP_SKIN("milsim_western_a", "3032", "wzm_soldier_2", "jup_mp_shieldmaiden", "body_mp_default", "head_mp_default"),
    /* Otter and Domino: only the bodies are in 3.10, so they borrow a masked head */
    HOP_SKIN("milsim_western_a", "3033", "wzm_soldier_3", "jup_mp_shieldmaiden", "body_mp_western_otter_3_1_lod1", SC_H "smg_1_1"),
    HOP_SKIN("milsim_western_a", "3034", "wzm_soldier_4", "jup_mp_shieldmaiden", "body_mp_western_domino_1_1_lod1", "head_mp_western_fireteam_west_smg_2_1"),
    HOP_SKIN("milsim_eastern_mgl_a", "3041", "milsim_eastern_mgl_b", "milsim_eastern_1", "body_mp_milsim_east_mgl_2_2", "head_mp_milsim_east_mgl_2_2"),
#define VOX(g, t, op, n) \
    HOP_SK("jup_mp_" g "_skin", "30" n "1", "wzm_voxel_" t "_1", op, "body_c_jup_mp_" g, "head_c_jup_mp_" g "a", ), \
    HOP_SK("jup_mp_" g "_skin", "30" n "2", "wzm_voxel_" t "_2", op, "body_c_jup_mp_" g, "head_c_jup_mp_" g "b", ), \
    HOP_SK("jup_mp_" g "_skin", "30" n "3", "wzm_voxel_" t "_3", op, "body_c_jup_mp_" g, "head_c_jup_mp_" g "c", )
    VOX("ghost_16", "ghost", "ghost_western", "5"), VOX("price_16", "price", "price_western", "6"),
    VOX("soap_14", "soap", "soap_western", "7"), VOX("farah_13", "farah", "farah_western", "8"),
};
/* operators.csv: 0 lootIndex, 1 ref, 8 not for bots (they pick by this flag), 22 defaultSkin (the rest as the milsim operator of the same side) */
static const HopRow hop_ops[] = {
    { "milsim_western_1", { {0, "901"}, {1, "default_male_t10"}, {8, "0"}, {7, HOP_IMG}, {21, HOP_IMG}, {35, HOP_IMG}, {22, "wzm_sas_1"}, {-1, 0} } },
    { "milsim_eastern_1", { {0, "902"}, {1, "default_female_t10"}, {8, "0"}, {7, HOP_IMG}, {21, HOP_IMG}, {35, HOP_IMG}, {22, "wzm_shadow_1"}, {-1, 0} } },
    { "milsim_western_1", { {0, "904"}, {1, "jup_mp_shieldmaiden"}, {8, "0"}, {7, HOP_IMG}, {21, HOP_IMG}, {35, HOP_IMG}, {22, "wzm_soldier_1"}, {-1, 0} } },
};
#undef VOX

static uint16_t hop_hash(const char *s) { uint32_t h = 0; for (; *s; s++) { int ch = *s; if (ch >= 'A' && ch <= 'Z') ch |= 0x20; h = h * 31 + (uint32_t)ch; } return (uint16_t)h; }
#define HOP16(a, i) (((volatile uint16_t *)(uintptr_t)(a))[i])
#define HOP64(a) (*(volatile uint64_t *)(uintptr_t)(a))
#define HOP32(a) (*(volatile uint32_t *)(uintptr_t)(a))
static const char *hop_text(uint64_t col, int row) {
    uint8_t ty = *(volatile uint8_t *)(uintptr_t)col; if (ty != 1) return NULL;
    return (const char *)(uintptr_t)HOP64(HOP64(col + 0x20) + 8ull * HOP16(HOP64(col + 0x10), row));
}
static int hop_find(uint64_t cols, int nrow, const char *ref) {
    for (int i = 0; i < nrow; i++) { const char *t = hop_text(cols + 0x28, i); if (t && !strcmp(t, ref)) return i; }
    return -1;
}
/* add `n` rows to the table; 1 = done (or already there), 0 = not possible now */
static int hop_extend(Ctx *c, const char *name, const HopRow *rows, int n, uint64_t *mine) {
    uint64_t t = 0;
    if (!(lab_call(c, 0xf28f20, (uint64_t)(uintptr_t)name, (uint64_t)(uintptr_t)&t, 0, 0) & 1) || !t) return 0;
    int ncol = (int)HOP32(t + 8), nrow = (int)HOP32(t + 0xc); uint64_t old = HOP64(t + 0x18);
    if (*mine && old == *mine) return 1;
    if (ncol < 23 || ncol > 64 || nrow < 1 || nrow > 4000 || !old) { fprintf(stderr, "[hiddenops] %s: unexpected table (%d columns, %d rows), left alone\n", name, ncol, nrow); fflush(stderr); return 1; }
    int src[64], use[64], m = 0;
    for (int k = 0; k < n && k < 64; k++) {
        const char *ref = NULL; for (const HopCell *q = rows[k].set; q->col >= 0; q++) if (q->col == 1) ref = q->s;
        int s = hop_find(old, nrow, rows[k].from);
        if (s < 0 || !ref || hop_find(old, nrow, ref) >= 0) { fprintf(stderr, "[hiddenops] %s: %s not added (%s)\n", name, ref ? ref : "?", s < 0 ? "no template row" : "already there"); continue; }
        src[m] = s; use[m++] = k;
    }
    if (!m) return 1;
    int total = nrow + m; uint8_t *cols = calloc((size_t)ncol, 0x28); if (!cols) return 1;
    for (int cn = 0; cn < ncol; cn++) {
        uint64_t oc = old + 0x28ull * cn; uint8_t *nc = cols + 0x28 * cn; memcpy(nc, (void *)(uintptr_t)oc, 0x28);
        int ty = nc[0], uq = HOP16(oc + 2, 0);
        uint16_t *h = malloc(2u * total), *ix = malloc(2u * total), *so = malloc(2u * total); uint64_t *val = NULL;
        if (!h || !ix || !so) return 1;
        uint64_t oh = HOP64(oc + 8), oi = HOP64(oc + 0x10), os = HOP64(oc + 0x18), ov = HOP64(oc + 0x20);
        memcpy(h, (void *)(uintptr_t)oh, 2u * nrow); memcpy(ix, (void *)(uintptr_t)oi, 2u * nrow); memcpy(so, (void *)(uintptr_t)os, 2u * nrow);
        for (int k = 0; k < m; k++) {
            int r = nrow + k; h[r] = h[src[k]]; ix[r] = ix[src[k]];
            for (const HopCell *q = rows[use[k]].set; q->col >= 0; q++) if (q->col == cn && ty == 1) {
                if (!val) { val = malloc(8u * (uq + m)); if (!val) return 1; memcpy(val, (void *)(uintptr_t)ov, 8u * uq); }
                h[r] = hop_hash(q->s); int f = -1;
                for (int v = 0; v < uq && f < 0; v++) if (!strcmp((const char *)(uintptr_t)val[v], q->s)) f = v;
                if (f < 0) { f = uq++; val[f] = (uint64_t)(uintptr_t)q->s; }
                ix[r] = (uint16_t)f; }
            int p = r; while (p > 0 && h[so[p - 1]] > h[r]) { so[p] = so[p - 1]; p--; }
            so[p] = (uint16_t)r;
        }
        *(uint16_t *)(nc + 2) = (uint16_t)uq; *(uint32_t *)(nc + 4) = (uint32_t)total;
        *(uint64_t *)(nc + 8) = (uint64_t)(uintptr_t)h; *(uint64_t *)(nc + 0x10) = (uint64_t)(uintptr_t)ix; *(uint64_t *)(nc + 0x18) = (uint64_t)(uintptr_t)so;
        if (val) *(uint64_t *)(nc + 0x20) = (uint64_t)(uintptr_t)val;
    }
    *mine = (uint64_t)(uintptr_t)cols;
    HOP64(t + 0x18) = *mine; __sync_synchronize(); HOP32(t + 0xc) = (uint32_t)total;
    fprintf(stderr, "[hiddenops] %s: %d rows added (%d -> %d)\n", name, m, nrow, total); fflush(stderr);
    return 1;
}
/* before the Lab's Lua reads the tables (lab_inject, the UI's Lua thread); a reloaded table is extended again */
static void hop_install(Ctx *c) {
    static uint64_t ms, mo;
    if (hop_extend(c, "operatorskins.csv", hop_skins, (int)(sizeof hop_skins / sizeof *hop_skins), &ms))
        hop_extend(c, "operators.csv", hop_ops, (int)(sizeof hop_ops / sizeof *hop_ops), &mo);
}
