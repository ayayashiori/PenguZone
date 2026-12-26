/* [w452] The BO6 guns' zones: loading them after the front end, save-data names, table override, picture packs.
 * Included by runtime/lab_offline.c (Windows, Linux) and tools/android/w452/w452_android.c (Android): the same code on every
 * platform. Needs lab_call, ld64, IMG, rt_host_path, stdio / stdlib / string. */
/* ---- Forced common/frontend zone load (offline port): the CDNi state machine never mounts the
 * non-on-disc scenarios (root, frontend), so nothing ever requests their zones. The shards are
 * installed into files/zone/ (output/WZM/install_zones.py); here we ask the engine's own
 * DB_LoadXAssets (0xfc37f0) to load them, the same call the CDNi driver uses for the bootstrap zones.
 * XZoneInfo = { const char *name; uint32 allocFlags; uint32 freeFlags; int32 0xffff } (0x18 bytes).
 * WZM_LAB_ZONES="name:hexflags,..." gives the list (1 = the default list); unset or 0 = off (the default). */
#define DB_LOADXASSETS    0xfc37f0    /* void DB_LoadXAssets(XZoneInfo *zones, uint count, int mode) */
#define DB_ZONE_STATUS    0xfc3e24    /* int  zone status by name (0..4) — diagnostic only */
typedef struct { uint64_t name; uint32_t alloc; uint32_t freef; int32_t tail; int32_t pad; } lab_xzone;
static char      lab_zone_names[256][64];
static lab_xzone lab_zones[256];
static int       lab_nzones = 0;

static void lab_zone_status(Ctx *c, const char *why) {
    char buf[512]; int o = 0;
    for (int i = 0; i < lab_nzones && o < (int)sizeof buf - 80; i++)
        o += snprintf(buf + o, sizeof buf - o, " %s=%d", lab_zone_names[i],
                      (int)lab_call(c, DB_ZONE_STATUS, (uint64_t)(uintptr_t)lab_zone_names[i], 0, 0, 0));
    fprintf(stderr, "[lab] zones(%s):%s\n", why, buf); fflush(stderr);
}

/* [w452] New guns and attachments in the save-data (DDL) enums. A loadout keeps a weapon / attachment only if its name
 * is a member of the DDL enum "LoadoutWeapon" (162 in 3.10, stored in 8 bits) / "Attachment" (3905, 16 bits) of the
 * loadout DDLs (code_post_gfx: ddl/mp/privateloadouts.ddl etc.); WEAPON.EquipBaseWeapon / attachment:set() silently
 * keep the old value otherwise. At the first Lua call (the DDLs are loaded, no loadout touched yet) the names of
 * wzm_w452_names.txt ("w <base name>" / "a <attachment>" per line; WZM_W452_NAMES = other file) are appended to both
 * enums of every loadout DDL: new hash table (sorted {fnv1a64(name), index}) and name array, counts raised, and the
 * enum fields' max value raised as far as their bit size allows. The saved data keeps its layout: the field sizes
 * stay. Arrays indexed by the enum (weapon_xp, blueprints) keep their 162 entries; the new guns have no place there.
 * DDLDef: +0x20 structs (56 B: +0x10 members, +0x20 u32 count), +0x28 enums (40 B: +0 name, +8 {u64 hash, u64 index}[],
 * +0x10/+0x14 u32 count, +0x18 char*[], +0x20 u32 count), +0x30 next DDLDef (older versions), +0x40 u32 structs,
 * +0x44 u32 enums. Member (32 B): +8 u32 bits, +0x14 u32 max, +0x1a u16 enum, +0x1e u8 type (0x0a = enum). */
#define DB_FIND_HEADER 0xfc2274   /* XAssetHeader DB_FindXAssetHeader(type, const char *name, int allowDefault) */
static uint64_t lab_fnv64(const char *s) { uint64_t h = 0xcbf29ce484222325ull; for (; *s; s++) h = (h ^ (uint8_t)*s) * 0x100000001b3ull; return h; }
static int lab_cmp_he(const void *a, const void *b) {
    uint64_t x = *(const uint64_t *)a, y = *(const uint64_t *)b; return x < y ? -1 : x > y;
}
/* [w452] The networked weapon names. A match registers only the weapons named in the netconststrings lists of type 0xe
 * ("ncs_wep_<zone>": code_post_gfx 1, global_shared_mp 48, global_stream_mp 250, ingame_* and the map's "ncs_wep_level");
 * a gun missing from all of them is dropped at spawn (the class keeps the other weapons, the player holds the secondary).
 * The global lists are registered as their zones load; only the level list is looked up by name, once per map
 * (0x1450064: DB_FindXAssetHeader(79, "ncs_wep_level", 0)). That lookup gets a copy of the map's list with the "w" guns of
 * wzm_w452_names.txt added as "<base>_mp", sorted like the game's lists (strcmp). Server and client are the same process
 * here, so both sides see the same list. Asset (40 B): {u64 hash, u32 type 0xe, u32 group, u64 0, u32 count at +0x14,
 * u32 hash at +0x18, +0x20 char *[]}. Off unless WZM_W452_LEVEL=1: the list zone carries its own list (ncs_wep_<zone>, group 1)
 * and that is enough (tested 2026-12-18). WZM_W452_TRACE=1 also logs the weapon / attachment / list lookups. */
static char *w452_guns[512]; static int w452_ngun = -1;
static int lab_w452_lost(const char *s);   /* [bo6safe] left out, further down */
/* the names file: WZM_W452_NAMES, else wzm_w452_names.txt in the game's zone folder (next to the BO6 gun zones) */
static FILE *lab_w452_open_names(void) {
    const char *fn = getenv("WZM_W452_NAMES");
    if (fn && *fn) return fopen(fn, "rb");
    extern const char *rt_host_path(const char *g, char *out, size_t n);
    char hp[1024];
    rt_host_path("/storage/emulated/0/Android/data/com.activision.callofduty.wzm310x/files/zone/wzm_w452_names.txt", hp, sizeof hp);
    return fopen(hp, "rb");
}
static void lab_w452_load_guns(void) {
    if (w452_ngun >= 0) return;
    w452_ngun = 0;
    FILE *f = lab_w452_open_names(); if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f) && w452_ngun < 512) {
        size_t l = strlen(line); while (l && (line[l-1] == '\n' || line[l-1] == '\r' || line[l-1] == ' ')) line[--l] = 0;
        if (l < 3 || line[0] != 'w' || line[1] != ' ' || lab_w452_lost(line + 2)) continue;
        char *cp = malloc(l + 2); if (!cp) break;
        memcpy(cp, line + 2, l - 2); memcpy(cp + l - 2, "_mp", 4); w452_guns[w452_ngun++] = cp;
    }
    fclose(f);
}
/* [bo6safe] (2026-12-24, Luka: BO6 ready for players) A missing or damaged BO6 file must not stop the game: that gun is left out.
 *  - Every start, cheap: is the file there, a fastfile whose length is the one in its header (+0x14 = length - 224, true for all 745 files
 *    we have made), and not zeros at its end (what a power cut leaves). With wzm_w452_files.txt (tools/weapons452/setsums.py, lines
 *    "<size> <xxh64> <file>", next to the zones) also the size of the other files of the set.
 *  - After a start that ended while the guns were loading (wzm_w452_start.txt, lab_w452_guard) the whole content of every file is compared
 *    with that list; what is wrong goes into wzm_w452_bad.txt and is compared again at each start until it is repaired.
 *  - After two such starts in a row the set stays off (w452_why 2) until the player asks for it again (w452:retry).
 * Shared files (list zone, picture packs, effects, sounds) are needed by every gun: one of them wrong = the whole set off (w452_why 1).
 * The phone does the same in wzm_android.js w452Set, before the game starts, and gives the result to w452_use (w452_android.c). */
static char w452_lostl[16384] = "|"; static int w452_nlost;   /* the guns left out: "|t10_ar_a|t10_sm_b|", and the operators (by the name the save has: "shadow_ar_western") */
static int w452_nlosto;   /* how many of them are operators */
static int w452_why;   /* 1 = a shared file is missing or damaged, 2 = the game ended twice while it loaded the guns */
static const char *lab_w452_path(const char *file, char *hp, size_t n) {   /* a file in the zone folder; w452_* (animations, sounds) can be next to wzm.exe (omni_clips.inc w4a_open) */
    if (!strncmp(file, "w452_", 5)) { FILE *f = fopen(file, "rb"); if (f) { fclose(f); snprintf(hp, n, "%s", file); return hp; } }
    extern const char *rt_host_path(const char *g, char *out, size_t n);
    char g[256]; snprintf(g, sizeof g, "/storage/emulated/0/Android/data/com.activision.callofduty.wzm310x/files/zone/%s", file);
    rt_host_path(g, hp, n); return hp;
}
/* is this gun left out? A base name, or an engine weapon name (t10_ar_a_mp+sight|0) */
static int lab_w452_lost(const char *s) {
    size_t n = strcspn(s, "+|#"); char k[112];
    if (!w452_nlost || !n || n > 100) return 0;
    if (n > 3 && !strncmp(s + n - 3, "_mp", 3)) n -= 3;
    k[0] = '|'; memcpy(k + 1, s, n); k[n + 1] = '|'; k[n + 2] = 0; return strstr(w452_lostl, k) != NULL;
}
static int lab_w452_lost_bp(const char *s) {   /* a blueprint of such a gun: <gun>_<theme> */
    for (const char *p = w452_lostl + 1; w452_nlost && *p; ) { size_t n = strcspn(p, "|"); if (n && !strncmp(s, p, n) && s[n] == '_') return 1; p += n; if (*p) p++; }
    return 0;
}
static int lab_w452_ff_ok(const char *hp) {   /* 1 = whole, 0 = not there, -1 = cut off or empty */
    FILE *f = fopen(hp, "rb"); if (!f) return 0;
    unsigned char h[24] = {0}, e[64] = {0}; int ok = fread(h, 1, sizeof h, f) == sizeof h && !memcmp(h, "IWffn100", 8), nz = 0;
    if (ok && !fseek(f, -64, SEEK_END) && fread(e, 1, sizeof e, f) == sizeof e) for (int i = 0; i < 64; i++) nz |= e[i];
    long n = ftell(f); fclose(f);
    return ok && nz && (uint32_t)n == ((uint32_t)h[20] | (uint32_t)h[21] << 8 | (uint32_t)h[22] << 16 | (uint32_t)h[23] << 24) + 224u ? 1 : -1;
}
static int lab_w452_zone_file(const char *zone) {   /* the zone is there and whole */
    char n[128], hp[1024]; snprintf(n, sizeof n, "%s.ff", zone); return lab_w452_ff_ok(lab_w452_path(n, hp, sizeof hp)) == 1;
}
/* XXH64 (seed 0) of a file, as in the package's plan; 0 = not readable */
static uint64_t lab_w452_sum(const char *hp) {
    const uint64_t P1 = 0x9E3779B185EBCA87ull, P2 = 0xC2B2AE3D27D4EB4Full, P3 = 0x165667B19E3779F9ull, P4 = 0x85EBCA77C2B2AE63ull, P5 = 0x27D4EB2F165667C5ull;
#define XR(x, r) ((x) << (r) | (x) >> (64 - (r)))
#define X1(a, w) (XR((a) + (w) * P2, 31) * P1)
    FILE *f = fopen(hp, "rb"); if (!f) return 0;
    enum { CAP = 1 << 20 }; unsigned char *b = malloc(CAP); if (!b) { fclose(f); return 0; }   /* 32 divides CAP */
    uint64_t v[4] = { P1 + P2, P2, 0, 0 - P1 }, h, w, tot = 0; size_t n, i = 0;
    while ((n = fread(b, 1, CAP, f)) > 0) {
        tot += n; for (i = 0; i + 32 <= n; i += 32) for (int k = 0; k < 4; k++) { memcpy(&w, b + i + 8 * k, 8); v[k] = X1(v[k], w); }
        if (n < CAP) break;
        i = n;
    }
    if (tot >= 32) { h = XR(v[0], 1) + XR(v[1], 7) + XR(v[2], 12) + XR(v[3], 18); for (int k = 0; k < 4; k++) h = (h ^ X1(0, v[k])) * P1 + P4; }
    else h = P5;
    h += tot;
    for (; i + 8 <= n; i += 8) { memcpy(&w, b + i, 8); h = XR(h ^ X1(0, w), 27) * P1 + P4; }
    if (i + 4 <= n) { uint32_t u; memcpy(&u, b + i, 4); h = XR(h ^ (uint64_t)u * P1, 23) * P2 + P3; i += 4; }
    for (; i < n; i++) h = XR(h ^ b[i] * P5, 11) * P1;
    h ^= h >> 33; h *= P2; h ^= h >> 29; h *= P3; h ^= h >> 32;
    free(b); fclose(f); return h ? h : 1;
#undef XR
#undef X1
}
/* How many starts in a row ended while the guns were loading. The file says so: count + 1 before the first zone is asked for, 0 some
 * 15 s after the last one is in (lab_force_zones_batch). */
