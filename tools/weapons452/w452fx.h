/* w452fx.h - the effects step of the BO6 gun recipe (Claude, 2026-12-24): effects, effect packages, tracers and lasers made on the device
 * from Activision's 4.5.2 zones by our conversion rules, byte for byte as tools/weapons452/fxplan.py (params and their format there;
 * proof: w452model_test.sh). Include after w452steps.h and w452model.h (their helpers).
 *   int w4s_fx(P, pn, ns, io, &err)   same rules as the other w4s_ steps: 1 = done, no libc, no mutable globals. */
#ifndef W452FX_H
#define W452FX_H
typedef struct { unsigned long at; w4s_u32 n, max; } W4fRule;      /* place of its words in the params, words, input bytes it reads */
typedef struct { W4sIo *io; w4s_u32 nz, nr, np, ns; w4s_u32 *zs; w4s_u64 *zb; W4fRule *r; const w4s_u8 *pairs; unsigned long *ps; w4s_u8 *in, *out; w4s_u32 cap; } W4f;
/* one word's rule: x = 0 (only step over it) or the input block of n bytes; *mx = the input bytes it needs */
static w4s_u32 w4f_word(W4mRd *r, const w4s_u8 *x, w4s_u32 n, w4s_u32 *mx) {
    w4s_u32 k, i, c, v = 0, w = 0; const w4s_u8 *p;
    if (r->bad || r->q >= r->pn) { r->bad = 1; return 0; }
    k = r->P[r->q++];
    if (k == 0) { if (r->q + 4 > r->pn) { r->bad = 1; return 0; } v = w4s_le32(r->P + r->q); r->q += 4; return v; }
    if (k == 1 || k == 2) {
        i = 4 * w4m_n(r, 1 << 16); if (mx && i + 4 > *mx) *mx = i + 4;
        v = w = x && i + 4 <= n ? w4s_le32(x + i) : 0; if (k == 1) return v;
        c = w4m_n(r, 1 << 16); if (r->bad || r->q + 8ul * c > r->pn) { r->bad = 1; return 0; }
        p = r->P + r->q; r->q += 8ul * c;
        for (i = 0; x && i < c; i++) if (w4s_le32(p + 8 * i) == w) return w4s_le32(p + 8 * i + 4);
        return v;
    }
    if (k != 3) { r->bad = 1; return 0; }
    c = w4m_n(r, 32);
    while (c--) {
        w4s_u32 q, s, t; if (r->bad || r->q >= r->pn) { r->bad = 1; return 0; }
        q = r->P[r->q++]; s = w4m_n(r, 1 << 16); if (r->bad || r->q >= r->pn) { r->bad = 1; return 0; }
        t = r->P[r->q++]; if (q > 31 || t > 31) { r->bad = 1; return 0; }
        if (!s) v |= 1u << q;
        else { s = 4 * (s - 1); if (mx && s + 4 > *mx) *mx = s + 4; if (x && s + 4 <= n) v |= ((w4s_le32(x + s) >> t) & 1) << q; }
    }
    return v;
}
static int w4f_room(W4f *m, w4s_u32 n) {
    w4s_u32 c = m->cap ? m->cap : 4096; if (n <= m->cap) return 1;
    if (n > (1u << 28)) return 0;
    while (c < n) c *= 2;
    w4s_free(m->in); w4s_free(m->out); m->in = m->out = 0; m->cap = 0; m->in = (w4s_u8 *)W4S_ALLOC(c); m->out = (w4s_u8 *)W4S_ALLOC(c); if (!m->in || !m->out) return 0;
    m->cap = c; return 1;
}
/* patch set k on the n bytes of m->out */
static int w4f_patch(W4f *m, const W4mRd *r0, w4s_u32 k, w4s_u32 n) {
    W4mRd r; w4s_u32 c; w4s_u64 q = 0;
    if (!k) return 1;
    if (k > m->ns) return 0;
    w4m_at(&r, r0, m->ps[k - 1]); c = w4m_n(&r, 1 << 20);
    while (c--) {
        w4s_u32 t, l; q += w4m_v(&r); if (r.bad || r.q >= r.pn) return 0;
        t = r.P[r.q++]; l = t < 2 ? 8 : t - 1; if (q > n || l > n - q) return 0;
        if (t < 2) { w4s_set(m->out + q, t ? 0xff : 0, 8); if (t) m->out[q] = 0xfe; }
        else { if (r.q + l > r.pn) return 0; w4s_cpy(m->out + q, r.P + r.q, l); r.q += l; }
        q += l;
    }
    return 1;
}
static int w4f_rd(W4f *m, w4s_u32 z, w4s_u64 off, void *b, w4s_u32 n) { return w4s_rd(m->io, (int)m->zs[z], b, n, m->zb[z] + off); }
static int w4f_asset(W4f *m, W4mRd *r) {
    w4s_u32 z = w4m_n(r, 1 << 20), c = w4m_n(r, 1 << 24), i, j; w4s_u64 last = 0, h = 0, p; int first = 1;
    if (r->bad || z >= m->nz) return 0;
    while (c--) {
        w4s_u32 x = w4m_n(r, 1 << 28), k = x & 7, n = 0, a; W4mRd e;
        if (r->bad) return 0;
        if (k == 0 || k == 5 || k == 6) {
            w4s_u32 l; a = w4m_n(r, 1 << 28); l = 224;
            if (k == 0) { int sh = a & 1; a >>= 1; if (a >= m->nr) return 0; l = sh ? w4m_n(r, 1 << 24) : m->r[a].max; }
            if (r->bad || a >= m->nr || !w4f_room(m, l > 4 * m->r[a].n ? l : 4 * m->r[a].n)) return 0;
            p = last + w4m_z(r); if (r->bad) return 0;
            if (k == 0) { last = p + l; if (l > m->r[a].max) l = m->r[a].max; if (!w4f_rd(m, z, p, m->in, l)) return 0; }
            else {
                if (!w4f_rd(m, z, p, m->in, 112)) return 0;
                last = p + 112; w4s_set(m->in + 112, 0, 112);
                if (k == 5) { p = last + w4m_z(r); last = p + 112; if (r->bad || !w4f_rd(m, z, p, m->in + 112, 112)) return 0; }
            }
            n = 4 * m->r[a].n; w4m_at(&e, r, m->r[a].at); for (i = 0; i < n; i += 4) w4s_w32(m->out + i, w4f_word(&e, m->in, l, 0));
            if (e.bad) return 0;
        } else if (k == 1) { n = w4m_n(r, 1 << 28); p = last + w4m_z(r); last = p + n; if (r->bad || !w4f_room(m, n) || !w4f_rd(m, z, p, m->out, n)) return 0; }
        else if (k == 2) {
            n = w4m_n(r, 1 << 20); a = w4m_n(r, 1 << 24); p = last + w4m_z(r); last = p + 8; if (r->bad || n < 8 || a > m->np || !w4f_room(m, n)) return 0;
            w4s_set(m->out, 0, n); if (a) w4s_cpy(m->out, m->pairs + 8ul * (a - 1), 8); else if (!w4f_rd(m, z, p, m->out, 8)) return 0;
            m->out[7] |= 0x80;
        } else if (k == 3) {      /* "wzm_bo6/<hash>" */
            static const w4s_u8 N[8] = { 'w', 'z', 'm', '_', 'b', 'o', '6', '/' };
            n = 25; if (!w4f_room(m, n)) return 0;
            w4s_cpy(m->out, N, 8); for (i = 0; i < 16; i++) { j = (w4s_u32)(h >> (60 - 4 * i)) & 15; m->out[8 + i] = (w4s_u8)(j < 10 ? '0' + j : 'a' + j - 10); } m->out[24] = 0;
        } else if (k == 4) { n = w4m_n(r, 1 << 24); if (r->bad || !w4f_room(m, n)) return 0; w4s_set(m->out, 0, n); }
        else return 0;
        if (!w4f_patch(m, r, x >> 3, n)) return 0;
        if (first) { if (n < 8) return 0; h = w4s_le64(m->out) & 0x7fffffffffffffffull; first = 0; }
        m->io->put(m->io->u, m->out, n);
    }
    return !r->bad;
}
static int w4s_fx(const w4s_u8 *P, unsigned long pn, int ns, W4sIo *io, const char **err) {
    W4f m; W4mRd r; w4s_u32 i, n, j, k; int ok = 0;
    w4s_set(&m, 0, sizeof m); m.io = io; r.P = P; r.pn = pn; r.q = 8; r.bad = 0; *err = "bad effect params";
    if (pn < 8 || P[0] != 'W' || P[1] != '4' || P[2] != 'F' || P[3] != 'R' || w4s_le32(P + 4) != 1) return 0;
    m.nz = w4m_n(&r, 1 << 20); m.zs = (w4s_u32 *)w4s_zalloc(4ul * m.nz); m.zb = (w4s_u64 *)w4s_zalloc(8ul * m.nz); if (!m.zs || !m.zb) { *err = "no memory"; goto done; }
    for (i = 0; i < m.nz; i++) { m.zs[i] = w4m_n(&r, (w4s_u32)ns - 1); m.zb[i] = w4m_v(&r); }
    m.nr = w4m_n(&r, 1 << 16); m.r = (W4fRule *)w4s_zalloc(sizeof(W4fRule) * (m.nr + 1ul)); if (!m.r) { *err = "no memory"; goto done; }
    for (i = 0; i < m.nr && !r.bad; i++) { n = w4m_n(&r, 1 << 16); m.r[i].n = n; m.r[i].at = r.q; k = 0; while (n-- && !r.bad) w4f_word(&r, 0, 0, &k); m.r[i].max = k; }
    m.np = w4m_n(&r, 1 << 24); if (r.bad || r.q + 8ul * m.np > pn) goto done;
    m.pairs = P + r.q; r.q += 8ul * m.np;
    m.ns = w4m_n(&r, 1 << 24); if (r.bad || m.ns > pn) goto done;
    m.ps = (unsigned long *)w4s_zalloc(sizeof(unsigned long) * (m.ns + 1ul)); if (!m.ps) { *err = "no memory"; goto done; }
    for (i = 0; i < m.ns && !r.bad; i++) { m.ps[i] = r.q; n = w4m_n(&r, 1 << 20); while (n-- && !r.bad) { w4m_v(&r); if (r.q >= pn) { r.bad = 1; break; } j = P[r.q++]; if (j > 1) r.q += j - 1; if (r.q > pn) r.bad = 1; } }
    n = w4m_n(&r, 1 << 24); if (r.bad) goto done;
    *err = "an effect could not be made";
    for (i = 0; i < n; i++) if (!w4f_asset(&m, &r)) goto done;
    *err = "bad effect params"; if (r.q != pn) goto done;
    ok = 1; *err = 0;
done:
    w4s_free(m.zs); w4s_free(m.zb); w4s_free(m.r); w4s_free(m.ps); w4s_free(m.in); w4s_free(m.out);
    return ok;
}
#endif
