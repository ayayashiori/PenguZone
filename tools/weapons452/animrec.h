/* BO6 (4.5.2) weapon clip -> 3.10 OMC2 entry, in C for the device's recipe step (Claude, 2026-12-22).
 * The same as anim452.py entry() (parse, build1, squeeze, shorten, header), checked byte for byte against it on all 6449
 * clips of w452_anims.bin (animrec_test.py). Plan and step: animrec.py. No game data in here.
 *   int anr_entry(h, r, rl, B, Bn, nB, sprint, b32, bctx, out, cap): r = the clip's 4.5.2 record, B[0..nB) its stream pieces
 *   (decoded), sprint = cut a super sprint loop to half its frames, b32 = 4.5.2 bone hash -> 3.10 bone hash. Returns the entry
 *   size, or < 0: -1 bad clip, -2 out of memory, -3 cap too small. */
#ifndef ANIMREC_H
#define ANIMREC_H
/* No libc needed (the Android tool is a Frida CModule): ANR_ALLOC / ANR_FREE may be defined before the include (default
 * malloc / free). Square roots: anr_sqrt, correctly rounded with integers (the same as every IEEE sqrt). */
#ifndef ANR_ALLOC
#include <stdlib.h>
#define ANR_ALLOC malloc
#define ANR_FREE free
#endif
typedef unsigned char anr_u8; typedef unsigned short anr_u16t; typedef unsigned int anr_u32t; typedef unsigned long long anr_u64;
typedef int anr_i32; typedef short anr_i16;
static void anr_cpy(void *d, const void *s, unsigned long n) { anr_u8 *a = (anr_u8 *)d; const anr_u8 *b = (const anr_u8 *)s; while (n--) *a++ = *b++; }
static void anr_set(void *d, int v, unsigned long n) { anr_u8 *a = (anr_u8 *)d; while (n--) *a++ = (anr_u8)v; }
static void *anr_calloc(unsigned long n, unsigned long z) { void *p = ANR_ALLOC(n * z); if (p) anr_set(p, 0, n * z); return p; }
static void anr_isort(int *a, int n) { for (int i = 1; i < n; i++) { int v = a[i], j = i - 1; while (j >= 0 && a[j] > v) { a[j + 1] = a[j]; j--; } a[j + 1] = v; } }
static double anr_fabs(double x) { return x < 0 ? -x : x; }
/* correctly rounded square root of a positive normal double (integer digit-by-digit root of a 106-bit number); 0 for x <= 0 */
typedef struct { anr_u64 h, l; } anr_w128;
/* by pointer: a struct assignment would make the phone's compiler call memmove, which a CModule does not have */
static int anr_ge(const anr_w128 *a, const anr_w128 *b) { return a->h > b->h || (a->h == b->h && a->l >= b->l); }
static void anr_add(anr_w128 *r, const anr_w128 *a, const anr_w128 *b) { anr_u64 l = a->l + b->l; r->h = a->h + b->h + (l < a->l); r->l = l; }
static void anr_sub(anr_w128 *r, const anr_w128 *b) { anr_u64 l = r->l; r->l = l - b->l; r->h = r->h - b->h - (l < b->l); }
static void anr_shr(anr_w128 *r, int n) { r->l = r->l >> n | r->h << (64 - n); r->h >>= n; }
static double anr_sqrt(double x) {
    union { double d; anr_u64 u; } v; int e; anr_u64 X; anr_w128 N, res, bit, t;
    if (!(x > 0)) return 0;
    v.d = x; e = (int)((v.u >> 52) & 0x7ff) - 1075; X = (v.u & 0xfffffffffffffull) | 1ull << 52;
    if (e & 1) { X <<= 1; e -= 1; }
    N.h = X >> 12; N.l = X << 52;                       /* X * 2^52, 105-106 bits */
    res.h = res.l = 0; bit.h = 1ull << 62; bit.l = 0;   /* 2^126 */
    while (!anr_ge(&N, &bit)) anr_shr(&bit, 2);
    while (bit.h | bit.l) {
        anr_add(&t, &res, &bit); anr_shr(&res, 1);
        if (anr_ge(&N, &t)) { anr_sub(&N, &t); anr_add(&res, &res, &bit); }
        anr_shr(&bit, 2);
    }
    if (N.h || N.l > res.l) res.l++;                    /* remainder > root: above the half-way point */
    e = (e - 52) / 2; v.u = (anr_u64)(e + 1023) << 52;
    return (double)res.l * v.d;
}
/* round to the nearest integer, ties to even (Python round(), C nearbyint) */
static double anr_rint(double x) {
    int neg = x < 0; double a = neg ? -x : x; if (a >= 4503599627370496.0) return x;
    long long k = (long long)a; double f = a - (double)k; if (f > 0.5 || (f == 0.5 && (k & 1))) k++;
    double r = (double)k; return neg ? -r : r;
}

