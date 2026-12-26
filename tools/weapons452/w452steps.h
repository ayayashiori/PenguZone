/* w452steps.h - three device-side plan steps for the BO6 list zone (Claude, 2026-12-23), the C versions of
 *   T  tools/weapons452/tabstep.py build        string tables (3.10's table from the 3.10 zones + our rows) -> tables.src
 *   W  tools/weapons452/lstep.py build          w452_lists.bin from the 4.5.2 ingame_shared_mp zone
 *   I  tools/weapons452/sidepack_index.py build the side pack's .xpak index from the built xsub + a 3.10 header page
 * byte for byte the same as the prototypes (proof: tools/weapons452/w452steps_test.sh). The formats of the params files are
 * in the prototypes' headers. Used by runtime/oldmap_tool.c (PC) and tools/android/oldmap.c (phone; make_android.py puts
 * this file in place of its #include, as oldmap_geo.h and animrec.h).
 *   int w4s_tables(P, pn, ns, io, &err)   sources 0..ns-1 = the 3.10 zones in the order the .tps names them
 *   int w4s_lists (P, pn, ns, io, &err)   source 0 = 4.5.2 ingame_shared_mp.zone
 *   int w4s_index (P, pn, ns, io, &err)   source 0 = the built xsub, source 1 = a 3.10 .xpak (its first 0x8000 bytes)
 *   int w4s_surfs (P, pn, ns, io, &err)   S: the guns' meshes (see the S part below), sources as the params name them
 * (the other steps: w452model.h = models, materials, images; w452snd.h = the sound zone; both use this file's helpers)
 * 1 = done (every byte went through io->put), 0 = failed (*err says why). No libc and no mutable globals (the phone's
 * tool is a Frida CModule): W4S_ALLOC / W4S_FREE may be defined before the include (default malloc / free). */
#ifndef W452STEPS_H
#define W452STEPS_H
#ifndef W4S_ALLOC
#include <stdlib.h>
#define W4S_ALLOC malloc
#define W4S_FREE free
#endif
typedef unsigned char w4s_u8; typedef unsigned short w4s_u16; typedef unsigned int w4s_u32; typedef unsigned long long w4s_u64; typedef long long w4s_i64;
/* rd: read up to n bytes of source src at off into b; returns the bytes read (short only at the end), < 0 on error */
typedef struct { long (*rd)(void *u, int src, void *b, unsigned long n, unsigned long long off); void (*put)(void *u, const void *p, unsigned long n); void *u; } W4sIo;

static w4s_u32 w4s_le32(const w4s_u8 *p) { return (w4s_u32)p[0] | (w4s_u32)p[1] << 8 | (w4s_u32)p[2] << 16 | (w4s_u32)p[3] << 24; }
static w4s_u16 w4s_le16(const w4s_u8 *p) { return (w4s_u16)(p[0] | p[1] << 8); }
static w4s_u64 w4s_le64(const w4s_u8 *p) { return (w4s_u64)w4s_le32(p) | (w4s_u64)w4s_le32(p + 4) << 32; }
static void w4s_w16(w4s_u8 *p, w4s_u32 v) { p[0] = (w4s_u8)v; p[1] = (w4s_u8)(v >> 8); }
static void w4s_w32(w4s_u8 *p, w4s_u32 v) { p[0] = (w4s_u8)v; p[1] = (w4s_u8)(v >> 8); p[2] = (w4s_u8)(v >> 16); p[3] = (w4s_u8)(v >> 24); }
static void w4s_w64(w4s_u8 *p, w4s_u64 v) { w4s_w32(p, (w4s_u32)v); w4s_w32(p + 4, (w4s_u32)(v >> 32)); }
static void w4s_cpy(void *d, const void *s, unsigned long n) { w4s_u8 *a = (w4s_u8 *)d; const w4s_u8 *b = (const w4s_u8 *)s; while (n--) *a++ = *b++; }
static void w4s_set(void *d, int v, unsigned long n) { w4s_u8 *a = (w4s_u8 *)d; while (n--) *a++ = (w4s_u8)v; }
static void *w4s_zalloc(unsigned long n) { void *p = W4S_ALLOC(n ? n : 1); if (p) w4s_set(p, 0, n); return p; }
static void w4s_free(void *p) { if (p) W4S_FREE(p); }
/* exact read */
static int w4s_rd(W4sIo *io, int s, void *b, unsigned long n, w4s_u64 off) { return n == 0 || io->rd(io->u, s, b, n, off) == (long)n; }
/* varint as the prototypes write it (7 bits, low first); 0 past the end */
static int w4s_vget(const w4s_u8 *P, unsigned long pn, unsigned long *q, w4s_u64 *v) {
    w4s_u64 r = 0; int s = 0;
    for (;;) { if (*q >= pn || s > 63) return 0; w4s_u8 c = P[(*q)++]; r |= (w4s_u64)(c & 0x7f) << s; s += 7; if (c < 0x80) { *v = r; return 1; } }
}
/* growable output buffer */
typedef struct { w4s_u8 *b; unsigned long n, cap; int bad; } W4sBuf;
static void w4s_put(W4sBuf *o, const void *p, unsigned long n) {
    if (o->bad) return;
    if (o->n + n > o->cap) {
        unsigned long c = o->cap ? o->cap : 1 << 16; while (c < o->n + n) c *= 2;
        w4s_u8 *nb = (w4s_u8 *)W4S_ALLOC(c); if (!nb) { o->bad = 1; return; }
        if (o->n) w4s_cpy(nb, o->b, o->n); w4s_free(o->b); o->b = nb; o->cap = c;
    }
    w4s_cpy(o->b + o->n, p, n); o->n += n;
}
/* stable merge sort of an index array with a compare function (cmp(ctx, a, b) < 0: a first) */
static int w4s_sort(w4s_u32 *a, w4s_u32 n, int (*cmp)(void *, w4s_u32, w4s_u32), void *ctx) {
    w4s_u32 *t = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)(n ? n : 1)), *src = a, *dst = t, w, i; if (!t) return 0;
    for (w = 1; w < n; w *= 2) {
        for (i = 0; i < n; i += 2 * w) {
            w4s_u32 l = i, m = i + w < n ? i + w : n, r = i + 2 * w < n ? i + 2 * w : n, x = l, y = m, k = l;
            while (x < m && y < r) dst[k++] = cmp(ctx, src[y], src[x]) < 0 ? src[y++] : src[x++];
            while (x < m) dst[k++] = src[x++];
            while (y < r) dst[k++] = src[y++];
        }
        { w4s_u32 *s = src; src = dst; dst = s; }
    }
    if (src != a) w4s_cpy(a, src, 4 * (unsigned long)n);
    w4s_free(t); return 1;
}
/* one-block read cache of a source (C strings of a zone) */
typedef struct { int src; w4s_u64 base; long n; w4s_u8 *b; } W4sCache;
#define W4S_CB (1 << 16)
/* the C string at off (without its \0): appended to the arena; returns its length, < 0 on error */
static long w4s_cstr(W4sIo *io, W4sCache *c, int src, w4s_u64 off, W4sBuf *ar) {
    long len = 0;
    for (;;) {
        if (c->src != src || off < c->base || off >= c->base + (w4s_u64)c->n) {
            c->src = src; c->base = off; c->n = io->rd(io->u, src, c->b, W4S_CB, off); if (c->n <= 0) { c->src = -1; c->n = 0; return -1; }
        }
        const w4s_u8 *p = c->b + (off - c->base), *e = c->b + c->n, *q = p;
        while (q < e && *q) q++;
        w4s_put(ar, p, (unsigned long)(q - p)); len += (long)(q - p); off += (w4s_u64)(q - p);
        if (q < e) return ar->bad ? -1 : len;
        if (c->n < W4S_CB) return -1;   /* no \0 before the end of the source */
    }
}

