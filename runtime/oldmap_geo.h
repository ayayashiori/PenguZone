/* oldmap_geo.h - plan step V of the recipes (runtime/oldmap_tool.c, tools/android/oldmap.c): the geometry of 4.5.2 gun parts
 * the way 3.10 reads it (2026-12-20). Same maths as tools/weapons452/partconv.py requant() / requant_boxes() / rewrite452():
 * plain doubles, one operation after the other (build without FMA contraction), so that every device gets the same bytes.
 *   V <params> <out> <n> <src>...   params: records of 48 bytes {u32 source, u32 vertices, u32 meshlets, u32 scale 1 / 0,
 *   u64 offset of the vertices, u64 offset of the meshlets, 3 x f32 centre, f32 half size}
 * Per record: the vertices (8 bytes, 3 x 21 bits; only with scale 1) around the origin instead of the surface's centre, then the
 * meshlet records (20 -> 32 bytes; with scale 1 their boxes in the new scale, min rounded down, max up). No libc in here. */
#ifdef __clang__
#pragma STDC FP_CONTRACT OFF
#endif
#define GEO_M 0x1fffff
static unsigned long long geo_r64(const unsigned char *p) { unsigned long long v = 0; int i; for (i = 7; i >= 0; i--) v = v << 8 | p[i]; return v; }
static void geo_w64(unsigned char *p, unsigned long long v) { int i; for (i = 0; i < 8; i++) p[i] = (unsigned char)(v >> (8 * i)); }
static double geo_at(unsigned long long v, int j, const double *c, double e) { double q = (double)((v >> (21 * j)) & GEO_M); q = q / 2097151.0; q = q * 2.0; q = q - 1.0; q = q * e; return c[j] + q; }
static unsigned long long geo_q(double p, double s, int mode) {   /* 0 nearest (ties to even), 1 down, 2 up */
  double t = p / s; t = t + 1.0; t = t / 2.0; t = t * 2097151.0;
  long long k; double f; if (t <= 0.0) return 0; if (t >= 2097151.0) return GEO_M;
  k = (long long)t; f = t - (double)k;
  if (mode == 0) { if (f > 0.5 || (f == 0.5 && (k & 1))) k++; } else if (mode == 2) { if (f > 0.0) k++; }
  return k > GEO_M ? GEO_M : (unsigned long long)k;
}
/* v: nv * 8 bytes, changed in place; m: nm * 20 bytes; mo: nm * 32 bytes */
static void geo_surface(unsigned char *v, unsigned int nv, const unsigned char *m, unsigned int nm, int scale, const float *c3, float half, unsigned char *mo) {
  static const unsigned char ml3[12] = { 0x00, 0x02, 0x08, 0xe0, 0, 0, 0, 0, 0xff, 0xff, 0x7f, 0xff };
  double c[3], e = (double)half, s = 0.0; unsigned int i; int j, k;
  for (j = 0; j < 3; j++) c[j] = (double)c3[j];
  if (scale) {
    for (i = 0; i < nv; i++) { unsigned long long w = geo_r64(v + 8 * (unsigned long)i); for (j = 0; j < 3; j++) { double p = geo_at(w, j, c, e); if (p < 0.0) p = -p; if (p > s) s = p; } }
    s = s * 1.0001; if (s == 0.0) s = 1.0;
    for (i = 0; i < nv; i++) { unsigned long long w = geo_r64(v + 8 * (unsigned long)i), o = w & 0x8000000000000000ULL;
      for (j = 0; j < 3; j++) o |= geo_q(geo_at(w, j, c, e), s, 0) << (21 * j);
      geo_w64(v + 8 * (unsigned long)i, o); }
  }
  for (i = 0; i < nm; i++) { const unsigned char *a = m + 20 * (unsigned long)i; unsigned char *b = mo + 32 * (unsigned long)i;
    for (k = 0; k < 16; k++) b[k] = a[k];
    if (scale) for (k = 0; k < 2; k++) { unsigned long long w = geo_r64(a + 8 * k), o = w & 0x8000000000000000ULL;
      for (j = 0; j < 3; j++) o |= geo_q(geo_at(w, j, c, e), s, k ? 2 : 1) << (21 * j);
      geo_w64(b + 8 * k, o); }
    for (k = 0; k < 12; k++) b[16 + k] = ml3[k];
    b[28] = a[16]; b[29] = a[17]; k = a[19] + 1; b[30] = (unsigned char)k; b[31] = (unsigned char)(k >> 8); }
}