enum { ANR_SIMPLE, ANR_NORMAL, ANR_SMALL, ANR_TRANS };
typedef struct { int kind, bone, n; int *t; int *m; const anr_u8 **d; anr_u8 *own; } AnrTr;
typedef struct {
    anr_u8 bc[12]; double fps, freq; anr_u32t nb; int ns4, ni, frames, pieces, nidx;
    AnrTr *tr; int ntr, nrot;           /* rotation tracks first (simple, normal), then small, trans */
    const anr_u8 *static_q, *static_t, *notrans, *ints; int nsq, nst, nnt, nints;
    const anr_u8 *bones; int nbones;
} AnrClip;

static anr_u16t anr_u16(const anr_u8 *p) { return (anr_u16t)(p[0] | p[1] << 8); }
static anr_u32t anr_u32(const anr_u8 *p) { return (anr_u32t)p[0] | (anr_u32t)p[1] << 8 | (anr_u32t)p[2] << 16 | (anr_u32t)p[3] << 24; }
static float anr_f32(const anr_u8 *p) { union { anr_u32t u; float f; } v; v.u = anr_u32(p); return v.f; }
static int anr_w(int kind) { return kind == ANR_SIMPLE ? 4 : kind == ANR_NORMAL ? 8 : kind == ANR_SMALL ? 3 : 6; }
static void anr_free(AnrClip *c) {
    if (c->tr) for (int i = 0; i < c->ntr; i++) { ANR_FREE(c->tr[i].t); ANR_FREE(c->tr[i].m); ANR_FREE(c->tr[i].d); ANR_FREE(c->tr[i].own); }
    ANR_FREE(c->tr); c->tr = 0;
}

