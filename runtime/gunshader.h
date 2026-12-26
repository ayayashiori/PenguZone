/* [gunshader] shorter gun shader (2026-12-22; notes/progress/2026-12-22-gun-cost.md)
 * The game's gun pixel shaders carry four material layers, camo versions of each and stickers. A gun rarely uses more than the
 * base layer and one camo layer, but the unused code costs GPU time just by being in the shader (S21 FE: 0.4 of 8.75 ms).
 * gs_make() turns such a SPIR-V module into two that are drawn one after the other:
 *   GS_SHORT  the code for one value of the material flags, GS_GUNFLAGS (camo layers 1 and 2, no plain layers, no camo layer 3):
 *             all guns read on the S21 FE have it, with and without a camo. Every load of the flags becomes that constant, so the
 *             driver drops the rest too. Drops triangles with other flags
 *   GS_FULL   the original code; drops the triangles GS_SHORT draws
 *   GS_BARE   GS_SHORT without the dropping, for a vertex shader that does it
 * Dropping in the pixel shader is not free (a gun of which nothing is left: 0.15 to 0.4 ms), so gs_vertex() makes the vertex shader
 * do it: it moves the triangles of the other half out of the picture. Drawn then: gs_vertex(GS_SHORT) + GS_BARE and
 * gs_vertex(GS_FULL) + the game's own pixel shader. GS_SHORT / GS_FULL are for pipelines whose vertex shader is not understood.
 * Both read the same two flag words as the shader itself, so every triangle is drawn once and looks as before.
 * The shader is recognised by its pattern. Any count that differs from the known family = 0 is returned and nothing changes.
 * Shared by wzm_android.js (CModule on the phone) and runtime/shims_vulkan.c: plain C, no library calls.
 * The includer defines GS_ALLOC(bytes) (zeroed memory) and GS_FREE(p). */
#ifndef GUNSHADER_H
#define GUNSHADER_H
typedef unsigned int gs_u;
enum { GS_SHORT = 1, GS_FULL = 2, GS_BARE = 3 };
#define GS_GUNFLAGS 0x300b03u    /* the material flags GS_SHORT is made for */
#define GS_MATLAYERS 0xfcu       /* material flags: base camo paths (4, 8, 16), plain layers 1..3 (32, 64, 128) */
#define GS_CAMO2 0x100300u       /* camo flags of layer 2 (used when material flag 0x200 is set), only part of the pattern */
#define GS_CAMO3 0x200c00u       /* camo flags of layer 3 (material flag 0x400) */
#define GS_OP(i) (w[i] & 0xffffu)
#define GS_LEN(i) (w[i] >> 16)
#define GS_ISC(id, v) ((id) < bound && def[id] && GS_OP(def[id]) == 43 && GS_LEN(def[id]) == 4 && w[def[id] + 3] == (v))
#define GS_IS(id, op) ((id) < bound && def[id] && GS_OP(def[id]) == (op))

/* cheap first look: a fragment shader with the constants only this family has together */
static int gs_candidate(const gs_u *w, gs_u n) {
  gs_u have = 0, frag = 0, i = 5;
  if (n < 5 || w[0] != 0x07230203u) return 0;
  while (i < n) { gs_u l = GS_LEN(i), op = GS_OP(i);
    if (!l || i + l > n || op == 54) break;
    if (op == 15) { if (w[i + 1] != 4) return 0; frag = 1; }
    if (op == 43 && l == 4) { gs_u v = w[i + 3]; if (v == 0x3ffffffu) have |= 1; else if (v == GS_CAMO2) have |= 2; else if (v == GS_CAMO3) have |= 4; else if (v == 388) have |= 8; }
    i += l; }
  return frag && have == 15;
}

static int gs_isvertex(const gs_u *w, gs_u n) {
  gs_u i = 5;
  if (n < 5 || w[0] != 0x07230203u) return 0;
  while (i + 1 < n) { gs_u l = GS_LEN(i); if (!l || GS_OP(i) == 54) return 0; if (GS_OP(i) == 15) return w[i + 1] == 0; i += l; }
  return 0;
}

