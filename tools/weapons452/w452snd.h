/* w452snd.h - the sound step of the BO6 gun recipe (Claude, 2026-12-24): every record of the BO6 sound zone (sounds, banks with
 * rows / variants / settings / lookup table, sound packages, the clips with the marker texts) made on the device from
 * Activision's 4.5.2 zones, 3.10's own bank and profile records and our rules, byte for byte as tools/weapons452/sndstep.py
 * (params and their format: sndplan.py; proof: w452model_test.sh). Include after w452steps.h and w452model.h (their helpers).
 *   int w4s_sound(P, pn, ns, io, &err)   same rules as the other w4s_ steps: 1 = done, no libc, no mutable globals. */
#ifndef W452SND_H
#define W452SND_H
/* 3.10 <- 4.5.2, words that move */
static const w4s_u16 W4E_SET[22][2] = { {0x20,0x38},{0x24,0x3c},{0x28,0x40},{0x2c,0x44},{0x30,0x48},{0x34,0x4c},{0x38,0x50},{0x40,0x58},{0x48,0x60},{0x50,0x68},{0x54,0x6c},
    {0x58,0x70},{0x64,0x7c},{0x68,0x80},{0x74,0x8c},{0x78,0x90},{0x7c,0x94},{0x80,0x98},{0x90,0xa8},{0xa8,0xc0},{0xb0,0xd8},{0xb4,0xe0} };
static const w4s_u16 W4E_PK[40][2] = { {0x38,0xcc},{0x3c,0xd0},{0x48,8},{0x4c,0xc},{0x68,0xdc},{0x6c,0xe0},{0x70,0xe4},{0x74,0xe8},{0x78,0xec},{0x7c,0xf0},{0x80,0xf4},{0x84,0xf8},{0x88,0xfc},
    {0x90,0x10},{0x94,0x14},{0x98,0x104},{0xa0,0x108},{0xa4,0x110},{0xb8,0x18},{0xbc,0x1c},{0xc8,0x20},{0xcc,0x24},{0xd0,0x28},{0xd4,0x2c},{0xd8,0x30},{0xdc,0x34},{0xf0,0x128},{0xf4,0x12c},
    {0xf8,0x100},{0xfc,0x130},{0x100,0x134},{0x104,0x138},{0x108,0x13c},{0x110,0x144},{0x114,0x148},{0x118,0x14c},{0x11c,0x150},{0x12c,0x160},{0x13c,0x154},{0x150,0x10c} };