/* anim452.parse */
static int anr_parse(AnrClip *c, const anr_u8 *r, int rl, const anr_u8 **B, const int *Bn, int nB) {
    if (rl < 0x38 || nB < 1 || Bn[0] < 160) return -1;
    const anr_u8 *D = B[0]; anr_u32t T[40]; anr_cpy(T, D, 160);
    anr_cpy(c->bc, r + 0x2c, 12);
    c->nidx = (int)anr_u32(r + 16); c->fps = anr_f32(r + 20); c->freq = anr_f32(r + 24); c->nb = anr_u32(r + 28);
    c->ns4 = anr_u16(r + 0x20); c->ni = anr_u16(r + 0x22); c->frames = anr_u16(r + 0x26);
    int lng = c->frames > 255;
    if (lng && nB > 1) return -1;
    anr_u32t P = T[0], S = T[1], I = T[15];
    int nrot = c->bc[2] + c->bc[3], ntr = nrot + c->bc[6] + c->bc[7];
    c->tr = anr_calloc(ntr ? ntr : 1, sizeof(AnrTr)); if (!c->tr) return -2; c->ntr = ntr; c->nrot = nrot;
    int ti = 0;
    for (int pass = 0; pass < 4; pass++) {
        int kind = pass == 0 ? ANR_SIMPLE : pass == 1 ? ANR_NORMAL : pass == 2 ? ANR_SMALL : ANR_TRANS;
        int cnt = c->bc[pass == 0 ? 2 : pass == 1 ? 3 : pass == 2 ? 6 : 7];
        if (pass == 2) {   /* rotation tracks done: the static quaternions */
            int n_ = c->bc[4] * 2 + c->bc[5] * 4; c->static_q = D + S; c->nsq = 2 * n_; S += 2 * n_;
        }
        for (int i = 0; i < cnt; i++) {
            AnrTr *x = &c->tr[ti++]; x->kind = kind; x->bone = -1;
            if (kind == ANR_SMALL || kind == ANR_TRANS) x->bone = D[P++];
            /* cnt() */
            int z = anr_u16(D + S); S += 2; int s[4];
            if (z <= 2 || nB == 1) { s[0] = z + 1; s[1] = s[2] = s[3] = 0; }
            else { for (int q = 0; q < 4; q++) s[q] = anr_u16(D + S + 2 * q); S += 8; if (s[0] + s[1] + s[2] + s[3] != z + 1) return -1; }
            /* times() */
            if (lng) {
                int n = s[0]; x->n = n; x->t = ANR_ALLOC(sizeof(int) * (n ? n : 1)); x->m = anr_calloc(n ? n : 1, sizeof(int)); if (!x->t || !x->m) return -2;
                if (n <= 64) { for (int k = 0; k < n; k++) x->t[k] = anr_u16(D + S + 2 * k); S += 2 * n; }
                else { S += 2 * ((n - 2) / 256 + 2); for (int k = 0; k < n; k++) x->t[k] = anr_u16(D + I + 2 * k); I += 2 * n; }
                for (int k = 0; k + 1 < n; k++) if (x->t[k] >= x->t[k + 1]) return -1;
                if (n && x->t[n - 1] > c->frames) return -1;
            } else {
                int n = s[0] + s[1] + s[2] + s[3]; x->n = n; x->t = ANR_ALLOC(sizeof(int) * (n ? n : 1)); x->m = ANR_ALLOC(sizeof(int) * (n ? n : 1));
                int *g = ANR_ALLOC(sizeof(int) * (n ? n : 1)), *gq = ANR_ALLOC(sizeof(int) * (n ? n : 1)); if (!x->t || !x->m || !g || !gq) { ANR_FREE(g); ANR_FREE(gq); return -2; }
                int k = 0; for (int q = 0; q < 4; q++) { for (int j = 0; j < s[q]; j++) { g[k] = D[P + j]; gq[k] = q; k++; } P += s[q]; }
                anr_cpy(x->t, g, sizeof(int) * n); anr_isort(x->t, n);
                for (int j = 0; j + 1 < n; j++) if (x->t[j] == x->t[j + 1]) { ANR_FREE(g); ANR_FREE(gq); return -1; }
                for (int j = 0; j < n; j++) { int mq = -1; for (int e = 0; e < n; e++) if (g[e] == x->t[j]) { mq = gq[e]; break; } x->m[j] = mq; }
                ANR_FREE(g); ANR_FREE(gq);
            }
        }
    }
    c->static_t = D + P; c->nst = c->bc[8]; P += c->bc[8]; c->notrans = D + P; c->nnt = c->bc[9]; P += c->bc[9];
    if (P - T[0] != c->nb) return -1;
    if (lng && (int)(I - T[15]) != 2 * c->nidx) return -1;
    if ((int)(S - T[1]) != 2 * c->ns4) return -1;
    c->ints = D + T[2]; c->nints = c->ni ? 4 * c->ni : 0;
    anr_u32t so[4], bo[4]; for (int i = 0; i < 4; i++) { so[i] = T[3 + i]; bo[i] = T[7 + i]; }      /* (no { } lists for locals: the phone's compiler calls memset for them) */
    for (int i = 0; i < ntr; i++) { c->tr[i].d = anr_calloc(c->tr[i].n ? c->tr[i].n : 1, sizeof(anr_u8 *)); if (!c->tr[i].d) return -2; }
    for (int q = 0; q < nB; q++) {
        anr_u32t ps = so[q], pb = bo[q];
        for (int i = 0; i < ntr; i++) { AnrTr *x = &c->tr[i]; int w = anr_w(x->kind);
            for (int j = 0; j < x->n; j++) { if (x->m[j] != q) continue;
                if (w == 3) { if (pb + 3 > (anr_u32t)Bn[q]) return -1; x->d[j] = B[q] + pb; pb += 3; }
                else { if (ps + w > (anr_u32t)Bn[q]) return -1; x->d[j] = B[q] + ps; ps += w; } } }
    }
    for (int i = 0; i < ntr; i++) for (int j = 0; j < c->tr[i].n; j++) if (!c->tr[i].d[j]) return -1;
    c->pieces = nB; c->bones = D + T[13]; c->nbones = c->bc[10];
    return 0;
}
static void anr_recount(AnrClip *c) {
    c->pieces = 1; long nb = 0; int nk = 0;
    for (int i = 0; i < c->ntr; i++) { nb += c->tr[i].n + (i >= c->nrot ? 1 : 0); nk++; }
    c->nb = (anr_u32t)(nb + c->nst + c->nnt); c->ns4 = nk + c->nsq / 2;
}
/* anim452.squeeze: more than 255 frames onto 255 (keys on one frame: the last one wins, at the first one's place) */
static void anr_squeeze(AnrClip *c, int n) {
    int F = c->frames;
    for (int i = 0; i < c->ntr; i++) { AnrTr *x = &c->tr[i]; int k = 0;
        for (int j = 0; j < x->n; j++) { int v = (int)anr_rint((double)x->t[j] * n / F);
            if (k && x->t[k - 1] == v) x->d[k - 1] = x->d[j]; else { x->t[k] = v; x->d[k] = x->d[j]; k++; } }
        x->n = k; for (int j = 0; j < k; j++) x->m[j] = 0; }
    c->frames = n; anr_recount(c);
}
/* anim452.shorten: a looped clip cut to n frames, the last `blend` frames faded into the frames before the start */
static int anr_shorten(AnrClip *c, int n, int blend) {
    int F = c->frames, NT = c->ntr; double **O = anr_calloc(NT, sizeof(double *)); if (!O) return -2;
    for (int i = 0; i < NT; i++) {
        AnrTr *x = &c->tr[i]; int w = (x->kind == ANR_SIMPLE) ? 2 : (x->kind == ANR_NORMAL) ? 4 : 3, rot = x->kind <= ANR_NORMAL;
        double *q = ANR_ALLOC(sizeof(double) * w * (x->n ? x->n : 1)); O[i] = ANR_ALLOC(sizeof(double) * w * (F + 1)); if (!q || !O[i]) { ANR_FREE(q); return -2; }
        for (int j = 0; j < x->n; j++) for (int e = 0; e < w; e++) {
            const anr_u8 *p = x->d[j]; q[j * w + e] = rot ? (double)(anr_i16)anr_u16(p + 2 * e) : x->kind == ANR_SMALL ? (double)p[e] : (double)anr_u16(p + 2 * e); }
        if (rot) for (int j = 1; j < x->n; j++) { double s = 0; for (int e = 0; e < w; e++) s += q[j * w + e] * q[(j - 1) * w + e]; if (s < 0) for (int e = 0; e < w; e++) q[j * w + e] = -q[j * w + e]; }
        int k = 0;
        for (int f = 0; f <= F; f++) {
            while (k + 1 < x->n && x->t[k + 1] <= f) k++;
            double *o = O[i] + f * w;
            if (f <= x->t[0] || k + 1 >= x->n) { const double *src = f <= x->t[0] ? q : q + (x->n - 1) * w; for (int e = 0; e < w; e++) o[e] = src[e]; }
            else { double u = (double)(f - x->t[k]) / (x->t[k + 1] - x->t[k]); for (int e = 0; e < w; e++) { double a = q[k * w + e], b = q[(k + 1) * w + e]; o[e] = a + (b - a) * u; } }
        }
        ANR_FREE(q);
    }
    /* the start whose frames n later fit it best (rotation tracks) */
    int s0 = 0; double best = 0;
    for (int a = 0; a < F; a++) { double tot = 0;
        for (int i = 0; i < c->nrot; i++) { int w = c->tr[i].kind == ANR_SIMPLE ? 2 : 4; double s = 0;
            const double *p = O[i] + (a % F) * w, *r = O[i] + ((a + n) % F) * w; for (int e = 0; e < w; e++) s += anr_fabs(p[e] - r[e]); tot += s; }
        if (a == 0 || tot < best) { best = tot; s0 = a; } }
    for (int i = 0; i < NT; i++) {
        AnrTr *x = &c->tr[i]; int w = (x->kind == ANR_SIMPLE) ? 2 : (x->kind == ANR_NORMAL) ? 4 : 3, rot = x->kind <= ANR_NORMAL, bw = anr_w(x->kind);
        double lo = rot ? -32767 : 0, hi = rot ? 32767 : x->kind == ANR_SMALL ? 255 : 65535;
        anr_u8 *own = ANR_ALLOC((unsigned long)bw * (n + 1)); int *t = ANR_ALLOC(sizeof(int) * (n + 1)), *m = anr_calloc(n + 1, sizeof(int)); const anr_u8 **d = ANR_ALLOC(sizeof(anr_u8 *) * (n + 1));
        if (!own || !t || !m || !d) return -2;
        for (int f = 0; f <= n; f++) {
            double v[4], e_[4]; const double *src = O[i] + ((s0 + f) % F) * w; for (int e = 0; e < w; e++) v[e] = src[e];
            double u = (double)(f - (n - blend)) / blend;
            if (u > 0) {
                int fi = ((s0 + f - n) % F + F) % F; const double *es = O[i] + fi * w; for (int e = 0; e < w; e++) e_[e] = es[e];
                if (rot) { double s = 0; for (int e = 0; e < w; e++) s += v[e] * e_[e]; if (s < 0) for (int e = 0; e < w; e++) e_[e] = -e_[e]; }
                u = u * u * (3 - 2 * u); for (int e = 0; e < w; e++) v[e] = v[e] + (e_[e] - v[e]) * u;
            }
            if (rot) { double s = 0; for (int e = 0; e < w; e++) s += v[e] * v[e]; double l = anr_sqrt(s);   /* Python s ** .5 (correctly rounded, like anr_sqrt) */ if (l == 0) l = 1; for (int e = 0; e < w; e++) v[e] = v[e] * 32767 / l; }
            anr_u8 *p = own + (unsigned long)f * bw;
            for (int e = 0; e < w; e++) { double rv = anr_rint(v[e]); if (rv < lo) rv = lo; if (rv > hi) rv = hi;
                if (x->kind == ANR_SMALL) p[e] = (anr_u8)rv; else { anr_u16t s16 = (anr_u16t)(int)rv; anr_cpy(p + 2 * e, &s16, 2); } }
            t[f] = f; d[f] = p;
        }
        ANR_FREE(x->t); ANR_FREE(x->m); ANR_FREE(x->d); ANR_FREE(x->own); x->t = t; x->m = m; x->d = d; x->own = own; x->n = n + 1;
    }
    for (int i = 0; i < NT; i++) ANR_FREE(O[i]); ANR_FREE(O);
    c->freq *= (double)F / n; c->frames = n; anr_recount(c); return 0;
}
/* Python round(x, 3) (correct decimal rounding) */
static double anr_round3(double x) { return anr_rint(x * 1000.0) / 1000.0; }

