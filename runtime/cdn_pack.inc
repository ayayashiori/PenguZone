/* ---------------- [cpak] streamed content in pack files (2026-12-15) ----------------
 * The streamed texture / model chunks (cod-assets.cdn.callofduty.com/android/wzm_2/23/<xx>/<key>_<size>_<flag>) used to
 * be one file each under cdn_cache/: ~412,000 files on a PC with everything downloaded (Defender scans each one on its
 * first open, copying / unzipping / deleting the folder took ages). Now each <xx> folder becomes one pack:
 *   cdn_cache/android/wzm_2/23/pack_<xx>.dat   records: u32 'CPK1', u32 size, u64 key, then the chunk's bytes
 *   cdn_cache/android/wzm_2/23/pack_<xx>.idx   32-byte entries: u64 key, u64 data offset, u32 size, u8 flag, 3 x 0,
 *                                                u32 crc32 of the first 24 bytes, u32 'CPKI'
 * The .dat record is written (and flushed) before its .idx entry, so a crash never leaves an index entry without its data;
 * an entry with a bad crc or past the end of the .dat is ignored. tools/content_setup.py writes the same format.
 * Reading: every chunk is looked up in the packs first (in-memory index of all .idx files, loaded on the first request),
 * then as a loose file, as before.
 * Writing: chunks saved during a session (online capture, offline stream fill) stay loose files; at the next start a
 * background thread moves every loose chunk into its pack and deletes it (the first time: the whole old cache, which can
 * take a while; the game reads from both meanwhile). Only one process packs at a time (cdn_cache/pack.lock holds its pid).
 * [network] cdn_pack=0 / WZM_CDN_PACK=0: no packing (packs are still read). WZM_CDN_PACK_MAX=n: at most n files per start.
 * Back to loose files (e.g. for an older build): python tools/content_setup.py --game <dir> --unpack. */
#ifndef _WIN32
#include <signal.h>
#endif
#define CPK_DMAGIC 0x314B5043u            /* "CPK1" */
#define CPK_IMAGIC 0x494B5043u            /* "CPKI" */
typedef struct { uint64_t key, off; uint32_t size; uint16_t pack; uint8_t flag, used; } CpkEnt;
typedef struct { char dir[512]; int bucket; FILE *rd, *wd, *wi; uint64_t dlen; int wopen; pthread_mutex_t mu; } CpkPack;
typedef struct { char dir[512]; int pack[256]; } CpkNs;
static CpkPack *cpk_packs[4096]; static int cpk_np;
static CpkNs cpk_ns[16]; static int cpk_nns;
static CpkEnt *cpk_tab; static size_t cpk_tcap, cpk_tn;
static pthread_mutex_t cpk_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t cpk_once = PTHREAD_ONCE_INIT;
static volatile long long cpk_hits, cpk_hit_bytes;