/* ---- T: string tables (tabstep.py build / read_table / write_table) */
static int w4s_inl(const w4s_u8 *p) { int i; for (i = 1; i < 8; i++) if (p[i] != 0xff) return 0; return p[0] == 0xfe || p[0] == 0xff; }
typedef struct { const w4s_u8 *r; w4s_u32 n; } W4sRuns;   /* n runs of {u64 first pointer, u32 zone offset, u32 count} */
static int w4s_alias(const W4sRuns *R, const w4s_u8 *q, w4s_u64 *zo) {
    w4s_u64 v = w4s_le64(q); long lo = 0, hi = (long)R->n - 1, k = -1;
    while (lo <= hi) { long m = (lo + hi) / 2; if (w4s_le64(R->r + 16 * m) <= v) { k = m; lo = m + 1; } else hi = m - 1; }
    if (k < 0) return 0;
    { w4s_u64 f = w4s_le64(R->r + 16 * k); w4s_u32 o = w4s_le32(R->r + 16 * k + 8), cnt = w4s_le32(R->r + 16 * k + 12);
      if (v - f >= cnt) return 0; *zo = (w4s_u64)o + (v - f); return 1; }
}
static w4s_u32 w4s_h16(const w4s_u8 *p, unsigned long n) {
    w4s_u32 h = 0; unsigned long i;
    for (i = 0; i < n; i++) { w4s_u32 c = p[i]; if ((c >= 0x41 && c <= 0x5a) || (c >= 0xc0 && c <= 0xde && c != 0xd7)) c += 0x20; h = (h * 31 + c) & 0xffff; }
    return h;
}
static int w4s_dec(w4s_i64 v, w4s_u8 *o) {   /* str(int) */
    w4s_u8 t[24]; int n = 0, k = 0; w4s_u64 u = v < 0 ? (w4s_u64)0 - (w4s_u64)v : (w4s_u64)v;
    do { t[n++] = (w4s_u8)('0' + u % 10); u /= 10; } while (u);
    if (v < 0) o[k++] = '-';
    while (n) o[k++] = t[--n];
    return k;
}
static int w4s_atoi(const w4s_u8 *p, unsigned long n, w4s_i64 *v) {   /* int(text) of a number as str(int) wrote it */
    unsigned long i = 0; int neg = 0; w4s_u64 u = 0;
    if (n && (p[0] == '-' || p[0] == '+')) { neg = p[0] == '-'; i = 1; }
    if (i >= n) return 0;
    for (; i < n; i++) { if (p[i] < '0' || p[i] > '9') return 0; u = u * 10 + (w4s_u64)(p[i] - '0'); }
    *v = neg ? (w4s_i64)((w4s_u64)0 - u) : (w4s_i64)u; return 1;
}
/* one column's cells: text (offset + length in the arena) or numbers */
typedef struct { int num; const w4s_u8 *ar; w4s_u64 *so; w4s_u32 *sl; w4s_i64 *nv; w4s_u16 *hs; } W4sCol;
static int w4s_ccmp(void *c_, w4s_u32 a, w4s_u32 b) {
    W4sCol *c = (W4sCol *)c_;
    if (c->num) return c->nv[a] < c->nv[b] ? -1 : c->nv[a] > c->nv[b];
    { const w4s_u8 *x = c->ar + c->so[a], *y = c->ar + c->so[b]; w4s_u32 n = c->sl[a] < c->sl[b] ? c->sl[a] : c->sl[b], i;
      for (i = 0; i < n; i++) if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
      return c->sl[a] < c->sl[b] ? -1 : c->sl[a] > c->sl[b]; }
}
static int w4s_hcmp(void *c_, w4s_u32 a, w4s_u32 b) { W4sCol *c = (W4sCol *)c_; return (int)c->hs[a] - (int)c->hs[b]; }
static int w4s_tables(const w4s_u8 *P, unsigned long pn, int ns, W4sIo *io, const char **err) {
    unsigned long q = 4, i; w4s_u32 nown, ntab, t; int ok = 1; w4s_u64 v;
    const w4s_u8 **os = 0; w4s_u32 *ol = 0; W4sCache C; W4sBuf ar, H, Bd;
    C.src = -1; C.base = 0; C.n = 0; C.b = 0; w4s_set(&ar, 0, sizeof ar); w4s_set(&H, 0, sizeof H); w4s_set(&Bd, 0, sizeof Bd);
    *err = "bad table params";
    if (pn < 12 || P[0] != 'T' || P[1] != 'P' || P[2] != 'S' || P[3] != '1') return 0;
    nown = w4s_le32(P + 4); q = 8;
    os = (const w4s_u8 **)w4s_zalloc(sizeof(*os) * ((unsigned long)nown + 1)); ol = (w4s_u32 *)w4s_zalloc(4 * ((unsigned long)nown + 1)); C.b = (w4s_u8 *)W4S_ALLOC(W4S_CB);
    if (!os || !ol || !C.b) { *err = "no memory"; ok = 0; goto done; }
    for (i = 0; ok && i < nown; i++) { if (!w4s_vget(P, pn, &q, &v) || q + v > pn) { ok = 0; break; } os[i] = P + q; ol[i] = (w4s_u32)v; q += (unsigned long)v; }
    if (!ok || q + 4 > pn) { ok = 0; goto done; }
    ntab = w4s_le32(P + q); q += 4;
    for (t = 0; ok && t < ntab; t++) {
        w4s_u8 rb[40], hb[40]; w4s_u32 rows, nnew, cols, j, k, tot; int zi; w4s_u64 root; const w4s_u8 *co; W4sRuns R; w4s_u8 *hdr = 0;
        if (q + 15 > pn) { ok = 0; break; }
        zi = P[q]; root = w4s_le64(P + q + 1); nnew = w4s_le32(P + q + 9); cols = w4s_le16(P + q + 13); q += 15;
        if (zi >= ns || q + 8 * (unsigned long)cols + 4 > pn) { ok = 0; break; }
        co = P + q; q += 8 * (unsigned long)cols; R.n = w4s_le32(P + q); q += 4; R.r = P + q;
        if (q + 16 * (unsigned long)R.n > pn) { ok = 0; break; }
        q += 16 * (unsigned long)R.n;
        if (!w4s_rd(io, zi, rb, 40, root)) { ok = 0; *err = "zone read failed"; break; }
        rows = w4s_le32(rb + 0xc); tot = rows + nnew;
        if (w4s_le32(rb + 8) != cols) { ok = 0; *err = "table has other columns than the params"; break; }
        if (tot > 0xffff) { ok = 0; *err = "table too big for 16-bit indices"; break; }
        hdr = (w4s_u8 *)W4S_ALLOC(40 * (unsigned long)(cols ? cols : 1));
        if (!hdr) { ok = 0; *err = "no memory"; break; }
        if (cols && !w4s_rd(io, zi, hdr, 40 * (unsigned long)cols, root + 40)) { w4s_free(hdr); ok = 0; *err = "zone read failed"; break; }
        w4s_w32(rb + 0xc, tot); w4s_set(rb + 0x18, 0xff, 8); rb[0x18] = 0xfe;
        H.n = Bd.n = 0; H.bad = Bd.bad = 0;
        for (j = 0; ok && j < cols; j++) {
            const w4s_u8 *h = hdr + 40 * j; w4s_u64 p = w4s_le64(co + 8 * j), a10 = 0, vp, zo; w4s_u32 nvl = w4s_le16(h + 2), r, nd;
            W4sCol c; w4s_u16 *vi = 0; w4s_u64 *vso = 0; w4s_u32 *vsl = 0, *ix = 0, *rank = 0, *ord = 0; w4s_i64 *vn = 0; w4s_u8 *tmp = 0;
            c.num = h[0] == 2; c.so = 0; c.sl = 0; c.nv = 0; c.hs = 0; ar.n = 0; ar.bad = 0;
            if (w4s_le16(h + 4) != rows) { ok = 0; *err = "column rows differ"; break; }
            /* +8 hashes, +0x10 value numbers, +0x18 sorted rows: inline (in the stream, in this order) or aliased */
            if (w4s_inl(h + 8)) p += 2 * (w4s_u64)rows;
            if (w4s_inl(h + 0x10)) { a10 = p; p += 2 * (w4s_u64)rows; } else if (!w4s_alias(&R, h + 0x10, &a10)) { ok = 0; *err = "pointer not in the params"; break; }
            if (w4s_inl(h + 0x18)) p += 2 * (w4s_u64)rows;
            if (w4s_inl(h + 0x20)) vp = p; else if (!w4s_alias(&R, h + 0x20, &vp)) { ok = 0; *err = "pointer not in the params"; break; }
            vi = (w4s_u16 *)W4S_ALLOC(2 * (unsigned long)rows + 2); tmp = (w4s_u8 *)W4S_ALLOC(8 * (unsigned long)(nvl > rows ? nvl : rows) + 8);
            if (c.num) vn = (w4s_i64 *)W4S_ALLOC(8 * (unsigned long)nvl + 8); else { vso = (w4s_u64 *)W4S_ALLOC(8 * (unsigned long)nvl + 8); vsl = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)nvl + 4); }
            c.so = (w4s_u64 *)W4S_ALLOC(8 * (unsigned long)tot + 8); c.sl = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)tot + 4); c.nv = (w4s_i64 *)W4S_ALLOC(8 * (unsigned long)tot + 8);
            c.hs = (w4s_u16 *)W4S_ALLOC(2 * (unsigned long)tot + 2); ix = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)tot + 4); rank = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)tot + 4); ord = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)tot + 4);
            if (!vi || !tmp || (c.num ? !vn : (!vso || !vsl)) || !c.so || !c.sl || !c.nv || !c.hs || !ix || !rank || !ord) { ok = 0; *err = "no memory"; goto col_end; }
            if (!w4s_rd(io, zi, tmp, 2 * (unsigned long)rows, a10)) { ok = 0; *err = "zone read failed"; goto col_end; }
            for (r = 0; r < rows; r++) vi[r] = w4s_le16(tmp + 2 * r);
            /* the game's values */
            if (c.num) {
                if (!w4s_rd(io, zi, tmp, 8 * (unsigned long)nvl, vp)) { ok = 0; *err = "zone read failed"; goto col_end; }
                for (k = 0; k < nvl; k++) vn[k] = (w4s_i64)w4s_le64(tmp + 8 * k);
            } else {
                w4s_u64 sp = vp + 8 * (w4s_u64)nvl;
                if (!w4s_rd(io, zi, tmp, 8 * (unsigned long)nvl, vp)) { ok = 0; *err = "zone read failed"; goto col_end; }
                for (k = 0; ok && k < nvl; k++) {
                    long n; vso[k] = ar.n;
                    if (w4s_inl(tmp + 8 * k)) { n = w4s_cstr(io, &C, zi, sp, &ar); if (n >= 0) sp += (w4s_u64)n + 1; }
                    else if (!w4s_alias(&R, tmp + 8 * k, &zo)) { ok = 0; *err = "pointer not in the params"; break; }
                    else n = w4s_cstr(io, &C, zi, zo, &ar);
                    if (ok && n < 0) { ok = 0; *err = "zone string read failed"; break; }
                    vsl[k] = (w4s_u32)n;
                }
                if (!ok) goto col_end;
            }
            /* the cells: the game's rows, then ours (game value number or own text) */
            for (r = 0; r < tot; r++) {
                w4s_u32 x;
                if (r < rows) x = vi[r];
                else {
                    if (!w4s_vget(P, pn, &q, &v)) { ok = 0; break; }
                    if (v & 1) {
                        w4s_u64 s = v >> 1; if (s >= nown) { ok = 0; break; }
                        if (c.num) { if (!w4s_atoi(os[s], ol[s], &c.nv[r])) { ok = 0; *err = "own number is not a number"; break; } }
                        else { c.so[r] = ar.n; c.sl[r] = ol[s]; w4s_put(&ar, os[s], ol[s]); }
                        continue;
                    }
                    if ((v >> 1) >= 0xffffffffull) { ok = 0; break; }
                    x = (w4s_u32)(v >> 1);
                }
                if (x >= nvl) { ok = 0; *err = "value number out of range"; break; }
                if (c.num) c.nv[r] = vn[x]; else { c.so[r] = vso[x]; c.sl[r] = vsl[x]; }
            }
            if (!ok || ar.bad) { if (ok) *err = "no memory"; ok = 0; goto col_end; }
            c.ar = ar.b;
            /* value order (sorted(set(col))), hash per row, rows sorted by hash (stable) */
            for (r = 0; r < tot; r++) { ix[r] = r; ord[r] = r; }
            if (!w4s_sort(ix, tot, w4s_ccmp, &c)) { ok = 0; *err = "no memory"; goto col_end; }
            nd = 0; for (r = 0; r < tot; r++) { if (r && w4s_ccmp(&c, ix[r - 1], ix[r]) != 0) nd++; rank[ix[r]] = nd; }
            if (tot) nd++;
            if (nd > 0xffff) { ok = 0; *err = "table too big for 16-bit indices"; goto col_end; }
            for (r = 0; r < tot; r++) {
                if (c.num) { w4s_u8 d[24]; int n = w4s_dec(c.nv[r], d); c.hs[r] = (w4s_u16)w4s_h16(d, (unsigned long)n); }
                else c.hs[r] = (w4s_u16)w4s_h16(c.ar + c.so[r], c.sl[r]);
            }
            if (!w4s_sort(ord, tot, w4s_hcmp, &c)) { ok = 0; *err = "no memory"; goto col_end; }
            w4s_cpy(hb, h, 40); w4s_w16(hb + 2, nd); w4s_w16(hb + 4, tot);
            for (k = 8; k < 0x28; k += 8) { w4s_set(hb + k, 0xff, 8); hb[k] = 0xfe; }
            w4s_put(&H, hb, 40);
            { w4s_u8 *o = (w4s_u8 *)W4S_ALLOC(6 * (unsigned long)tot + 2); if (!o) { ok = 0; *err = "no memory"; goto col_end; }
              for (r = 0; r < tot; r++) { w4s_w16(o + 2 * r, c.hs[r]); w4s_w16(o + 2 * (tot + r), rank[r]); w4s_w16(o + 2 * (2 * tot + r), ord[r]); }
              w4s_put(&Bd, o, 6 * (unsigned long)tot); w4s_free(o); }
            if (c.num) {
                for (r = 0; r < tot; r++) if (!r || w4s_ccmp(&c, ix[r - 1], ix[r]) != 0) { w4s_u8 e[8]; w4s_w64(e, (w4s_u64)c.nv[ix[r]]); w4s_put(&Bd, e, 8); }
            } else {
                w4s_u8 ng[8], z = 0; w4s_set(ng, 0xff, 8); ng[0] = 0xfe;
                for (k = 0; k < nd; k++) w4s_put(&Bd, ng, 8);
                for (r = 0; r < tot; r++) if (!r || w4s_ccmp(&c, ix[r - 1], ix[r]) != 0) { w4s_put(&Bd, c.ar + c.so[ix[r]], c.sl[ix[r]]); w4s_put(&Bd, &z, 1); }
            }
            if (H.bad || Bd.bad) { ok = 0; *err = "no memory"; }
        col_end:
            w4s_free(vi); w4s_free(tmp); w4s_free(vn); w4s_free(vso); w4s_free(vsl); w4s_free(c.so); w4s_free(c.sl); w4s_free(c.nv); w4s_free(c.hs); w4s_free(ix); w4s_free(rank); w4s_free(ord);
        }
        w4s_free(hdr);
        if (!ok) break;
        io->put(io->u, rb, 40); if (H.n) io->put(io->u, H.b, H.n); if (Bd.n) io->put(io->u, Bd.b, Bd.n);
    }
    if (ok && q != pn) { ok = 0; *err = "bad table params"; }