static int anr_entry(anr_u64 h, const anr_u8 *r, int rl, const anr_u8 **B, const int *Bn, int nB, int sprint,
                     anr_u32t (*b32)(const void *, anr_u64), const void *bctx, anr_u8 *out, int cap) {
    AnrClip c; anr_set(&c, 0, sizeof c); int e = anr_parse(&c, r, rl, B, Bn, nB);
    if (e) { anr_free(&c); return e; }
    if (sprint && c.frames > 100 && (e = anr_shorten(&c, c.frames / 2, 12))) { anr_free(&c); return e; }
    if (c.frames > 255) anr_squeeze(&c, 255);
    for (int i = 0; i < c.ntr; i++) for (int j = 0; j < c.tr[i].n; j++) if (c.tr[i].t[j] > 255) { anr_free(&c); return -1; }
    /* build1: data, then the header in front */
    unsigned long nby = 0, nsh = 0, n8 = 0, n16 = 0;
    for (int i = 0; i < c.ntr; i++) { AnrTr *x = &c.tr[i]; nby += x->n + (i >= c.nrot); nsh += 2;
        if (x->kind == ANR_SMALL) n8 += 3 * (unsigned long)x->n; else n16 += (unsigned long)anr_w(x->kind) * x->n; }
    unsigned long dmax = nby + c.nst + c.nnt + nsh + c.nsq + c.nints + n8 + n16 + 6 * 16 + 16;
    unsigned long nbl = ((unsigned long)c.nbones * 4 + 15) / 16 * 16, need = 0x20 + 0xd0 + nbl + dmax;
    if (need > (unsigned long)cap) { anr_free(&c); return -3; }
    anr_u8 *d = out + 0x20 + 0xd0 + nbl; unsigned long a = 0;
#define PAD16 while (a % 16) d[a++] = 0
    for (int i = 0; i < c.nrot; i++) for (int j = 0; j < c.tr[i].n; j++) d[a++] = (anr_u8)c.tr[i].t[j];
    for (int i = c.nrot; i < c.ntr; i++) { d[a++] = (anr_u8)c.tr[i].bone; for (int j = 0; j < c.tr[i].n; j++) d[a++] = (anr_u8)c.tr[i].t[j]; }
    anr_cpy(d + a, c.static_t, c.nst); a += c.nst; anr_cpy(d + a, c.notrans, c.nnt); a += c.nnt;
    PAD16; int o1 = (int)a;
    for (int i = 0; i < c.nrot; i++) { anr_u16t v = (anr_u16t)(c.tr[i].n - 1); anr_cpy(d + a, &v, 2); a += 2; }
    anr_cpy(d + a, c.static_q, c.nsq); a += c.nsq;
    for (int i = c.nrot; i < c.ntr; i++) { anr_u16t v = (anr_u16t)(c.tr[i].n - 1); anr_cpy(d + a, &v, 2); a += 2; }
    PAD16; int o2 = (int)a; anr_cpy(d + a, c.ints, c.nints); a += c.nints; PAD16; int o3 = (int)a;
    for (int i = 0; i < c.ntr; i++) if (c.tr[i].kind == ANR_SMALL) for (int j = 0; j < c.tr[i].n; j++) { anr_cpy(d + a, c.tr[i].d[j], 3); a += 3; }
    PAD16; int o4 = (int)a;
    for (int i = 0; i < c.ntr; i++) if (c.tr[i].kind != ANR_SMALL) { int w = anr_w(c.tr[i].kind); for (int j = 0; j < c.tr[i].n; j++) { anr_cpy(d + a, c.tr[i].d[j], w); a += w; } }
    PAD16; anr_set(d + a, 0, 16); a += 16;
#undef PAD16
    int of[5]; of[0] = 0; of[1] = o1; of[2] = c.ni ? o2 : -1; of[3] = n8 ? o3 : -1; of[4] = n16 ? o4 : -1;
    anr_u32t k8 = 0, k16 = 0;
    for (int i = 0; i < c.ntr; i++) { AnrTr *x = &c.tr[i];
        if (x->kind == ANR_SMALL) k8 += 3 * x->n; else k16 += (anr_u32t)x->n * (x->kind == ANR_SIMPLE ? 2 : x->kind == ANR_NORMAL ? 4 : 3); }
    int ns = c.ns4; if (c.pieces > 1) { int m4 = 0; for (int i = 0; i < c.ntr; i++) m4 += c.tr[i].n > 3; ns -= 4 * m4; }
    anr_u8 *Hd = out + 0x20; anr_set(Hd, 0, 0xd0);
    float fr; if (c.frames) { double v = anr_round3(c.freq * c.frames); fr = (float)(v != 0 ? v : 30.0); } else fr = 30.0f;
    float fq = (float)c.freq; anr_u32t z0 = 0;
    anr_cpy(Hd + 0x40, &k16, 4); anr_cpy(Hd + 0x44, &k8, 4); anr_cpy(Hd + 0x48, &z0, 4); anr_cpy(Hd + 0x4c, &fr, 4); anr_cpy(Hd + 0x50, &fq, 4); anr_cpy(Hd + 0x54, &c.nb, 4);
    { anr_u16t v = (anr_u16t)ns, w = (anr_u16t)c.ni, f = (anr_u16t)c.frames; anr_cpy(Hd + 0x58, &v, 2); anr_cpy(Hd + 0x5a, &w, 2); anr_cpy(Hd + 0x5e, &f, 2); }
    anr_cpy(Hd + 0x64, c.bc, 11);
    { anr_i32 v[3]; v[0] = of[0]; v[1] = of[1]; v[2] = of[2]; anr_cpy(Hd + 0x88, v, 12); anr_cpy(Hd + 0x94, &z0, 4); anr_i32 m1 = -1; anr_cpy(Hd + 0xa8, &m1, 4); Hd[0xac] = 1;
      anr_u32t u[2]; u[0] = 0x10000010; u[1] = (anr_u32t)a; anr_cpy(Hd + 0xc0, u, 8); }
    if (Hd[0x64] & 2) { anr_free(&c); return -1; }
    anr_u8 *bl = out + 0x20 + 0xd0; anr_set(bl, 0, nbl);
    for (int i = 0; i < c.nbones; i++) { anr_u64 bh; anr_cpy(&bh, c.bones + 8 * i, 8); anr_u32t v = b32(bctx, bh); anr_cpy(bl + 4 * i, &v, 4); }
    anr_u32t tot = (anr_u32t)(0x20 + 0xd0 + nbl + a), nbo = (anr_u32t)c.nbones, dl = (anr_u32t)a; anr_i32 o8 = of[3], o16 = of[4];
    anr_cpy(out, &h, 8); anr_cpy(out + 8, &tot, 4); anr_cpy(out + 12, &nbo, 4); anr_cpy(out + 16, &dl, 4); anr_cpy(out + 20, &o8, 4); anr_cpy(out + 24, &o16, 4); anr_set(out + 28, 0, 4);
    anr_free(&c); return (int)tot;
}