static uint32_t cpk_crc32(const uint8_t *p, size_t n) {   /* zlib's crc32 (IEEE, reflected 0xEDB88320) */
    static uint32_t t[256]; static int init;
    if (!init) { for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; t[i] = c; } init = 1; }
    uint32_t c = 0xFFFFFFFFu; for (size_t i = 0; i < n; i++) c = t[(c ^ p[i]) & 0xff] ^ (c >> 8); return c ^ 0xFFFFFFFFu;
}
static int cpk_seek(FILE *f, uint64_t off) {
#ifdef _WIN32
    return _fseeki64(f, (long long)off, SEEK_SET);
#else
    return fseeko(f, (off_t)off, SEEK_SET);
#endif
}
static uint64_t cpk_fsize(const char *p) {
#ifdef _WIN32
    struct __stat64 st; return _stat64(p, &st) ? 0 : (uint64_t)st.st_size;
#else
    struct stat st; return stat(p, &st) ? 0 : (uint64_t)st.st_size;
#endif
}
static void cpk_put_le(uint8_t *b, uint64_t v, int n) { for (int i = 0; i < n; i++) b[i] = (uint8_t)(v >> (8 * i)); }
static uint64_t cpk_get_le(const uint8_t *b, int n) { uint64_t v = 0; for (int i = n - 1; i >= 0; i--) v = v << 8 | b[i]; return v; }
static int cpk_hex(const char *s, int n, uint64_t *out) {
    uint64_t v = 0;
    for (int i = 0; i < n; i++) { char c = s[i]; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (d < 0) return 0; v = v << 4 | (uint64_t)d; }
    *out = v; return 1;
}
/* chunk file name "<16 hex>_<8 hex>_<digit>" */
static int cpk_name(const char *nm, uint64_t *key, uint32_t *size, int *flag) {
    if (strlen(nm) != 27 || nm[16] != '_' || nm[25] != '_' || nm[26] < '0' || nm[26] > '9') return 0;
    uint64_t s; if (!cpk_hex(nm, 16, key) || !cpk_hex(nm + 17, 8, &s)) return 0;
    *size = (uint32_t)s; *flag = nm[26] - '0'; return 1;
}
/* "/android/wzm_2/23/ab/<name>" -> namespace dir "cdn_cache/android/wzm_2/23", bucket 0xab, key, size, flag */
static int cpk_parse(const char *up, char *ns, size_t nn, int *bucket, uint64_t *key, uint32_t *size, int *flag) {
    if (strncmp(up, "/android/wzm_", 13)) return 0;
    const char *a = up + 9, *b = strchr(a, '/'); if (!b) return 0;                 /* wzm_2 */
    const char *c = strchr(b + 1, '/'); if (!c || c == b + 1) return 0;            /* 23 */
    const char *d = c + 1; if (strlen(d) < 3 || d[2] != '/') return 0;             /* ab/ */
    uint64_t bk; if (!cpk_hex(d, 2, &bk)) return 0;
    if (!cpk_name(d + 3, key, size, flag)) return 0;
    for (const char *p = a; p < c; p++) if (!((*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '_' || *p == '/')) return 0;
    if ((size_t)snprintf(ns, nn, "cdn_cache/android/%.*s", (int)(c - a), a) >= nn) return 0;
    *bucket = (int)bk; return 1;
}
static int cpk_ns_find(const char *ns, int add) {     /* cpk_mu held */
    for (int i = 0; i < cpk_nns; i++) if (!strcmp(cpk_ns[i].dir, ns)) return i;
    if (!add || cpk_nns >= 16) return -1;
    CpkNs *n = &cpk_ns[cpk_nns]; snprintf(n->dir, sizeof n->dir, "%s", ns); for (int i = 0; i < 256; i++) n->pack[i] = -1;
    return cpk_nns++;
}
static int cpk_pack_get(const char *ns, int bucket, int add) {   /* cpk_mu held: pack id, -1 = none */
    int ni = cpk_ns_find(ns, add); if (ni < 0) return -1;
    if (cpk_ns[ni].pack[bucket] >= 0 || !add) return cpk_ns[ni].pack[bucket];
    if (cpk_np >= 4096) return -1;
    CpkPack *p = calloc(1, sizeof *p); if (!p) return -1;
    snprintf(p->dir, sizeof p->dir, "%s", ns); p->bucket = bucket; pthread_mutex_init(&p->mu, NULL);
    char dp[600]; snprintf(dp, sizeof dp, "%s/pack_%02x.dat", ns, bucket); p->dlen = cpk_fsize(dp);
    cpk_packs[cpk_np] = p; cpk_ns[ni].pack[bucket] = cpk_np; return cpk_np++;
}
static uint64_t cpk_hash(int pack, uint64_t key, uint32_t size, int flag) {
    uint64_t h = key ^ ((uint64_t)pack << 40) ^ ((uint64_t)size * 0x9E3779B97F4A7C15ull) ^ (uint64_t)flag;
    h ^= h >> 33; h *= 0xff51afd7ed558ccdull; h ^= h >> 33; h *= 0xc4ceb9fe1a85ec53ull; h ^= h >> 33; return h;
}
static CpkEnt *cpk_slot(int pack, uint64_t key, uint32_t size, int flag) {   /* cpk_mu held: its entry or the free slot */
    size_t m = cpk_tcap - 1, i = (size_t)cpk_hash(pack, key, size, flag) & m;
    for (;;) { CpkEnt *e = &cpk_tab[i];
        if (!e->used || (e->key == key && e->pack == pack && e->size == size && e->flag == flag)) return e;
        i = (i + 1) & m; }
}
static int cpk_insert(int pack, uint64_t key, uint32_t size, int flag, uint64_t off) {   /* cpk_mu held */
    if ((cpk_tn + 1) * 10 >= cpk_tcap * 7) {
        size_t nc = cpk_tcap ? cpk_tcap * 2 : (size_t)1 << 20; CpkEnt *old = cpk_tab; size_t oc = cpk_tcap;
        CpkEnt *nt = calloc(nc, sizeof *nt); if (!nt) return 0;
        cpk_tab = nt; cpk_tcap = nc;
        for (size_t i = 0; i < oc; i++) if (old[i].used) *cpk_slot(old[i].pack, old[i].key, old[i].size, old[i].flag) = old[i];
        free(old);
    }
    CpkEnt *e = cpk_slot(pack, key, size, flag);
    if (!e->used) cpk_tn++;
    e->key = key; e->size = size; e->flag = (uint8_t)flag; e->pack = (uint16_t)pack; e->off = off; e->used = 1; return 1;
}
/* directory listing: cb(name, is_dir) for each entry */
static void cpk_list(const char *dir, void (*cb)(const char *, int, void *), void *u) {
#ifdef _WIN32
    char pat[700]; snprintf(pat, sizeof pat, "%s\\*", dir);
    WIN32_FIND_DATAA fd; HANDLE h = FindFirstFileA(pat, &fd); if (h == INVALID_HANDLE_VALUE) return;
    do { if (strcmp(fd.cFileName, ".") && strcmp(fd.cFileName, "..")) cb(fd.cFileName, (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0, u); }
    while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir); if (!d) return; struct dirent *e;
    while ((e = readdir(d))) { if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        int isd = e->d_type == DT_DIR;
        if (e->d_type == DT_UNKNOWN) { char p[1200]; struct stat st; snprintf(p, sizeof p, "%s/%s", dir, e->d_name); isd = !stat(p, &st) && S_ISDIR(st.st_mode); }
        cb(e->d_name, isd, u); }
    closedir(d);
#endif
}
/* every namespace dir cdn_cache/android/wzm_<v>/<n>: cb(nsdir) */
typedef struct { void (*f)(const char *, void *); void *u; char base[720]; int depth; } CpkWalk;
static void cpk_walk_cb(const char *nm, int isd, void *u) {
    CpkWalk *w = u; if (!isd) return;
    if (w->depth == 0 && strncmp(nm, "wzm_", 4)) return;
    char p[760]; snprintf(p, sizeof p, "%s/%s", w->base, nm);
    if (w->depth == 1) { w->f(p, w->u); return; }
    CpkWalk w2 = *w; snprintf(w2.base, sizeof w2.base, "%s", p); w2.depth = 1; cpk_list(p, cpk_walk_cb, &w2);
}
static void cpk_each_ns(void (*f)(const char *, void *), void *u) {
    CpkWalk w; w.f = f; w.u = u; w.depth = 0; snprintf(w.base, sizeof w.base, "cdn_cache/android"); cpk_list(w.base, cpk_walk_cb, &w);
}
/* load: every pack_<xx>.idx of a namespace */
typedef struct { const char *ns; long long ents, bad; } CpkLoad;
static void cpk_load_idx(const char *nm, int isd, void *u) {
    CpkLoad *L = u; uint64_t b;
    if (isd || strlen(nm) != 11 || strncmp(nm, "pack_", 5) || strcmp(nm + 7, ".idx") || !cpk_hex(nm + 5, 2, &b)) return;
    char ip[700]; snprintf(ip, sizeof ip, "%s/%s", L->ns, nm);
    int pid = cpk_pack_get(L->ns, (int)b, 1); if (pid < 0) return;
    uint64_t dlen = cpk_packs[pid]->dlen;
    FILE *f = fopen(ip, "rb"); if (!f) return;
    uint8_t r[32 * 1024];
    size_t got;
    while ((got = fread(r, 32, 1024, f)) > 0) {
        for (size_t i = 0; i < got; i++) { const uint8_t *e = r + 32 * i;
            uint64_t key = cpk_get_le(e, 8), off = cpk_get_le(e + 8, 8); uint32_t size = (uint32_t)cpk_get_le(e + 16, 4); int flag = e[20];
            if ((uint32_t)cpk_get_le(e + 28, 4) != CPK_IMAGIC || (uint32_t)cpk_get_le(e + 24, 4) != cpk_crc32(e, 24) || off < 16 || off + size > dlen) { L->bad++; continue; }
            if (cpk_insert(pid, key, size, flag, off)) L->ents++; }
    }
    fclose(f);
}
static long long cpk_load_ents, cpk_load_bad;
static void cpk_load_ns(const char *ns, void *u) {
    (void)u; CpkLoad L = { ns, 0, 0 }; cpk_list(ns, cpk_load_idx, &L); cpk_load_ents += L.ents; cpk_load_bad += L.bad;
}
static void cpk_compact_start(void);
static void cpk_init(void) {
    long t0 = (long)time(NULL);
    pthread_mutex_lock(&cpk_mu);
    cpk_each_ns(cpk_load_ns, NULL);
    int np = cpk_np;
    pthread_mutex_unlock(&cpk_mu);
    fprintf(stderr, "[cpak] %lld streamed files in %d pack(s), %lld bad index entries ignored (%ld s)\n", cpk_load_ents, np, cpk_load_bad, (long)time(NULL) - t0);
    cpk_compact_start();
}
/* chunk from a pack: 1 = *data (malloc'd) / *len set */
static int cpk_get(const char *up, uint8_t **data, size_t *len) {
    char ns[600]; int bucket, flag; uint64_t key; uint32_t size;
    if (!cpk_parse(up, ns, sizeof ns, &bucket, &key, &size, &flag)) return 0;
    pthread_once(&cpk_once, cpk_init);
    pthread_mutex_lock(&cpk_mu);
    int pid = cpk_pack_get(ns, bucket, 0); uint64_t off = 0; int found = 0;
    if (pid >= 0 && cpk_tcap) { CpkEnt *e = cpk_slot(pid, key, size, flag); if (e->used) { off = e->off; found = 1; } }
    CpkPack *p = found ? cpk_packs[pid] : NULL;
    pthread_mutex_unlock(&cpk_mu);
    if (!p) return 0;
    uint8_t *b = malloc((size_t)size + 16); if (!b) return 0;
    int ok = 0;
    pthread_mutex_lock(&p->mu);
    if (!p->rd) { char dp[600]; snprintf(dp, sizeof dp, "%s/pack_%02x.dat", p->dir, p->bucket); p->rd = fopen(dp, "rb"); }
    if (p->rd && !cpk_seek(p->rd, off - 16) && fread(b, 1, (size_t)size + 16, p->rd) == (size_t)size + 16)
        ok = (uint32_t)cpk_get_le(b, 4) == CPK_DMAGIC && (uint32_t)cpk_get_le(b + 4, 4) == size && cpk_get_le(b + 8, 8) == key;
    pthread_mutex_unlock(&p->mu);
    if (!ok) { free(b); static int nb = 0; if (nb++ < 10) fprintf(stderr, "[cpak] bad record for %s: read as missing\n", up); return 0; }
    memmove(b, b + 16, size); *data = b; *len = size;
    long long nh = __atomic_add_fetch(&cpk_hits, 1, __ATOMIC_RELAXED); __atomic_add_fetch(&cpk_hit_bytes, (long long)size, __ATOMIC_RELAXED);
    if (nh <= 3 || nh % 2000 == 0) fprintf(stderr, "[cpak] %s from its pack (%lld served from packs so far, %lld MB)\n", up, nh, cpk_hit_bytes >> 20);
    return 1;
}
/* append one chunk (the packer thread only): 1 = stored (or already there) */
static int cpk_put(const char *ns, int bucket, uint64_t key, uint32_t size, int flag, const uint8_t *data) {
    pthread_mutex_lock(&cpk_mu);
    int pid = cpk_pack_get(ns, bucket, 1); int have = 0;
    if (pid >= 0 && cpk_tcap) have = cpk_slot(pid, key, size, flag)->used;
    CpkPack *p = pid >= 0 ? cpk_packs[pid] : NULL;
    pthread_mutex_unlock(&cpk_mu);
    if (!p) return 0;
    if (have) return 1;
    pthread_mutex_lock(&p->mu);
    if (!p->wopen) { char dp[600], ip[600]; snprintf(dp, sizeof dp, "%s/pack_%02x.dat", p->dir, p->bucket); snprintf(ip, sizeof ip, "%s/pack_%02x.idx", p->dir, p->bucket);
        p->wd = fopen(dp, "ab"); p->wi = fopen(ip, "ab"); p->wopen = 1; p->dlen = cpk_fsize(dp);
        uint64_t isz = cpk_fsize(ip);   /* a torn last entry: pad it to a whole (ignored) entry so the next ones stay aligned */
        if (p->wi && isz % 32) { uint8_t z[32] = {0}; fwrite(z, 1, (size_t)(32 - isz % 32), p->wi); fflush(p->wi); } }
    int ok = 0; uint64_t off = p->dlen + 16;
    if (p->wd && p->wi) {
        uint8_t h[16]; cpk_put_le(h, CPK_DMAGIC, 4); cpk_put_le(h + 4, size, 4); cpk_put_le(h + 8, key, 8);
        ok = fwrite(h, 1, 16, p->wd) == 16 && fwrite(data, 1, size, p->wd) == size && fflush(p->wd) == 0;
        if (ok) { uint8_t e[32]; memset(e, 0, sizeof e); cpk_put_le(e, key, 8); cpk_put_le(e + 8, off, 8); cpk_put_le(e + 16, size, 4); e[20] = (uint8_t)flag;
            cpk_put_le(e + 24, cpk_crc32(e, 24), 4); cpk_put_le(e + 28, CPK_IMAGIC, 4);
            ok = fwrite(e, 1, 32, p->wi) == 32 && fflush(p->wi) == 0; }
        if (ok) p->dlen = off + size;
        else { char dp[600]; snprintf(dp, sizeof dp, "%s/pack_%02x.dat", p->dir, p->bucket); fflush(p->wd); p->dlen = cpk_fsize(dp); }   /* a torn record stays as dead bytes */
    }
    pthread_mutex_unlock(&p->mu);
    if (!ok) return 0;
    pthread_mutex_lock(&cpk_mu); cpk_insert(pid, key, size, flag, off); pthread_mutex_unlock(&cpk_mu);
    return 1;
}
/* ---- packer: loose chunk files -> packs, then deleted ---- */
static int cpk_lock_fd = -1;
static int cpk_pid_alive(long pid) {
#ifdef _WIN32
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid); if (!h) return 0;
    DWORD code = 0; int alive = GetExitCodeProcess(h, &code) && code == STILL_ACTIVE; CloseHandle(h); return alive;
#else
    return kill((pid_t)pid, 0) == 0 || errno == EPERM;
#endif
}
static long cpk_my_pid(void) {
#ifdef _WIN32
    return (long)GetCurrentProcessId();
#else
    return (long)getpid();
#endif
}
static int cpk_lock(void) {   /* cdn_cache/pack.lock with our pid; a lock of a process that is gone is taken over */
    for (int tries = 0; tries < 2; tries++) {
        int fd = open("cdn_cache/pack.lock", O_CREAT | O_EXCL | O_WRONLY, 0644);
        if (fd >= 0) { char b[32]; int n = snprintf(b, sizeof b, "%ld\n", cpk_my_pid()); if (write(fd, b, (unsigned)n) != n) {} cpk_lock_fd = fd; return 1; }
        FILE *f = fopen("cdn_cache/pack.lock", "rb"); long pid = 0; if (f) { if (fscanf(f, "%ld", &pid) != 1) pid = 0; fclose(f); }
        if (pid > 0 && cpk_pid_alive(pid)) return 0;
        remove("cdn_cache/pack.lock");
    }
    return 0;
}
static void cpk_unlock(void) { if (cpk_lock_fd >= 0) { close(cpk_lock_fd); cpk_lock_fd = -1; remove("cdn_cache/pack.lock"); } }
typedef struct { const char *ns; char dir[700]; int bucket; long long files, bytes, left, fail; } CpkPackRun;
static long long cpk_run_files, cpk_run_bytes, cpk_run_left, cpk_run_fail; static long cpk_run_t0;
static long long cpk_max; static volatile int cpk_stop;   /* WZM_CDN_PACK_MAX=n: pack at most n files per start (tests) */
static void cpk_pack_file(const char *nm, int isd, void *u) {
    CpkPackRun *r = u; uint64_t key; uint32_t size; int flag;
    if (cpk_stop) { if (!isd) r->left++; return; }
    if (isd || !cpk_name(nm, &key, &size, &flag)) { if (!isd) r->left++; return; }   /* .part / .fill temp files: left alone */
    char fp[800]; snprintf(fp, sizeof fp, "%s/%s", r->dir, nm);
    FILE *f = fopen(fp, "rb"); if (!f) { r->fail++; return; }
    uint8_t *b = malloc(size ? size : 1); size_t got = b ? fread(b, 1, size, f) : 0; int extra = b && got == size ? fgetc(f) != EOF : 1; fclose(f);
    if (!b || got != size || extra) { free(b); r->left++; return; }   /* wrong size: not a finished chunk, keep it */
    int ok = cpk_put(r->ns, r->bucket, key, size, flag, b); free(b);
    if (!ok) { r->fail++; return; }
    if (remove(fp)) { r->left++; return; }   /* open elsewhere (Windows): stays, packed already, deleted next time */
    r->files++; r->bytes += size;
    long long n = __atomic_add_fetch(&cpk_run_files, 1, __ATOMIC_RELAXED);
    if (cpk_max && n >= cpk_max) cpk_stop = 1;
    if (n % 20000 == 0) fprintf(stderr, "[cpak] packing streamed files: %lld so far (%ld s)\n", n, (long)time(NULL) - cpk_run_t0);
}
static void cpk_pack_bucket(const char *nm, int isd, void *u) {
    const char *ns = u; uint64_t b;
    if (!isd || strlen(nm) != 2 || !cpk_hex(nm, 2, &b)) return;
    CpkPackRun r; memset(&r, 0, sizeof r); r.ns = ns; r.bucket = (int)b; snprintf(r.dir, sizeof r.dir, "%s/%s", ns, nm);
    cpk_list(r.dir, cpk_pack_file, &r);
    cpk_run_bytes += r.bytes; cpk_run_left += r.left; cpk_run_fail += r.fail;
    if (!r.left && !r.fail) {
#ifdef _WIN32
        RemoveDirectoryA(r.dir);
#else
        rmdir(r.dir);
#endif
    }
}
static void cpk_pack_ns(const char *ns, void *u) { (void)u; cpk_list(ns, cpk_pack_bucket, (void *)ns); }
static void *cpk_packer(void *arg) {
    (void)arg;
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    if (!cpk_lock()) { fprintf(stderr, "[cpak] another WZM process is packing streamed files: not packing in this one\n"); return NULL; }
    cpk_run_t0 = (long)time(NULL);
    { const char *m = getenv("WZM_CDN_PACK_MAX"); cpk_max = m ? atoll(m) : 0; }
    cpk_each_ns(cpk_pack_ns, NULL);
    for (int i = 0; i < cpk_np; i++) { CpkPack *p = cpk_packs[i]; pthread_mutex_lock(&p->mu);
        if (p->wd) fclose(p->wd);
        if (p->wi) fclose(p->wi);
        p->wd = p->wi = NULL; p->wopen = 0; pthread_mutex_unlock(&p->mu); }
    cpk_unlock();
    if (cpk_run_files || cpk_run_fail) fprintf(stderr, "[cpak] packed %lld loose streamed files (%.1f MB) in %ld s; %lld left loose, %lld failed; %zu in packs now\n",
        cpk_run_files, cpk_run_bytes / 1048576.0, (long)time(NULL) - cpk_run_t0, cpk_run_left, cpk_run_fail, cpk_tn);
    return NULL;
}
static void cpk_compact_start(void) {
    extern const char *rt_setting(const char *, const char *, const char *);
    const char *e = getenv("WZM_CDN_PACK"); if (!e) e = rt_setting("network", "cdn_pack", "1");
    if (!strcmp(e, "0")) { fprintf(stderr, "[cpak] packing off (cdn_pack=0): loose streamed files stay as they are\n"); return; }
    pthread_t t; if (pthread_create(&t, NULL, cpk_packer, NULL) == 0) pthread_detach(t);
}
/* a chunk by its URL path: the packs first, then the loose file `hp`. 1 = *data (malloc'd), *len */
static int cpk_read_chunk(const char *up, const char *hp, uint8_t **data, size_t *len) {
    if (cpk_get(up, data, len)) return 1;
    FILE *f = fopen(hp, "rb"); if (!f) return 0;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *b = sz >= 0 ? malloc((size_t)sz + 1) : NULL;
    int ok = b && (sz == 0 || fread(b, 1, (size_t)sz, f) == (size_t)sz); fclose(f);
    if (!ok) { free(b); return cpk_get(up, data, len); }   /* packed and deleted meanwhile */
    *data = b; *len = (size_t)sz; return 1;
}
