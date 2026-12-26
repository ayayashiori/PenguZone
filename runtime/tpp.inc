/* [tpp] Third person as a match rule (2026-12-16, Luka: "add tpp into the beta branch as gamerule"). Included by main.c; called
 * from the 0.5 s loop. notes/progress/2026-12-16-third-person-rule.md
 *
 * 3.10 has the whole mode: bool dvar c00e244ea59d530e (default 0). Every movement step (0x4741298, server and the client's
 * prediction) copies it into the player's third-person state (ps +0x5174 bit 0), and the camera, the aim and the animation ask
 * 0x451654c, which reads that state. The match scripts read the same dvar (player spawn, gunship, chopper gunner, cruise
 * missile), so it has to be set before the match loads: it is kept set in the menu too.
 * Host and guests predict the same movement, so a guest takes the host's rule (wzmGraphics.lua -> lan:lobby_tpp=<0|1>, -1 =
 * not a guest). Rule off = the dvar is only put back when we had set it. Android: tppTick in tools/android/wzm_android.js. */
volatile int rt_tpp_guest = -1;   /* lan:lobby_tpp: the host's rule while we are its guest */
static void tpp_tick(void) {
    extern uint64_t rt_img_base; extern int rt_setting_int(const char *, const char *, int);
    static int set, nl;
    if (!rt_img_base) return;
    int g = rt_tpp_guest, on = g >= 0 ? g == 1 : rt_setting_int("rules", "third_person", -1) == 1;
    if (!on && !set) return;
    uint8_t *d = dvar_bucket_find(0xc00e244ea59d530eull); if (!d) return;
    char msg[128]; int r = dvar_write(d, on ? "1" : "0", msg, sizeof msg);
    if (r < 0) return;
    set = on;
    if (r == 1 && nl++ < 100) { fprintf(stderr, "[tpp] third person %s%s (%s)\n", on ? "on" : "off", g >= 0 ? " (the host's rule)" : "", msg); fflush(stderr); }
}
