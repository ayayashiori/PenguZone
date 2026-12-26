/* [gunshader] the extra gun pipelines (gunshader.h) are built by a thread of our own (2026-12-22)
 * They cost 14 to 17 s of compile time on the first start of a Galaxy S21 FE. The game must not wait for that: gsq_pipeline() copies
 * what a pipeline needs and returns, the thread makes the shaders and the two pipelines, GSQ_COMMIT() hands them over. Until then
 * (and if anything fails) the gun is drawn with the game's own pipeline. A create info with parts gsq_clone() does not know is
 * built at once instead, as before.
 * What the game may destroy meanwhile goes through gsq_forget(): a waiting job is dropped (or loses its cache), a running one is
 * waited for. A render pass or layout goes through gsq_late() first: the game destroys most of them right after the pipeline is
 * made, so the thread does it for the game once no job needs them. Shared by wzm_android.js (CModule: no writable globals, so all state is in the GSQ struct of the includer) and
 * runtime/shims_vulkan.c. The includer defines, besides GS_ALLOC / GS_FREE:
 *   GSQ_S, GSQ_LINK                  the state (GSQ, zeroed): its name, and static or extern
 *   GSQ_LOCK() GSQ_UNLOCK() GSQ_WAIT() GSQ_WAKE()   one mutex and one condition (wake all)
 *   GSQ_SPAWN(fn)                    starts void *fn(void *), 0 = failed
 *   GSQ_MODULE(dev, words, n, &h)  GSQ_PIPE(dev, cache, ci, &h)  GSQ_DMODULE(dev, h)  GSQ_DPIPE(dev, h)    the driver, 0 = ok
 *   GSQ_PREP(o, s, f)  GSQ_COMMIT(slot, o)  GSQ_UNPREP(slot)        hand over (called with the lock held; slot < 0 = no room)
 *   GSQ_DLATE(dev, kind, h, al)     destroys for the game: kind 0 = render pass, 1 = pipeline layout; al = its allocator
 *   GSQ_USEC()                       a clock in microseconds
 *   GSQ_VERTEX_OK(layout)           optional: 1 = this pipeline layout lets the vertex stage read set 1, binding 34. With it the vertex shader is
 *                                    changed only if the pixel shader reads that buffer (so it is bound at every draw of the pipeline) and the vertex
 *                                    shader may: it does already, or the layout says so. Else the pixel shaders drop the triangles, as for a
 *                                    vertex shader that is not understood
 *   GSQ_MARK(on)                    optional, called with the lock held: 1 = compiling starts, 0 = nothing is left to compile. The includer
 *                                    keeps a file meanwhile: a driver that crashes on these shaders leaves it, and after 2 (PC) or 3 (Android)
 *                                    such starts the feature stays off for that version */
#ifndef GUNQUEUE_H
#define GUNQUEUE_H
#ifndef GSQ_MARK
#define GSQ_MARK(on) ((void)0)
#endif
typedef unsigned long long gs_q;
typedef unsigned char gs_b;
typedef struct GsJob { struct GsJob *next; void *dev; gs_q cache, o, rp, layout; gs_b *ci; gs_u *pw, *vw; gs_u pn, vn; int j, vj, dead; } GsJob;
typedef struct GsLate { struct GsLate *next; void *dev; gs_q h; const void *al; int kind; } GsLate;
typedef struct { volatile gs_q h; gs_u * volatile w; volatile gs_u n; volatile int gun; } GsWords;
#ifndef GSQ_WORDS
#define GSQ_WORDS 16384     /* the game keeps thousands of vertex shaders */
#endif
typedef struct {
  GsJob * volatile head, * volatile run; volatile int thread;
  volatile gs_u jobs, done, failed, byvertex, inplace, unknown, dropped, full, guns, ms;     /* unknown: sType of the last part not understood */
  GsWords words[GSQ_WORDS]; volatile gs_u kept, peak;                /* copies there now, most at once */
  GsLate * volatile late; volatile gs_u nlate;                       /* waiting to be destroyed; how many there were in all */
  volatile int busy, marked;                                         /* builds running now, the marker is set */
} GSQ;
GSQ_LINK GSQ GSQ_S;
#define GSQ_PTR(p, off) (*(gs_b **)((gs_b *)(p) + (off)))
#define GSQ_U32(p, off) (*(gs_u *)((gs_b *)(p) + (off)))
#define GSQ_U64(p, off) (*(gs_q *)((gs_b *)(p) + (off)))