/* 1 = the code itself reads the buffer with the gun flags (set 1, binding 34) */
static int gs_readsflags(const gs_u *w, gs_u n) {
  gs_u i, *A, fn = 0; int r = 0;
  if (n < 5 || w[0] != 0x07230203u || w[3] > 200000u) return 0;
  A = (gs_u *)GS_ALLOC(w[3] * 4ul); if (!A) return 0;                  /* per id: 1 = set 1, 2 = binding 34 */
  for (i = 5; i < n && !r; i += GS_LEN(i)) { gs_u l = GS_LEN(i), op = GS_OP(i); if (!l || i + l > n) break;
    if (op == 71 && l == 4 && w[i + 1] < w[3]) { if (w[i + 2] == 34 && w[i + 3] == 1) A[w[i + 1]] |= 1; if (w[i + 2] == 33 && w[i + 3] == 34) A[w[i + 1]] |= 2; }
    if (op == 54) fn = 1;
    if (fn && (op == 65 || op == 66) && l > 4 && w[i + 3] < w[3] && A[w[i + 3]] == 3) r = 1; }
  GS_FREE(A); return r;
}

/* the new module (GS_ALLOC) and its word count, or 0 */
static gs_u *gs_make(const gs_u *w, gs_u n, int mode, gs_u *outn) {
  gs_u bound, i, k, *def, *out = 0, *isf, fn = 0, fa = 0, nfa = 0, ww = 0, nww = 0, ca = 0, inst = 0, cam = 0, fals = 0, tbool = 0, tuint = 0;
  gs_u tests[8], seen[8], nt = 0, br[8], nbr = 0, ev[8], ek[8], ne = 0, entry = 0, term = 0, at, o, id, lm, bad = 0;
  if (!gs_candidate(w, n)) return 0;
  bound = w[3]; if (bound > 200000u) return 0;
  def = (gs_u *)GS_ALLOC(bound * 4ul); isf = (gs_u *)GS_ALLOC(bound * 4ul);   /* isf: 1 = always 0, 2 = always false (for GS_SHORT) */
  if (!def || !isf) goto done;
  for (k = 0; k < 8; k++) seen[k] = 0;
  for (i = 5; i < n; i += GS_LEN(i)) { gs_u op = GS_OP(i), l = GS_LEN(i);
    if (!l || i + l > n) goto done;
    if (op == 54) { if (fn) goto done; fn = i; }                       /* one function only */
    if (op == 42) fals = w[i + 2];
    if (!fn && op != 43 && op != 41 && op != 42 && op != 59) continue;
    if (op == 248) { if (!entry) entry = w[i + 1]; continue; }
    if (entry && !term && (op == 247 || op == 246 || (op >= 249 && op <= 255))) term = i;
    if (op == 43 || op == 59 || op == 61 || op == 65 || op == 81 || op == 128 || op == 132 || op == 167 || op == 171 || op == 194 || op == 199) {
      if (l < 4 && op != 61) goto done; if (w[i + 2] >= bound) goto done; def[w[i + 2]] = i; }
    if (op == 65 && l >= 6) {                                          /* material flags: buffer[(instance + 388) >> 2] */
      gs_u x = w[i + l - 1];
      if (GS_IS(x, 194) && GS_ISC(w[def[x] + 4], 2) && GS_IS(w[def[x] + 3], 128) && GS_ISC(w[def[w[def[x] + 3]] + 4], 388)) { nfa++; fa = i; inst = w[def[w[def[x] + 3]] + 3]; }
    }
    if (op == 199 && GS_ISC(w[i + 4], 0x3ffffffu)) {                   /* camo flags: buffer[((camo * 128) >> 2) + 1] & 0x3ffffff */
      gs_u x = w[i + 3], y, z; nww++; ww = w[i + 2]; tuint = w[i + 1];
      if (!GS_IS(x, 61) || !GS_IS(w[def[x] + 3], 65)) goto done; ca = def[w[def[x] + 3]]; y = w[ca + GS_LEN(ca) - 1];
      if (!GS_IS(y, 128) || !GS_ISC(w[def[y] + 4], 1)) goto done; z = w[def[y] + 3];
      if (!GS_IS(z, 194) || !GS_ISC(w[def[z] + 4], 2)) goto done; z = w[def[z] + 3];
      if (!GS_IS(z, 132) || !GS_ISC(w[def[z] + 4], 128)) goto done; cam = w[def[z] + 3];
    } else if (op == 199) {                                            /* the seven tests that are never true for a short triangle */
      gs_u a = w[i + 3], q = 99;
      if (fa && GS_IS(a, 61) && w[def[a] + 3] == w[fa + 2]) { for (k = 0; k < 6; k++) if (GS_ISC(w[i + 4], 4u << k)) q = k; }
      else if (ww && a == ww) { if (GS_ISC(w[i + 4], GS_CAMO2)) { if (seen[6]) goto done; seen[6] = 1; } else if (GS_ISC(w[i + 4], GS_CAMO3)) q = 7; }
      if (q != 99) { if (seen[q] || nt >= 8) goto done; seen[q] = 1; tests[nt++] = i; isf[w[i + 2]] = 1; }
    }
    if (op == 171) { tbool = w[i + 1]; if (w[i + 3] < bound && isf[w[i + 3]] == 1 && GS_ISC(w[i + 4], 0)) isf[w[i + 2]] = 2; }
    if (op == 167 && w[i + 3] < bound && w[i + 4] < bound && (isf[w[i + 3]] == 2 || isf[w[i + 4]] == 2)) isf[w[i + 2]] = 2;
    if (op == 62) {                                                    /* flag[k] = false: remembered per variable and index */
      gs_u p = w[i + 1], v = w[i + 2], f = v < bound && isf[v] == 2;
      if (GS_IS(p, 65)) { gs_u q = def[p], c = GS_LEN(q) == 5 && GS_IS(w[q + 4], 43) ? w[def[w[q + 4]] + 3] : 0xffffffffu;
        for (k = 0; k < ne; k++) if (ev[k] == w[q + 3] && (c == 0xffffffffu || ek[k] == c)) { if (!f) bad = 1; break; }
        if (k == ne && f) { if (ne >= 8 || c == 0xffffffffu) goto done; ev[ne] = w[q + 3]; ek[ne++] = c; } }
      else for (k = 0; k < ne; k++) if (ev[k] == p) bad = 1;
    }
    if (op == 61 && GS_IS(w[i + 3], 65)) { gs_u q = def[w[i + 3]];
      if (GS_LEN(q) == 5 && GS_IS(w[q + 4], 43)) for (k = 0; k < ne; k++) if (ev[k] == w[q + 3] && ek[k] == w[def[w[q + 4]] + 3]) isf[w[i + 2]] = 2; }
    if (op == 250 && w[i + 1] < bound && isf[w[i + 1]] == 2) { if (nbr >= 8) goto done; br[nbr++] = i; }
  }
  if (bad || !fn || !fals || !tbool || !term || nfa != 1 || nww != 1 || nt != 7 || !seen[6] || nbr != 7 || !inst || !cam || inst >= bound || cam >= bound) goto done;
  for (k = 0; k < 2; k++) { gs_u x = k ? cam : inst;                    /* instance and camo number: a load, or one part of a loaded input (Mali) */
    if (GS_IS(x, 81) && GS_LEN(def[x]) == 5) { x = w[def[x] + 3]; if (!GS_IS(x, 61) || !GS_IS(w[def[x] + 3], 59) || w[def[w[def[x] + 3]] + 3] != 1) goto done; }
    else if (!GS_IS(x, 61)) goto done; }
  at = def[inst] > def[cam] ? def[inst] : def[cam]; if (at >= term) goto done;    /* both ids are loaded in the first block */
  at += GS_LEN(at); int sh = mode != GS_FULL;
  out = (gs_u *)GS_ALLOC((n + 200ul) * 4ul); if (!out) goto done;
  id = bound; o = 0;
#define GS_E1(a) out[o++] = (a)
#define GS_CONST(var, v) gs_u var = id++; GS_E1((4u << 16) | 43); GS_E1(tuint); GS_E1(var); GS_E1(v)
#define GS_BIN(var, op, t, a, b) gs_u var = id++; GS_E1((5u << 16) | (op)); GS_E1(t); GS_E1(var); GS_E1(a); GS_E1(b)
#define GS_SEL(var, c, a, b) gs_u var = id++; GS_E1((6u << 16) | 169); GS_E1(tuint); GS_E1(var); GS_E1(c); GS_E1(a); GS_E1(b)
#define GS_LOADC(var, ch, ix) gs_u var##p = id++, var = id++; for (k = 0; k < GS_LEN(ch); k++) out[o + k] = w[(ch) + k]; out[o + 2] = var##p; out[o + GS_LEN(ch) - 1] = ix; o += GS_LEN(ch); GS_E1((4u << 16) | 61); GS_E1(tuint); GS_E1(var); GS_E1(var##p)
  for (i = 0; i < fn; i++) out[o++] = w[i];
  { GS_CONST(c0, 0); GS_CONST(c2, 2); GS_CONST(c388, 388); GS_CONST(cf, GS_GUNFLAGS);
    gs_u shift = o - fn;
    for (i = fn; i < at; i++) out[o++] = w[i];
    lm = entry;
    if (mode != GS_BARE) { GS_BIN(a1, 128, tuint, inst, c388); GS_BIN(a2, 194, tuint, a1, c2); GS_LOADC(f, fa, a2);
      GS_BIN(q, sh ? 171 : 170, tbool, f, cf);   /* true = drop */
      gs_u lk = id++; lm = id++;
      GS_E1((3u << 16) | 247); GS_E1(lm); GS_E1(0); GS_E1((4u << 16) | 250); GS_E1(q); GS_E1(lk); GS_E1(lm);
      GS_E1((2u << 16) | 248); GS_E1(lk); GS_E1((1u << 16) | 252); GS_E1((2u << 16) | 248); GS_E1(lm); }
    { gs_u shift2 = o - at;
      for (i = at; i < n; i += GS_LEN(i)) { for (k = 0; k < GS_LEN(i); k++) out[i + shift2 + k] = w[i + k];
        if (GS_OP(i) == 245) for (k = 4; k < GS_LEN(i); k += 2) if (w[i + k] == entry) out[i + shift2 + k] = lm; }
      o = n + shift2;
      if (sh) {
        for (i = at; i < n; i += GS_LEN(i)) if (GS_OP(i) == 61 && w[i + 3] == w[fa + 2]) { out[i + shift2] = (4u << 16) | 83; out[i + shift2 + 3] = cf; }   /* load -> constant */
        for (k = 0; k < 7; k++) out[tests[k] + (tests[k] >= at ? shift2 : shift) + 4] = c0;
        for (k = 0; k < 7; k++) out[br[k] + shift2 + 1] = fals; } } }
  out[3] = id; *outn = o;
done:
  GS_FREE(def); GS_FREE(isf);
  return out;
}