done:
    w4s_free((void *)os); w4s_free(ol); w4s_free(C.b); w4s_free(ar.b); w4s_free(H.b); w4s_free(Bd.b);
    if (ok) *err = 0; return ok;
}

/* ---- W: w452_lists.bin (lstep.py build) */
static w4s_i64 w4s_uz(w4s_u64 v) { return (w4s_i64)(v >> 1) ^ -(w4s_i64)(v & 1); }
static int w4s_lists(const w4s_u8 *P, unsigned long pn, int ns, W4sIo *io, const char **err) {
    unsigned long q = 4; w4s_u32 ntp, nl, i, k; w4s_u64 v; w4s_i64 lr = 0, lc = 0, lt = 0; int ok = 1;
    w4s_u32 *TI = 0, *TJ = 0, *ZI = 0, *ZM = 0, zcap; w4s_u8 e[16], *Sb = 0; unsigned long scap = 0;
    const w4s_u64 M63 = 0x7fffffffffffffffull, NUH = 0x3ad19ab2f8639a54ull;
    *err = "bad list params";
    if (ns < 1 || pn < 12 || P[0] != 'L' || P[1] != 'P' || P[2] != 'S' || P[3] != '1') return 0;
    ntp = w4s_le32(P + 4); q = 8;
    TI = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)ntp + 4); TJ = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)ntp + 4);
    ZI = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)ntp + 4); ZM = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)ntp + 4);
    zcap = ntp;
    if (!TI || !TJ || !ZI || !ZM) { ok = 0; *err = "no memory"; goto done; }
    for (i = 0; ok && i < ntp; i++) { w4s_u64 a, b; if (!w4s_vget(P, pn, &q, &a) || !w4s_vget(P, pn, &q, &b) || a > 0xffff || b >= 431) ok = 0; else { TI[i] = (w4s_u32)a; TJ[i] = (w4s_u32)b; } }
    if (!ok || q + 4 > pn) { ok = 0; goto done; }
    nl = w4s_le32(P + q); q += 4;
    e[0] = 'W'; e[1] = '4'; e[2] = 'L'; e[3] = '2'; w4s_w32(e + 4, nl); io->put(io->u, e, 8);
    for (i = 0; ok && i < nl; i++) {
        w4s_u64 h = 0, nsl, s, c; w4s_u32 nz = 0; w4s_u8 ar[862];
        if (!w4s_vget(P, pn, &q, &v)) { ok = 0; break; }
        if (v) { lr += w4s_uz(v); if (lr < 1 || !w4s_rd(io, 0, e, 8, (w4s_u64)(lr - 1))) { ok = 0; *err = "zone read failed"; break; } h = w4s_le64(e) & M63; }
        if (!w4s_vget(P, pn, &q, &nsl) || nsl > 0xffff) { ok = 0; break; }
        if (scap < 10 * nsl + 10) { w4s_free(Sb); scap = 10 * (unsigned long)nsl + 10; Sb = (w4s_u8 *)W4S_ALLOC(scap); if (!Sb) { ok = 0; *err = "no memory"; break; } }
        for (k = 0; ok && k < nsl; k++) {
            if (!w4s_vget(P, pn, &q, &s) || s > 0xffff || !w4s_vget(P, pn, &q, &v)) { ok = 0; break; }
            if (v == 0) c = NUH;
            else if (v == 1) { if (q + 8 > pn) { ok = 0; break; } c = w4s_le64(P + q); q += 8; }
            else { lc += w4s_uz(v - 2); if (lc < 0 || !w4s_rd(io, 0, e, 8, (w4s_u64)lc)) { ok = 0; *err = "zone read failed"; break; } c = w4s_le64(e) & M63; }
            w4s_w16(Sb + 10 * k, (w4s_u32)s); w4s_w64(Sb + 10 * k + 2, c);
        }
        if (!ok) break;
        if (!w4s_vget(P, pn, &q, &v)) { ok = 0; break; }
        if (v == 1 || v == 2) {
            w4s_u64 kind = v, m, x, ms;
            if (!w4s_vget(P, pn, &q, &v)) { ok = 0; break; }
            lt += w4s_uz(v); if (lt < 0 || !w4s_rd(io, 0, ar, 862, (w4s_u64)lt)) { ok = 0; *err = "zone read failed"; break; }
            if (ntp > zcap) { w4s_free(ZI); w4s_free(ZM); zcap = ntp; ZI = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)zcap + 4); ZM = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)zcap + 4); if (!ZI || !ZM) { ok = 0; *err = "no memory"; break; } }
            for (k = 0; k < ntp; k++) { w4s_u32 a = w4s_le16(ar + 2 * TJ[k]); if (kind == 1 || (a != 0 && a != 65535)) { ZI[nz] = TI[k]; ZM[nz] = a; nz++; } }
            if (!w4s_vget(P, pn, &q, &m)) { ok = 0; break; }
            for (k = 0; ok && k < m; k++) { if (!w4s_vget(P, pn, &q, &x) || !w4s_vget(P, pn, &q, &ms) || x >= nz || ms > 0xffff) ok = 0; else ZM[x] = (w4s_u32)ms; }
        } else if (v == 3) {
            w4s_u64 m, a, b;
            if (!w4s_vget(P, pn, &q, &m) || m > 0xffff) { ok = 0; break; }
            if (m > zcap) { w4s_free(ZI); w4s_free(ZM); zcap = (w4s_u32)m; ZI = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)zcap + 4); ZM = (w4s_u32 *)W4S_ALLOC(4 * (unsigned long)zcap + 4); if (!ZI || !ZM) { ok = 0; *err = "no memory"; break; } }
            for (k = 0; ok && k < m; k++) { if (!w4s_vget(P, pn, &q, &a) || !w4s_vget(P, pn, &q, &b) || a > 0xffff || b > 0xffff) ok = 0; else { ZI[nz] = (w4s_u32)a; ZM[nz] = (w4s_u32)b; nz++; } }
        } else if (v != 0) ok = 0;
        if (!ok) break;
        w4s_w64(e, h); w4s_w16(e + 8, (w4s_u32)nsl); w4s_w16(e + 10, nz); io->put(io->u, e, 12);
        if (nsl) io->put(io->u, Sb, 10 * (unsigned long)nsl);
        for (k = 0; k < nz; k++) { w4s_w16(e, ZI[k]); w4s_w16(e + 2, ZM[k]); io->put(io->u, e, 4); }
    }
    if (ok) { if (q + 4 > pn || q + 4 + (unsigned long)w4s_le32(P + q) > pn) ok = 0; else { w4s_u32 m = w4s_le32(P + q); if (m) io->put(io->u, P + q + 4, m); } }
