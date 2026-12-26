/* w452mark.h - the marker / time step of the BO6 gun recipe (Claude, 2026-12-24): w452_times.txt, w452_sounds.bin and the marker block of
 * w452_anims.bin, every time taken on the device from Activision's 4.5.2 animpkg tables and clip markers (and 3.10's own markers), byte for
 * byte as tools/weapons452/markplan.py (params and their format there; proof: w452model_test.sh). Include after w452steps.h and w452model.h.
 *   int w4s_marks(P, pn, ns, io, &err)   same rules as the other w4s_ steps: 1 = done, no libc, no mutable globals. */
#ifndef W452MARK_H
#define W452MARK_H
typedef struct { W4sIo *io; w4s_u32 nz, nc, nn; w4s_u32 *zs, *cs; w4s_u64 *zb, *cb; const w4s_u8 *hash; unsigned long *nm; w4s_u32 cur, nk; w4s_u8 *mk; } W4k;
static float w4k_f(const w4s_u8 *p) { union { w4s_u32 u; float f; } x; x.u = w4s_le32(p); return x.f; }
static int w4k_rnd(double x) { int n = (int)x; double d = x - n; return n + (d > .5 || (d == .5 && (n & 1)) ? 1 : 0); }      /* nearest, ties to even; x >= 0 */
static int w4k_val(double t) { int v = t >= 1 ? 9990 : w4k_rnd(t * 10000); return v < 9990 ? v : 9990; }
static double w4k_r4(double t) { return w4k_rnd(t * 1e4) / 1e4; }
static void w4k_str(W4sBuf *o, W4mRd *r) { w4s_u32 n = w4m_n(r, 1 << 16); if (r->bad || r->q + n > r->pn) { r->bad = 1; return; } w4s_put(o, r->P + r->q, n); r->q += n; }
static void w4k_ch(W4sBuf *o, char c) { w4s_put(o, &c, 1); }
static void w4k_num(W4sBuf *o, w4s_u32 v) { char b[12]; int i = 12; do { b[--i] = (char)('0' + v % 10); v /= 10; } while (v); w4s_put(o, b + i, (unsigned long)(12 - i)); }
static void w4k_u32(W4sBuf *o, w4s_u32 v) { w4s_u8 b[4]; w4s_w32(b, v); w4s_put(o, b, 4); }
/* the marker records of clip c (16 bytes each) into m->mk */
static int w4k_clip(W4k *m, w4s_u32 c) {
    w4s_u8 h[28]; w4s_u32 p, n;
    if (c >= m->nc) return 0;
    if (m->cur == c + 1) return 1;
    m->cur = 0; w4s_free(m->mk); m->mk = 0; if (!w4s_rd(m->io, (int)m->cs[c], h, 28, m->cb[c] + 64)) return 0;
    p = w4s_le32(h); n = w4s_le32(h + 24); n = n == 0xffffffffu ? 0 : n & 0xffff;
    m->mk = (w4s_u8 *)W4S_ALLOC(16ul * n + 1); if (!m->mk || !w4s_rd(m->io, (int)m->cs[c], m->mk, 16ul * n, m->cb[c] + p)) return 0;
    m->nk = n; m->cur = c + 1; return 1;
}
/* "W4S1" / "W4N2" clips: hash, count, count x {number, the time of a marker} */
static int w4k_clips(W4k *m, W4mRd *r, W4sBuf *o, w4s_u32 n) {
    while (n--) {
        w4s_u32 c = w4m_n(r, 1 << 24), k = w4m_n(r, 1 << 20), x, j; if (r->bad || !w4k_clip(m, c)) return 0;
        w4s_put(o, m->hash + 8ul * c, 8); w4k_u32(o, k);
        while (k--) { x = (w4s_u32)w4m_v(r); j = w4m_n(r, 1 << 16); if (r->bad || j >= m->nk) return 0; w4k_u32(o, x); w4s_put(o, m->mk + 16ul * j + 4, 4); }
        if (o->n > 1 << 20) { if (o->bad) return 0; m->io->put(m->io->u, o->b, o->n); o->n = 0; }
    }
    return !o->bad;
}
static int w4k_name(W4k *m, const W4mRd *r, W4sBuf *o, w4s_u32 i) { W4mRd e; if (i >= m->nn) return 0; w4m_at(&e, r, m->nm[i]); w4k_str(o, &e); return !e.bad; }
/* one 3.10 clip's sounds */
static int w4k_pair(W4k *m, W4mRd *r, W4sBuf *o, w4s_u64 *last) {
    w4s_u32 a = w4m_n(r, 1 << 24), b = w4m_n(r, 1 << 24), n3 = w4m_n(r, 1 << 16), c = w4m_n(r, 1 << 24), k = w4m_n(r, 1 << 17), i, j, q, z, nk = 0; w4s_u8 *d = 0; double *K = 0; int ok = 0;
    if (r->bad || !w4k_clip(m, c)) return 0;
    w4k_ch(o, '@'); if (!w4k_name(m, r, o, a)) return 0;
    w4k_ch(o, ' '); if (!w4k_name(m, r, o, b)) return 0;
    w4k_ch(o, ' '); w4k_num(o, n3); w4k_ch(o, ' ');
    if (k & 1) {
        z = w4m_n(r, 1 << 20); *last += w4m_z(r); nk = w4m_n(r, 1 << 16); if (r->bad || z >= m->nz) return 0;
        d = (w4s_u8 *)W4S_ALLOC(32ul * n3 + 1); K = (double *)W4S_ALLOC(sizeof(double) * 2 * (nk + 2ul)); if (!d || !K || !w4s_rd(m->io, (int)m->zs[z], d, 32ul * n3, m->zb[z] + *last)) goto done;
        K[0] = 0; K[1] = 0; K[2 * nk + 2] = 1; K[2 * nk + 3] = 1;
        for (q = 1; q <= nk; q++) {
            double y; i = w4m_n(r, 1 << 16); j = w4m_n(r, 1 << 16); if (r->bad || i >= n3 || j >= m->nk) goto done;
            y = w4k_f(m->mk + 16ul * j + 4); K[2 * q] = w4k_r4(w4k_f(d + 32ul * i + 4)); K[2 * q + 1] = y < .99 ? y : .99;
        }
    }
    for (q = 0; q < k >> 1; q++) {
        double t; i = w4m_n(r, 1 << 16); if (r->bad) goto done;
        if (k & 1) {
            if (i >= n3) goto done;
            t = w4k_r4(w4k_f(d + 32ul * i + 4));
            if (t >= 1) t = 1;
            else { for (j = nk + 1; j && !(K[2 * j] <= t); j--) ; if (j > nk) goto done;
                if (t != K[2 * j]) { double s = (K[2 * j + 3] - K[2 * j + 1]) / (K[2 * j + 2] - K[2 * j]); s = s * (t - K[2 * j]); t = s + K[2 * j + 1]; } else t = K[2 * j + 1]; }
        } else { j = w4m_n(r, 1 << 16); if (r->bad || j >= m->nk) goto done; t = w4k_f(m->mk + 16ul * j + 4); }
        if (!(t >= 0)) goto done;      /* a marker at the very end has the largest float */
        if (q) w4k_ch(o, ' ');
        w4k_num(o, i); w4k_ch(o, '='); w4k_num(o, (w4s_u32)w4k_val(t));
    }
    w4k_ch(o, '\n'); ok = 1;
done:
    w4s_free(d); w4s_free(K); return ok;
}
static int w4s_marks(const w4s_u8 *P, unsigned long pn, int ns, W4sIo *io, const char **err) {
    W4k m; W4mRd r; W4sBuf o; w4s_u32 i, n, k, nm, s3, s4; w4s_u32 *M = 0; w4s_u64 last; int ok = 0;
    w4s_set(&m, 0, sizeof m); w4s_set(&o, 0, sizeof o); m.io = io; r.P = P; r.pn = pn; r.q = 8; r.bad = 0; *err = "bad marker params";
    if (pn < 8 || P[0] != 'W' || P[1] != '4' || P[2] != 'Q' || P[3] != 'R' || w4s_le32(P + 4) != 1) return 0;
    m.nz = w4m_n(&r, 1 << 20); m.zs = (w4s_u32 *)w4s_zalloc(4ul * m.nz); m.zb = (w4s_u64 *)w4s_zalloc(8ul * m.nz); if (!m.zs || !m.zb) goto mem;
    for (i = 0; i < m.nz; i++) { m.zs[i] = w4m_n(&r, (w4s_u32)ns - 1); m.zb[i] = w4m_v(&r); }
    m.nc = w4m_n(&r, 1 << 20); m.cs = (w4s_u32 *)w4s_zalloc(4ul * m.nc); m.cb = (w4s_u64 *)w4s_zalloc(8ul * m.nc); if (!m.cs || !m.cb) goto mem;
    for (i = 0; i < m.nc; i++) { m.cs[i] = w4m_n(&r, (w4s_u32)ns - 1); m.cb[i] = w4m_v(&r); }
    if (r.bad || r.q + 8ul * m.nc > pn) goto done;
    m.hash = P + r.q; r.q += 8ul * m.nc; w4k_str(&o, &r);
    nm = w4m_n(&r, 431); if (r.bad) goto done;
    M = (w4s_u32 *)w4s_zalloc(8ul * nm); if (!M) goto mem;
    for (i = 0, s3 = s4 = 0; i < nm; i++) { s3 += w4m_n(&r, 431); s4 += (w4s_u32)w4m_z(&r); if (r.bad || s4 > 430) goto done; M[2 * i] = s3; M[2 * i + 1] = s4; }
    n = w4m_n(&r, 1 << 20); last = 0;
    while (n--) {
        w4s_u8 t[862]; w4s_u32 z; int first = 1;
        w4k_str(&o, &r); w4k_ch(&o, ' '); w4k_num(&o, w4m_n(&r, 9)); w4k_ch(&o, ' '); z = w4m_n(&r, 1 << 20); last += w4m_z(&r);
        if (r.bad || z >= m.nz || r.q + (nm + 7) / 8 > pn) goto done;
        if (!w4s_rd(io, (int)m.zs[z], t, 862, m.zb[z] + last)) { *err = "cannot read a source"; goto done; }
        for (i = 0; i < nm; i++) if (P[r.q + (i >> 3)] >> (i & 7) & 1) { if (!first) w4k_ch(&o, ' '); first = 0; w4k_num(&o, M[2 * i]); w4k_ch(&o, '='); w4k_num(&o, w4s_le16(t + 2 * M[2 * i + 1])); }
        w4k_ch(&o, '\n'); r.q += (nm + 7) / 8;
    }
    m.nn = w4m_n(&r, 1 << 20); m.nm = (unsigned long *)w4s_zalloc(sizeof(unsigned long) * (m.nn + 1ul)); if (!m.nm) goto mem;
    for (i = 0; i < m.nn; i++) { m.nm[i] = r.q; k = w4m_n(&r, 1 << 16); r.q += k; if (r.bad || r.q > pn) goto done; }
    n = w4m_n(&r, 1 << 20); last = 0; *err = "a time could not be made";
    while (n--) if (!w4k_pair(&m, &r, &o, &last)) goto done;
    if (r.q >= pn) goto done;
    if (P[r.q++]) { w4s_put(&o, "W4S1", 4); w4k_u32(&o, (w4s_u32)w4m_v(&r)); w4k_u32(&o, (w4s_u32)w4m_v(&r)); n = w4m_n(&r, 1 << 20); w4k_u32(&o, n); if (r.bad || !w4k_clips(&m, &r, &o, n)) goto done; }
    if (r.q >= pn) goto done;
    if (P[r.q++]) {
        w4s_u8 z6[6]; w4s_set(z6, 0, 6); n = w4m_n(&r, 1 << 20); if (r.bad || r.q + 10ul * n > pn) goto done;
        w4s_put(&o, "W4N2", 4); w4k_u32(&o, n); while (n--) { w4s_put(&o, P + r.q, 10); w4s_put(&o, z6, 6); r.q += 10; }
        n = w4m_n(&r, 1 << 20); w4k_u32(&o, n); if (r.bad || !w4k_clips(&m, &r, &o, n)) goto done;
    }
    if (r.q != pn) { *err = "bad marker params"; goto done; }
    if (o.bad) goto mem;
    io->put(io->u, o.b, o.n); ok = 1; *err = 0; goto done;
mem:
    *err = "no memory";
done:
    w4s_free(m.zs); w4s_free(m.zb); w4s_free(m.cs); w4s_free(m.cb); w4s_free(m.nm); w4s_free(m.mk); w4s_free(M); w4s_free(o.b);
    return ok;
}
#endif