/* ---- copy of a VkGraphicsPipelineCreateInfo with everything it points to: first run without memory = size only ---- */
typedef struct { gs_b *b; gs_u o, bad; } GsClone;
static void gsq_copy(gs_b *d, const gs_b *s, gs_u n) { gs_u i; for (i = 0; i < n; i++) d[i] = s[i]; }
static gs_b *gsq_put(GsClone *k, const gs_b *s, gs_u n) {
  gs_u o = k->o; k->o = (o + n + 7) & ~7u;
  if (!k->b) return 0;
  gsq_copy(k->b + o, s, n); return k->b + o;
}
static void gsq_arr(GsClone *k, const gs_b *s, gs_b *d, gs_u off, gs_u bytes) {      /* the array s + off points to */
  gs_b *q; if (!GSQ_PTR(s, off)) return;
  q = gsq_put(k, GSQ_PTR(s, off), bytes); if (d) GSQ_PTR(d, off) = q;
}
static void gsq_next(GsClone *k, const gs_b *s, gs_b *d) {                           /* the pNext chain of s */
  gs_b *p = GSQ_PTR(s, 8), *last = d;
  if (d) GSQ_PTR(d, 8) = 0;
  for (; p; p = GSQ_PTR(p, 8)) {
    gs_u t = GSQ_U32(p, 0), n = 0; gs_b *q;
    if (t == 1000192000u) continue;                                    /* creation feedback: an output, not needed */
    if (t == 1000044002u) n = 40;                                      /* rendering (formats) */
    else if (t == 1000226001u || t == 1000068000u) n = 32;             /* shading rate, robustness */
    else if (t == 1000102001u || t == 1000254001u || t == 1000225001u) n = 24;   /* depth clip, provoking vertex, subgroup size */
    if (!n) { k->bad = t; return; }
    q = gsq_put(k, p, n); if (q) GSQ_PTR(q, 8) = 0;
    if (t == 1000044002u) gsq_arr(k, p, q, 24, 4 * GSQ_U32(p, 20));
    if (last && q) { GSQ_PTR(last, 8) = q; last = q; }
  }
}
static void gsq_part(GsClone *k, const gs_b *ci, gs_b *d, gs_u off, gs_u bytes) {     /* one state struct of the create info */
  gs_b *s = GSQ_PTR(ci, off), *q; if (!s) return;
  q = gsq_put(k, s, bytes); if (d) GSQ_PTR(d, off) = q;
  gsq_next(k, s, q);
  if (off == 32) { gsq_arr(k, s, q, 24, 12 * GSQ_U32(s, 20)); gsq_arr(k, s, q, 40, 16 * GSQ_U32(s, 32)); }        /* vertex input */
  if (off == 56) { gsq_arr(k, s, q, 24, 24 * GSQ_U32(s, 20)); gsq_arr(k, s, q, 40, 16 * GSQ_U32(s, 32)); }        /* viewports */
  if (off == 72) gsq_arr(k, s, q, 32, 4 * ((GSQ_U32(s, 20) + 31) / 32));                                          /* sample mask */
  if (off == 88) gsq_arr(k, s, q, 32, 32 * GSQ_U32(s, 28));                                                       /* blending */
  if (off == 96) gsq_arr(k, s, q, 24, 4 * GSQ_U32(s, 20));                                                        /* dynamic states */
}
static void gsq_walk(GsClone *k, const gs_b *ci) {
  gs_b *d = gsq_put(k, ci, 144), *ss = GSQ_PTR(ci, 24), *ds; gs_u j, sc = GSQ_U32(ci, 20);
  gsq_next(k, ci, d);
  ds = gsq_put(k, ss, 48 * sc); if (d) GSQ_PTR(d, 24) = ds;
  for (j = 0; j < sc; j++) {
    gs_b *s = ss + 48 * j, *q = ds ? ds + 48 * j : 0, *nm = GSQ_PTR(s, 32), *sp = GSQ_PTR(s, 40), *z; gs_u n = 0;
    gsq_next(k, s, q);
    while (nm[n]) n++;
    gsq_arr(k, s, q, 32, n + 1);
    if (!sp) continue;
    z = gsq_put(k, sp, 32); if (q) GSQ_PTR(q, 40) = z;                                /* specialization: entries of 16 bytes, data */
    gsq_arr(k, sp, z, 8, 16 * GSQ_U32(sp, 0)); gsq_arr(k, sp, z, 24, (gs_u)GSQ_U64(sp, 16));
  }
  gsq_part(k, ci, d, 32, 48); gsq_part(k, ci, d, 40, 32); gsq_part(k, ci, d, 48, 24); gsq_part(k, ci, d, 56, 48); gsq_part(k, ci, d, 64, 64);
  gsq_part(k, ci, d, 72, 48); gsq_part(k, ci, d, 80, 104); gsq_part(k, ci, d, 88, 56); gsq_part(k, ci, d, 96, 32);
}
static gs_b *gsq_clone(const gs_b *ci, gs_u *bad) {
  GsClone k; k.b = 0; k.o = 0; k.bad = 0;
  gsq_walk(&k, ci); *bad = k.bad; if (k.bad) return 0;
  k.b = (gs_b *)GS_ALLOC(k.o); if (!k.b) return 0;
  k.o = 0; gsq_walk(&k, ci); return k.b;
}