done:
    w4s_free(TI); w4s_free(TJ); w4s_free(ZI); w4s_free(ZM); w4s_free(Sb);
    if (ok) *err = 0; return ok;
}

/* ---- I: side pack index (sidepack_index.py build) */
#define W4S_P1 0x9E3779B185EBCA87ULL
#define W4S_P2 0xC2B2AE3D27D4EB4FULL
#define W4S_P3 0x165667B19E3779F9ULL
#define W4S_P4 0x85EBCA77C2B2AE63ULL
#define W4S_P5 0x27D4EB2F165667C5ULL
static w4s_u64 w4s_rot(w4s_u64 v, int s) { return (v << s) | (v >> (64 - s)); }
static w4s_u64 w4s_xr(w4s_u64 a, w4s_u64 in) { a += in * W4S_P2; a = w4s_rot(a, 31); return a * W4S_P1; }
static w4s_u64 w4s_xxh64(const w4s_u8 *p, unsigned long n) {
    unsigned long i = 0; w4s_u64 h;
    if (n >= 32) {
        w4s_u64 v1 = W4S_P1 + W4S_P2, v2 = W4S_P2, v3 = 0, v4 = 0 - W4S_P1;
        for (; i + 32 <= n; i += 32) { v1 = w4s_xr(v1, w4s_le64(p + i)); v2 = w4s_xr(v2, w4s_le64(p + i + 8)); v3 = w4s_xr(v3, w4s_le64(p + i + 16)); v4 = w4s_xr(v4, w4s_le64(p + i + 24)); }
        h = w4s_rot(v1, 1) + w4s_rot(v2, 7) + w4s_rot(v3, 12) + w4s_rot(v4, 18);
        h = (h ^ w4s_xr(0, v1)) * W4S_P1 + W4S_P4; h = (h ^ w4s_xr(0, v2)) * W4S_P1 + W4S_P4; h = (h ^ w4s_xr(0, v3)) * W4S_P1 + W4S_P4; h = (h ^ w4s_xr(0, v4)) * W4S_P1 + W4S_P4;
    } else h = W4S_P5;
    h += (w4s_u64)n;
    for (; i + 8 <= n; i += 8) { h ^= w4s_xr(0, w4s_le64(p + i)); h = w4s_rot(h, 27) * W4S_P1 + W4S_P4; }
    if (i + 4 <= n) { h ^= (w4s_u64)w4s_le32(p + i) * W4S_P1; h = w4s_rot(h, 23) * W4S_P2 + W4S_P3; i += 4; }
    for (; i < n; i++) { h ^= p[i] * W4S_P5; h = w4s_rot(h, 11) * W4S_P1; }
    h ^= h >> 33; h *= W4S_P2; h ^= h >> 29; h *= W4S_P3; h ^= h >> 32; return h;
}
/* a packed chunk at pos of the xsub: its key, stored length (all "1d f0" headers) and unpacked size (first header) */
static int w4s_packed(W4sIo *io, w4s_u64 pos, w4s_u8 *hb, w4s_u64 *key, w4s_u64 *len, w4s_u64 *us) {
    w4s_u64 qo = pos; int first = 1;
    for (;;) {
        w4s_u32 nx, nb, i; w4s_u64 end = 0;
        if (!w4s_rd(io, 0, hb, 0x17, qo)) return 0;
        nx = w4s_le32(hb + 0xe); nb = hb[0x16];
        if (!nb || !w4s_rd(io, 0, hb + 0x17, 21 * (unsigned long)nb, qo + 0x17)) return 0;
        if (first) { *key = w4s_le64(hb + 2); *us = 0; for (i = 0; i < nb; i++) *us += w4s_le32(hb + 0x17 + 21 * i + 5); first = 0; }
        for (i = 0; i < nb; i++) { w4s_u64 x = (w4s_u64)w4s_le32(hb + 0x17 + 21 * i + 9) + w4s_le32(hb + 0x17 + 21 * i + 1); if (x > end) end = x; }
        if (!nx) { *len = qo - pos + end; return 1; }
        qo = pos + nx;
    }
}
static int w4s_index(const w4s_u8 *P, unsigned long pn, int ns, W4sIo *io, const char **err) {
    unsigned long q = 0, nbit; w4s_u64 n, j, prev = 0, pos = 0x8000, d, sz, k, us, mx = 0; int ok = 1, bl = 0;
    w4s_u8 *idx = 0, *h = 0, *hb = 0;
    *err = "bad index params";
    if (ns < 2 || !w4s_vget(P, pn, &q, &n) || n > 0x7ffffff) return 0;
    nbit = (unsigned long)((n + 7) / 8); if (q + nbit > pn) return 0;
    { const w4s_u8 *bits = P + q; q += nbit;
      idx = (w4s_u8 *)W4S_ALLOC(20 * (unsigned long)n + 20); h = (w4s_u8 *)W4S_ALLOC(0x8000); hb = (w4s_u8 *)W4S_ALLOC(0x17 + 21 * 256);
      if (!idx || !h || !hb) { ok = 0; *err = "no memory"; goto done; }
      for (j = 0; ok && j < n; j++) {
          w4s_u32 f;
          if (bits[j >> 3] >> (j & 7) & 1) { if (!w4s_packed(io, pos, hb, &k, &sz, &us)) { ok = 0; *err = "bad packed chunk in the xsub"; break; } f = 1; }
          else { if (!w4s_vget(P, pn, &q, &d) || !w4s_vget(P, pn, &q, &sz)) { ok = 0; break; } prev += d; k = prev; us = sz; f = 0; }
          if (sz >= 0x80000000ull || us > 0xffffffffull || pos / 128 > 0xffffffffull) { ok = 0; *err = "chunk too big for the index"; break; }
          w4s_w64(idx + 20 * j, k); w4s_w32(idx + 20 * j + 8, (w4s_u32)(sz << 1 | f)); w4s_w32(idx + 20 * j + 12, (w4s_u32)(pos / 128)); w4s_w32(idx + 20 * j + 16, (w4s_u32)us);
          if (pos / 128 > mx) mx = pos / 128;   /* 0x14: 32 - bits of the largest block offset (entry +12) */
          pos += sz; pos += (128 - pos % 128) % 128;
      }
    }
    if (ok && q != pn) { ok = 0; *err = "bad index params"; }
    if (ok && !w4s_rd(io, 1, h, 0x8000, 0)) { ok = 0; *err = "cannot read the header page"; }
    if (ok) {
        unsigned long il = 20 * (unsigned long)n; w4s_u64 pid = w4s_xxh64(idx, il), size = (0x8000 + (w4s_u64)il + 0x7fff) & ~(w4s_u64)0x7fff, at = 0x8000 + il; w4s_u8 pad[4096];
        while (mx >> bl) bl++;
        w4s_w32(h + 0x14, (w4s_u32)(32 - bl)); w4s_w64(h + 0x18, size); w4s_w64(h + 0x20, pid); w4s_w64(h + 0x28, 1);
        w4s_w64(h + 0x7a0, n); w4s_w64(h + 0x7a8, 0x8000); w4s_w64(h + 0x7b0, il);
        w4s_w64(h + 0x800, pid); w4s_w32(h + 0x808, 0); w4s_w16(h + 0x80c, 0);
        io->put(io->u, h, 0x8000); if (il) io->put(io->u, idx, il);
        w4s_set(pad, 0xa7, sizeof pad);
        while (at < size) { w4s_u64 m = size - at; if (m > sizeof pad) m = sizeof pad; io->put(io->u, pad, (unsigned long)m); at += m; }
    }
done:
    w4s_free(idx); w4s_free(h); w4s_free(hb);
    if (ok) *err = 0; return ok;
}