/* ---- plan step N (Claude, 2026-12-22): w452_anims.bin from a resolved plan ("ANR3", bo6recipe.py) and the device's sources.
 *   "ANR3", u32 nb, nb x {u64 4.5.2 bone, u32 3.10 bone} (sorted), u32 nb2, nb2 x the same (looked at first for clips with flag 2: made
 *   after the converter had learned more names), u32 nc, nc x {u64 clip hash, u8 flags (1 sprint loop, 2 second bone table),
 *   u8 source, u16 record size, u64 record offset, u8 np, np x {u8 source, u32 size, u64 offset}}, u32 tail size, tail.
 *   Tail size 0xffffffff: the tail is u8 source, u32 size, u64 offset (the marker block step Q made, w452mark.h).
 * Writes "OMC2", u32 nc, the entries, the tail, through io->put. Returns 1, or 0 with *err set. */
typedef struct { int (*rd)(void *u, int src, void *b, unsigned long n, unsigned long long off); void (*put)(void *u, const void *p, unsigned long n); void *u; } AnrIo;
typedef struct { const anr_u8 *t, *t2; anr_u32t n, n2; } AnrBones;      /* no globals: the phone's CModule memory is read-only */
static anr_u64 anr_r64(const anr_u8 *p) { return (anr_u64)anr_u32(p) | (anr_u64)anr_u32(p + 4) << 32; }
static int anr_find(const anr_u8 *t, anr_u32t n, anr_u64 h, anr_u32t *o) {
    long lo = 0, hi = (long)n - 1;
    while (lo <= hi) { long m = (lo + hi) / 2; anr_u64 v = anr_r64(t + 12 * m); if (v == h) { *o = anr_u32(t + 12 * m + 8); return 1; } if (v < h) lo = m + 1; else hi = m - 1; }
    return 0;
}
static anr_u32t anr_b32(const void *c, anr_u64 h) {
    const AnrBones *a = (const AnrBones *)c; anr_u32t v; if (a->n2 && anr_find(a->t2, a->n2, h, &v)) return v;
    if (anr_find(a->t, a->n, h, &v)) return v;
    { anr_u32t f = (anr_u32t)((h ^ (h >> 32)) & 0xffffffffu); return f ? f : 1; }
}
static int anr_step(const anr_u8 *P, unsigned long pn, int ns, AnrIo *io, const char **err) {
    unsigned long q = 8, i; anr_u32t nc; int ok = 1, j;
    const anr_u8 *B[64]; int Bn[64]; anr_u8 *buf[65]; unsigned long cap[65]; anr_u8 *out = 0; unsigned long ocap = 1 << 22; anr_u8 hd[8]; AnrBones bt1, bt2;
    *err = "bad animation plan";
    if (pn < 12 || P[0] != 'A' || P[1] != 'N' || P[2] != 'R' || P[3] != '3') return 0;
    bt1.n = anr_u32(P + 4); bt1.t = P + 8; bt1.n2 = 0; bt1.t2 = 0; q = 8 + 12 * (unsigned long)bt1.n; if (q + 4 > pn) return 0;
    bt2.n = bt1.n; bt2.t = bt1.t; bt2.n2 = anr_u32(P + q); bt2.t2 = P + q + 4; q += 4 + 12 * (unsigned long)bt2.n2; if (q + 4 > pn) return 0;
    nc = anr_u32(P + q); q += 4;
    for (j = 0; j < 65; j++) { buf[j] = 0; cap[j] = 0; }
    out = (anr_u8 *)ANR_ALLOC(ocap); if (!out) { *err = "no memory"; return 0; }
    hd[0] = 'O'; hd[1] = 'M'; hd[2] = 'C'; hd[3] = '2'; hd[4] = (anr_u8)nc; hd[5] = (anr_u8)(nc >> 8); hd[6] = (anr_u8)(nc >> 16); hd[7] = (anr_u8)(nc >> 24); io->put(io->u, hd, 8);
    for (i = 0; ok && i < nc; i++) {
        if (q + 21 > pn) { ok = 0; break; }
        anr_u64 h = anr_r64(P + q); int fl = P[q + 8], rs = P[q + 9]; anr_u32t rl = anr_u16(P + q + 10); anr_u64 ro = anr_r64(P + q + 12); int np = P[q + 20]; q += 21;
        if (rs >= ns || np < 1 || np > 64 || q + 13 * (unsigned long)np > pn) { ok = 0; break; }
        for (j = 0; ok && j <= np; j++) {
            int s = j ? P[q + 13 * (j - 1)] : rs; unsigned long n = j ? anr_u32(P + q + 13 * (j - 1) + 1) : rl; anr_u64 o = j ? anr_r64(P + q + 13 * (j - 1) + 5) : ro;
            if (s >= ns) { ok = 0; break; }
            if (cap[j] < n + 16) { ANR_FREE(buf[j]); cap[j] = n + (n >> 2) + 4096; buf[j] = (anr_u8 *)ANR_ALLOC(cap[j]); if (!buf[j]) { cap[j] = 0; ok = 0; *err = "no memory"; break; } }
            if (!io->rd(io->u, s, buf[j], n, o)) { ok = 0; *err = "source read failed"; break; }
            if (j) { B[j - 1] = buf[j]; Bn[j - 1] = (int)n; }
        }
        if (!ok) break;
        q += 13 * (unsigned long)np;
        for (;;) {
            int n = anr_entry(h, buf[0], (int)rl, B, Bn, np, fl & 1, anr_b32, fl & 2 ? &bt2 : &bt1, out, (int)ocap);
            if (n == -3) { ANR_FREE(out); ocap *= 2; out = (anr_u8 *)ANR_ALLOC(ocap); if (!out || ocap > (1ul << 30)) { ok = 0; *err = "no memory"; break; } continue; }
            if (n <= 0) { ok = 0; *err = n == -2 ? "no memory" : "animation not rebuilt"; break; }
            io->put(io->u, out, (unsigned long)n); break;
        }
    }
    if (ok && q + 17 == pn && anr_u32(P + q) == 0xffffffffu) {
        int s = P[q + 4]; anr_u32t left = anr_u32(P + q + 5), k; anr_u64 o = anr_r64(P + q + 9);
        if (s >= ns) { ok = 0; *err = "bad animation plan"; }
        while (ok && left) { k = left < 65536 ? left : 65536; if (!io->rd(io->u, s, out, k, o)) { ok = 0; *err = "source read failed"; break; } io->put(io->u, out, k); o += k; left -= k; }
    } else if (ok) { if (q + 4 > pn || q + 4 + anr_u32(P + q) != pn) { ok = 0; *err = "bad animation plan"; } else io->put(io->u, P + q + 4, anr_u32(P + q)); }
    for (j = 0; j < 65; j++) ANR_FREE(buf[j]);
    ANR_FREE(out); if (ok) *err = 0; return ok;
}
#endif