/* ---- the code of the shader modules that exist now: vertex shaders and gun pixel shaders ---- */
static gs_u *gsq_dup(const gs_u *w, gs_u n) { gs_u i, *q = (gs_u *)GS_ALLOC(n * 4ul); if (q) for (i = 0; i < n; i++) q[i] = w[i]; return q; }
static void gsq_module(gs_q h, const gs_u *w, gs_u n) {                /* after vkCreateShaderModule, with the game's own code */
  GSQ *S = &GSQ_S; int i, gun = 0; gs_u *q;
  if (!h || !w || n < 6 || n > 250000) return;
  if (gs_candidate(w, n)) { gs_u on = 0; q = gs_make(w, n, GS_BARE, &on); if (!q) return; GS_FREE(q); gun = 1; }
  else if (!gs_isvertex(w, n)) return;
  q = gsq_dup(w, n); if (!q) return;
  GSQ_LOCK();
  for (i = 0; i < GSQ_WORDS; i++) if (!S->words[i].h) { S->words[i].w = q; S->words[i].n = n; S->words[i].gun = gun; S->words[i].h = h; q = 0; S->guns += gun; if (++S->kept > S->peak) S->peak = S->kept; break; }
  if (q) S->full++;
  GSQ_UNLOCK();
  if (q) GS_FREE(q);
}
static void gsq_module_gone(gs_q h) {
  GSQ *S = &GSQ_S; int i; gs_u *q = 0; if (!h) return;
  GSQ_LOCK(); for (i = 0; i < (int)S->peak; i++) if (S->words[i].h == h) { q = S->words[i].w; S->words[i].w = 0; S->words[i].h = 0; S->kept--; break; } GSQ_UNLOCK();
  if (q) GS_FREE(q);
}