/* ---- S: the guns' meshes (xmodelsurfs) from Activision's 4.5.2 surface arrays + mesh chunks, byte for byte as
 * tools/weapons452/surfstep.py convert() (= partconv.PartConv.surfs: rewrite452 with region 5 dropped, requant /
 * requant_boxes for scale -1 surfaces, the lens rule, the record map). Proof of the core: surfcheck.py (C = Python).
 *   long w4s_surf(S4, n, d4, dn, lens, rlen, out, cap, recs): one mesh. S4 = n 4.5.2 surface records (192 bytes), d4 / dn =
 *     the mesh chunk, lens = n bytes 1 = lens glass (or NULL), rlen = per surface the rigid entries kept (0xffff = as the
 *     record says; or NULL); out = the 3.10 blob (cap bytes, w4s_surf_cap() is enough), recs = n 3.10 records with the
 *     pointer fields +0x68 / +0x70 / +0xb0 left 0. Returns the blob's length or -1.
 *   int w4s_surfs(P, pn, ns, io, &err): plan step S, params = surfplan.py's resolved form (.spr);
 *     output = every xmodelsurfs once, whole, one after the other (surf.src).
 * Doubles as Python's / numpy's float64, in the same order (no fused multiply-add: -ffp-contract=off; TinyCC does not
 * fuse); floor / ceil / rint / half floats done here (no libm). */
static double w4u_f32(const w4s_u8 *p) { union { w4s_u32 u; float f; } v; v.u = w4s_le32(p); return (double)v.f; }
static void w4u_wf32(w4s_u8 *p, double d) { union { w4s_u32 u; float f; } v; v.f = (float)d; w4s_w32(p, v.u); }
/* |x| < 2^52 here (or the result is clipped / compared anyway) */
static double w4u_trunc(double x) { if (x != x || x > 4.5e15 || x < -4.5e15) return x; return (double)(w4s_i64)x; }
static double w4u_floor(double x) { double t = w4u_trunc(x); return t > x ? t - 1.0 : t; }
static double w4u_ceil(double x) { double t = w4u_trunc(x); return t < x ? t + 1.0 : t; }
static double w4u_rint(double x) {          /* round half to even, as numpy rint */
    double f = w4u_floor(x), r = x - f;
    if (r > 0.5) return f + 1.0;
    if (r < 0.5) return f;
    return (w4u_trunc(f * 0.5) * 2.0 == f) ? f : f + 1.0;
}
static double w4u_h2d(w4s_u16 h) {          /* IEEE half -> double */
    int e = (h >> 10) & 31; double m = (double)(h & 1023), v;
    if (e == 31) { v = m ? (0.0 / 0.0) : (1.0 / 0.0); }
    else if (e == 0) v = m / 16777216.0;
    else { v = 1.0 + m / 1024.0; while (e > 15) { v *= 2.0; e--; } while (e < 15) { v *= 0.5; e++; } }
    return (h & 0x8000) ? -v : v;
}
static double w4u_d2h(double d) {           /* a float32 value -> the nearest half (as a double), ties to even */
    double a = d < 0 ? -d : d, u = 1.0 / 16777216.0, p = 1.0 / 16384.0;   /* subnormal step 2^-24 below 2^-14 */
    if (d != d || a == 1.0 / 0.0) return d;
    if (a >= p) { u = 1.0 / 1024.0; p = 1.0; while (a >= 2.0 * p) { p *= 2.0; u *= 2.0; } while (a < p) { p *= 0.5; u *= 0.5; } }
    a = w4u_rint(a / u) * u;
    if (a > 65504.0) a = 1.0 / 0.0;
    return d < 0 ? -a : a;
}

