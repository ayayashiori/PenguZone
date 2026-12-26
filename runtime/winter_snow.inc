/* [winter] falling snow on the winter Nuketown (Luka, 2026-12-22). Included by lab_offline.c, called on the main thread.
 * The winter zone's copy of vfx_hhat_dust_motes_constant is edited into a box of falling flakes (winter/snowfx.py). Once a
 * second it is placed around the local player (0x2560248: lc, &def, time, origin, axis 3x3, the call the Android flashlight
 * test uses) and each placement is ended after 8 s (0x12af178: fx system, handle; checks the handle's generation). */
#include "winter_lights.h"
/* the strings of lights: each lamp is one placement of a bulb flare (three of the map's flares, recoloured in the zone); a
 * placement lasts about 10 s, so every lamp is placed again after 8 s and the old one ended a second later. A few per frame. */
static void winter_lights_tick(Ctx *c, uint64_t sys, int time, int reset) {
    enum { MAXN = 600 }; static float pos[MAXN][4]; static int N;
    static struct { int h, old; uint32_t t; } lamp[MAXN]; static uint64_t def[3]; static int loaded, said; static unsigned at;
    if (reset) { memset(lamp, 0, sizeof lamp); loaded = 0; return; }
    if (!loaded) {
        N = (int)(sizeof winter_lights / sizeof *winter_lights); if (N > MAXN) N = MAXN; memcpy(pos, winter_lights, (size_t)N * sizeof pos[0]);
        static const char *const nm[3] = { "vfx/iw8_mp/level/hardhat/vfx_hhat_bulb_lensflare.vfx", "vfx/iw8_mp/level/hardhat/vfx_hhat_bulb_big_lensflare.vfx",
                                           "vfx/iw8_mp/level/hardhat/vfx_hhat_square_lensflare.vfx" };
        for (int i = 0; i < 3; i++) { def[i] = 0; lab_call(c, 0x255ee8c, (uint64_t)(uintptr_t)nm[i], (uint64_t)(uintptr_t)&def[i], 0, 0); }
        loaded = 1; fprintf(stderr, "[winter] lights: %d lamps, effects %d %d %d\n", N, def[0] != 0, def[1] != 0, def[2] != 0); fflush(stderr);
    }
    static float org[4], ax[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; uint32_t now = (uint32_t)lab_now_ms();
    for (int k = 0, n = 0; k < N && n < 12; k++) {
        unsigned i = (at + k) % (unsigned)N; int q = (int)pos[i][3]; if (q < 0 || q > 2) continue;
        if (lamp[i].old && now - lamp[i].t > 1000) { if (sys) lab_call(c, 0x12af178, sys, (uint32_t)lamp[i].old, 0, 0); lamp[i].old = 0; }
        if (!def[q] || (lamp[i].t && now - lamp[i].t < 8000)) continue;
        for (int j = 0; j < 3; j++) org[j] = pos[i][j];
        lamp[i].old = lamp[i].h; lamp[i].t = now ? now : 1; n++;
        lamp[i].h = (int)lab_call6(c, 0x2560248, 0, (uint64_t)(uintptr_t)&def[q], (uint32_t)time, (uint64_t)(uintptr_t)org, (uint64_t)(uintptr_t)ax, 0);
        if (said < 3) { said++; fprintf(stderr, "[winter] lamp %u placed, handle %d\n", i, lamp[i].h); fflush(stderr); }
        if (n == 12) at = i + 1;
    }
}

static void winter_snow_tick(Ctx *c) {
    extern int rt_in_frontend(void); extern volatile int lab_nk_live;
    static struct { int h; uint32_t t; } ring[12]; static unsigned pos; static uint32_t next; static uint64_t def; static int last_time, said;
    if (lab_nk_live != 2 || rt_in_frontend()) { def = 0; memset(ring, 0, sizeof ring); last_time = 0; winter_lights_tick(c, 0, 0, 1); return; }   /* the effect goes with the map's zone */
    uint32_t now = (uint32_t)lab_now_ms();
    uint64_t cgs = BR_RD64(IMG(0x5657898)); if (!cgs) return;
    uint64_t cg = BR_RD64(cgs); if (!cg) return;
    int time = (int)BR_RD32(cg + 0x1439d8); if (time <= 0) return;
    if (time < last_time) { def = 0; memset(ring, 0, sizeof ring); winter_lights_tick(c, 0, 0, 1); }   /* another match */
    last_time = time;
    uint64_t sys = BR_RD64(IMG(0x5658758)); if (sys) sys = BR_RD64(sys);
    winter_lights_tick(c, sys, time, 0);
    if ((int32_t)(now - next) < 0) return; next = now + 1000;
    uint64_t all = BR_RD64(IMG(0x56579d0)); if (!all) return;
    uint64_t ent = BR_RD64(all); if (!ent) return;
    uint64_t ps = BR_RD64(ent + 0x168); if (!ps) return;
    if (!def) {
        static const char name[] = "vfx/iw8_mp/level/hardhat/vfx_hhat_dust_motes_constant.vfx"; static volatile uint64_t slot; slot = 0;
        lab_call(c, 0x255ee8c, (uint64_t)(uintptr_t)name, (uint64_t)(uintptr_t)&slot, 0, 0); def = slot;
        if (said < 3) { said++; fprintf(stderr, "[winter] snow effect %s\n", def ? "loaded" : "NOT found"); fflush(stderr); }
        if (!def) { next = now + 10000; return; }
    }
    static float org[4], ax[12] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; static uint64_t dslot; dslot = def;
    for (int i = 0; i < 3; i++) org[i] = *(volatile float *)(uintptr_t)(ps + 0x40 + 4 * i);
    for (unsigned i = 0; i < 12; i++) if (ring[i].h && now - ring[i].t > 8000) { if (sys) lab_call(c, 0x12af178, sys, (uint32_t)ring[i].h, 0, 0); ring[i].h = 0; }
    int h = (int)lab_call6(c, 0x2560248, 0, (uint64_t)(uintptr_t)&dslot, (uint32_t)time, (uint64_t)(uintptr_t)org, (uint64_t)(uintptr_t)ax, 0);
    ring[pos].h = h; ring[pos].t = now; pos = (pos + 1) % 12;
    if (said < 6) { said++; fprintf(stderr, "[winter] snow placed at %.0f %.0f %.0f, handle %d\n", org[0], org[1], org[2], h); fflush(stderr); }
}