/* the vertex shader that keeps only the triangles GS_SHORT (or GS_FULL) stands for, or 0. The instance number is the first part of the
 * flat output with the highest location (as in the pixel shaders); the flags are read from the same buffer (set 1, binding 34), which
 * is declared if the shader does not have it (its set is shared by all shaders of the pass). */
static gs_u *gs_vertex(const gs_u *w, gs_u n, int mode, gs_u *outn) {
  gs_u i, o = 0, bound, fn = 0, ret = 0, nret = 0, deco = 0, *A, *out = 0, tuint = 0, tfloat = 0, tbool = 0, id, vert = 0, pos = 0, posty = 0, vi = 0, vity = 0, hi = 0, buf = 0, like = 0, sc = 0, pu = 0;
  if (n < 5 || w[0] != 0x07230203u || w[3] > 60000u) return 0;
  bound = w[3]; A = (gs_u *)GS_ALLOC(bound * 24ul); if (!A) return 0;   /* per id: 0 where it is declared, 1 location + 1, 2 flat, 3 set + 1, 4 binding + 1, 5 position */
#define GS_A(x, f) A[(x) * 6u + (f)]
  for (i = 5; i < n; i += GS_LEN(i)) { gs_u l = GS_LEN(i), op = GS_OP(i);
    if (!l || i + l > n) goto done;
    if (op == 15) { if (w[i + 1] != 0 || vert) goto done; vert = 1; }
    if (op == 54) { if (fn) goto done; fn = i; }
    if (op == 253 || op == 254) { nret++; ret = i; }
    if (fn) continue;
    if (op == 71 && w[i + 1] < bound) { gs_u x = w[i + 1], d = w[i + 2]; deco = i + l;
      if (d == 30 && l == 4) GS_A(x, 1) = w[i + 3] + 1; else if (d == 14) GS_A(x, 2) = 1; else if (d == 34 && l == 4) GS_A(x, 3) = w[i + 3] + 1;
      else if (d == 33 && l == 4) GS_A(x, 4) = w[i + 3] + 1; else if (d == 11 && l == 4 && w[i + 3] == 0) GS_A(x, 5) = 1; }
    if ((op >= 19 && op <= 32) && w[i + 1] < bound) { GS_A(w[i + 1], 0) = i;
      if (op == 21 && w[i + 2] == 32 && w[i + 3] == 0) tuint = w[i + 1]; if (op == 22 && w[i + 2] == 32) tfloat = w[i + 1]; if (op == 20) tbool = w[i + 1]; }
    if (op == 59 && w[i + 2] < bound && w[i + 1] < bound && GS_A(w[i + 1], 0)) { gs_u v = w[i + 2], p = GS_A(w[i + 1], 0), y = w[p + 3], c = w[i + 3]; GS_A(v, 0) = i;
      if (y >= bound || !GS_A(y, 0)) continue; gs_u yi = GS_A(y, 0);
      if (c == 3 && GS_A(v, 5) && GS_OP(yi) == 23 && w[yi + 2] == tfloat && w[yi + 3] == 4) { pos = v; posty = y; }
      if (c == 3 && GS_A(v, 1) > hi) { hi = GS_A(v, 1); vi = GS_A(v, 2) && GS_OP(yi) == 23 && w[yi + 2] == tuint ? v : 0; vity = y; }
      if ((c == 2 || c == 12) && GS_A(v, 3) == 2 && GS_OP(yi) == 30 && GS_LEN(yi) == 3 && w[yi + 2] < bound && GS_A(w[yi + 2], 0)) { gs_u r = GS_A(w[yi + 2], 0);
        if (GS_OP(r) == 29 && w[r + 2] == tuint) { if (!like) { like = v; sc = c; } if (GS_A(v, 4) == 35) { buf = v; like = v; sc = c; } } } }
  }
  if (!vert || !fn || nret != 1 || GS_OP(ret) != 253 || !deco || !tuint || !tfloat || !tbool || !pos || !vi || !like) goto done;
  for (i = 5; i < fn; i += GS_LEN(i)) if (GS_OP(i) == 32 && w[i + 2] == sc && w[i + 3] == tuint) pu = w[i + 1];
  out = (gs_u *)GS_ALLOC((n + 200ul) * 4ul); if (!out) goto done;
  id = bound;
  for (i = 0; i < deco; i++) out[o++] = w[i];
  { gs_u nb = 0; if (!buf) { nb = id++; GS_E1((4u << 16) | 71); GS_E1(nb); GS_E1(34); GS_E1(1); GS_E1((4u << 16) | 71); GS_E1(nb); GS_E1(33); GS_E1(34); }
    for (; i < fn; i++) out[o++] = w[i];
    if (!buf) { buf = nb; GS_E1((4u << 16) | 59); GS_E1(w[GS_A(like, 0) + 1]); GS_E1(nb); GS_E1(sc); }
    if (!pu) { pu = id++; GS_E1((4u << 16) | 32); GS_E1(pu); GS_E1(sc); GS_E1(tuint); } }
  { GS_CONST(c0, 0); GS_CONST(c2, 2); GS_CONST(c388, 388); GS_CONST(cf, GS_GUNFLAGS);
    gs_u f2 = id++, f1 = id++; GS_E1((4u << 16) | 43); GS_E1(tfloat); GS_E1(f2); GS_E1(0x40000000u); GS_E1((4u << 16) | 43); GS_E1(tfloat); GS_E1(f1); GS_E1(0x3f800000u);
    for (i = fn; i < ret; i++) out[o++] = w[i];
    gs_u v = id++, x = id++, p = id++, f = id++, s = id++, px = id++, pw = id++, nx = id++, nw = id++, q1 = id++, q2 = id++;
    GS_E1((4u << 16) | 61); GS_E1(vity); GS_E1(v); GS_E1(vi); GS_E1((5u << 16) | 81); GS_E1(tuint); GS_E1(x); GS_E1(v); GS_E1(0);
    GS_BIN(a1, 128, tuint, x, c388); GS_BIN(a2, 194, tuint, a1, c2);
    GS_E1((6u << 16) | 65); GS_E1(pu); GS_E1(p); GS_E1(buf); GS_E1(c0); GS_E1(a2); GS_E1((4u << 16) | 61); GS_E1(tuint); GS_E1(f); GS_E1(p);
    GS_BIN(q, mode == GS_SHORT ? 171 : 170, tbool, f, cf);             /* true = out of the picture: x = 2, w = 1 */
    GS_E1((4u << 16) | 61); GS_E1(posty); GS_E1(s); GS_E1(pos);
    GS_E1((5u << 16) | 81); GS_E1(tfloat); GS_E1(px); GS_E1(s); GS_E1(0); GS_E1((5u << 16) | 81); GS_E1(tfloat); GS_E1(pw); GS_E1(s); GS_E1(3);
    GS_E1((6u << 16) | 169); GS_E1(tfloat); GS_E1(nx); GS_E1(q); GS_E1(f2); GS_E1(px); GS_E1((6u << 16) | 169); GS_E1(tfloat); GS_E1(nw); GS_E1(q); GS_E1(f1); GS_E1(pw);
    GS_E1((6u << 16) | 82); GS_E1(posty); GS_E1(q1); GS_E1(nx); GS_E1(s); GS_E1(0); GS_E1((6u << 16) | 82); GS_E1(posty); GS_E1(q2); GS_E1(nw); GS_E1(q1); GS_E1(3);
    GS_E1((3u << 16) | 62); GS_E1(pos); GS_E1(q2);
    for (i = ret; i < n; i++) out[o++] = w[i]; }
  out[3] = id; *outn = o;
done:
  GS_FREE(A);
  return out;
}
#endif