static const w4s_u32 W4E_PKC[8][2] = { {0xc0,0x3e8},{0xe0,0x3e800000},{0xe4,0x3f400000},{0xec,0x3dcccccd},{0x10c,0x3f800000},{0x130,0x1f4},{0x134,0xc8},{0x138,0xc8} };
static const w4s_u32 W4E_CLIP[10][2] = { {0x44,0x41f00000},{0x48,0x40555555},{0x54,0x90000},{0x60,0x1000000},{0x64,6},{0x7c,0xffffffffu},{0x80,0xffffffffu},{0x84,0xffffffffu},{0x9c,0xffffffffu},{0xb4,0x40000006} };
typedef struct { W4sIo *io; w4s_u32 nz, nr, nm[2], nc, np, nb; w4s_u32 *zs; w4s_u64 *zb, *last, *bk; const w4s_u8 *rules, *map[2], *cat; w4s_u8 *prof; w4s_u8 root[376]; W4sBuf T, B, A; } W4e;
static int w4e_rd(W4e *m, w4s_u32 z, w4s_u64 off, void *b, w4s_u32 n) { return z < m->nz && w4s_rd(m->io, (int)m->zs[z], b, n, m->zb[z] + off); }
/* the next thing of n bytes in zone z: from the end of the one before */
static w4s_u64 w4e_at(W4e *m, W4mRd *r, w4s_u32 z, w4s_u32 n) { w4s_u64 x; if (z >= m->nz) { r->bad = 1; return 0; } x = m->last[z] + w4m_z(r); m->last[z] = x + n; return x; }
/* the rules blob: rules, two hash maps, categories */
static int w4e_rules(W4e *m, const w4s_u8 *b, unsigned long n) {
    unsigned long p = 4; w4s_u32 i;
    if (n < 4) return 0;
    m->rules = b + 4; m->nr = w4s_le32(b);
    for (i = 0; i < m->nr; i++) {
        w4s_u32 a, k; if (p + 4 > n) return 0;
        k = b[p]; a = w4s_le16(b + p + 1); p += 4 + (k == 1 ? 1024 : 256); if (k > 2 || p > n || a + (k == 1 ? 4u : 1u) > (k == 2 ? 48u : 216u) || (k == 2 && b[p - 257] > 63)) return 0;
    }
    for (i = 0; i < 2; i++) { if (p + 4 > n) return 0; m->nm[i] = w4s_le32(b + p); m->map[i] = b + p + 4; if (m->nm[i] > n / 16) return 0; p += 4 + 16ul * m->nm[i]; }
    if (p + 4 > n) return 0;
    m->nc = w4s_le32(b + p); m->cat = b + p + 4; return m->nc <= 256 && p + 4 + 9ul * m->nc == n;
}
static w4s_u64 w4e_map(W4e *m, int t, w4s_u64 k) {      /* the last of equal keys counts, as in the reference (there are none) */
    long i; for (i = (long)m->nm[t] - 1; i >= 0; i--) if (w4s_le64(m->map[t] + 16 * i) == k) return w4s_le64(m->map[t] + 16 * i + 8);
    return 0;
}
/* kind 0 / 1 rules into settings, kind 2 into a row */
static void w4e_apply(W4e *m, const w4s_u8 *x, w4s_u8 *o, int row) {
    const w4s_u8 *q = m->rules; w4s_u32 i;
    for (i = 0; i < m->nr; i++) {
        int k = q[0]; w4s_u32 a = w4s_le16(q + 1), j = q[3]; q += 4;
        if (k == 1) { if (!row) w4s_cpy(o + a, q + 4 * x[j], 4); q += 1024; } else { if ((k == 2) == row) o[a] = q[x[j]]; q += 256; }
    }
}
static void w4e_set(W4e *m, const w4s_u8 *x, w4s_u8 *o) {      /* sndstep.settings_blob */
    w4s_u32 i; w4s_set(o, 0, 216);
    for (i = 0; i < 22; i++) w4s_cpy(o + W4E_SET[i][0], x + W4E_SET[i][1], 4);
    w4s_w32(o + 0x44, 0x3f800000); w4s_w32(o + 0x6c, 0x3f800000); w4s_w32(o + 0x70, 0x3f800000); w4s_w32(o + 0xa0, 0x3f800000); w4s_w32(o + 0xa4, 0x3e809bcc);
    w4e_apply(m, x, o, 0); w4s_w64(o, w4e_map(m, 0, w4s_le64(x))); w4s_w64(o + 8, w4e_map(m, 1, w4s_le64(x + 0x20)));
    if (w4s_le64(x + 0x100)) w4s_cpy(o + 0xd0, x + 0x100, 8);
    else { w4s_set(o + 0xd0, 0, 8); for (i = 0; i < m->nc; i++) if (m->cat[9 * i] == x[0xe4]) { w4s_cpy(o + 0xd0, m->cat + 9 * i + 1, 8); break; } }
}
/* a bank's lookup table (sndstep.table): slot = hash % n holds {row, next slot}; the rows of taken slots go to the free ones, rising */
static int w4e_table(W4e *m, const w4s_u8 *rows, w4s_u32 n) {
    w4s_u8 *t = (w4s_u8 *)W4S_ALLOC(4ul * n + 4); w4s_u32 i, q, fr = 0; w4s_u8 *own; int ok = 0;
    if (!t) return 0;
    own = (w4s_u8 *)w4s_zalloc((unsigned long)n + 1); if (!own) { W4S_FREE(t); return 0; }
    w4s_set(t, 0xff, 4ul * n);
    for (i = 0; i < n; i++) { q = (w4s_u32)(w4s_le64(rows + 48ul * i + 8) % n); if (w4s_le16(t + 4 * q) == 0xffff) { w4s_w16(t + 4 * q, i); own[i] = 1; } }
    for (i = 0; i < n; i++) {
        w4s_u32 g = 0; if (own[i]) continue;
        q = (w4s_u32)(w4s_le64(rows + 48ul * i + 8) % n);
        while (w4s_le16(t + 4 * q + 2) != 0xffff) { q = w4s_le16(t + 4 * q + 2); if (q >= n || g++ > n) goto done; }
        while (fr < n && w4s_le16(t + 4 * fr) != 0xffff) fr++;
        if (fr >= n) goto done;
        w4s_w16(t + 4 * fr, i); w4s_w16(t + 4 * q + 2, fr);
    }
    m->io->put(m->io->u, t, 4ul * n); ok = 1;
done:
    W4S_FREE(own); W4S_FREE(t); return ok;
}
static void w4e_neg2(w4s_u8 *p) { p[0] = 0xfe; w4s_set(p + 1, 0xff, 7); }
static int w4e_sound(W4e *m, W4mRd *r) {
    w4s_u32 z = w4m_n(r, 1 << 20), n; w4s_u64 x = w4e_at(m, r, z, 64), h; w4s_u8 a[64], o[88];
    n = w4m_n(r, 1 << 26); if (r->bad || !w4e_rd(m, z, x, a, 64)) return 0;
    w4s_snd1(a, o); if (a[0x3c] & 0x10) w4e_neg2(o + 0x28);
    m->io->put(m->io->u, o, 88); if (!n) return 1;
    h = x + 64 + w4m_z(r);
    while (n) { w4s_u8 c[256]; w4s_u32 k = n < 256 ? n : 256; if (r->bad || !w4e_rd(m, z, h, c, k)) return 0; m->io->put(m->io->u, c, k); h += k; n -= k; }
    return 1;
}
static int w4e_bank(W4e *m, W4mRd *r) {
    w4s_u64 h, h2, mem; w4s_u32 nl, nr, i, j, nu = 0, used[64]; const w4s_u8 *nm; w4s_u8 o[376]; W4sBuf *T = &m->T, *B = &m->B;
    if (r->q + 16 > r->pn) return 0;
    h = w4s_le64(r->P + r->q); h2 = w4s_le64(r->P + r->q + 8); r->q += 16; nl = w4m_n(r, 255); nm = r->P + r->q; if (r->bad || r->q + nl > r->pn) return 0; r->q += nl;
    mem = w4m_v(r); nr = w4m_n(r, 0xffff); T->n = B->n = 0; if (r->bad || !nr) return 0;
    for (i = 0; i < nr; i++) {
        w4s_u32 z = w4m_n(r, 1 << 20), n; w4s_u64 x = w4e_at(m, r, z, 64), vx, p; w4s_u8 a[64], w[48]; long k = -1; unsigned long vb;
        vx = p = x + 64 + w4m_z(r); n = w4m_n(r, 4096); if (r->bad || !w4e_rd(m, z, x, a, 64)) return 0;
        w4s_set(w, 0, 48); w4e_neg2(w); w4s_cpy(w + 8, a + 0x18, 16); w4s_w16(w + 0x18, n); w4s_w16(w + 0x1a, 0xffff); w4e_apply(m, a, w, 1); w4s_put(T, w, 48);
        vb = B->n; for (j = 0; j < n; j++) { w4s_u8 v[64]; w4s_set(v, 0, 64); w4s_put(B, v, 64); }      /* the variants, then each one's settings and sound */
        for (j = 0; j < n; j++) {
            w4s_u8 v[56], s[264], q[216], f[88], *d; w4s_u64 sx, pr; w4s_u32 u, c;
            k += 1 + (long)w4m_n(r, 4096); sx = p + w4m_z(r); p = sx + 264;
            if (r->bad || !w4e_rd(m, z, vx + 56ull * (w4s_u64)k, v, 56) || !w4e_rd(m, z, sx, s, 264) || B->bad) return 0;
            d = B->b + vb + 64ul * j; w4e_neg2(d + 8); w4s_cpy(d + 0x20, v + 0x18, 16); w4e_neg2(d + 0x30); w4s_cpy(d + 0x38, v + 0x30, 4);
            w4e_set(m, s, q); w4s_put(B, q, 216); w4s_set(f, 0, 88); w4s_w64(f, w4s_le64(v + 0x28) | (w4s_u64)1 << 63); w4s_put(B, f, 88);
            pr = w4s_le64(q); if (!pr) continue;
            for (c = 0; c < m->np && w4s_le64(m->prof + 136ul * c) != pr; c++) ;
            if (c == m->np) return 0;
            for (u = 0; u < nu && used[u] != c; u++) ;
            if (u == nu) { if (nu == 64) return 0; used[nu++] = c; }
        }
    }
    if (T->bad || B->bad) return 0;
    w4s_cpy(o, m->root, 376); for (i = 0; i < 5; i++) w4e_neg2(o + (i < 3 ? 8 + 8 * i : 0x28 + 8 * (i - 3)));
    w4s_set(o + 0x128, 0, 8); if (nu) w4e_neg2(o + 0x128);
    w4s_w64(o, h); w4s_w32(o + 0x20, nr); w4s_w64(o + 0x38, h2); w4s_w32(o + 0x120, nu); w4s_w32(o + 0x160, (w4s_u32)mem);
    m->io->put(m->io->u, o, 376); m->io->put(m->io->u, nm, nl); m->io->put(m->io->u, "\0eng\0all", 9);
    m->io->put(m->io->u, T->b, T->n); if (B->n) m->io->put(m->io->u, B->b, B->n);
    if (!w4e_table(m, T->b, nr)) return 0;
    for (i = 0; i < nu; i++) m->io->put(m->io->u, m->prof + 136ul * used[i], 136);
    return 1;
}
static w4s_u32 w4e_slot(w4s_u32 o) { return o < 0x80 ? o : o < 0x228 ? o + 0x18 : o < 0x2b8 ? o + 0x20 : o < 0x2f0 ? o + 0x40 : o + 0x48; }
static int w4e_package(W4e *m, W4mRd *r) {
    static const w4s_u16 SF[4] = { 0x20, 0x50, 0xa8, 0xb0 }, BF[2] = { 0x28, 0x30 }, BS[2] = { 0x98, 0xa0 }, OR[7] = { 0x10, 0x20, 0x28, 0x30, 0x50, 0xa8, 0xb0 };
    w4s_u32 z = w4m_n(r, 1 << 20), tn, i, j, base, sn[4], bk[2]; w4s_u64 x = w4e_at(m, r, z, 384), tp, sp[4]; w4s_u8 a[384], t[1416], o[344], al[1168], f[376];
    tn = w4m_n(r, 1416); tp = x + w4m_z(r); for (i = 0; i < 4; i++) { sn[i] = w4m_n(r, 256); sp[i] = sn[i] ? x + w4m_z(r) : 0; }
    base = w4m_n(r, 1); bk[0] = w4m_n(r, 1 << 20); bk[1] = w4m_n(r, 1 << 20);
    if (r->bad || !w4e_rd(m, z, x, a, 384) || !w4e_rd(m, z, tp, t, tn)) return 0;
    w4s_set(o, 0, 344); w4s_set(al, 0, 1168); w4s_cpy(o, a, 8); o[7] &= 0x7f;
    for (i = 0; i < 40; i++) w4s_cpy(o + W4E_PK[i][0], a + W4E_PK[i][1], 4);
    for (i = 0; i < 8; i++) w4s_w32(o + W4E_PKC[i][0], W4E_PKC[i][1]);
    for (i = 0; i < 1168; i += 8) { j = w4e_slot(i); if (j + 8 <= tn) w4s_cpy(al + i, t + j, 8); }
    w4e_neg2(o + 8); if (base) w4e_neg2(o + 0x10);
    for (i = 0; i < 4; i++) if (sn[i]) w4e_neg2(o + SF[i]);
    for (i = 0; i < 2; i++) if (bk[i]) w4e_neg2(o + BF[i]);
    m->io->put(m->io->u, o, 344); m->io->put(m->io->u, al, 1168);
    for (j = 0; j < 7; j++) {      /* what the fields point to, in their order */
        if (OR[j] == 0x10 && base) { w4s_set(f, 0, 344); w4s_w64(f, w4s_le64(a + 0x60) | (w4s_u64)1 << 63); m->io->put(m->io->u, f, 344); }
        for (i = 0; i < 2; i++) if (OR[j] == BF[i] && bk[i]) {
            w4s_u64 h; if (bk[i] == 1) h = w4s_le64(a + BS[i]); else { if (bk[i] - 2 >= m->nb) return 0; h = m->bk[bk[i] - 2]; }
            w4s_set(f, 0, 376); w4s_w64(f, h | (w4s_u64)1 << 63); m->io->put(m->io->u, f, 376);
        }
        for (i = 0; i < 4; i++) if (OR[j] == SF[i] && sn[i]) { if (!w4e_rd(m, z, sp[i], f, sn[i])) return 0; m->io->put(m->io->u, f, sn[i]); }
    }
    return 1;
}
static int w4e_clip(W4e *m, W4mRd *r) {
    w4s_u8 o[208], t[32]; w4s_u64 h; w4s_u32 nl, a, n, i; const w4s_u8 *nm;
    if (r->q + 8 > r->pn) return 0;
    h = w4s_le64(r->P + r->q); r->q += 8; nl = w4m_n(r, 255); nm = r->P + r->q; if (r->bad || r->q + nl > r->pn) return 0; r->q += nl;
    a = w4m_n(r, 0x7fffffff); n = w4m_n(r, 255); if (r->bad) return 0;
    w4s_set(o, 0, 208); for (i = 0; i < 10; i++) w4s_w32(o + W4E_CLIP[i][0], W4E_CLIP[i][1]);
    w4s_w64(o, h); w4e_neg2(o + 8); w4e_neg2(o + 0x20); o[0x6f] = (w4s_u8)n; m->io->put(m->io->u, o, 208); m->io->put(m->io->u, nm, nl); w4s_set(t, 0, 32); m->io->put(m->io->u, t, 1);
    w4s_w32(t + 4, 0x3f800000); for (i = 0; i < n; i++) { w4s_w32(t, a + i); m->io->put(m->io->u, t, 32); }
    return 1;
}
static int w4s_sound(const w4s_u8 *P, unsigned long pn, int ns, W4sIo *io, const char **err) {
    W4e m; W4mRd r, s; w4s_u32 i, n, k, rl, z; w4s_u64 x; int ok = 0, pass;
    w4s_set(&m, 0, sizeof m); m.io = io; r.P = P; r.pn = pn; r.q = 8; r.bad = 0; *err = "bad sound params";
    if (pn < 8 || P[0] != 'W' || P[1] != '4' || P[2] != 'E' || P[3] != 'R' || w4s_le32(P + 4) != 1) return 0;
    m.nz = w4m_n(&r, 1 << 20); m.zs = (w4s_u32 *)w4s_zalloc(4ul * m.nz); m.zb = (w4s_u64 *)w4s_zalloc(8ul * m.nz); m.last = (w4s_u64 *)w4s_zalloc(8ul * m.nz); m.bk = (w4s_u64 *)w4s_zalloc(8ul * 1024);
    if (!m.zs || !m.zb || !m.last || !m.bk) { *err = "no memory"; goto done; }
    for (i = 0; i < m.nz; i++) { m.zs[i] = w4m_n(&r, (w4s_u32)ns - 1); m.zb[i] = w4m_v(&r); }
    rl = w4m_n(&r, 1 << 24); if (r.bad || r.q + rl > pn || !w4e_rules(&m, P + r.q, rl)) goto done;
    r.q += rl; z = w4m_n(&r, 1 << 20); x = w4m_v(&r); m.np = w4m_n(&r, 4096); if (r.bad) goto done;
    m.prof = (w4s_u8 *)w4s_zalloc(136ul * m.np); if (!m.prof) { *err = "no memory"; goto done; }
    *err = "cannot read a source"; if (!w4e_rd(&m, z, x, m.root, 376)) goto done;
    for (i = 0; i < m.np; i++) { z = w4m_n(&r, 1 << 20); x = w4e_at(&m, &r, z, 136); if (r.bad || !w4e_rd(&m, z, x, m.prof + 136ul * i, 136)) goto done; }
    *err = "bad sound params"; n = w4m_n(&r, 1 << 24); if (r.bad) goto done;
    /* first the names of our banks (packages before a bank name it too), then the records */
    w4m_at(&s, &r, r.q);
    for (pass = 0; pass < 2; pass++) for (i = 0; i < n; i++) {
        W4mRd *q = pass ? &r : &s; k = w4m_n(q, 3); if (q->bad) goto done;
        if (pass) { if (!(k == 0 ? w4e_sound(&m, q) : k == 1 ? w4e_bank(&m, q) : k == 2 ? w4e_package(&m, q) : w4e_clip(&m, q)) || q->bad) { *err = "a sound record could not be made"; goto done; } }
        else {
            w4s_u32 j, c, v;
            if (k == 0) { w4m_v(q); w4m_v(q); if (w4m_v(q)) w4m_v(q); }
            else if (k == 1) { if (q->q + 16 > pn || m.nb == 1024) goto done; m.bk[m.nb++] = w4s_le64(P + q->q); q->q += 16; q->q += w4m_n(q, 255); w4m_v(q); c = w4m_n(q, 0xffff);
                for (j = 0; j < c && !q->bad; j++) { w4m_v(q); w4m_v(q); w4m_v(q); v = w4m_n(q, 4096); while (v-- && !q->bad) { w4m_v(q); w4m_v(q); } } }
            else if (k == 2) { for (j = 0; j < 4; j++) w4m_v(q); for (j = 0; j < 4; j++) if (w4m_v(q)) w4m_v(q); for (j = 0; j < 3; j++) w4m_v(q); }
            else { q->q += 8; q->q += w4m_n(q, 255); w4m_v(q); w4m_v(q); }
        }
    }
    if (r.q != pn) goto done;
    ok = 1; *err = 0;
done:
    w4s_free(m.zs); w4s_free(m.zb); w4s_free(m.last); w4s_free(m.bk); w4s_free(m.prof); w4s_free(m.T.b); w4s_free(m.B.b); w4s_free(m.A.b);
    return ok;
}
#endif