/* ---- building ---- */
static void gsq_free(GsJob *b) { if (b->ci) GS_FREE(b->ci); if (b->pw) GS_FREE(b->pw); if (b->vw) GS_FREE(b->vw); GS_FREE(b); }
static gs_q gsq_mk(GsJob *b, int vertex, int mode) {                   /* mode 0 = the game's own code */
  gs_u on = 0, *q = 0; gs_q h = 0; const gs_u *w = vertex ? b->vw : b->pw; gs_u n = vertex ? b->vn : b->pn;
  if (mode) { q = vertex ? gs_vertex(w, n, mode, &on) : gs_make(w, n, mode, &on); if (!q) return 0; w = q; n = on; }
  if (GSQ_MODULE(b->dev, w, n, &h) != 0) h = 0;
  if (q) GS_FREE(q);
  return h;
}
static void gsq_build(GsJob *b) {
  GSQ *S = &GSQ_S; gs_q vm[2], pm[2], np[2]; int k, byv = 0, ok, slot = -1, put = 0; gs_b *st = GSQ_PTR(b->ci, 24); long long t0 = GSQ_USEC();
  vm[0] = vm[1] = pm[0] = pm[1] = np[0] = np[1] = 0;
  GSQ_LOCK(); S->busy++; if (!S->marked) { S->marked = 1; GSQ_MARK(1); } GSQ_UNLOCK();
  if (b->vw) { vm[0] = gsq_mk(b, 1, GS_SHORT); if (vm[0]) vm[1] = gsq_mk(b, 1, GS_FULL); byv = vm[0] && vm[1]; }
  pm[0] = gsq_mk(b, 0, byv ? GS_BARE : GS_SHORT); if (pm[0]) pm[1] = gsq_mk(b, 0, byv ? 0 : GS_FULL);
  ok = pm[0] && pm[1];
  for (k = 0; ok && k < 2 && !b->dead; k++) {
    GSQ_U64(st, 48 * b->j + 24) = pm[k]; if (byv) GSQ_U64(st, 48 * b->vj + 24) = vm[k];
    if (GSQ_PIPE(b->dev, b->cache, b->ci, &np[k]) != 0) { np[k] = 0; ok = 0; }
  }
  for (k = 0; k < 2; k++) { if (vm[k]) GSQ_DMODULE(b->dev, vm[k]); if (pm[k]) GSQ_DMODULE(b->dev, pm[k]); }
  ok = ok && np[0] && np[1];
  /* the lock is let go once between writing the two handles and showing them, so that no other core sees them half written */
  GSQ_LOCK(); if (ok && !b->dead) slot = GSQ_PREP(b->o, np[0], np[1]); GSQ_UNLOCK();
  GSQ_LOCK();
  if (slot >= 0) { if (b->dead) GSQ_UNPREP(slot); else { GSQ_COMMIT(slot, b->o); put = 1; } }
  if (put) { S->done++; if (byv) S->byvertex++; } else if (b->dead) S->dropped++; else S->failed++;
  S->ms += (gs_u)((GSQ_USEC() - t0) / 1000);
  GSQ_UNLOCK();
  if (!put) for (k = 0; k < 2; k++) if (np[k]) GSQ_DPIPE(b->dev, np[k]);
  /* last: gsq_forget() waits for run = 0, after that the device may be gone */
  GSQ_LOCK();
  if (S->run == b) { S->run = 0; GSQ_WAKE(); }
  if (--S->busy == 0 && !S->head && S->marked) { S->marked = 0; GSQ_MARK(0); }
  GSQ_UNLOCK();
}
/* render passes and layouts the game destroyed while a job still needed them */
static int gsq_needed(gs_q h) {                                        /* with the lock held */
  GSQ *S = &GSQ_S; GsJob *b = S->run;
  if (b && (b->rp == h || b->layout == h)) return 1;
  for (b = S->head; b; b = b->next) if (b->rp == h || b->layout == h) return 1;
  return 0;
}
static void gsq_sweep(void) {
  GSQ *S = &GSQ_S; GsLate *l, *p = 0, *nx;
  GSQ_LOCK();                                                          /* also with an empty list: the other thread may still be destroying */
  for (l = S->late; l; l = nx) {
    nx = l->next; if (gsq_needed(l->h)) { p = l; continue; }
    if (p) p->next = nx; else S->late = nx;
    GSQ_DLATE(l->dev, l->kind, l->h, l->al); GS_FREE(l);
  }
  GSQ_UNLOCK();
}
static void *gsq_thread(void *a) {
  GSQ *S = &GSQ_S; (void)a;
  for (;;) {
    GsJob *b;
    GSQ_LOCK(); while (!S->head) GSQ_WAIT(); b = S->head; S->head = b->next; S->run = b; GSQ_UNLOCK();
    gsq_build(b); gsq_free(b); gsq_sweep();
  }
  return 0;
}
/* after vkCreateGraphicsPipelines, for each pipeline o made from ci */
static void gsq_pipeline(void *dev, gs_q cache, const gs_b *ci, gs_q o) {
  GSQ *S = &GSQ_S; gs_b *st = GSQ_PTR(ci, 24); gs_u j, sc = GSQ_U32(ci, 20), bad = 0; int i, now = 0; GsJob *b;
  if (!S->guns || !o || !st || !sc || sc > 4 || (GSQ_U32(ci, 16) & 0x800)) return;             /* 0x800: pipeline library */
  b = (GsJob *)GS_ALLOC(sizeof(GsJob)); if (!b) return;
  b->j = b->vj = -1;
  GSQ_LOCK();
  for (j = 0; j < sc; j++) {
    gs_q m = GSQ_U64(st, 48 * j + 24); gs_u bit = GSQ_U32(st, 48 * j + 20); if (!m || (bit != 16 && bit != 1)) continue;
    for (i = 0; i < (int)S->peak; i++) if (S->words[i].h == m) {
      if (bit == 16 && S->words[i].gun) { b->pw = gsq_dup(S->words[i].w, S->words[i].n); b->pn = S->words[i].n; b->j = (int)j; }
      if (bit == 1 && !S->words[i].gun && sc == 2) { b->vw = gsq_dup(S->words[i].w, S->words[i].n); b->vn = S->words[i].n; b->vj = (int)j; }
      break;
    }
  }
  GSQ_UNLOCK();
  if (b->j < 0 || !b->pw) { gsq_free(b); return; }
#ifdef GSQ_VERTEX_OK
  if (b->vw && !(gs_readsflags(b->pw, b->pn) && (gs_readsflags(b->vw, b->vn) || GSQ_VERTEX_OK(GSQ_U64(ci, 104))))) { GS_FREE(b->vw); b->vw = 0; b->vj = -1; }
#endif
  b->dev = dev; b->cache = cache; b->o = o; b->layout = GSQ_U64(ci, 104); b->rp = GSQ_U64(ci, 112);
  b->ci = gsq_clone(ci, &bad);
  if (!b->ci) {                                                        /* not understood: build it here, only the stages are copied */
    if (bad) S->unknown = bad;
    b->ci = (gs_b *)GS_ALLOC(144 + 48 * sc); if (!b->ci) { gsq_free(b); return; }
    gsq_copy(b->ci, ci, 144); gsq_copy(b->ci + 144, st, 48 * sc); GSQ_PTR(b->ci, 24) = b->ci + 144; now = 1;
  }
  GSQ_U32(b->ci, 16) &= ~(4u | 0x100u | 0x200u);                       /* no derivative, no "fail if it has to compile" */
  GSQ_U64(b->ci, 128) = 0; GSQ_U32(b->ci, 136) = 0xffffffffu;
  GSQ_LOCK();
  S->jobs++;
  if (!now && !S->thread) S->thread = GSQ_SPAWN(gsq_thread) ? 1 : 2;
  if (S->thread == 2) now = 1;
  if (now) S->inplace++;
  else { if (!S->head) S->head = b; else { GsJob *q = S->head; while (q->next) q = q->next; q->next = b; } GSQ_WAKE(); }
  GSQ_UNLOCK();
  if (now) { gsq_build(b); gsq_free(b); }
}
/* before the game destroys a pipeline, pipeline layout, render pass or pipeline cache; h = 0: the device, everything goes */
static void gsq_forget(gs_q h) {
  GSQ *S = &GSQ_S; GsJob *b, *p = 0, *nx, *gone = 0;
  if (!S->jobs) return;
  GSQ_LOCK();
  for (b = S->head; b; b = nx) {
    nx = b->next;
    if (h && b->cache == h) b->cache = 0;
    if (!h || b->o == h || b->rp == h || b->layout == h) { if (p) p->next = nx; else S->head = nx; b->next = gone; gone = b; S->dropped++; }
    else p = b;
  }
  b = S->run;
  if (b) {
    if (!h || b->o == h) b->dead = 1;
    if (!h || b->rp == h || b->layout == h || b->cache == h) while (S->run == b) GSQ_WAIT();
  }
  if (!S->head && !S->busy && S->marked) { S->marked = 0; GSQ_MARK(0); }
  GSQ_UNLOCK();
  while (gone) { nx = gone->next; gsq_free(gone); gone = nx; }
  gsq_sweep();
}
/* the game destroys a render pass (kind 0) or a pipeline layout (1): 1 = a job still needs it, the thread destroys it later */
static int gsq_late(void *dev, gs_q h, int kind, const void *al) {
  GSQ *S = &GSQ_S; GsLate *l = 0; int used;
  if (!h || !S->jobs) return 0;
  GSQ_LOCK();
  used = gsq_needed(h);
  if (used) { l = (GsLate *)GS_ALLOC(sizeof(GsLate)); if (l) { l->dev = dev; l->h = h; l->kind = kind; l->al = al; l->next = S->late; S->late = l; S->nlate++; } }
  GSQ_UNLOCK();
  if (used && !l) gsq_forget(h);
  return l != 0;
}
#endif
