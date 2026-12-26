/* [winterfog] Bots do not see the fog, so the command layer holds their trigger (command bit 0) while nobody they could be shooting at is
 * within the fog's sight range: no living player or bot of another squad inside a cone of 25 degrees around the view. The brain keeps
 * its enemy and moves on it. Used by runtime/lab_offline.c (PC) and tools/android/br_director.c (CModule, no libm); both have
 * brd_alive, brd_maxc, brd_ent before it and define WF_U64 and WF_SIN. range 0 = no fog. br: the team byte ps+0x7bfc is the squad. */
static int wf_blind(WF_U64 ent, int range, int br) {      /* 1 = hold the fire */
    if (range <= 0 || !ent) return 0;
    int id = *(volatile short *)ent; WF_U64 ps, p2; if (id < 0 || id >= brd_maxc() || !brd_alive(id, &ps)) return 0;
    const volatile float *o = (const volatile float *)(ps + 0x40); float yaw = *(const volatile float *)(ps + 0x2d0) * 0.0174533f, r = (float)range;
    float dx = WF_SIN(yaw + 1.5707963f), dy = WF_SIN(yaw); int team = *(const volatile unsigned char *)(ps + 0x7bfc);
    for (int j = 0, n = brd_maxc(); j < n; j++) {
        if (j == id || !brd_alive(j, &p2)) continue;
        if (br && *(const volatile unsigned char *)(p2 + 0x7bfc) == team) continue;
        const volatile float *q = (const volatile float *)(p2 + 0x40); float x = q[0] - o[0], y = q[1] - o[1], z = q[2] - o[2], h = x * x + y * y, al = x * dx + y * dy;
        if (h + z * z > r * r) continue;
        if (h < 250.f * 250.f || (al > 0.f && al * al > 0.8214f * h)) return 0;      /* right beside it, or in the cone: cos(25)^2 */
    }
    return 1;
}
