/* w452run.h: the BO6 steps by plan letter, for both plan runners (runtime/oldmap_tool.c, tools/android/oldmap.c). Include last.
 *   "<letter> <params> <out> <size> <xxh64> <n> <src>..."; W has one source and I two, without the count. */
#ifndef W452RUN_H
#define W452RUN_H
static int w4s_isop(int c) { return c == 'T' || c == 'W' || c == 'I' || c == 'S' || c == 'E' || c == 'B' || c == 'P' || c == 'Q'; }
static int w4s_step(int op, const w4s_u8 *P, unsigned long pn, int ns, W4sIo *io, const char **err) {
    switch (op) {
    case 'T': return w4s_tables(P, pn, ns, io, err);
    case 'W': return w4s_lists(P, pn, ns, io, err);
    case 'I': return w4s_index(P, pn, ns, io, err);
    case 'S': return w4s_surfs(P, pn, ns, io, err);
    case 'E': return w4s_sound(P, pn, ns, io, err);
    case 'B': return w4s_models(P, pn, ns, io, err);
    case 'P': return w4s_fx(P, pn, ns, io, err);
    case 'Q': return w4s_marks(P, pn, ns, io, err);
    }
    *err = "unknown step"; return 0;
}
#endif
