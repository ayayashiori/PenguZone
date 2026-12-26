/* w452model.h - the model / material step of the BO6 gun recipe (Claude, 2026-12-24): the guns' xmodel and material records
 * made on the device from Activision's 4.5.2 zones and 3.10's own materials, byte for byte as tools/weapons452/modelstep.py
 * (proof: w452model_test.sh; params: modelplan.py, whose header has their format). Include after w452steps.h (it uses its helpers).
 *   int w4s_models(P, pn, ns, io, &err)   sources as the params name them; same rules as the w4s_ steps: 1 = done, no libc,
 * no mutable globals, no floats. The output = every asset once, one after the other. */
#ifndef W452MODEL_H
#define W452MODEL_H
typedef struct { const w4s_u8 *P; unsigned long pn, q; int bad; } W4mRd;
/* a second reader at q (field by field: no struct copy, the phone's compiler would call memmove for it) */
static void w4m_at(W4mRd *e, const W4mRd *r, unsigned long q) { e->P = r->P; e->pn = r->pn; e->q = q; e->bad = 0; }
static w4s_u64 w4m_v(W4mRd *r) { w4s_u64 v = 0; if (r->bad || !w4s_vget(r->P, r->pn, &r->q, &v)) { r->bad = 1; return 0; } return v; }
static w4s_u32 w4m_n(W4mRd *r, w4s_u32 max) { w4s_u64 v = w4m_v(r); if (v > max) { r->bad = 1; return 0; } return (w4s_u32)v; }
static w4s_u64 w4m_z(W4mRd *r) { w4s_u64 v = w4m_v(r); return (v >> 1) ^ ((w4s_u64)0 - (v & 1)); }      /* added modulo 2^64 */
typedef struct { w4s_u8 root[88]; w4s_u64 tech; w4s_u32 np; unsigned long oP, oT, nT, oA, nA, oC, nC; } W4mTpl;      /* o..: in the template buffer */
typedef struct { W4sIo *io; int ns; w4s_u32 nz, nb, nt, ne; w4s_u32 *zs; w4s_u64 *zb, *last; const w4s_u8 *bones; W4mTpl *t; W4sBuf tb; unsigned long *ed; W4sBuf o, a; } W4m;
/* n bytes of zone z at off, appended to b; their place in b, or -1 */
static long w4m_get(W4m *m, W4sBuf *b, w4s_u32 z, w4s_u64 off, w4s_u32 n) {
    unsigned long at = b->n; w4s_u8 x[256]; w4s_u32 k;
    if (z >= m->nz) return -1;
    while (n) { k = n < sizeof x ? n : (w4s_u32)sizeof x; if (!w4s_rd(m->io, (int)m->zs[z], x, k, m->zb[z] + off)) return -1; w4s_put(b, x, k); off += k; n -= k; }
    return b->bad ? -1 : (long)at;
}
static int w4m_u64(W4m *m, w4s_u32 z, w4s_u64 off, w4s_u64 *v) { w4s_u8 x[8]; if (z >= m->nz || !w4s_rd(m->io, (int)m->zs[z], x, 8, m->zb[z] + off)) return 0; *v = w4s_le64(x); return 1; }
static void w4m_neg2(w4s_u8 *p) { p[0] = 0xfe; w4s_set(p + 1, 0xff, 7); }
static void w4m_fill(W4sBuf *o, int neg2) { w4s_u8 x[8]; w4s_set(x, 0, 8); if (neg2) w4m_neg2(x); w4s_put(o, x, 8); }
/* a reference to another asset: its hash with the top bit set, then zeros */
static void w4m_ref(W4sBuf *o, w4s_u64 h, w4s_u32 size) { w4s_u8 x[96]; w4s_set(x, 0, sizeof x); w4s_w64(x, h | (w4s_u64)1 << 63); w4s_put(o, x, size); }
static w4s_u32 w4m_bone(W4m *m, w4s_u64 h) {
    w4s_u64 k = h & ~((w4s_u64)1 << 63); long lo = 0, hi = (long)m->nb - 1; w4s_u32 w;
    while (lo <= hi) { long c = (lo + hi) / 2; w4s_u64 v = w4s_le64(m->bones + 12 * c); if (v == k) return w4s_le32(m->bones + 12 * c + 8); if (v < k) lo = c + 1; else hi = c - 1; }
    w = (w4s_u32)(h ^ (h >> 32)); return w ? w : 1;
}
/* a material: the 3.10 template with the 4.5.2 hash, its pictures and our slot edits (modelstep.material) */
static int w4m_mat(W4m *m, W4mRd *r) {
    static const w4s_u8 PF[5] = { 0x28, 0x30, 0x38, 0x40, 0x48 };
    w4s_u32 ti = w4m_n(r, 1 << 24), ei = w4m_n(r, 1 << 24), z = w4m_n(r, 1 << 24), np4, i, n, np, nT, l = 0, inl, nr; w4s_u64 root, pl, h, cp = 0; W4mRd e, c; W4mTpl *t; w4s_u8 *b, x[8]; long at, pa; W4sBuf *o = &m->o;
    if (r->bad || ti >= m->nt || ei >= m->ne || z >= m->nz) return 0;
    root = m->last[z] + w4m_z(r); m->last[z] = root; pl = root + w4m_z(r); np4 = w4m_n(r, 4096);
    if (r->bad || !w4m_u64(m, z, root, &h)) return 0;
    if ((at = w4m_get(m, &m->a, z, pl, 8 * np4)) < 0) return 0;
    t = m->t + ti; np = t->np; nT = (w4s_u32)t->nT;
    /* the pictures' hashes (work buffer, room for the added ones), then the slot table */
    pa = (long)m->a.n; w4s_put(&m->a, m->tb.b + t->oP, 8ul * np);
    w4m_at(&e, r, m->ed[ei]); inl = w4m_n(&e, 1);
    w4m_at(&c, &e, e.q); for (i = 0; i < 2; i++) for (n = 2 * w4m_n(&c, 256); n; n--) w4m_v(&c);      /* c: the runs of constants */
    nr = w4m_n(&c, 4096); if (nr) cp = pl + 8ull * np4 + w4m_z(r);
    if (c.bad || r->bad) return 0;
    n = w4m_n(&e, 256);
    for (i = 0; i < n; i++) {
        w4s_u32 p = w4m_n(&e, 255), j = w4m_n(&e, 4096);
        if (e.bad || p > np || j >= np4) return 0;
        w4s_cpy(x, m->a.b + at + 8ul * j, 8);
        if (p == np) { w4s_put(&m->a, x, 8); if (m->a.bad) return 0; np++; } else w4s_cpy(m->a.b + pa + 8ul * p, x, 8);
    }
    w4s_put(o, t->root, 88); if (o->bad) return 0;
    b = o->b; w4s_w64(b, (h & ~((w4s_u64)1 << 63)) | (w4s_le64(b) & (w4s_u64)1 << 63)); if (np) b[0x1b] = (w4s_u8)np;
    for (i = 0; i < 5; i++) { w4s_u64 v = w4s_le64(b + PF[i]); if (v && (inl || v != ~(w4s_u64)0)) w4m_neg2(b + PF[i]); }
    if (w4s_le64(t->root + 0x28)) w4m_ref(o, t->tech, 48);
    if (w4s_le64(t->root + 0x30)) {
        unsigned long q = o->n; w4s_put(o, m->tb.b + t->oT, nT); n = w4m_n(&e, 256); if (o->bad) return 0;
        for (i = 0; i < n; i++) { l += w4m_n(&e, 255); if (2 * l + 1 >= nT) return 0; o->b[q + 2 * l + 1] = (w4s_u8)w4m_n(&e, 255); }
        if (e.bad) return 0;
    }
    if (w4s_le64(t->root + 0x38)) {
        for (i = 0; i < np; i++) w4m_fill(o, 1);
        for (i = 0; i < np; i++) w4m_ref(o, w4s_le64(m->a.b + pa + 8ul * i), 64);
    }
    if (w4s_le64(t->root + 0x40)) w4s_put(o, m->tb.b + t->oA, t->nA);
    if (w4s_le64(t->root + 0x48)) {      /* the constants, some runs from the 4.5.2 material's own */
        unsigned long q = o->n, k = 0; w4s_put(o, m->tb.b + t->oC, t->nC); if (o->bad) return 0;
        for (i = 0; i < nr; i++) {
            w4s_u32 a = w4m_n(&c, 1 << 20), ln = w4m_n(&c, 1 << 20); k += a;
            if (c.bad || k + ln > t->nC || !w4s_rd(m->io, (int)m->zs[z], o->b + q + k, ln, m->zb[z] + cp + k)) return 0;
            k += ln;
        }
    }
    return !o->bad;
}
/* a model (modelstep.model): fields in the order their bytes stand behind the root; c copy, n / b names, m materials, l levels */
static int w4m_mdl(W4m *m, W4mRd *r) {
    static const w4s_u16 FO[16] = { 8, 0x30, 0x38, 0x40, 0x48, 0x88, 0xb0, 0xb8, 0xc0, 0xc8, 0xd0, 0xd8, 0xe8, 0xf0, 0x100, 0x108 };
    static const char FK[17] = "ccccncbcccccmlcc";
    w4s_u32 z = w4m_n(r, 1 << 24), fl = w4m_n(r, 7), mask, f, i, n, ng = 0, nom = 0; w4s_u64 root, p, x; w4s_u8 a[208], s[8], *b; unsigned long gq = 0; W4sBuf *o = &m->o; long at;
    if (r->bad || z >= m->nz) return 0;
    root = m->last[z] + w4m_z(r); m->last[z] = root; p = root + 208;
    if (r->bad || !w4s_rd(m->io, (int)m->zs[z], a, 208, m->zb[z] + root)) return 0;
    for (i = 0; i < 45; i++) w4m_fill(o, 0);
    if (o->bad) return 0;
    b = o->b; w4s_cpy(b, a, 8); w4s_cpy(b + 0x10, a + 0x10, 8); b[0x19] = a[0x18]; b[0x1b] = b[0x20] = b[0x21] = a[0x19];
    w4s_cpy(b + 0x24, a + 0x1c, 8); b[0x2b] = 0x2c; b[0x2c] = 1; w4s_cpy(b + 0x50, a + 0x24, 0x28); b[0x77] = 4;
    if (w4m_n(r, 1)) {
        x = p + w4m_z(r); p = x + 8; if (r->bad || !w4s_rd(m->io, (int)m->zs[z], s, 8, m->zb[z] + x)) return 0;
        b[0x20] = s[0]; b[0x21] = s[1]; b[0x22] = s[6];
    }
    mask = w4m_n(r, 0xffff);
    if (fl & 2) { ng = w4m_n(r, 4096); gq = r->q; for (i = 0; i < ng; i++) w4m_n(r, 4096); }      /* empty material places, read again below */
    if (fl & 4) nom = w4m_n(r, 0xffffffffu);      /* levels without a mesh */
    if (!(mask & 1 << 4)) b[0x2c] = 0;
    for (f = 0; f < 16; f++) {
        if (!(mask & 1 << f)) continue;
        w4m_neg2(o->b + FO[f]); n = w4m_n(r, 1 << 26); if (r->bad) return 0;
        if (FK[f] == 'm') w4s_w16(o->b + 0x10, n / 8);
        if (!n) continue;
        x = p + w4m_z(r); p = x + n;
        if (r->bad) return 0;
        if (FK[f] == 'c') { if (w4m_get(m, o, z, x, n) < 0) return 0; continue; }
        if ((at = w4m_get(m, &m->a, z, x, n)) < 0) return 0;
        if (FK[f] == 'n' || FK[f] == 'b') {
            for (i = 0; i < n / 8; i++) { w4s_w32(s, w4m_bone(m, w4s_le64(m->a.b + at + 8ul * i))); w4s_put(o, s, 4); }
        } else if (FK[f] == 'm') {
            int pass; w4s_u32 g, k;
            for (pass = 0; pass < 2; pass++) {
                W4mRd e; w4m_at(&e, r, gq); k = 0; g = ng ? w4m_n(&e, 4096) : 0xffffffffu;      /* places rise */
                for (i = 0; i < n / 8; i++) {
                    int gap = i == g; if (gap) g = ++k < ng ? w4m_n(&e, 4096) : 0xffffffffu;
                    if (!pass) w4m_fill(o, !gap); else if (!gap) w4m_ref(o, w4s_le64(m->a.b + at + 8ul * i), 88);
                }
            }
        } else {
            w4s_u64 h0 = 0, h;
            for (i = 0; i < n / 56; i++) { w4m_fill(o, !(i < 32 && nom >> i & 1)); w4m_fill(o, 0); w4s_put(o, m->a.b + at + 56ul * (fl & 1 ? 0 : i) + 16, 40); }
            for (i = 0; i < n / 56; i++) {
                x = p + w4m_z(r); p = x + 8; if (r->bad || !w4m_u64(m, z, x, &h)) return 0;
                if (!i) h0 = h;
                if (!(i < 32 && nom >> i & 1)) w4m_ref(o, fl & 1 ? h0 : h, 80);
            }
        }
    }
    return !o->bad && !r->bad;
}
/* an image header (modelstep.image): the 4.5.2 one, the format number one lower from 0x30 on; its stream part list and pixels when kept */
static int w4m_img(W4m *m, W4mRd *r) {
    w4s_u32 z = w4m_n(r, 1 << 24), fl, i, n; w4s_u64 root, p, x; w4s_u8 a[64], *b; W4sBuf *o = &m->o;
    if (r->bad || z >= m->nz) return 0;
    root = m->last[z] + w4m_z(r); m->last[z] = root; p = root + 64; fl = w4m_n(r, 7);
    if (r->bad || !w4s_rd(m->io, (int)m->zs[z], a, 64, m->zb[z] + root)) return 0;
    if (a[0x2a] >= 0x30) a[0x2a]--;
    if (fl & 4) { if (r->q + 8 > r->pn) return 0; w4s_cpy(a, r->P + r->q, 8); r->q += 8; }
    w4s_put(o, a, 64); if (o->bad) return 0;
    for (i = 0; i < 2; i++) {
        if (!(fl >> i & 1)) continue;
        b = o->b; w4m_neg2(b + 0x30 + 8 * i); n = w4m_n(r, 1 << 26); x = p + w4m_z(r); p = x + n;
        if (r->bad || w4m_get(m, o, z, x, n) < 0) return 0;
    }
    return 1;
}
static int w4s_models(const w4s_u8 *P, unsigned long pn, int ns, W4sIo *io, const char **err) {
    W4m m; W4mRd r; w4s_u32 i, j, n; int ok = 0;
    w4s_set(&m, 0, sizeof m); m.io = io; m.ns = ns; r.P = P; r.pn = pn; r.q = 8; r.bad = 0;
    *err = "bad model params";
    if (pn < 8 || P[0] != 'W' || P[1] != '4' || P[2] != 'M' || P[3] != 'R' || w4s_le32(P + 4) != 1) return 0;
    m.nz = w4m_n(&r, 1 << 20); m.zs = (w4s_u32 *)w4s_zalloc(4ul * m.nz); m.zb = (w4s_u64 *)w4s_zalloc(8ul * m.nz); m.last = (w4s_u64 *)w4s_zalloc(8ul * m.nz);
    if (!m.zs || !m.zb || !m.last) { *err = "no memory"; goto done; }
    for (i = 0; i < m.nz; i++) { m.zs[i] = w4m_n(&r, (w4s_u32)ns - 1); m.zb[i] = w4m_v(&r); }
    m.nb = w4m_n(&r, 1 << 20); if (r.bad || r.q + 12ul * m.nb > pn) goto done;
    m.bones = P + r.q; r.q += 12ul * m.nb;
    m.nt = w4m_n(&r, 1 << 20); m.t = (W4mTpl *)w4s_zalloc(sizeof(W4mTpl) * (unsigned long)m.nt); if (!m.t) { *err = "no memory"; goto done; }
    for (i = 0; i < m.nt; i++) {
        W4mTpl *t = m.t + i; w4s_u32 z = w4m_n(&r, 1 << 20); w4s_u64 root = w4m_z(&r), te = root + 88 + w4m_z(&r), sl = te + 8 + w4m_z(&r), p, x; long at; int k;
        if (r.bad || z >= m.nz) goto done;
        *err = "cannot read a source";
        if (!w4s_rd(io, (int)m.zs[z], t->root, 88, m.zb[z] + root) || !w4m_u64(&m, z, te, &t->tech)) goto done;
        t->nT = 2ul * t->root[0x18]; if ((at = w4m_get(&m, &m.tb, z, sl, (w4s_u32)t->nT)) < 0) goto done;
        t->oT = (unsigned long)at; p = sl + t->nT; t->np = w4m_n(&r, 255); t->oP = m.tb.n;
        for (j = 0; j < t->np; j++) { x = p + w4m_z(&r); p = x + 8; if (r.bad || w4m_get(&m, &m.tb, z, x, 8) < 0) goto done; }
        for (k = 0; k < 2; k++) {
            n = w4m_n(&r, 1 << 20); at = (long)m.tb.n; if (n) { x = p + w4m_z(&r); p = x + n; if (r.bad || (at = w4m_get(&m, &m.tb, z, x, n)) < 0) goto done; }
            if (k) { t->oC = (unsigned long)at; t->nC = n; } else { t->oA = (unsigned long)at; t->nA = n; }
        }
        *err = "bad model params";
    }
    m.ne = w4m_n(&r, 1 << 20); m.ed = (unsigned long *)w4s_zalloc(sizeof(unsigned long) * (unsigned long)m.ne); if (!m.ed) { *err = "no memory"; goto done; }
    for (i = 0; i < m.ne && !r.bad; i++) { int k; m.ed[i] = r.q; w4m_v(&r); for (k = 0; k < 3; k++) { n = w4m_n(&r, 256); for (j = 0; j < 2 * n; j++) w4m_v(&r); } }
    n = w4m_n(&r, 1 << 24); if (r.bad) goto done;
    for (i = 0; i < n; i++) {
        w4s_u32 kind = w4m_n(&r, 2); if (r.bad) goto done;
        m.o.n = m.a.n = 0;
        if (!(kind == 2 ? w4m_img(&m, &r) : kind ? w4m_mdl(&m, &r) : w4m_mat(&m, &r)) || r.bad) { *err = "a model, material or image header could not be made"; goto done; }
        io->put(io->u, m.o.b, m.o.n);
    }
    if (r.q != pn) goto done;
    ok = 1; *err = 0;
done:
    w4s_free(m.zs); w4s_free(m.zb); w4s_free(m.last); w4s_free(m.t); w4s_free(m.tb.b); w4s_free(m.ed); w4s_free(m.o.b); w4s_free(m.a.b);
    return ok;
}
#endif
