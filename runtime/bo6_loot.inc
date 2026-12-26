/* [bo6loot] BO6 guns as loot in Warzone and DMZ (2026-12-24). Included by lab_offline.c after bot_rarity.inc; the phone has the same in
 * wzm_android.js (BOL) and br_director.c (brd_chest_near, give drops). Three ways, all on the host, all only while the BO6 set is on:
 *  1. a chest that is opened (builtin 070d4dd6a65fdf16, 0x4747478) at times also leaves a BO6 gun at the feet of the player who opens it;
 *  2. a Warzone bot's later, better gun is at times a BO6 gun, which it drops when it dies;
 *  3. some DMZ grunts carry one.
 * The guns on the ground are the engine's own dropped weapons, as those of dead bots, not items of the loot table: the item table keeps
 * its rows (a different number of rows on host and guest is DEV ERROR 5819). They have standard parts, default ammo, no rarity colour.
 * THE NUMBERS TO CHANGE (keep them the same in wzm_android.js): */
#define BL_CHEST_WZ   20   /* percent of the opened chests, Warzone */
#define BL_CHEST_DMZ  15   /* DMZ */
#define BL_CHEST_FORT 35   /* DMZ, a player is in the fort */
#define BL_BOT        25   /* percent of the bots' better guns */
#define BL_GRUNT      20   /* percent of the DMZ grunts */
enum { BL_PI, BL_SM, BL_AR, BL_LM, BL_SN, BL_KINDS };   /* pistol / SMG, shotgun / assault rifle / LMG, marksman rifle / sniper */
static const int bl_weight[BL_KINDS] = { 25, 35, 25, 10, 5 };
/* left out: Ray Gun, Thrustodyne M23 (jetgun), Beamsmasher (drillgun), launchers, melee; AS VAL (t10_ar_p06_asvalor) because of its
 * shot effect (notes/weapons452/ASVAL-CRASH.md), it can come back once that is fixed */
static const struct { const char *ref; uint8_t kind; } bl_gun[] = {
    { "t10_pi_p12_paris30_mp", BL_PI }, { "t10_pi_p13_usugar9_mp", BL_PI }, { "t10_pi_p14_mable_mp", BL_PI }, { "t10_pi_p14_stiger_mp", BL_PI },
    { "t10_sm_p02_geasy9_mp", BL_SM }, { "t10_sm_p03_safox_mp", BL_SM }, { "t10_sm_p04_chuck9_mp", BL_SM }, { "t10_sm_p06_sroger3_mp", BL_SM },
    { "t10_sm_p12_roger31_mp", BL_SM }, { "t10_sm_p21_pparis90_mp", BL_SM }, { "t10_sm_p28_saug_mp", BL_SM }, { "t10_sm_p29_goslo_mp", BL_SM },
    { "t10_sm_p41_perth_mp", BL_SM }, { "t10_sm_p43_schuck_mp", BL_SM }, { "t10_sm_p44_napa_mp", BL_SM },
    { "t10_sh_p10_moslo500_mp", BL_SM }, { "t10_sh_p25_uncle12_mp", BL_SM }, { "t10_sh_p27_jhavana_mp", BL_SM },
    { "t10_ar_p01_coslo723_mp", BL_AR }, { "t10_ar_p02_aking74_mp", BL_AR }, { "t10_ar_p04_clove_mp", BL_AR }, { "t10_ar_p05_fable_mp", BL_AR },
    { "t10_ar_p05_rmary2_mp", BL_AR }, { "t10_ar_p22_able18_mp", BL_AR }, { "t10_ar_p23_love85_mp", BL_AR },
    { "t10_ar_p34_tbaker_mp", BL_AR }, { "t10_ar_p45_kent_mp", BL_AR }, { "t10_ar_p47_gilroy_mp", BL_AR },
    { "t10_lm_p01_aroger10_mp", BL_LM }, { "t10_lm_p02_puncle21_mp", BL_LM }, { "t10_lm_p07_ksugar58_mp", BL_LM }, { "t10_lm_p33_uxray_mp", BL_LM },
    { "t10_dm_p01_sroger25_mp", BL_LM }, { "t10_dm_p02_aeasy_mp", BL_LM }, { "t10_dm_p03_sgeorge550_mp", BL_LM }, { "t10_dm_p05_falove_mp", BL_LM },
    { "t10_dm_p09_svalor_mp", BL_LM },
    { "t10_sn_p08_ultiger_mp", BL_SN }, { "t10_sn_p09_droger_mp", BL_SN }, { "t10_sn_p24_love96_mp", BL_SN }, { "t10_sn_p26_mary82_mp", BL_SN },
    { "t10_sn_p46_hugo_mp", BL_SN } };