#define W452_GUARD "wzm_w452_start.txt"
static int lab_w452_guard(int set) {   /* set < 0: read, else write */
    char hp[1024], l[16] = ""; lab_w452_path(W452_GUARD, hp, sizeof hp);
    FILE *f = fopen(hp, set < 0 ? "rb" : "wb"); if (!f) return 0;
    if (set < 0) { if (!fgets(l, sizeof l, f)) l[0] = 0; set = atoi(l); } else { snprintf(l, sizeof l, "%d\n", set); fwrite(l, 1, strlen(l), f); }
    fclose(f); return set;
}
#ifdef W4A_OPEN   /* the phone: wzm_android.js w452Set has decided before the game started (w452_use) */
static char w452_tagv[8];
static const char *lab_w452_set(void) { return w452_tagv; }
static const char *lab_w452_tag(void) { return w452_tagv; }
#else
typedef struct { char name[72]; uint64_t size, sum; int bad; } W452File;
static W452File *w452_fl; static int w452_nfl;
static void lab_w452_files(void) {   /* wzm_w452_files.txt, and what wzm_w452_bad.txt names of it */
    char hp[1024], l[256], n[72]; unsigned long long s, x; int cap = 0;
    FILE *f = fopen(lab_w452_path("wzm_w452_files.txt", hp, sizeof hp), "rb");
    while (f && fgets(l, sizeof l, f)) if (sscanf(l, "%llu %llx %71s", &s, &x, n) == 3) {
        if (w452_nfl == cap) { W452File *q = realloc(w452_fl, (size_t)(cap = cap ? cap * 2 : 256) * sizeof *q); if (!q) break; w452_fl = q; }
        W452File *e = &w452_fl[w452_nfl++]; snprintf(e->name, sizeof e->name, "%s", n); e->size = s; e->sum = x; e->bad = 0; }
    if (f) fclose(f);
    if ((f = fopen(lab_w452_path("wzm_w452_bad.txt", hp, sizeof hp), "rb"))) {
        while (fgets(l, sizeof l, f)) if (sscanf(l, "%71s", n) == 1) for (int i = 0; i < w452_nfl; i++) if (!strcmp(w452_fl[i].name, n)) w452_fl[i].bad = 1;
        fclose(f); }
}
static W452File *lab_w452_file(const char *name) { for (int i = 0; i < w452_nfl; i++) if (!strcmp(w452_fl[i].name, name)) return &w452_fl[i]; return NULL; }
/* 1 = good, 0 = not there, -1 = damaged. deep: compare the content too (always for a file that was found damaged before) */
/* the empty zone that stands in for the language copies ("ww_", "eng_" ...) our zones do not have (rt.c [w452]; without it DEV ERROR 6036 and
 * a crash at every start). It is made here, so no package has to bring it: one empty text, no assets, every number a size, a count or a
 * version. The same bytes in wzm_android.js w452Empty. Our own copy is written when there is none or a damaged one; if that fails the
 * check right after it switches the set off. */
static void lab_w452_empty(void) {
    static const uint32_t v[][2] = { {0x08, 0x17}, {0x0c, 0x22ab}, {0x14, 68}, {0x18, 0xf545f430}, {0x1c, 0x199886}, {0x20, 0x199886}, {0x24, 0x199886}, {0x38, 40}, {0x40, 0x2541ca},
        {0x50, 0x9670}, {0x58, 0x6683c00}, {0x80, 0xafd60}, {0xc0, 8}, {0xe0, 0x43574902}, {0xe4, 40}, {0xe8, 0x0f010000}, {0xec, 42}, {0xf0, 40}, {0xf8, 0x10acc} };
    unsigned char b[292] = "IWffn100"; char hp[1024], nw[1040]; lab_w452_path("wzm_empty.ff", hp, sizeof hp); int r = lab_w452_ff_ok(hp); if (r == 1) return;
    for (unsigned i = 0; i < sizeof v / sizeof *v; i++) for (int k = 0; k < 4; k++) b[v[i][0] + k] = (unsigned char)(v[i][1] >> 8 * k);
    memset(b + 0x102, 0xff, 8); memset(b + 0x112, 0xff, 8); b[0x102] = b[0x112] = 0xfe;   /* "the list follows here", twice */
    snprintf(nw, sizeof nw, "%s.new", hp); FILE *f = fopen(nw, "wb"); int ok = f && fwrite(b, 1, sizeof b, f) == sizeof b; if (f && fclose(f)) ok = 0;
    if (ok) { remove(hp); ok = !rename(nw, hp); }   /* never into the old file: it can be a link that other folders share */
    if (!ok) remove(nw);
    fprintf(stderr, "[w452] wzm_empty.ff was %s: %s\n", r ? "damaged" : "missing", ok ? "written" : "could not be written"); fflush(stderr);
}
static int lab_w452_check(const char *name, int deep) {
    char hp[1024]; lab_w452_path(name, hp, sizeof hp); size_t l = strlen(name); W452File *e = lab_w452_file(name);
    int r = l > 3 && !strcmp(name + l - 3, ".ff") ? lab_w452_ff_ok(hp) : 1;
    FILE *f = fopen(hp, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); uint64_t n = (uint64_t)(uint32_t)ftell(f); fclose(f);
    if (r == 1 && e) { if (n != (uint32_t)e->size) r = -1; else if (deep || e->bad) { e->bad = lab_w452_sum(hp) != e->sum; if (e->bad) r = -1; } }
    if (r < 0) fprintf(stderr, "[w452] %s is damaged\n", name);
    return r;
}
/* [w452] (2026-12-23) Is the BO6 set usable, and which one is it? "" = not used: no list zone or names file, a shared file is wrong, no gun
 * is left, or WZM_W452=0. Else "x" and four letters, made from the names file, the size of the list zone and the guns left out. The lobby
 * version (lab_offline.c lobby_wzv) carries it: a host sends BO6 guns, camos and operators by names, numbers and table rows that a game
 * without the same set does not have, so only games with the same set, with the same guns in it, meet. Without the files the version is
 * the plain one. The same in wzm_android.js w452Set: both must give the same letters. */