typedef struct { w4s_u32 off, si, j; } W4uReg;
static int w4u_rcmp(void *c, w4s_u32 a, w4s_u32 b) {
    const W4uReg *r = (const W4uReg *)c;
    if (r[a].off != r[b].off) return r[a].off < r[b].off ? -1 : 1;
    if (r[a].si != r[b].si) return r[a].si < r[b].si ? -1 : 1;
    return r[a].j < r[b].j ? -1 : r[a].j > r[b].j;
}
static w4s_u32 w4s_surf_cap(const w4s_u8 *S4, w4s_u32 n, w4s_u32 dn) {
    w4s_u64 c = (w4s_u64)dn + 16; w4s_u32 i;
    for (i = 0; i < n; i++) { const w4s_u8 *a = S4 + 192 * i; c += 12 * 16 + 12ull * w4s_le16(a + 6) + 16 + 8ull * w4s_le16(a + 2) + 16 + 32ull * w4s_le16(a + 6); }
    return c > 0xffffffffull ? 0xffffffffu : (w4s_u32)c;
}
static const w4s_u8 W4U_ML3[12] = { 0x00, 0x02, 0x08, 0xe0, 0, 0, 0, 0, 0xff, 0xff, 0x7f, 0xff };

/* partconv.requant: returns the scale S */
static double w4u_requant(w4s_u8 *d, w4s_u32 nv, const double C[3], double E) {
    const double M = 2097151.0; double S = 0.0; w4s_u32 k; int j;
    for (k = 0; k < nv; k++) {
        w4s_u64 v = w4s_le64(d + 8 * k);
        for (j = 0; j < 3; j++) { double q = (double)((v >> (21 * j)) & 0x1fffff) / M * 2.0 - 1.0, p = C[j] + q * E; if (p < 0) p = -p; if (p > S) S = p; }
    }
    S = S * 1.0001; if (S == 0.0) S = 1.0;
    for (k = 0; k < nv; k++) {
        w4s_u64 v = w4s_le64(d + 8 * k), w = v & ~0x7fffffffffffffffull;
        for (j = 0; j < 3; j++) {
            double q = (double)((v >> (21 * j)) & 0x1fffff) / M * 2.0 - 1.0, p = C[j] + q * E, r = w4u_rint((p / S + 1.0) / 2.0 * M);
            if (r < 0.0) r = 0.0; if (r > M) r = M;
            w |= (w4s_u64)r << (21 * j);
        }
        w4s_w64(d + 8 * k, w);
    }
    return S;
}
/* partconv.requant_boxes */
static void w4u_boxes(w4s_u8 *d, w4s_u32 nm, const double C[3], double E, double S) {
    const double M = 2097151.0; w4s_u32 k; int c, j;
    for (k = 0; k < nm; k++) for (c = 0; c < 2; c++) {
        w4s_u8 *o = d + 32 * k + 8 * c; w4s_u64 v = w4s_le64(o), w = v & ~0x7fffffffffffffffull;
        for (j = 0; j < 3; j++) {
            double p = C[j] + ((double)((v >> (21 * j)) & 0x1fffff) / M * 2.0 - 1.0) * E, x = (p / S + 1.0) / 2.0 * M;
            x = c ? w4u_ceil(x) : w4u_floor(x); if (x < 0.0) x = 0.0; if (x > M) x = M;
            w |= (w4s_u64)x << (21 * j);
        }
        w4s_w64(o, w);
    }
}