enum { BL_N = sizeof bl_gun / sizeof *bl_gun };
static const char *lab_w452_tag(void); static int lab_w452_lost(const char *s);
/* [debug] bo6_loot: -1 = the numbers above, 0 = off, 1..100 = this percentage everywhere (tests) */
static int bl_chance(int normal) {
    static int v = -2; extern int rt_setting_int(const char *, const char *, int);
    if (v == -2) v = rt_setting_int("debug", "bo6_loot", -1);
    return !lab_w452_tag()[0] ? 0 : v < 0 ? normal : v;
}
static int bl_roll(int normal) { int p = bl_chance(normal); return p > 0 && rand() % 100 < p; }
/* the gun with this number, complete with its standard parts, into w (0x60 bytes) */
static int bl_make(Ctx *c, int i, uint8_t *w) {
    uint64_t resolver = BR_RD64(IMG(0x566a038)); if (!resolver || lab_w452_lost(bl_gun[i].ref)) return 0;
    memset(w, 0, 0x60);
    if (!(lab_call(c, 0x3cf84c4, (uint64_t)(uintptr_t)bl_gun[i].ref, (uint64_t)(uintptr_t)w, resolver, 0) & 0xffffffffu)) return 0;
    if (!br_firearm(c, (uint64_t)(uintptr_t)w) || !brdd_model(*(uint16_t *)w)) return 0;
    wpn_std_parts(w); return 1;
}
/* a random gun of the kinds in mask (bit = BL_*), by the weights */
static const char *bl_pick(Ctx *c, unsigned mask, uint8_t *w) {
    for (int t = 0; t < 8; t++) {
        int sum = 0, k = 0, m = 0, at[BL_N]; for (int i = 0; i < BL_KINDS; i++) if (mask >> i & 1) sum += bl_weight[i];
        if (!sum) return NULL;
        int r = rand() % sum; for (int i = 0; i < BL_KINDS; i++) if (mask >> i & 1) { k = i; if ((r -= bl_weight[i]) < 0) break; }
        for (int i = 0; i < BL_N; i++) if (bl_gun[i].kind == k) at[m++] = i;
        int g = at[rand() % m]; if (bl_make(c, g, w)) return bl_gun[g].ref;
    }
    static int n; if (n++ < 5) { fprintf(stderr, "[bo6loot] no BO6 gun could be made\n"); fflush(stderr); }
    return NULL;
}
/* where a scriptable stands: its instance (0x98 bytes each, +0 the definition, +0x18 three floats) */
static int bl_where(unsigned num, float *o) {
    uint64_t inf = BR_RD64(IMG(0x5657e58)), tab = BR_RD64(IMG(0x5bb5f00)); if (!inf || !tab || num >= (uint32_t)BR_RD32(inf)) return 0;
    uint64_t s = tab + (uint64_t)num * 0x98; if (!BR_RD64(s)) return 0;
    for (int i = 0; i < 3; i++) o[i] = *(volatile float *)(uintptr_t)(s + 0x18 + 4 * i);
    return 1;
}
/* the player who opens it: the human next to it. Nobody there: a bot opens it (bots do that all over the map; until 2026-12-24 its gun then
 * fell at the feet of the only human, wherever that player was) */