static const char *lab_w452_set(void) {   /* the set that is installed */
    static char tag[8]; static volatile int done; if (done) return tag;
    const char *off = getenv("WZM_W452");
    char hp[1024], line[256], num[24], t[8] = ""; int guns = 0, ch; uint32_t h = 2166136261u;
    FILE *f = off && *off == '0' ? NULL : lab_w452_open_names(); if (!f) { done = 1; return tag; }
    int deep = lab_w452_guard(-1) == 1; lab_w452_files();
    if (deep) fprintf(stderr, "[w452] the last start ended while the BO6 guns were loading: checking %d files\n", w452_nfl);
    /* needed by every gun; all but the list zone and the empty one only when the list of files names them */
    static const char *shared[] = { "wzm_bo6_list.ff", "wzm_bo6_list.xpak", "wzm_bo6_list-00000.xsub", "wzm_bo6_fx.ff", "wzm_bo6_snd.ff",
        "wzm_bo6_camo.ff", "wzm_bo6_camo.xpak", "wzm_bo6_camo-00000.xsub",
        "w452_anims.bin", "w452_anims.txt", "w452_times.txt", "w452_lists.bin", "w452_sounds.bin", "wzm_empty.ff" };
    lab_w452_empty();
    for (unsigned i = 0; i < sizeof shared / sizeof *shared; i++) if (!i || i == sizeof shared / sizeof *shared - 1 || lab_w452_file(shared[i])) {
        int r = lab_w452_check(shared[i], deep); if (r != 1) { w452_why = 1; if (!r) fprintf(stderr, "[w452] %s is missing\n", shared[i]); } }
    size_t o = 1; w452_lostl[0] = '|'; w452_lostl[1] = 0;
    while (fgets(line, sizeof line, f)) {
        for (const char *p = line; *p; p++) if (*p != '\r') h = (h ^ (uint8_t)*p) * 16777619u;
        size_t l = strlen(line); while (l && (line[l-1] == '\n' || line[l-1] == '\r' || line[l-1] == ' ')) line[--l] = 0;
        if (l < 3 || l > 90 || line[1] != ' ') continue;
        char z[128], zn[64], sl[64];
        if (line[0] == 'o' && sscanf(line + 2, "%63s %63s", zn, sl) == 2) {   /* a BO6 operator: "o <file> <operator name>" */
            static const char *part[] = { ".ff", ".xpak", "-00000.xsub" }; int r = 1;
            for (int i = 0; i < 3 && r == 1; i++) { snprintf(z, sizeof z, "wzm_bo6_op_%s%s", zn, part[i]); if (!i || lab_w452_file(z)) r = lab_w452_check(z, deep); }
            if (r != 1 && !lab_w452_lost(sl) && o + strlen(sl) + 2 < sizeof w452_lostl) { o += (size_t)snprintf(w452_lostl + o, sizeof w452_lostl - o, "%s|", sl); w452_nlost++; w452_nlosto++;
                fprintf(stderr, "[w452] operator %s left out: %s is %s\n", sl, z, r ? "damaged" : "missing"); }
            continue; }
        if (line[0] != 'w') continue;
         snprintf(z, sizeof z, "wzm_%s_mp.ff", line + 2); guns++;
        int r = lab_w452_check(z, deep); if (!r) { snprintf(z, sizeof z, "wzm_%s.ff", line + 2); r = lab_w452_check(z, deep); }
        if (r != 1 && o + l < sizeof w452_lostl) { o += (size_t)snprintf(w452_lostl + o, sizeof w452_lostl - o, "%s|", line + 2); w452_nlost++; if (strncmp(line + 2, "t10_", 4)) w452_why = 1;   /* a launcher's round, not a gun: which gun fires it is not known here */
            fprintf(stderr, "[w452] %s left out: its file is %s\n", line + 2, r ? "damaged" : "missing"); }
    }
    fclose(f);
    int nb = 0; for (int i = 0; i < w452_nfl; i++) nb += w452_fl[i].bad;
    lab_w452_path("wzm_w452_bad.txt", hp, sizeof hp);
    if (!nb) remove(hp); else if ((f = fopen(hp, "wb"))) { for (int i = 0; i < w452_nfl; i++) if (w452_fl[i].bad) fprintf(f, "%s\n", w452_fl[i].name); fclose(f); }
    if ((f = fopen(lab_w452_path("wzm_bo6_list.ff", hp, sizeof hp), "rb"))) { fseek(f, 0, SEEK_END); snprintf(num, sizeof num, "%ld", ftell(f)); fclose(f); } else num[0] = 0;
    for (int i = 0; (ch = num[i]); i++) h = (h ^ (uint8_t)ch) * 16777619u;
    if (w452_nlost) for (const char *p = w452_lostl; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    /* The number of the code that sends BO6 names between two games. One more for every change that both sides need (ddls[], the name tables), here
     * and in wzm_android.js w452Set: games with a different number do not meet with BO6 on. 2 = with ddl/mp/playerdata.ddl (2026-12-24) */
    for (const char *p = "#2"; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
    if (!guns || w452_nlost - w452_nlosto == guns) w452_why = 1;
    if (!w452_why) { t[0] = 'x'; for (int i = 1; i < 5; i++, h /= 26) t[i] = (char)('a' + h % 26); }
    else { fprintf(stderr, "[w452] the BO6 set is not complete (%d guns, %d without their zone): not used\n", guns, w452_nlost - w452_nlosto); w452_nlost = w452_nlosto = 0; w452_lostl[1] = 0; }
    fflush(stderr); memcpy(tag, t, sizeof tag); done = 1; return tag;
}
/* [bo6onoff] (2026-12-23, Luka: players with and without the BO6 guns play together) BO6 GUNS: OFF ([game] bo6_guns = 0) = the set is
 * there but nothing of it is loaded, from the start of the game to its end: the same game as one without the files, and the plain
 * version. The setting is read once; a change counts from the next start (the menu offers to start the game again). */
static const char *lab_w452_tag(void) {   /* the set this game runs with */
    static volatile int on = -1; extern int rt_setting_int(const char *, const char *, int);
    if (on < 0) { int v = rt_setting_int("game", "bo6_guns", 1) != 0;
        if (!v && lab_w452_set()[0]) { fprintf(stderr, "[w452] BO6 GUNS is OFF: the set stays unused\n"); fflush(stderr); }
        if (v && lab_w452_set()[0] && lab_w452_guard(-1) >= 2) { v = 0; w452_why = 2; fprintf(stderr, "[w452] two starts ended while the BO6 guns were loading: the set stays off\n"); fflush(stderr); }   /* [bo6safe] */
        if (!v) { w452_nlost = w452_nlosto = 0; w452_lostl[1] = 0; }   /* off: every BO6 gun is out, not single ones */
        on = v; }
    return on ? lab_w452_set() : "";
}
#endif
/* a name of the BO6 set (gun, attachment, camo, blueprint)? The names file, and "t10_" when the files are gone */
static int lab_w452_is_name(const char *s) {
    static uint32_t *h; static int n; static volatile int done;
    if (!strncmp(s, "t10_", 4)) return 1;
    if (!done) {
        FILE *f = lab_w452_open_names(); char line[256], w[128]; int cap = 0;
        while (f && fgets(line, sizeof line, f)) if (line[0] && strchr("wacbo", line[0]) && line[1] == ' ' && sscanf(line + 2, line[0] == 'o' ? "%*s %127s" : "%127s", w) == 1) {
            if (n == cap) { uint32_t *p = realloc(h, (size_t)(cap = cap ? cap * 2 : 1024) * sizeof *h); if (!p) break; h = p; }
            uint32_t v = 2166136261u; for (const char *p = w; *p; p++) v = (v ^ (uint8_t)*p) * 16777619u; h[n++] = v; }
        if (f) fclose(f);
        done = 1;
    }
    uint32_t v = 2166136261u; for (const char *p = s; *p; p++) v = (v ^ (uint8_t)*p) * 16777619u;
    for (int i = 0; i < n; i++) if (h[i] == v) return 1;
    return 0;
}
/* [bo6safe] what the saved classes must not give to the game: with the set off every BO6 name, else only the guns left out */
static int lab_w452_held(const char *s) { return lab_w452_tag()[0] ? lab_w452_lost(s) : lab_w452_is_name(s); }
static char *lab_w452_auto_zones(void) {
    if (!lab_w452_tag()[0]) return NULL;
    FILE *f = lab_w452_open_names(); if (!f) return NULL;
    size_t cap = 256 * 64, len = 0; char *out = malloc(cap), line[256]; int n = 0;
    if (!out) { fclose(f); return NULL; }
    out[0] = 0;
    /* the guns' own tracers, lasers and effects (tools/weapons452/fxconv.py) and sounds (sndconv.py): first, the gun zones point to them */
    if (lab_w452_zone_file("wzm_bo6_fx")) len += (size_t)snprintf(out + len, cap - len, "wzm_bo6_fx,");
    if (lab_w452_zone_file("wzm_bo6_snd")) len += (size_t)snprintf(out + len, cap - len, "wzm_bo6_snd,");
    /* the BO6 camos 3.10 does not have (tools/weapons452/camoconv.py, 2026-12-21); their pictures are in the list zone's pack */
    if (lab_w452_zone_file("wzm_bo6_camo")) len += (size_t)snprintf(out + len, cap - len, "wzm_bo6_camo,");
    while (fgets(line, sizeof line, f) && n < 120) {
        size_t l = strlen(line); while (l && (line[l-1] == '\n' || line[l-1] == '\r' || line[l-1] == ' ')) line[--l] = 0;
        if (l < 3 || line[0] != 'w' || line[1] != ' ' || l > 80 || lab_w452_lost(line + 2)) continue;
        char z[100];
        snprintf(z, sizeof z, "wzm_%s_mp", line + 2);
        if (!lab_w452_zone_file(z)) { snprintf(z, sizeof z, "wzm_%s", line + 2); if (!lab_w452_zone_file(z)) continue; }
        if (len + strlen(z) + 2 >= cap) break;
        len += (size_t)snprintf(out + len, cap - len, "%s,", z); n++;
    }
    if (!n) { fclose(f); free(out); return NULL; }
    /* [bo6safe] the operators' models (lines "o <file> <operator name>"); without such a line their files are not loaded, as before */
    int no = 0; rewind(f);
    while (fgets(line, sizeof line, f) && no < 40) {
        char zn[64], sl[64], z[100]; if (line[0] != 'o' || line[1] != ' ' || sscanf(line + 2, "%63s %63s", zn, sl) != 2 || lab_w452_lost(sl)) continue;
        snprintf(z, sizeof z, "wzm_bo6_op_%s", zn); if (!lab_w452_zone_file(z) || len + strlen(z) + 16 >= cap) continue;
        len += (size_t)snprintf(out + len, cap - len, "%s,", z); no++;
    }
    len += (size_t)snprintf(out + len, cap - len, "wzm_bo6_list");
    /* blueprint zones (2026-12-21, bo6conv.py BP_ZONE): lines "b <blueprint>" load wzm_bp_<blueprint> after every gun zone.
     * Each holds one BO6 blueprint with its own models; its copies of the blueprint assets replace the gun zone's, which
     * have the BO6 name and picture but no models of their own (the 3.10 model / material pools cannot hold all 450). */
    /* WZM_W452_BP_MAX (default 24): at most that many, the 3.10 model / material pools have little room left */
    const char *bm = getenv("WZM_W452_BP_MAX"); int bpmax = bm && *bm ? atoi(bm) : 24;
    int nb = 0; rewind(f);
    while (fgets(line, sizeof line, f) && n + nb < 240 && nb < bpmax) {
        size_t l = strlen(line); while (l && (line[l-1] == '\n' || line[l-1] == '\r' || line[l-1] == ' ')) line[--l] = 0;
        if (l < 3 || line[0] != 'b' || line[1] != ' ' || l > 80 || lab_w452_lost_bp(line + 2)) continue;
        char z[100]; snprintf(z, sizeof z, "wzm_bp_%s", line + 2);
        if (!lab_w452_zone_file(z) || len + strlen(z) + 2 >= cap) continue;
        len += (size_t)snprintf(out + len, cap - len, ",%s", z); nb++;
    }
    fclose(f);
    fprintf(stderr, "[w452] %d BO6 gun zones + wzm_bo6_list + %d operator zones + %d blueprint zones found: loading them after the front end\n", n, no, nb); fflush(stderr);
    return out;
}
static int lab_cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
int lab_w452_find_hook(Ctx *c) {
    static int trace = -1; if (trace < 0) { const char *e = getenv("WZM_W452_TRACE"); trace = e && *e == '1'; }
    int ty = (int)(c->x[0] & 0xffffffff);
    if (ty != 79 && !(trace && (ty == 60 || ty == 59 || ty == 73 || ty == 119 || ty == 122))) return 0;
    const char *nm = (const char *)(uintptr_t)c->x[1]; if (!nm) return 0;
    if (trace) {
        static uint64_t seen[4096]; static int ns = 0; uint64_t h = 0xcbf29ce484222325ull ^ (uint64_t)ty; int dup = 0;
        for (const char *q = nm; *q && q - nm < 200; q++) h = (h ^ (uint8_t)*q) * 0x100000001b3ull;
        for (int i = 0; i < ns; i++) if (seen[i] == h) { dup = 1; break; }
        if (!dup) { if (ns < 4096) seen[ns++] = h;
            fprintf(stderr, "[w452] find %s %.200s (allowDefault %d)\n", ty == 60 ? "weapon" : ty == 59 ? "attachment" : ty == 73 ? "stringtable" : ty == 119 ? "scriptbundle" : ty == 122 ? "camo" : "netconststrings",
                    nm, (int)(c->x[2] & 0xff));
            static __thread int tbusy = 0;
            if (ty == 122 && !tbusy) {   /* [w452 camo diag, 2026-12-22] which camo the lookup returns and its first pictures */
                uint64_t sv3[31]; memcpy(sv3, c->x, sizeof sv3);
                tbusy = 1; uint64_t a = lab_call(c, DB_FIND_HEADER, sv3[0], sv3[1], sv3[2], 0); tbusy = 0;
                memcpy(c->x, sv3, sizeof sv3);
                if (a) { const uint8_t *cb = (const uint8_t *)(uintptr_t)a; const uint8_t *im = *(const uint8_t *const *)(cb + 0x10);
                    fprintf(stderr, "[w452]   -> camo %#llx hash %016llx +8 %08x +c %08x pic0 %p", (unsigned long long)a,
                            (unsigned long long)*(const uint64_t *)cb, *(const uint32_t *)(cb + 8), *(const uint32_t *)(cb + 0xc), (const void *)im);
                    if (im) fprintf(stderr, " (hash %016llx fmt %02x data %p)", (unsigned long long)*(const uint64_t *)im, im[0x2a], *(void *const *)(im + 0x30));
                    fprintf(stderr, "\n"); }
                else fprintf(stderr, "[w452]   -> camo not found\n");
            }
            if (ty == 73 && !tbusy) {   /* which copy the lookup finds: its rows (a copy from a BO6 zone has more) */
                uint64_t sv2[31]; memcpy(sv2, c->x, sizeof sv2);
                tbusy = 1; uint64_t a = lab_call(c, DB_FIND_HEADER, sv2[0], sv2[1], sv2[2], 0); tbusy = 0;
                memcpy(c->x, sv2, sizeof sv2);
                if (a) fprintf(stderr, "[w452]   -> %#llx: %u columns, %u rows\n", (unsigned long long)a,
                               *(uint32_t *)(uintptr_t)(a + 8), *(uint32_t *)(uintptr_t)(a + 0xc));
            } }
    }
    if (ty != 79 || strcmp(nm, "ncs_wep_level") != 0) return 0;
    { static int lv = -1; if (lv < 0) { const char *e = getenv("WZM_W452_LEVEL"); lv = e && *e == '1'; } if (!lv) return 0; }
    lab_w452_load_guns(); if (w452_ngun <= 0) return 0;
    static __thread int busy = 0; if (busy) return 0;
    uint64_t sv[31]; memcpy(sv, c->x, sizeof sv);
    busy = 1; uint64_t a = lab_call(c, DB_FIND_HEADER, sv[0], sv[1], sv[2], 0); busy = 0;
    memcpy(c->x, sv, sizeof sv);
    static uint64_t last_src = 0, last_out = 0;
    if (!a) { c->x[0] = 0; return 1; }
    if (a == last_src && last_out) { c->x[0] = last_out; return 1; }
    uint32_t n = *(uint32_t *)(uintptr_t)(a + 0x14); char **old = *(char ***)(uintptr_t)(a + 0x20);
    char **arr = malloc(sizeof(char *) * (n + (uint32_t)w452_ngun)); uint8_t *na = malloc(0x28);
    if (!arr || !na || (n && !old)) { free(arr); free(na); c->x[0] = a; return 1; }
    uint32_t m = 0;
    for (uint32_t i = 0; i < n; i++) arr[m++] = old[i];
    for (int g = 0; g < w452_ngun; g++) {
        int have = 0; for (uint32_t i = 0; i < n; i++) if (old[i] && strcmp(old[i], w452_guns[g]) == 0) { have = 1; break; }
        if (!have) arr[m++] = w452_guns[g];
    }
    qsort(arr, m, sizeof *arr, lab_cmp_str);
    memcpy(na, (void *)(uintptr_t)a, 0x28);
    *(uint32_t *)(na + 0x14) = m; *(char ***)(na + 0x20) = arr;
    last_src = a; last_out = (uint64_t)(uintptr_t)na;
    fprintf(stderr, "[w452] ncs_wep_level: %u -> %u weapon names\n", n, m);
    w452_rearm = 1;
    c->x[0] = last_out; return 1;
}
#ifndef W4A_OPEN   /* the PC only: on the phone wzm_android.js (dmzDdl12) does this, with and without the guns */
/* [dmzop] the 12th place of the DMZ backpack (Luka 2026-12-22: small 6, medium 9, large 12). The save layout ddl/mp/playerdata.ddl,
 * struct RankedMatchData, has dmzBackpack with 11 places of 96 bits, other fields right behind them. dmzInventory (the stash of the
 * original DMZ, 50 places of the same struct) is not used by our DMZ: dmzBackpack becomes its last 12 places. Nothing else moves.
 * The same in wzm_android.js (dmzDdl12); host and guests need it alike. Member (32 B): +0 name, +8 u32 bits, +0x10 u32 offset
 * in the struct, +0x18 u16 array size, +0x1a u16 struct number. Only the newest layout (the first DDLDef) is touched. */
static void dmz_ddl12(Ctx *c) {
    uint64_t h = lab_call(c, DB_FIND_HEADER, 76, (uint64_t)(uintptr_t)"ddl/mp/playerdata.ddl", 0, 0), def = h ? BR_RD64(h + 8) : 0; if (!def) { fprintf(stderr, "[dmzop] backpack: no player data layout\n"); fflush(stderr); return; }
    uint64_t ss = BR_RD64(def + 0x20); uint32_t ns = BR_RD32(def + 0x40);
    for (uint32_t i = 0; i < ns && i < 4096; i++) {
        uint64_t s = ss + 56ull * i, mb = BR_RD64(s + 0x10), bp = 0, inv = 0; uint32_t mc = BR_RD32(s + 0x20);
        for (uint32_t k = 0; k < mc && k < 4096; k++) { uint64_t m = mb + 32ull * k; const char *n = (const char *)(uintptr_t)BR_RD64(m); if (!n) continue; if (!strcmp(n, "dmzBackpack")) bp = m; else if (!strcmp(n, "dmzInventory")) inv = m; }
        if (!bp || !inv) continue;
        uint32_t n = BR_RDU16(bp + 0x18), N = BR_RDU16(inv + 0x18), el = N ? (uint32_t)BR_RD32(inv + 8) / N : 0;
        if (n == 11 && N >= 24 && el && BR_RDU16(bp + 0x1a) == BR_RDU16(inv + 0x1a) && (uint32_t)BR_RD32(bp + 8) == 11 * el) {
            *(uint32_t *)(uintptr_t)(bp + 8) = 12 * el; *(uint32_t *)(uintptr_t)(bp + 0x10) = (uint32_t)BR_RD32(inv + 0x10) + (N - 12) * el; *(uint16_t *)(uintptr_t)(bp + 0x18) = 12;
            fprintf(stderr, "[dmzop] backpack: 12 places in the player data\n");
        } else fprintf(stderr, "[dmzop] backpack: unknown player data layout (%u places, %u x %u bits)\n", n, N, el);
        fflush(stderr); return;
    }
}
#else
#define dmz_ddl12(c) ((void)(c))
#endif
static void lab_ddl_extend(Ctx *c) {
    { const char *z = getenv("WZM_LAB_ZONES"); if (!(z && *z) && !lab_w452_tag()[0]) return; }   /* no set, or one with a hole */
    FILE *f = lab_w452_open_names(); if (!f) return;
    static char *nm[3][8192]; int nn[3] = {0, 0, 0}; char line[256];   /* w guns, a attachments, c camos */
    static char *rp[2][64]; int nr = 0;   /* "r <old> <new>": the new gun takes an old enum entry's place (index kept) */
    while (fgets(line, sizeof line, f)) {
        size_t l = strlen(line); while (l && (line[l-1] == '\n' || line[l-1] == '\r' || line[l-1] == ' ')) line[--l] = 0;
        if (line[0] == 'r' && line[1] == ' ' && nr < 64) {
            char *sp = strchr(line + 2, ' '); if (!sp || lab_w452_lost(sp + 1)) continue; *sp = 0;
            size_t a = strlen(line + 2) + 1, b = strlen(sp + 1) + 1; rp[0][nr] = malloc(a); rp[1][nr] = malloc(b);
            if (!rp[0][nr] || !rp[1][nr]) break;
            memcpy(rp[0][nr], line + 2, a); memcpy(rp[1][nr], sp + 1, b); nr++; continue;
        }
        if (l < 3 || line[1] != ' ' || (line[0] != 'w' && line[0] != 'a' && line[0] != 'c') || (line[0] == 'w' && lab_w452_lost(line + 2))) continue;
        int k = line[0] == 'a' ? 1 : line[0] == 'c' ? 2 : 0; char *cp = malloc(l - 1); if (!cp) break; memcpy(cp, line + 2, l - 1);
        if (nn[k] < 8192) nm[k][nn[k]++] = cp;
    }
    fclose(f);
    static const char *ddls[] = { "ddl/mp/privateloadouts.ddl", "ddl/mp/rankedloadouts.ddl", "ddl/mp/leagueplayloadouts.ddl",
        "ddl/mp/wzprivateloadouts.ddl", "ddl/mp/wzrankedloadouts.ddl", "ddl/mp/wzleagueplayloadouts.ddl", "ddl/mp/cploadouts.ddl",
        "ddl/mp/showcaseloadout.ddl", "ddl/mp/recipes.ddl", "ddl/mp/commondata.ddl", "ddl/mp/cpdata.ddl", "ddl/mp/blueprints.ddl",
        "ddl/mp/playerdata.ddl" };   /* 2026-12-24: RankedMatchData.dmzWeapon. DMZ writes a gun stowed in the backpack there, name by name, and
                                      * builds it again from what it reads: a BO6 gun, part or camo was not taken and the old value came back */
    /* [w452] "Camouflage" (2026-12-21): a class kept "none" for every BO6 camo because the loadout data only takes camo
     * names of this enum (2595 hashed names in code_post_gfx, indices 0..2594, no name strings); lines "c <camo>" */
    static const char *enames[3] = { "LoadoutWeapon", "Attachment", "Camouflage" };
    int nenum = 0, nfield = 0, nadd = 0;
    for (unsigned d = 0; d < sizeof ddls / sizeof *ddls; d++) {
        uint8_t *a = (uint8_t *)(uintptr_t)lab_call(c, DB_FIND_HEADER, 76, (uint64_t)(uintptr_t)ddls[d], 0, 0);
        if (!a) continue;
        uint8_t *def = *(uint8_t **)(a + 8);
        for (int guard = 0; def && guard < 64; guard++, def = *(uint8_t **)(def + 0x30)) {
            uint8_t *es = *(uint8_t **)(def + 0x28), *ss = *(uint8_t **)(def + 0x20);
            uint32_t ne = *(uint32_t *)(def + 0x44), ns = *(uint32_t *)(def + 0x40);
            if (!es || ne > 4096 || ns > 65536) continue;
            for (uint32_t ei = 0; ei < ne; ei++) {
                uint8_t *e = es + 40 * ei; const char *en = *(const char **)e;
                int k = en && !strcmp(en, enames[0]) ? 0 : en && !strcmp(en, enames[1]) ? 1 : en && !strcmp(en, enames[2]) ? 2 : -1;
                if (k < 0 || (!nn[k] && !(k == 0 && nr))) continue;
                if (k == 0 && guard == 0 && getenv("WZM_DDL_DUMP") && ss) {   /* [w452 diag] members that mention this enum or 162/163 */
                    uint32_t n0 = *(uint32_t *)(e + 0x10);
                    for (uint32_t si = 0; si < ns; si++) { uint8_t *s2 = ss + 56 * si, *mb = *(uint8_t **)(s2 + 0x10); uint32_t mc = *(uint32_t *)(s2 + 0x20);
                        for (uint32_t mi = 0; mb && mi < mc && mi < 100000; mi++) { uint8_t *mm = mb + 32 * mi; int hit = 0;
                            for (int q = 8; q < 32; q += 2) { uint16_t v = *(uint16_t *)(mm + q); if (v == n0 || v == n0 + 1 || (v == ei && q != 0x1a)) hit = 1; }
                            if (*(uint16_t *)(mm + 0x1a) == ei && mm[0x1e] == 0x0a) hit = 0;
                            if (!hit) continue;
                            const char *mn = *(const char **)mm, *sn = *(const char **)s2;
                            fprintf(stderr, "[w452] ddlm %s %s.%s ei %u n %u |", ddls[d], sn ? sn : "?", mn ? mn : "?", ei, n0);
                            for (int q = 8; q < 32; q += 4) fprintf(stderr, " %08x", *(uint32_t *)(mm + q)); fprintf(stderr, "\n"); } } }
                uint32_t n = *(uint32_t *)(e + 0x10); uint64_t *ht = *(uint64_t **)(e + 8); char **names = *(char ***)(e + 0x18);
                uint32_t lim = k == 1 ? 0xffff : k == 2 ? 0xfff : 0xff;   /* the fields' bit sizes: 16 / 12 or more / 8 */
                if (!ht || n > 65536) continue;
                uint32_t next = 0; for (uint32_t j = 0; j < n; j++) if (ht[2*j+1] >= next) next = (uint32_t)ht[2*j+1] + 1;   /* new index after the last one */
                uint32_t nslot = (next > n ? next : n) + nn[k];   /* the names are by index */
                uint64_t *nh = malloc(sizeof(uint64_t) * 2 * (n + nn[k])); char **nnm = calloc(nslot, sizeof(char *));
                if (!nh || !nnm) return;
                memcpy(nh, ht, 16 * (size_t)n);
                if (names) memcpy(nnm, names, sizeof(char *) * n);
                uint32_t m = n; int nrep = 0;
                for (int q = 0; q < nr && k == 0; q++) {
                    uint64_t ho = lab_fnv64(rp[0][q]), hn = lab_fnv64(rp[1][q]);
                    for (uint32_t j = 0; j < n; j++) if (nh[2*j] == ho) { nh[2*j] = hn; nnm[nh[2*j+1]] = rp[1][q]; nrep++; break; }
                }
                for (int i = 0; i < nn[k] && m <= lim; i++) {
                    uint64_t h = lab_fnv64(nm[k][i]); int have = 0;
                    for (uint32_t j = 0; j < m && !have; j++) have = nh[2*j] == h;
                    if (have) continue;
                    if (next > lim) break;
                    nh[2*m] = h; nh[2*m+1] = next; nnm[next] = nm[k][i]; m++; next++;
                }
                if (m == n && !nrep) { free(nh); free(nnm); continue; }
                qsort(nh, m, 16, lab_cmp_he);
                *(uint64_t **)(e + 8) = nh; if (names) *(char ***)(e + 0x18) = nnm;
                *(uint32_t *)(e + 0x10) = m; *(uint32_t *)(e + 0x14) = m; *(uint32_t *)(e + 0x20) = m;
                nenum++; nadd += m - n;
                for (uint32_t si = 0; ss && si < ns; si++) {       /* enum fields: max value up to the new last index */
                    uint8_t *s = ss + 56 * si, *mb = *(uint8_t **)(s + 0x10); uint32_t mc = *(uint32_t *)(s + 0x20);
                    for (uint32_t mi = 0; mb && mi < mc && mi < 100000; mi++) {
                        uint8_t *mm = mb + 32 * mi;
                        /* the max is the last index (n - 1) in most fields, the count (n) in others: a loadout weapon
                         * field with max 162 took the first new gun (index 162) and dropped the class at 163 and up */
                        uint32_t was = *(uint32_t *)(mm + 0x14);
                        if (k == 0 && *(uint16_t *)(mm + 0x1a) == ei && getenv("WZM_DDL_DUMP")) {   /* [w452 diag] fields that use LoadoutWeapon */
                            static int nd = 0; if (nd++ < 300) { const char *mn = *(const char **)mm, *sn = *(const char **)s;
                                fprintf(stderr, "[w452] ddl %s %s.%s type %#x bits %u max %u n %u |", ddls[d], sn ? sn : "?", mn ? mn : "?", mm[0x1e],
                                        *(uint32_t *)(mm + 8), was, n);
                                for (int q = 0; q < 32; q += 4) fprintf(stderr, " %08x", *(uint32_t *)(mm + q)); fprintf(stderr, "\n"); } }
                        if (mm[0x1e] != 0x0a || *(uint16_t *)(mm + 0x1a) != ei || (was != n - 1 && was != n)) continue;
                        uint32_t bits = *(uint32_t *)(mm + 8); uint32_t mx = bits >= 32 ? 0xffffffffu : (1u << bits) - 1;
                        uint32_t want = was == n ? m : m - 1;
                        *(uint32_t *)(mm + 0x14) = want < mx ? want : mx; nfield++;
                    }
                }
            }
        }
    }
    fprintf(stderr, "[w452] DDL enums extended: %d enums, %d names added, %d fields (%d guns / %d attachments / %d camos listed)\n",
            nenum, nadd, nfield, nn[0], nn[1], nn[2]); fflush(stderr);
}

static int lab_zone_next;   /* [w452] forced zones are loaded in batches: index of the first zone not yet requested */
static int w452_hold = 0;   /* Android: 1 = names and lists are set up, but no zone is requested yet (the installer is still at work) */
static void lab_force_zones_batch(Ctx *c);
static void lab_force_zones(Ctx *c) {
    static int done = 0;
    if (done) { lab_force_zones_batch(c); return; }
    {   static int ddl_done = 0; if (!ddl_done) { ddl_done = 1; lab_ddl_extend(c); dmz_ddl12(c); } }
    /* [w452] BO6 guns for players: with no WZM_LAB_ZONES, the zone folder's BO6 set is loaded by itself: every gun named
     * in wzm_w452_names.txt whose zone (wzm_<gun>_mp.ff or wzm_<gun>.ff) is there, then the list zone wzm_bo6_list.ff
     * (none without it), after mp_frontend_mgl. WZM_W452=0 off. */
    static char *auto_spec = NULL; static int auto_done = 0;
    if (!auto_done) {
        auto_done = 1;
        const char *sp0 = getenv("WZM_LAB_ZONES"), *w0 = getenv("WZM_W452");
        if ((!sp0 || !*sp0) && !(w0 && *w0 == '0')) auto_spec = lab_w452_auto_zones();
    }
    if (w452_hold) return;
    {   /* [w452] WZM_LAB_ZONES_AFTER=<zone>: wait until the game has loaded that zone. Zones loaded at the first Lua call
         * come before global_stream_mp etc., and the game's own copies of weapons / bundles then replace ours: a BO6 gun
         * under a 3.10 name kept the 3.10 attachment lists in the menu. Loaded after mp_frontend_mgl, ours come last. */
        const char *after = getenv("WZM_LAB_ZONES_AFTER");
        if (auto_spec && !(after && *after)) after = "mp_frontend_mgl";
        if (after && *after && (int)lab_call(c, DB_ZONE_STATUS, (uint64_t)(uintptr_t)after, 0, 0, 0) < 2) return;
    }
    done = 1;
    /* OFF unless WZM_LAB_ZONES names zones (or the BO6 set above). With the content complete in shard_cache the game's
     * own installer (CDNi) reaches EnterFrontEnd and loads these zones itself; forcing them earlier deadlocks it: CDNi
     * pauses the shard FS for GarbageCollection / ExitInstallStage and waits for the Database thread, which is then stuck
     * in the forced load waiting for a paused read. */
    const char *spec = auto_spec ? auto_spec : getenv("WZM_LAB_ZONES");
    if (!spec || !*spec || !strcmp(spec, "0")) return;
    if (!strcmp(spec, "1"))
        spec = "global:4,ingame:4,frontend_ui_boot:400000,frontend_ui:400000,mp_frontend_mgl:400000";
    const char *p = spec;
    while (*p && lab_nzones < 256) {   /* [w452] 62 BO6 gun zones + their list zone + blueprint zones */
        const char *e = strchr(p, ','); size_t n = e ? (size_t)(e - p) : strlen(p);
        char item[96]; if (n >= sizeof item) n = sizeof item - 1; memcpy(item, p, n); item[n] = 0;
        char *colon = strchr(item, ':'); uint32_t fl = 4;
        if (colon) { *colon = 0; fl = (uint32_t)strtoul(colon + 1, NULL, 16); }
        if (item[0]) {
            snprintf(lab_zone_names[lab_nzones], 64, "%s", item);
            lab_zones[lab_nzones].name  = (uint64_t)(uintptr_t)lab_zone_names[lab_nzones];
            lab_zones[lab_nzones].alloc = fl; lab_zones[lab_nzones].freef = 0;
            lab_zones[lab_nzones].tail  = 0xffff; lab_zones[lab_nzones].pad = 0;
            lab_nzones++;
        }
        p = e ? e + 1 : p + n;
    }
    if (!lab_nzones) return;
    lab_zone_status(c, "before");
    lab_force_zones_batch(c);
}
/* [w452] One DB_LoadXAssets request with more than 26 BO6 gun zones (each also pulls in ww_/eng_ stand-ins: 3 zone
 * loads per gun) never finished: all its zones stayed in status 1 and the front end never came. So the forced zones go
 * in batches of WZM_LAB_ZONES_BATCH (default 16), each requested once every zone of the batch before it has loaded
 * (status >= 2). Called from the Lua bridge every ~1.5 s until all are requested. */
/* [w452] Which copy of an asset the game finds. Every asset name has one entry in the asset hash table; a copy from a
 * zone loaded later is only put on that entry's override chain, and the game keeps finding the first copy (the asset
 * linker 0xfc0758 replaces it at once only while the first copy belongs to no zone). Loaded before the front end
 * (early), the BO6 list zone came first and its tables won; loaded after it, the game's loot / weapon / attachment
 * tables won, the match found no row for a BO6 gun and gave the class the default gun (the M4). So once all forced
 * zones are in, the copies from our list zones (the zones with a ncs_wep_<zone> list) are made the found ones with
 * the engine's own override step 0xfdabb4(new entry, entry), as for a zone that overrides: the game's header keeps its
 * address and gets our data. Only string tables (73) and script bundles (119). Entry (stride at pool +0x14):
 * {+0 header, +8 u32 next in bucket, +0xc u32 next copy, +0x10 flags, +0x11 type, +0x12 u16 zone}; buckets: u32
 * entry index at [img+0x5a316c0][(hash ^ type << 8) & 0x7ffff]; the asset table is guarded by the rwlock img+0x590e430
 * with a per-thread write depth (img+0x567a730, through 0x54dd704), as the engine's own override pass does it. */
#define DB_ENTRIES   0x5a31610
#define DB_BUCKETS   0x5a316c0
#define DB_OVERRIDE  0xfdabb4
#define DB_ZONE_TABLE   0x5a5e238
static void lab_w452_override(Ctx *c) {
    const char *e = getenv("WZM_W452_OVERRIDE"); if (e && *e == '0') return;
    uint64_t base = ld64(IMG(DB_ENTRIES)); uint32_t stride = *(uint32_t *)(uintptr_t)IMG(DB_ENTRIES + 0x14);
    uint32_t *bk = (uint32_t *)(uintptr_t)ld64(IMG(DB_BUCKETS));
    if (!base || !stride || !bk) return;
#define ENT(i) ((uint8_t *)(uintptr_t)(base + (uint64_t)(i) * stride))
    static uint8_t ours[0x10000 / 8]; int nours = 0;
    for (int z = 0; z < lab_nzones; z++) {
        char nm[96]; snprintf(nm, sizeof nm, "ncs_wep_%s", lab_zone_names[z]);
        uint64_t h = lab_call(c, DB_FIND_HEADER, 79, (uint64_t)(uintptr_t)nm, 0, 0);
        if (!h) continue;
        uint64_t hash = ld64(h);
        for (uint32_t i = bk[((uint32_t)hash ^ (79u << 8)) & 0x7ffff]; i; i = *(uint32_t *)(ENT(i) + 8)) {
            uint8_t *en = ENT(i); int hit = 0;
            for (uint32_t k = i; k; k = *(uint32_t *)(ENT(k) + 0xc))
                if (ld64((uint64_t)(uintptr_t)ENT(k)) == h) { uint16_t zi = *(uint16_t *)(ENT(k) + 0x12); ours[zi >> 3] |= 1 << (zi & 7); nours++; hit = 1; break; }
            if (hit) break; (void)en;
        }
    }
    /* blueprint zones (wzm_bp_*): their weapon / attachment blueprints (162 / 163) win over the gun zone's light copies */
    static uint8_t bpz[0x10000 / 8]; int nbp = 0;
    {   uint64_t zt = ld64(IMG(DB_ZONE_TABLE));
        for (int z = 0; zt && z < lab_nzones; z++) {
            if (strncmp(lab_zone_names[z], "wzm_bp_", 7)) continue;
            for (uint32_t b = 0; b < 0x800; b++)
                for (uint32_t i = *(uint16_t *)(uintptr_t)(zt + 0xb8e98 + 2 * b), n = 0; i && i != 0xffff && n < 4096; n++) {
                    if (!strncmp((const char *)(uintptr_t)(zt + (uint64_t)i * 0xf8 + 0xf8), lab_zone_names[z], 0x40)) { bpz[i >> 3] |= 1 << (i & 7); nbp++; b = 0x800; break; }
                    i = *(uint16_t *)(uintptr_t)(zt + (uint64_t)i * 0xf8 + 0x1e6);
                }
        }
    }
    if (!nours && !nbp) { fprintf(stderr, "[w452] override: no list zone found\n"); return; }
    uint64_t wd = lab_call(c, 0x54dd704, IMG(0x567a730), 0, 0, 0);
    if (!*(uint32_t *)(uintptr_t)wd) lab_call(c, 0x550ed40, IMG(0x590e430), 0, 0, 0);
    (*(uint32_t *)(uintptr_t)wd)++;
    int nov = 0, ty_n[2] = {0, 0}, nbpo = 0;
    for (uint32_t b = 0; b < 0x80000; b++)
        for (uint32_t i = bk[b]; i; i = *(uint32_t *)(ENT(i) + 8)) {
            uint8_t *en = ENT(i); uint8_t ty = en[0x11];
            const uint8_t *set = (ty == 73 || ty == 119) ? ours : (ty == 162 || ty == 163) && nbp ? bpz : NULL;
            if (!set) continue;
            uint16_t zi = *(uint16_t *)(en + 0x12);
            if (set[zi >> 3] & (1 << (zi & 7))) continue;
            uint32_t pick = 0;
            for (uint32_t k = *(uint32_t *)(en + 0xc); k; k = *(uint32_t *)(ENT(k) + 0xc)) {
                uint16_t z2 = *(uint16_t *)(ENT(k) + 0x12);
                if (set[z2 >> 3] & (1 << (z2 & 7))) pick = k;
            }
            if (!pick) continue;
            if (set == bpz) { lab_call(c, DB_OVERRIDE, (uint64_t)(uintptr_t)ENT(pick), (uint64_t)(uintptr_t)en, 0, 0); nbpo++; continue; }
            if (ty == 73) fprintf(stderr, "[w452] override: string table %u -> %u rows\n", *(uint32_t *)(uintptr_t)(ld64((uint64_t)(uintptr_t)en) + 0xc),
                                  *(uint32_t *)(uintptr_t)(ld64((uint64_t)(uintptr_t)ENT(pick)) + 0xc));
            lab_call(c, DB_OVERRIDE, (uint64_t)(uintptr_t)ENT(pick), (uint64_t)(uintptr_t)en, 0, 0);
            nov++; ty_n[ty == 119]++;
        }
    if (!--(*(uint32_t *)(uintptr_t)wd)) lab_call(c, 0x550ed50, IMG(0x590e430), 0, 0, 0);
#undef ENT
    fprintf(stderr, "[w452] override: %d of the game's assets now use the copy from our list zone (%d string tables, %d bundles); %d blueprints from %d blueprint zones\n", nov, ty_n[0], ty_n[1], nbpo, nbp);
    fflush(stderr);
}
/* [w452] Stream packs of the forced zones. The game opens "<zone>.xpak" (the picture / mesh side pack beside a zone,
 * tools/weapons452/sidepack.py) only in its own zone loader (0xfc91e4: after the load, 0x17702d0(name, zone index) if
 * the zone's flags +0x1e0 have none of 0x0f3fc000 and +0x1e9 is still 0). The zones forced in by lab_force_zones_batch
 * skip that step, so the BO6 parts had no picture data (drawn black). 0x17702d0 also opens a pack only if the zone's name
 * is in the game's pack catalog (hash table 0x71ddbf0), which has no wzm_* names; its next step, 0x17708cc(3, pack
 * name, zone index), opens "<name>.xpak" (or adds the zone to an open pack: table 0x71b9540, 256 x 0x1e8, name at +0,
 * zones +0xe8, count +0x1dc). That one is called here once the forced zones are loaded, for the zones named in
 * WZM_W452_XPAK_ZONES (comma list, default wzm_bo6_list, and wzm_bo6_camo and wzm_bo6_op_* where they have a pack [bo6safe]: tools/weapons452/bo6all.sh writes one pack for all BO6
 * guns beside the list zone; one pack per gun ran out of the game's stream files: DEV ERROR 5433, crash at the 36th).
 * Zone table: *(img+0x5a5e238); entry i at +i*0xf8: +0xf8 name, +0x1d8 hash, +0x1e0 flags, +0x1e6 u16 next,
 * +0x1e9 pack opened; buckets u16[0x800] at +0xb8e98. WZM_W452_XPAK=0: off. */
#define DB_STREAM_OPEN  0x17708cc   /* void (int 3, const char *pack name, int zone index) */
#define DB_STREAM_PACKS 0x71b9540
static void lab_w452_xpaks(Ctx *c) {
    const char *e = getenv("WZM_W452_XPAK"); if (e && !strcmp(e, "0")) return;
    uint64_t base = ld64(IMG(DB_ZONE_TABLE)); if (!base) return;
    int done = 0, fail = 0, skip = 0;
    for (int z = 0; z < lab_nzones; z++) {
        const char *nm = lab_zone_names[z];
        if (strncmp(nm, "wzm_", 4)) continue;
        if (z >= lab_zone_next) break;   /* not asked for yet (WZM_W452_XPAK_EARLY) */
        {   const char *zl = getenv("WZM_W452_XPAK_ZONES"); size_t ln = strlen(nm); int want = 0;
            if (!zl || !*zl) { zl = "wzm_bo6_list";
                if (!strcmp(nm, "wzm_bo6_camo") || !strncmp(nm, "wzm_bo6_op_", 11)) { char pf[128], hp[1024]; snprintf(pf, sizeof pf, "%s.xpak", nm); FILE *f = fopen(lab_w452_path(pf, hp, sizeof hp), "rb"); if (f) { fclose(f); want = 1; } } }
            for (const char *q = zl; *q && !want; ) {
                const char *e2 = strchr(q, ','); size_t l = e2 ? (size_t)(e2 - q) : strlen(q);
                if (l == ln && !strncmp(q, nm, l)) want = 1;
                q += l + (e2 ? 1 : 0);
            }
            if (!want) continue; }
        uint32_t zi = 0;
        for (uint32_t b = 0; b < 0x800 && !zi; b++)
            for (uint32_t i = *(uint16_t *)(uintptr_t)(base + 0xb8e98 + 2 * b), n = 0; i && i != 0xffff && n < 4096; n++) {
                if (!strncmp((const char *)(uintptr_t)(base + (uint64_t)i * 0xf8 + 0xf8), nm, 0x40)) { zi = i; break; }
                i = *(uint16_t *)(uintptr_t)(base + (uint64_t)i * 0xf8 + 0x1e6);
            }
        if (!zi) { fprintf(stderr, "[w452] xpak: zone %s not in the zone table\n", nm); fail++; continue; }
        uint8_t *en = (uint8_t *)(uintptr_t)(base + (uint64_t)zi * 0xf8);
        uint32_t fl = *(uint32_t *)(en + 0x1e0);
        if (en[0x1e9]) { skip++; continue; }
        if (fl & 0x0f3fc000u) { fprintf(stderr, "[w452] xpak: %s flags 0x%x, not opened\n", nm, fl); skip++; continue; }
        lab_call(c, DB_STREAM_OPEN, 3, (uint64_t)(uintptr_t)(en + 0xf8), zi, 0);
        int r = 0;
        for (int k = 0; k < 256 && !r; k++) {
            const uint8_t *pk = (const uint8_t *)(uintptr_t)IMG(DB_STREAM_PACKS + 0x1e8 * k);
            if (*(int32_t *)(pk + 0x1dc) > 0 && !strncmp((const char *)pk, nm, 0x40)) r = 1;
        }
        if (r) { en[0x1e9] = 1; done++; } else fail++;
        fprintf(stderr, "[w452] xpak: %s (zone %u) -> %s\n", nm, zi, r ? "opened" : "none");
    }
    fprintf(stderr, "[w452] xpak: %d stream packs opened, %d none, %d skipped\n", done, fail, skip); fflush(stderr);
}
/* [w452] The networked names (netconststrings) are registered by 0x144ff28: with the byte at 0x6413148 = 1 it clears the
 * tables, then registers every list in the netconststrings pool (and the map's "ncs_<type>_level" lists by name). The
 * game runs it at the front end and at each map load, before our zones are in: in the menu a class refuses every BO6 camo
 * (the loadout camo setter takes only names of a type-0x20 list; tested 2026-12-21 on the dev PC). Run it once more after
 * our zones (lists ncs_camo_wzm_bo6_camo, ncs_wep_wzm_bo6_list) are loaded. WZM_W452_NCS=0 off. */
#define NCS_INIT        0x144ff28
#define NCS_RESET_FLAG  0x6413148
static void lab_w452_ncs(Ctx *c) {
    const char *e = getenv("WZM_W452_NCS"); if (e && *e == '0') return;
    *(volatile uint8_t *)(uintptr_t)IMG(NCS_RESET_FLAG) = 1;
    lab_call(c, NCS_INIT, 0, 0, 0, 0);
    fprintf(stderr, "[w452] networked names registered again\n");
    /* what the init saw: the netconststrings pool (0x22eb2c8(79): +0 base, +0x14 stride, +0xb0 in-use bitmap words,
     * +0xb8 word count); the init takes at most 300 lists from it (0x14500ec: cmp #0x12b). Log the pool size and where our
     * lists sit, so a list past the cap shows. */
    uint64_t pool = lab_call(c, 0x22eb2c8, 79, 0, 0, 0);
    if (pool) {
        uint64_t base = ld64(pool), bm = ld64(pool + 0xb0);
        uint32_t stride = *(uint32_t *)(uintptr_t)(pool + 0x14), nw = *(uint32_t *)(uintptr_t)(pool + 0xb8);
        int n = 0;
        for (uint32_t w = 0; w < nw && bm; w++) {
            uint32_t bits = *(uint32_t *)(uintptr_t)(bm + 4ull * w);
            for (int b = 0; b < 32; b++) if (bits & (0x80000000u >> b)) {
                uint64_t a = base + (uint64_t)stride * (w * 32 + b);
                uint32_t ty = *(uint32_t *)(uintptr_t)(a + 8), cnt = *(uint32_t *)(uintptr_t)(a + 0x14);
                if (ty == 0x20 || (ty == 0xe && cnt > 100))
                    fprintf(stderr, "[w452] ncs pool #%d: type 0x%x group %u count %u hash %016llx\n", n, ty,
                            *(uint32_t *)(uintptr_t)(a + 0xc), cnt, (unsigned long long)ld64(a));
                n++;
            }
        }
        fprintf(stderr, "[w452] ncs pool: %d lists (the init takes the first 300)\n", n);
    }
    fflush(stderr);
}
/* [bo6safe] The list zone was made with every gun of the set. A gun whose own zone is left out must go from its two lists, in memory:
 *  - the networked weapon names (ncs_wep_wzm_bo6_list): their registration looks each name up and stops the game at one without a weapon
 *    (0x41b3814, DEV ERROR 1146, before the main menu). The game runs it by itself too (front end, each map), so this is done at its entry
 *    (0x144ff28: tools/hooks.txt + rt.c, wzm_android.js) and not after our zones.
 *  - the list of weapons the menus offer (WEAPON.GetAllWeapons), after our tables became the found ones.
 * The rows of the gun in the other tables stay: nothing offers it any more, and the numbers of the rows behind it do not move. */
static void lab_w452_ncs_drop(Ctx *c) {
    if (!w452_nlost) return;
    Ctx sv = *c; uint64_t pool = lab_call(c, 0x22eb2c8, 79, 0, 0, 0); *c = sv; if (!pool) return;
    uint64_t base = ld64(pool), bm = ld64(pool + 0xb0); uint32_t stride = *(uint32_t *)(uintptr_t)(pool + 0x14), nw = *(uint32_t *)(uintptr_t)(pool + 0xb8);
    for (uint32_t w = 0; bm && w < nw; w++) for (uint32_t b = 0, bits = *(uint32_t *)(uintptr_t)(bm + 4ull * w); bits && b < 32; b++) if (bits & (0x80000000u >> b)) {
        uint64_t a = base + (uint64_t)stride * (w * 32 + b); if (*(uint32_t *)(uintptr_t)(a + 8) != 0xe) continue;
        uint32_t n = *(uint32_t *)(uintptr_t)(a + 0x14), m = 0; char **s = *(char ***)(uintptr_t)(a + 0x20); if (!s || n > 4096) continue;
        for (uint32_t i = 0; i < n; i++) if (!s[i] || !lab_w452_lost(s[i])) { if (m != i) s[m] = s[i]; m++; }
        if (m == n) continue;
        *(uint32_t *)(uintptr_t)(a + 0x14) = m; fprintf(stderr, "[w452] networked weapon names: %u -> %u, guns without their file left out\n", n, m); fflush(stderr);
    }
}
#define W452_LIST_HASH 0x32d29641da7521b9ull   /* tools/weapons452/wbundle.py LIST_HASH: root +0x18 text, +0x38 -> {7, -> {count, -> count x {6, -> gun}}} */
static int lab_w452_list_cut(uint64_t root) {   /* gun: +0x18 -> {5, place of its name in the text}. Returns how many are gone, -1 = not as known */
    uint64_t txt = ld64(root + 0x18), val = ld64(root + 0x38), len = ld64(root + 0x10); if (!txt || !val || ld64(val) != 7) return -1;
    uint64_t arr = ld64(val + 8), n = arr ? ld64(arr) : 0, it = arr ? ld64(arr + 8) : 0, m = 0; if (!it || !n || n > 4096) return -1;
    for (uint64_t i = 0; i < n; i++) {   /* look first, change nothing when one entry is not as known */
        uint64_t g = ld64(it + 16 * i) == 6 ? ld64(it + 16 * i + 8) : 0, v = g ? ld64(g + 0x18) : 0; if (!v || ld64(v) != 5 || ld64(v + 8) >= len) return -1; }
    for (uint64_t i = 0; i < n; i++) {
        uint64_t *e = (uint64_t *)(uintptr_t)(it + 16 * i), v = ld64(e[1] + 0x18);
        if (lab_w452_lost((const char *)(uintptr_t)(txt + ld64(v + 8)))) continue;
        if (m != i) memcpy((void *)(uintptr_t)(it + 16 * m), e, 16);
        m++; }
    *(uint64_t *)(uintptr_t)arr = m; return (int)(n - m);
}
static void lab_w452_list_drop(void) {
    if (!w452_nlost) return;
    uint64_t base = ld64(IMG(DB_ENTRIES)); uint32_t stride = *(uint32_t *)(uintptr_t)IMG(DB_ENTRIES + 0x14), *bk = (uint32_t *)(uintptr_t)ld64(IMG(DB_BUCKETS)); int r = -1;
    if (base && stride && bk) for (uint32_t i = bk[((uint32_t)W452_LIST_HASH ^ (119u << 8)) & 0x7ffff], k = 0; i && k < 4096; k++) {
        uint64_t en = base + (uint64_t)i * stride, h = ld64(en);
        if (*(uint8_t *)(uintptr_t)(en + 0x11) == 119 && h && (ld64(h) & 0x7fffffffffffffffull) == W452_LIST_HASH) { r = lab_w452_list_cut(h); break; }
        i = *(uint32_t *)(uintptr_t)(en + 8); }
    fprintf(stderr, r < 0 ? "[w452] the menu's weapon list is not as known: %d\n" : "[w452] the menu's weapon list: %d guns left out\n", r); fflush(stderr);
}
static int w452_zones_done, w452_guarding;   /* done: 1 = every forced zone is in and our tables are the found ones; guarding: this start is noted in W452_GUARD */
#ifdef W4A_OPEN
static int w452_again = 9;   /* the phone: wzm_android.js w452Again */
static int lab_w452_again_cfg(void) { return 0; }
#else
#define FE_SCENE_STATE 0xba11cb8
#define FE_SCENE_AGAIN 0x1f64044
#define WEAPONS_REGISTERED 0xe0aabd0
static int w452_again = -1;   /* [bo6again] the front-end map's second start (lab_w452_again_frame): 9 = over or not needed */
static int w452_ui;                 /* the UI reload, below; it comes after the second start: that one switches the menu's model streaming off (0x1f64044 clears
                                     * 0xbda1bf4), only a new menu Lua state switches it on again, and until then no operator stood in the main menu (2026-12-24) */
static uint64_t w452_back;          /* when the second start was over; 0 = there was none */
/* for the menu: 1 = still to come, JOIN / HOST / START MATCH and messages wait; 2 = still to come, but after 90 s of main menu nobody waits any longer */
static int lab_w452_again_cfg(void) {
    static uint64_t t0; int sc = *(volatile int *)(uintptr_t)IMG(FE_SCENE_STATE);
    if (w452_again == 9 && w452_back && w452_ui == 1 && lab_now_ms() - w452_back < 15000) return 1;   /* the UI reload comes at once */
    if (w452_again == 9 || lab_nzones <= 0) return 0;
    if (!t0 && (sc == 8 || sc == 9)) t0 = lab_now_ms();
    return t0 && lab_now_ms() - t0 > 90000 ? 2 : 1;
}
#endif
static int w452_told;   /* the menu has said that guns are left out / off (w452:told), once per start */
/* [w452] UI reload (2026-12-22): the game reads its operator list once per menu Lua state, before our zones are in, so
 * the BO6 operators showed only after the next UI reset. 0 = no zones of ours (or not in yet), 1 = in: the menu Lua
 * may reload the UI once (wzmGraphics.lua, G.tick), 2 = a new menu Lua state started after that, nothing more to do.
 * WZM_W452_UIRELOAD=0 switches it off. The menu hears of it (1) when the front end's second start is over or left out. */
#ifdef W4A_OPEN
static int w452_ui;
#endif
static void lab_w452_cfg(char *cfg, size_t cap) {   /* adds w452ui=<state> to the menu tick's settings table */
    size_t l = strlen(cfg); if (!l || cfg[l - 1] != '}' || cap - l < 160) return;
    extern int rt_can_restart(void); extern int rt_setting_int(const char *, const char *, int);
    int on = lab_w452_tag()[0] != 0;   /* [bo6onoff] bo6_set = the letters of the installed set, "" = none */
    char ops[1024]; size_t on_ = 0; ops[0] = 0;   /* bo6_ops: the operators left out, "|a|b|" ("" = none) */
    for (const char *p = w452_lostl + 1; w452_nlosto && *p; ) { size_t n = strcspn(p, "|"); if (n && strncmp(p, "t10_", 4) && on_ + n + 3 < sizeof ops) on_ += (size_t)snprintf(ops + on_, sizeof ops - on_, on_ ? "%.*s|" : "|%.*s|", (int)n, p); p += n; if (*p) p++; }
    snprintf(cfg + l - 1, cap - l + 1, "%sw452ui=%d,bo6_set='%s',bo6_on=%d,bo6_next=%d,bo6_lost=%d,bo6_ops='%s',bo6_why=%d,bo6_told=%d,bo6_again=%d,can_restart=%d}", (l > 1 && cfg[l - 2] != '{' && cfg[l - 2] != ',') ? "," : "", w452_ui == 1 && w452_again != 9 ? 0 : w452_ui,
             lab_w452_set(), on, rt_setting_int("game", "bo6_guns", 1) != 0, w452_nlost - w452_nlosto, ops, w452_why, w452_told, on ? lab_w452_again_cfg() : 0, rt_can_restart());   /* bo6_again: the menu is about to start again, messages wait */
}
/* the engine's UI-restart request (2026-12-22): 0x1e95594 stores an int that the UI frame (0x1cb8460) checks each
 * frame; nonzero = it jumps to its own setjmp and restarts the UI through 0x1cb7618, which clears it again. A menu Lua
 * error takes the same path with 2 (0x1cae378); we ask with 1 */
#define UI_RESTART_REQ 0x1e95594
static void lab_w452_ui_request(Ctx *c) {
    if (w452_ui != 1) return;
    lab_call(c, UI_RESTART_REQ, 1, 0, 0, 0);
    fprintf(stderr, "[w452] UI reload requested (the engine's UI restart)\n"); fflush(stderr);
}
static void lab_w452_ui_newstate(void) { if (w452_ui == 1) { w452_ui = 2; fprintf(stderr, "[w452] UI reloaded: new menu Lua state with the BO6 operators\n"); fflush(stderr); } }
/* [bo6parts] (2026-12-24) The list "picture part -> pack" and our packs. The game makes that list (DB_PARTS_MAKE) only while the byte
 * DB_PARTS_NEW is 1, and only at the end of a zone load or when the picture loader is asked for it (0x24873ac sets DB_PARTS_ASK to 0xf,
 * 0x2487418 does the work and sets it back to 0). Opening a pack sets the byte, but nobody asks in a quiet menu, and a list that is being
 * made at that moment misses the pack and clears the byte at its end: the BO6 guns and operators stayed black until a match (Retroid:
 * 60394 parts in no pack in the menu, 741 after a match; PC: every operator whose pack came after the ninth). So: the packs are opened
 * while no list is being made, and the list is made right after, with the engine's own steps (0x176b2d0..0x176b478): the picture loader
 * stops, the list is made, the loader goes on. Every STREAM_STOP needs its STREAM_GO (counter 0xc115514). Before (3b968418) one more empty
 * zone was to ask for it; on the Retroid its missing file froze the menu (DEV ERROR 6036). The menu's second start and the UI reload come
 * after this. Called every 1.5 s; 0 = come again. WZM_W452_PARTS=0: the packs only. */
#define DB_PARTS_NEW    0x71ddb81
#define DB_PARTS_ASK    0xc115534
#define DB_PARTS_MAKE   0x1772300
#define STREAM_STOP     0x2474db4
#define STREAM_GO       0x247656c
static int lab_w452_parts_step(Ctx *c) {
    static int done, n, idle; if (done) return 1;
    volatile uint8_t *stale = (volatile uint8_t *)(uintptr_t)IMG(DB_PARTS_NEW); volatile uint32_t *ask = (volatile uint32_t *)(uintptr_t)IMG(DB_PARTS_ASK);
    idle = *ask ? 0 : idle + 1; if (idle < 2 && n++ < 20) return 0;   /* idle twice in a row: no list is being made that could clear the byte below */
    fprintf(stderr, "[w452] picture parts: opening our packs (loader %s, %d waits)\n", *ask ? "BUSY" : "idle", n); fflush(stderr); done = 1;
    lab_w452_override(c); lab_w452_list_drop(); lab_w452_xpaks(c);
    const char *e = getenv("WZM_W452_PARTS"); if (e && *e == '0') return 1;
    uint64_t t0 = lab_now_ms(); lab_call(c, STREAM_STOP, 0, 0, 0, 0);
    *stale = 1; lab_call(c, DB_PARTS_MAKE, 0, 0, 0, 0); int left = *stale;
    lab_call(c, STREAM_GO, 0, 0, 0, 0);
    fprintf(stderr, "[w452] picture parts: new list %s in %llu ms\n", left ? "NOT MADE" : "made", (unsigned long long)(lab_now_ms() - t0)); fflush(stderr);
    return 1;
}
static void lab_force_zones_batch(Ctx *c) {
    static int calm;   /* [bo6safe] this start is noted while the guns load, about 15 s longer for the menu's own reload */
    /* a game that ends while the front-end map starts again counts too; not waited for longer than about a minute (a match can start before) */
    if (lab_zone_next >= lab_nzones && w452_zones_done) { if (w452_guarding && ++calm >= 10 && (w452_again == 9 || calm >= 40)) { w452_guarding = 0; lab_w452_guard(0); } return; }
    if (!lab_zone_next && !w452_guarding && lab_w452_tag()[0]) { w452_guarding = 1; lab_w452_guard(lab_w452_guard(-1) + 1); }
    for (int i = 0; i < lab_zone_next; i++)
        if ((int)lab_call(c, DB_ZONE_STATUS, (uint64_t)(uintptr_t)lab_zone_names[i], 0, 0, 0) < 2) return;
    if (lab_zone_next >= lab_nzones) { int st = lab_nzones > 0 ? lab_w452_parts_step(c) : 1; if (!st) return;
        w452_zones_done = 1; if (lab_nzones > 0) lab_w452_ncs(c); else { lab_w452_override(c); lab_w452_list_drop(); lab_w452_xpaks(c); }   /* [bo6safe] nothing loaded = the game's own names stay as they are */
        { const char *e = getenv("WZM_W452_UIRELOAD"); if (lab_nzones > 0 && !(e && *e == '0') && !w452_ui) w452_ui = 1; }
        return; }
    /* WZM_W452_XPAK_EARLY=1 (test, off by default): the picture packs of the zones that are in are opened after every batch, not only after
     * the last one: with 61 guns the camo zone is in 4 batches before its pack */
    if (lab_zone_next) { const char *e = getenv("WZM_W452_XPAK_EARLY"); if (e && *e == '1') lab_w452_xpaks(c); }
    const char *bs = getenv("WZM_LAB_ZONES_BATCH");
    int batch = bs ? atoi(bs) : 16; if (batch <= 0) batch = lab_nzones;
    int first = lab_zone_next, n = lab_nzones - first < batch ? lab_nzones - first : batch;
    const char *m = getenv("WZM_LAB_ZONES_MODE");
    uint64_t mode = m ? strtoul(m, NULL, 0) : 2;
    fprintf(stderr, "[lab] forcing zones %d-%d of %d via DB_LoadXAssets (mode %llu):", first + 1, first + n, lab_nzones, (unsigned long long)mode);
    for (int i = first; i < first + n; i++) fprintf(stderr, " %s/0x%x", lab_zone_names[i], lab_zones[i].alloc);
    fprintf(stderr, "\n"); fflush(stderr);
    lab_zone_next = first + n;
    lab_call(c, DB_LOADXASSETS, (uint64_t)(uintptr_t)(lab_zones + first), (uint64_t)n, mode, 0);
    fprintf(stderr, "[lab] DB_LoadXAssets returned\n"); fflush(stderr);
    if (lab_zone_next >= lab_nzones) lab_zone_status(c, "after");
}
#ifndef W4A_OPEN   /* the PC only */
/* [camodiag] (2026-12-24, dev builds only) Why a BO6 gun stays plain. The drawing code (0x1ad4600..0x1ad46cc) takes a gun's new camo
 * only when 0x1093d8c(camo) says that all its pictures are streamed in; until then the old one stays (0 = plain grey), without an
 * error. Once a second, for everything drawn with a camo in that second (hook at 0x1093d8c, from there only):
 *   [camodiag] gate <camo>: asked n times, now OPEN/SHUT, object o wants w has h1 / h2   (index + 1; 0: plain)
 *   [camodiag]   pic <slot> #<pool index> <name> flags, levels, wanted (streamer priority), bits (sets A B C), loaded yes/no
 * and for every weapon asked for its camo (hook at 0x446aaa8): camo number and the camo the table has under it. Nothing under "gate"
 * while a gun with a camo number is in the hands = the number or the way to the drawn part is wrong; SHUT = streaming.
 * WZM_W452_CAMODIAG=0 off. WZM_W452_CAMOGATE=1 (test only): the camo is taken at once, its pictures are still asked for. */
#define CD_MAX 24
static struct { uint64_t camo; uint32_t n, obj, want; } cd_g[CD_MAX];
static struct { uint64_t head; uint32_t camo, n; uint64_t last; } cd_w[CD_MAX * 5];
static int cd_on = -1;
static int lab_camodiag_on(void) { if (cd_on < 0) { const char *e = getenv("WZM_W452_CAMODIAG"); cd_on = WZM_DEV && !(e && *e == '0'); } return cd_on; }
void lab_camodiag_gate(Ctx *c) {
    if (!lab_camodiag_on() || !c->x[0]) return;
    for (int i = 0; i < CD_MAX; i++) {
        uint64_t o = __atomic_load_n(&cd_g[i].camo, __ATOMIC_ACQUIRE);
        if (!o && __atomic_compare_exchange_n(&cd_g[i].camo, &o, c->x[0], 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) o = c->x[0];
        if (o != c->x[0]) continue;
        cd_g[i].obj = (uint32_t)(c->x[19] >> 7); cd_g[i].want = (uint32_t)(c->x[30] == IMG(0x1ad46ac) ? c->x[22] : c->x[21]) & 0xffff;
        __atomic_add_fetch(&cd_g[i].n, 1, __ATOMIC_RELAXED); return;
    }
}
void lab_camodiag_weapon(Ctx *c) {
    if (!lab_camodiag_on() || !c->x[0]) return;
    uint64_t h = *(uint64_t *)(uintptr_t)c->x[0]; uint32_t cm = *(uint16_t *)(uintptr_t)(c->x[0] + 0x3e);
    uint64_t key = h | 1ull << 63;
    for (int i = 0; i < CD_MAX * 5; i++) {
        uint64_t o = __atomic_load_n(&cd_w[i].head, __ATOMIC_ACQUIRE);
        if (!o && __atomic_compare_exchange_n(&cd_w[i].head, &o, key, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) { o = key; cd_w[i].camo = cm; }
        if (o != key || cd_w[i].camo != cm) continue;
        __atomic_add_fetch(&cd_w[i].n, 1, __ATOMIC_RELAXED); return;
    }
}
#ifdef _WIN32   /* asks Windows, does not try: the tries of IsBadReadPtr / IsBadStringPtrA stood in the log as "[crash] access violation" (2026-12-24) */
#define CD_OK(p, n) sv_readable(p, n)
#else
#define CD_OK(p, n) (!IsBadReadPtr((void *)(uintptr_t)(p), n))
#endif
static const char *cd_name(uint64_t a) {   /* the name an asset starts with */
    uint64_t p; if (!a || !CD_OK(a, 8)) return "?";
    p = *(uint64_t *)(uintptr_t)a; if (p < 0x10000 || !CD_OK(p, 80)) return "?";
    return (const char *)(uintptr_t)p;
}
void lab_camodiag_frame(Ctx *c) {
    static uint64_t at, sig[CD_MAX]; static uint32_t tick;
    if (!lab_camodiag_on()) return;
    uint64_t now = GetTickCount64(); if (now < at) return;
    at = now + 1000; tick++;
    for (int i = 0; i < CD_MAX * 5; i++) {
        uint32_t n = __atomic_exchange_n(&cd_w[i].n, 0, __ATOMIC_RELAXED); if (!n) continue;
        uint32_t k = cd_w[i].camo, lim = *(uint32_t *)(uintptr_t)IMG(0x56aabc4); uint64_t t = ld64(IMG(0x56aabb8)), a = t && k < lim ? ld64(t + 8ull * k) : 0;
        uint32_t wi = (uint32_t)cd_w[i].head & 0xffff; const char *wn = wi < 1024 ? cd_name(ld64(IMG(0xe0aabe0) + 8ull * wi)) : "?";
        if (!k && strncmp(wn, "t10_", 4)) continue;   /* no camo: only told for the BO6 guns */
        if (cd_w[i].last == a + 1 && tick % 10) continue;   /* the same again: every 10 s is enough */
        cd_w[i].last = a + 1;
        fprintf(stderr, "[camodiag] weapon %u %.60s: camo number %u of %u -> %s (asked %u times)\n", wi, wn, k, lim, a ? cd_name(a) : "nothing", n);
    }
    static const uint8_t po[12] = { 0x10, 0x28, 0x40, 0x58, 0x18, 0x30, 0x48, 0x60, 0x20, 0x38, 0x50, 0x68 };
    uint64_t st = ld64(IMG(0x56583b8)); st = st ? ld64(st) : 0; if (!st) return;
    uint64_t A = ld64(st + 0x773758), B = ld64(st + 0x773760), C = ld64(st + 0x773788); uint32_t fr = *(uint32_t *)(uintptr_t)(st + 0x773730);
    for (int i = 0; i < CD_MAX; i++) {
        uint32_t n = __atomic_exchange_n(&cd_g[i].n, 0, __ATOMIC_RELAXED); if (!n) continue;
        Ctx sv = *c; uint64_t camo = cd_g[i].camo, s = 0; char ln[12][240]; int nl = 0, all = 1;
        for (int k = 0; k < 12; k++) {
            uint64_t im = ld64(camo + po[k]); if (!im) continue;
            uint32_t f = *(uint32_t *)(uintptr_t)(im + 0x14), ix = (uint32_t)lab_call(c, 0xfc1794, im, 0, 0, 0), lv = (uint32_t)lab_call(c, 0x19e4774, im, 0, 0, 0) & 0xff;
            int ok = (int)(lab_call(c, 0x1093d94, im, 6, 0, 0) & 1); uint32_t b[3] = { 0, 0, 0 }, rq = fr < 8 ? *(uint32_t *)(uintptr_t)(st + (uint64_t)fr * 0x126f00 + 0x588920 + 4ull * ix) : 0;
            for (uint32_t m = 0; m < 6; m++) { uint32_t q = ix * 6 + m;
                if (A && *(uint32_t *)(uintptr_t)(A + q / 32 * 4) >> (q & 31) & 1) b[0] |= 1u << m;
                if (B && *(uint32_t *)(uintptr_t)(B + q / 32 * 4) >> (q & 31) & 1) b[1] |= 1u << m;
                if (C && *(uint32_t *)(uintptr_t)(C + q / 32 * 4) >> (q & 31) & 1) b[2] |= 1u << m; }
            all &= ok; s = s * 31 + ok + b[0] * 2 + b[1] * 128 + b[2] * 8192;
            snprintf(ln[nl++], sizeof ln[0], "pic %d #%u %.60s flags %#x levels %u wanted %08x bits A%02x B%02x C%02x loaded %s", k, ix, cd_name(im), f, lv, rq, b[0], b[1], b[2], ok ? "yes" : "NO");
        }
        *c = sv;
        uint32_t h1 = 0, h2 = 0; if (cd_g[i].obj < 0x180) { h1 = *(uint16_t *)(uintptr_t)(IMG(0xace5780) + 0x20481c + 2ull * cd_g[i].obj); h2 = *(uint16_t *)(uintptr_t)(IMG(0xace5780) + 0x204b1c + 2ull * cd_g[i].obj); }
        fprintf(stderr, "[camodiag] gate %s: asked %u times, now %s, object %u wants %u has %u / %u\n", cd_name(camo), n, all ? "OPEN" : "SHUT", cd_g[i].obj, cd_g[i].want, h1, h2);
        if (sig[i] != s + 1 || !(tick % 10)) for (int k = 0; k < nl; k++) fprintf(stderr, "[camodiag]   %s\n", ln[k]);
        sig[i] = s + 1;
    }
    fflush(stderr);
}
int lab_camodiag_open(Ctx *c) {   /* WZM_W452_CAMOGATE=1: ask for the pictures as the game does, then answer yes */
    static int on = -1; if (on < 0) { const char *e = getenv("WZM_W452_CAMOGATE"); on = WZM_DEV && e && *e == '1'; }
    if (!on || !c->x[0]) return 0;
    Ctx sv = *c; lab_call(c, 0x1091108, c->x[0], 6, 0, 0); *c = sv; c->x[0] = 1; return 1;
}
#endif
/* [bo6again] (2026-12-24) The front end registers every weapon once, when its map starts (0x222eb4c: the networked names through
 * 0x144ff28; 0x40b4f14 / 0x40b4f28: the weapon table). The Gunsmith finds a gun only among these (0x1d5f414 -> 0x1cf88bc -> 0x3cf84c4):
 * a BO6 gun whose own zone or the list zone came later had no parts and no model, only receivers (2 and 4 guns were in time, 31 and
 * 61 not; after a match all was right). Holding the front end until the zones are in does not work: they need the thread that is held
 * (13c23920, 60 s and 32 of 65 zones). So when all zones are in, the front-end map starts again once. 0x1f64044 is the engine's own
 * call for it: the client leaves the menu's server, the scene state goes back to 1, and the state machine 0x1f64410 starts the map
 * again; on the way the old game is shut down, which empties the weapon table (0x3cf4c60; with weapons in it 0x40b4efc would skip the
 * registration). Called at the entry of 0x209f6f0 from the main frame (rt.c), outside of any Lua call; 0x1f64044 comes by 0x209f6f0
 * too, so the step is counted before the call. WZM_W452_AGAIN=0 off. The phone has the same steps in wzm_android.js (w452Again);
 * notes/weapons452/ANDROID-GUNSMITH.md. */
#ifndef W4A_OPEN
void lab_w452_again_frame(Ctx *c) {
    static uint64_t at;
    if (w452_again == 9) return;
    if (w452_again < 0) { const char *e = getenv("WZM_W452_AGAIN"); w452_again = e && *e == '0' ? 9 : 0; }
    if (!w452_zones_done) return;
    int sc = *(volatile int *)(uintptr_t)IMG(FE_SCENE_STATE); uint64_t now = lab_now_ms();
    if (w452_again == 0) {
        if (!lab_nzones || sc < 5) { w452_again = 9; if (lab_nzones) fprintf(stderr, "[w452] again: not needed (%d zones, scene state %d: the front end starts later anyway)\n", lab_nzones, sc); fflush(stderr); return; }
        if (sc != 8 && sc != 9) { at = 0; return; }   /* the menu is still coming up */
        if (!at) at = now;
        if (now - at < 2000) return;
        w452_again = 1; at = now;
        fprintf(stderr, "[w452] again: all zones in, the front-end map starts again (scene state %d, %d weapons registered)\n", sc, *(volatile int *)(uintptr_t)IMG(WEAPONS_REGISTERED)); fflush(stderr);
        Ctx sv = *c; lab_call(c, FE_SCENE_AGAIN, 0, 0, 0, 0); *c = sv;
        fprintf(stderr, "[w452] again: asked, scene state %d, %d weapons registered\n", *(volatile int *)(uintptr_t)IMG(FE_SCENE_STATE), *(volatile int *)(uintptr_t)IMG(WEAPONS_REGISTERED)); fflush(stderr);
        return;
    }
    if (sc != 8 && sc != 9 && now - at < 60000) return;
    w452_again = 9; w452_back = now; fprintf(stderr, "[w452] again: %s after %llu ms (scene state %d, %d weapons registered)\n", sc == 8 || sc == 9 ? "the front end is back" : "NOT BACK", (unsigned long long)(now - at), sc, *(volatile int *)(uintptr_t)IMG(WEAPONS_REGISTERED)); fflush(stderr);
}
#endif