static long w4s_surf(const w4s_u8 *S4, w4s_u32 n, const w4s_u8 *d4, w4s_u32 dn, const w4s_u8 *lens, const w4s_u16 *rlen,
                     w4s_u8 *out, w4s_u32 cap, w4s_u8 *recs) {
    W4uReg *R = 0; w4s_u32 *ix = 0, *offs = 0, nr = 0, i, j, len = 0; long ret = -1; w4s_u8 *raw = 0;
    double *sc = 0, *bk = 0, *bb = 0; w4s_u8 *has = 0; w4s_u32 *seenO = 0, *seenB = 0, ns = 0, nb = 0;
    if (!S4 || !d4 || !out || !recs) return -1;
    R = (W4uReg *)w4s_zalloc(sizeof(W4uReg) * 12 * (n + 1)); ix = (w4s_u32 *)w4s_zalloc(4 * 12 * (n + 1)); offs = (w4s_u32 *)w4s_zalloc(4 * 12 * (n + 1));
    sc = (double *)w4s_zalloc(sizeof(double) * (n + 1)); has = (w4s_u8 *)w4s_zalloc(n + 1);
    seenO = (w4s_u32 *)w4s_zalloc(4 * (n + 1)); seenB = (w4s_u32 *)w4s_zalloc(4 * (n + 1)); bk = (double *)w4s_zalloc(sizeof(double) * 9 * (n + 1)); bb = (double *)w4s_zalloc(sizeof(double) * 6 * (n + 1));
    if (!R || !ix || !offs || !sc || !has || !seenO || !seenB || !bk || !bb) goto done;
    /* --- rewrite452(data4, surfs, drop=(5,)) --- */
    for (i = 0; i < n; i++) for (j = 0; j < 12; j++) {
        w4s_u32 x = w4s_le32(S4 + 192 * i + 0x30 + 4 * j);
        if (x == 0xffffffffu || (j == 3 && x == 0)) continue;
        if (x > dn) goto done;
        R[nr].off = x; R[nr].si = i; R[nr].j = j; ix[nr] = nr; nr++;
    }
    if (!w4s_sort(ix, nr, w4u_rcmp, R)) goto done;
    {
        w4s_u32 first = nr ? R[ix[0]].off : dn, k, prev_set = 0, prev = 0;
        if (first > cap) goto done;
        w4s_cpy(out, d4, first); len = first;
        for (k = 0; k < nr; k++) {
            W4uReg *r = &R[ix[k]]; w4s_u32 off = r->off, end = k + 1 < nr ? R[ix[k + 1]].off : dn;
            if (r->j == 3) {
                w4s_u32 pad = 0, q, z = 1;
                if (prev_set && off >= prev && off - prev < 16) pad = off - prev;
                else while (pad < 15 && off >= pad + 1 && d4[off - pad - 1] == 0) pad++;
                if (pad && len >= pad) { for (q = 0; q < pad; q++) if (out[len - pad + q]) z = 0; if (z) len -= pad; }
                while (len % 16) { if (len >= cap) goto done; out[len++] = 0; }
            }
            if (r->j == 5) continue;
            offs[12 * r->si + r->j] = len; prev_set = 0;
            if (r->j == 4) {
                w4s_u32 nm = w4s_le16(S4 + 192 * r->si + 6), m, tail = off + 20 * nm;
                if ((w4s_u64)off + 20ull * nm > dn || (w4s_u64)len + 32ull * nm > cap) goto done;
                for (m = 0; m < nm; m++) {
                    const w4s_u8 *s = d4 + off + 20 * m; w4s_u8 *o = out + len;
                    w4s_cpy(o, s, 16); w4s_cpy(o + 16, W4U_ML3, 12); w4s_w16(o + 28, w4s_le16(s + 16)); w4s_w16(o + 30, (w4s_u32)s[19] + 1); len += 32;
                }
                if (end > tail) { if (len + (end - tail) > cap) goto done; w4s_cpy(out + len, d4 + tail, end - tail); len += end - tail; }
                prev = tail; prev_set = 1;
            } else if (end > off) { if (len + (end - off) > cap) goto done; w4s_cpy(out + len, d4 + off, end - off); len += end - off; }
        }
        while (len % 16) { if (len >= cap) goto done; out[len++] = 0; }
    }
    for (i = 0; i < n; i++) for (j = 0; j < 12; j++) {
        w4s_u32 x = w4s_le32(S4 + 192 * i + 0x30 + 4 * j);
        if (x == 0xffffffffu || j == 5) offs[12 * i + j] = 0xffffffffu; else if (j == 3 && x == 0) offs[12 * i + j] = 0;
    }
    /* --- scale -1 surfaces: positions and meshlet boxes to the new scale (shared blocks once) --- */
    raw = (w4s_u8 *)w4s_zalloc(len); if (!raw) goto done; w4s_cpy(raw, out, len);
    for (i = 0; i < n; i++) {
        const w4s_u8 *a = S4 + 192 * i; double C[3], E, e1, e2; w4s_u32 nv = w4s_le16(a + 2), nm = w4s_le16(a + 6), o = offs[12 * i], q, t;
        if (!(w4u_f32(a + 0x2c) < 0) || o == 0xffffffffu) continue;
        C[0] = w4u_f32(a + 0x90); C[1] = w4u_f32(a + 0x94); C[2] = w4u_f32(a + 0x98);
        E = w4u_f32(a + 0x9c); e1 = w4u_f32(a + 0xa0); e2 = w4u_f32(a + 0xa4); if (e1 > E) E = e1; if (e2 > E) E = e2;   /* Python max: first of equals */
        for (t = 0; t < ns; t++) if (seenO[t] == o) break;
        if (t < ns && (w4s_u32)bk[9 * t] == nv && bk[9 * t + 1] == C[0] && bk[9 * t + 2] == C[1] && bk[9 * t + 3] == C[2] && bk[9 * t + 4] == E) sc[i] = bk[9 * t + 5];
        else {
            if (t < ns) {
                while (len % 16) { if (len >= cap) goto done; out[len++] = 0; }
                if ((w4s_u64)o + 8ull * nv > len || (w4s_u64)len + 8ull * nv > cap) goto done;
                w4s_cpy(out + len, raw + o, 8 * nv); offs[12 * i] = len; len += 8 * nv;
            }
            if ((w4s_u64)offs[12 * i] + 8ull * nv > len) goto done;
            sc[i] = w4u_requant(out + offs[12 * i], nv, C, E);
            if (t == ns) { seenO[ns++] = o; }
            bk[9 * t] = nv; bk[9 * t + 1] = C[0]; bk[9 * t + 2] = C[1]; bk[9 * t + 3] = C[2]; bk[9 * t + 4] = E; bk[9 * t + 5] = sc[i];
        }
        has[i] = 1; q = offs[12 * i + 4];
        if (q != 0xffffffffu) {
            w4s_u32 b2;
            for (b2 = 0; b2 < nb; b2++) if (seenB[b2] == q) break;
            if (b2 < nb) {
                double *x = bb + 6 * b2;   /* seenb[q] == (nm, cc, ee, scale) */
                if ((w4s_u32)x[0] == nm && x[1] == C[0] && x[2] == C[1] && x[3] == C[2] && x[4] == E && x[5] == sc[i]) continue;
                while (len % 16) { if (len >= cap) goto done; out[len++] = 0; }
                if ((w4s_u64)q + 32ull * nm > len || (w4s_u64)len + 32ull * nm > cap) goto done;
                w4s_cpy(out + len, raw + q, 32 * nm); offs[12 * i + 4] = len; len += 32 * nm;
            } else b2 = nb++;
            if ((w4s_u64)offs[12 * i + 4] + 32ull * nm > len) goto done;
            w4u_boxes(out + offs[12 * i + 4], nm, C, E, sc[i]);
            { double *x = bb + 6 * b2; x[0] = nm; x[1] = C[0]; x[2] = C[1]; x[3] = C[2]; x[4] = E; x[5] = sc[i]; }
            seenB[b2] = q;
        }
    }
    /* --- lens surfaces: a second UV set that does not span the glass becomes a copy of the first --- */
    for (i = 0; lens && i < n; i++) {
        w4s_u32 nv = w4s_le16(S4 + 192 * i + 2), u1 = offs[12 * i + 1], u7 = offs[12 * i + 7], k; double mn[2], mx[2], d0, d1; int nan = 0;
        if (!lens[i] || u1 == 0xffffffffu || u7 == 0xffffffffu || !nv) continue;
        if ((w4s_u64)u7 + 4ull * nv > len || (w4s_u64)u1 + 4ull * nv > len) goto done;
        for (k = 0; k < nv; k++) for (j = 0; j < 2; j++) {
            double v = w4u_h2d(w4s_le16(out + u7 + 4 * k + 2 * j));
            if (v != v) nan = 1;
            if (!k || v < mn[j]) mn[j] = v; if (!k || v > mx[j]) mx[j] = v;
        }
        if (nan) continue;
        /* numpy float16 subtract: the exact difference rounded to float32, then to half (npy_float_to_half) */
        d0 = w4u_d2h((double)(float)(mx[0] - mn[0])); d1 = w4u_d2h((double)(float)(mx[1] - mn[1]));
        if (d0 != d0 || d1 != d1) continue;
        if ((d0 < d1 ? d0 : d1) < 0.5) w4s_cpy(out + u7, out + u1, 4 * nv);
    }
    /* --- the records --- */
    for (i = 0; i < n; i++) {
        const w4s_u8 *a = S4 + 192 * i; w4s_u8 *b = recs + 192 * i; w4s_u32 f4 = w4s_le16(a), nl = w4s_le16(a + 0xa);
        w4s_set(b, 0, 192); w4s_cpy(b, a, 8); w4s_w16(b, (f4 & 0x17) | ((f4 & 0x40) ? 0x20 : 0)); w4s_cpy(b + 8, a + 6, 2);
        if (rlen && nl && rlen[i] != 0xffff && rlen[i] < nl) nl = rlen[i];
        w4s_w16(b + 0xc, nl);
        w4s_cpy(b + 0x14, a + 0x10, 4); w4s_cpy(b + 0x18, a + 0x14, 8); w4s_cpy(b + 0x28, a + 0x24, 4); w4s_cpy(b + 0x30, a + 0x2c, 4);
        if (has[i]) w4u_wf32(b + 0x30, sc[i]);
        for (j = 0; j < 12; j++) w4s_w32(b + 0x34 + 4 * j, offs[12 * i + j]);
        w4s_cpy(b + 0x78, a + 0x70, 8); w4s_cpy(b + 0x80, a + 0x78, 8); w4s_cpy(b + 0x88, a + 0x80, 0x28);
    }
    ret = (long)len;
done:
    w4s_free(R); w4s_free(ix); w4s_free(offs); w4s_free(sc); w4s_free(has); w4s_free(seenO); w4s_free(seenB); w4s_free(bk); w4s_free(bb); w4s_free(raw);
    return ret;
}

/* a varint / zigzag varint of the params at *q; 1 in *bad when they end */
static w4s_u64 w4u_v(const w4s_u8 *P, unsigned long pn, unsigned long *q, int *bad) { w4s_u64 v = 0; if (*bad || !w4s_vget(P, pn, q, &v)) { *bad = 1; return 0; } return v; }
static w4s_u64 w4u_z(const w4s_u8 *P, unsigned long pn, unsigned long *q, int *bad) { w4s_u64 v = w4u_v(P, pn, q, bad); return (v >> 1) ^ ((w4s_u64)0 - (v & 1)); }
/* plan step S: every xmodelsurfs as it stands in the finished zone (surfstep.asset): root, surface records, mesh descriptor, mesh,
 * rigid lists. Params: surfplan.py, 'W4SR' 2. */