static int bl_opener(unsigned num, float *o, int *known) {
    int who = -1; float best = 180.f * 180.f; *known = bl_where(num, o); if (!*known) return -1;
    for (int j = 0, mc = brd_maxc(); j < mc; j++) { uint64_t ps; if (brd_is_bot(j) || !brd_alive(j, &ps)) continue;
        const float *q = (const float *)(uintptr_t)(ps + 0x40); float dx = q[0] - o[0], dy = q[1] - o[1], dz = q[2] - o[2], d = dx * dx + dy * dy + dz * dz;
        if (d < best) { best = d; who = j; } }
    return who;
}
void rt_bo6_loot_chest(Ctx *c) {   /* rt.c case 0x4747478, before what the chest holds is made (the script's thread on the server) */
    static uint32_t seen[128]; static int ns, last; int now = br_now();
    if (ftue_live || !brdd_on() || bl_chance(1) <= 0) return;
    uint64_t vm = c->x[0]; if (BR_RD32(vm + 0xc1cc) < 1) return;
    /* its argument is an object (type 1); the object's row (24 bytes, table at vm + 0x3a88) has the class at +0x14 (9 = scriptable) and
     * the number at +4, as 0x2e808fc / 0x10fbbb8 read it (2026-12-24: the type 9 was looked for on the stack, so no chest ever counted) */
    uint64_t top = BR_RD64(vm + 0xc1c0); if (!top || *(uint8_t *)(uintptr_t)(top + 8) != 1) return;
    uint64_t row = BR_RD64(vm + 0x3a88); if (!row) return;
    row += 24ull * (uint32_t)BR_RD32(top); if (*(uint8_t *)(uintptr_t)(row + 0x14) != 9) return;
    uint32_t num = (uint32_t)BR_RD32(row + 4);
    if (now < last) ns = 0;
    last = now;
    for (int i = 0; i < ns && i < 128; i++) if (seen[i] == num) return;   /* one try for each chest */
    seen[ns++ % 128] = num;
    float o[3] = { 0, 0, 0 }; int known, who = bl_opener(num, o, &known); static int nl;
    int dmz = rt_dmz_exfil_n != 0, roll = who >= 0 && bl_roll(!dmz ? BL_CHEST_WZ : rt_dmz_in_fort() ? BL_CHEST_FORT : BL_CHEST_DMZ);
    if (nl < 40 && !roll) { nl++; fprintf(stderr, "[bo6loot] chest %u (%s %.0f %.0f %.0f), player %d: no BO6 gun\n", num, known ? "at" : "place not known", o[0], o[1], o[2], who); fflush(stderr); }
    if (!roll) return;
    static uint8_t w[0x60]; BrSave s; br_save(c, &s); const char *ref = bl_pick(c, (1u << BL_KINDS) - 1, w); br_load(c, &s);
    uint64_t ps; if (!ref || !brd_alive(who, &ps)) return;
    while (__atomic_exchange_n(&brdd_lock, 1, __ATOMIC_ACQUIRE)) { while (brdd_lock) __builtin_ia32_pause(); }
    if (brdd_qn < 32) { BrDrop *d = &brdd_q[brdd_qn++]; memset(d, 0, sizeof *d); d->id = (int16_t)who; d->n = 1; d->give = 1;
        for (int j = 0; j < 3; j++) d->pos[j] = *(float *)(uintptr_t)(ps + 0x40 + 4 * j); memcpy(d->desc[0], w, 0x60); }
    __atomic_store_n(&brdd_lock, 0, __ATOMIC_RELEASE);
    if (nl++ < 80) { fprintf(stderr, "[bo6loot] chest %u (%s %.0f %.0f %.0f), player %d: %s\n", num, known ? "at" : "place not known", o[0], o[1], o[2], who, ref); fflush(stderr); }
}