static int w4s_surfs(const w4s_u8 *P, unsigned long pn, int ns, W4sIo *io, const char **err) {
    unsigned long q = 8; w4s_u32 nz, nc, ne, e, i; int ok = 0, bad = 0; w4s_u8 *S4 = 0, *d4 = 0, *out = 0, *recs = 0, *lens = 0, *fls = 0, *lists = 0; w4s_u16 *rl = 0;
    w4s_u32 *zs = 0, *cs = 0, *cn = 0; w4s_u64 *zb = 0, *cb = 0, *last = 0;
#define V_ w4u_v(P, pn, &q, &bad)
#define Z_ w4u_z(P, pn, &q, &bad)
    *err = "bad S params";
    if (pn < 8 || P[0] != 'W' || P[1] != '4' || P[2] != 'S' || P[3] != 'R' || w4s_le32(P + 4) != 2) return 0;
    nz = (w4s_u32)V_; if (bad || nz > pn) return 0;
    zs = (w4s_u32 *)w4s_zalloc(4ul * nz); zb = (w4s_u64 *)w4s_zalloc(8ul * nz); last = (w4s_u64 *)w4s_zalloc(8ul * nz); if (!zs || !zb || !last) { *err = "no memory"; goto done; }
    for (i = 0; i < nz; i++) { zs[i] = (w4s_u32)V_; zb[i] = V_; if (zs[i] >= (w4s_u32)ns) bad = 1; }
    nc = (w4s_u32)V_; if (bad || nc > pn) goto done;
    cs = (w4s_u32 *)w4s_zalloc(4ul * nc); cn = (w4s_u32 *)w4s_zalloc(4ul * nc); cb = (w4s_u64 *)w4s_zalloc(8ul * nc); if (!cs || !cn || !cb) { *err = "no memory"; goto done; }
    for (i = 0; i < nc; i++) { cs[i] = (w4s_u32)V_; cb[i] = V_; cn[i] = (w4s_u32)V_; if (cs[i] >= (w4s_u32)ns) bad = 1; }
    ne = (w4s_u32)V_;
    for (e = 0; e < ne; e++) {
        w4s_u32 z = (w4s_u32)V_, n, lod, pad, k, ms, mn, cap, nl, j; w4s_u64 root, so, p, x, mo; long ln; w4s_u8 r4[40], h[96], c[16]; unsigned long l = 0, lcap = 0;
        *err = "bad S params"; if (bad || z >= nz) goto done;
        root = last[z] + Z_; last[z] = root; so = root + 40 + Z_; n = (w4s_u32)V_; lod = (w4s_u32)V_; pad = (w4s_u32)V_; k = (w4s_u32)V_; p = so + 192ull * n;
        if (bad || !n || n > 4096) goto done;
        if (k) { if (k > nc) goto done; ms = cs[k - 1]; mo = cb[k - 1]; mn = cn[k - 1]; } else { ms = zs[z]; mo = zb[z] + p + Z_; mn = (w4s_u32)V_; }
        if (bad || mn > (1u << 30)) goto done;
        S4 = (w4s_u8 *)w4s_zalloc(192ul * n); d4 = (w4s_u8 *)W4S_ALLOC(mn + 1ul); recs = (w4s_u8 *)w4s_zalloc(192ul * n); rl = (w4s_u16 *)w4s_zalloc(2ul * n); lens = (w4s_u8 *)w4s_zalloc(n); fls = (w4s_u8 *)w4s_zalloc(n);
        if (!S4 || !d4 || !recs || !rl || !lens || !fls) { *err = "no memory"; goto done; }
        *err = "cannot read a source";
        if (!w4s_rd(io, (int)zs[z], r4, 40, zb[z] + root) || !w4s_rd(io, (int)zs[z], S4, 192ul * n, zb[z] + so) || !w4s_rd(io, (int)ms, d4, mn, mo)) goto done;
        for (i = 0; i < n; i++) lcap += 24ul * w4s_le16(S4 + 192ul * i + 0xa);
        *err = "bad S params"; lists = (w4s_u8 *)W4S_ALLOC(lcap + 1); if (!lists) { *err = "no memory"; goto done; }
        for (i = 0; i < n; i++) {      /* per surface: flags, entry count, the rigid lists */
            w4s_u32 fl = (w4s_u32)V_, m4 = w4s_le16(S4 + 192ul * i + 0xa); nl = fl & 8 ? (w4s_u32)V_ : m4;
            if (bad || fl > 31 || nl > m4) goto done;
            rl[i] = (w4s_u16)nl; lens[i] = fl & 1; fls[i] = (w4s_u8)fl;
            for (j = 2; j < 5; j += 2) if (fl & j) { x = p + Z_; p = x + 12ull * nl; if (bad || l + 12ul * nl > lcap || !w4s_rd(io, (int)zs[z], lists + l, 12ul * nl, zb[z] + x)) goto done; l += 12ul * nl; }
        }
        w4s_set(h, 0, 96); w4s_cpy(h, r4, 8); w4s_set(h + 8, 0xff, 8); h[8] = 0xfe;
        w4s_w32(h + 0x20, 192 * n + 1 + pad); w4s_w32(h + 0x24, 0x1f); w4s_cpy(h + 0x28, r4 + 0x18, 16); w4s_w32(h + 0x4c, lod);
        cap = w4s_surf_cap(S4, n, mn); out = (w4s_u8 *)w4s_zalloc(cap);
        ln = out ? w4s_surf(S4, n, d4, mn, lens, rl, out, cap, recs) : -1;
        for (i = 0; ln >= 0 && i < n; i++) {
            w4s_u8 *r = recs + 192ul * i;
            if (i) w4s_cpy(r + 0x68, h + 0x20, 8); else w4s_cpy(r + 0x68, h + 8, 8);
            if (fls[i] & 16) w4s_cpy(r + 0x20, S4 + 192ul * i + 0x1c, 8);      /* vertices with 5 .. 8 bone weights */
            if (fls[i] & 2) w4s_cpy(r + 0x70, h + 8, 8);
            if (fls[i] & 4) w4s_cpy(r + 0xb0, h + 8, 8);
        }
        if (ln < 0) { *err = out ? "mesh conversion failed" : "no memory"; goto done; }
        io->put(io->u, h, 80); io->put(io->u, recs, 192ul * n); w4s_cpy(c, h + 8, 8); w4s_w32(c + 8, (w4s_u32)ln); w4s_w32(c + 12, 2); io->put(io->u, c, 16);
        io->put(io->u, out, (unsigned long)ln); if (l) io->put(io->u, lists, l);
        w4s_free(S4); w4s_free(d4); w4s_free(out); w4s_free(recs); w4s_free(rl); w4s_free(lens); w4s_free(fls); w4s_free(lists); S4 = d4 = out = recs = lens = fls = lists = 0; rl = 0;
    }
    if (q != pn || bad) { *err = "bad S params"; goto done; }
    ok = 1; *err = 0;
#undef V_
#undef Z_
done:
    w4s_free(S4); w4s_free(d4); w4s_free(out); w4s_free(recs); w4s_free(rl); w4s_free(lens); w4s_free(fls); w4s_free(lists); w4s_free(zs); w4s_free(zb); w4s_free(last); w4s_free(cs); w4s_free(cn); w4s_free(cb);
    return ok;
}

/* ---- a BO6 sound entry (sndasset, 88 bytes) from Activision's 4.5.2 one (64 bytes), as tools/weapons452/sndstep.py asset(); used by
 * the sound step (w452snd.h) */
static void w4s_snd1(const w4s_u8 *x, w4s_u8 *o) {
    int s = x[0x3c] & 0x10, nst = !s && (x[0x3c] & 0x18) == 8, i; w4s_u32 p; double e2 = x[0x36], e3 = x[0x37], e4 = x[0x38], e5 = x[0x39], L[4];
    w4s_set(o, 0, 88); w4s_cpy(o, x, 8);
    if (s || nst) { w4s_cpy(o + 0x18, x + 8, 8); w4s_w32(o + 0x20, w4s_le32(x + 0x20) + w4s_le32(x + 0x24)); }
    if (s) w4s_cpy(o + 0x30, x + 0x18, 4);
    if (!(s || nst)) w4s_cpy(o + 0x10, x + 0x10, 8);
    w4s_cpy(o + 0x38, x + 0x20, 12); w4s_w32(o + 0x44, 48000); p = w4s_le16(x + 0x32); w4s_w16(o + 0x48, p); w4s_w16(o + 0x4a, p);
    o[0x4c] = (w4s_u8)((x[0x3c] & 1) | (s ? 8 : nst ? 4 : 0)); o[0x4d] = 0x10; o[0x4e] = x[0x3e]; o[0x4f] = x[0x3a];
    L[0] = .45 * e2 - 9; L[1] = .14 * e2 + .2 * e3 + 23; L[2] = .07 * e2 + .15 * e3 + .07 * e4 + 30; L[3] = .46 * e5 - 4;   /* loudness 0..100 */
    for (i = 0; i < 4; i++) { int v = (int)(L[i] + .5); o[0x50 + i] = (w4s_u8)(v < 0 ? 0 : v > 100 ? 100 : v); }
    if (s) { o[0x28] = 0xfe; for (i = 0x29; i < 0x30; i++) o[i] = 0xff; }
}
#endif
