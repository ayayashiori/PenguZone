/* [omni] Omnimovement as a match rule (2026-12-15, Luka: "build the omnimovement from 4.0.0, make it a new rule set inside
 * the game rules"). Included by main.c; called from the 0.5 s loop. notes/progress/2026-12-15-omnimovement.md
 *
 * 3.10 carries most of it, switched off:
 *  - Sprint, tactical sprint and slide in every direction: byte +0x240 of the suit (asset type 0x5b, the player's movement
 *    definition). The sprint start / continue checks (0x4582310, 0x4584980, 0x4584b58) then compare the stick's magnitude
 *    with the sprint threshold instead of the forward part, the strafe slow-down is skipped while sprinting (0x45866a0),
 *    and the animation code reads the same byte. A slide needs a sprint and nothing else about the direction.
 *  - Dive to prone (0x441f444..0x4421100) keeps the direction of the velocity; only its start check (0x441f558) wants the
 *    player to move within 45 degrees of the view. Bool dvar ea6e9aa9400563da (default 1) is that check.
 *  - Slide push: for the first moments of a slide (suit +0x19c ms after ps +0x5b0) the slide step 0x4596524 overwrites the
 *    stick with "fully forward", which bent a sideways slide from 90 to 40 degrees and cost most of its push (recorded
 *    2026-12-15). omni_slide_hook turns that forced input to the direction the player really moves in.
 * The client predicts the movement with the same code, so host and guests must agree: a guest takes the host's rule
 * (wzmGraphics.lua, lobby settings -> lan:lobby_move=<0|1>, -1 = not a guest).
 *  - Prone: the view turns at most 85 degrees against the body, in the dive (ps +0x1c bit 0x10) 180. omni_prone_hook lets the
 *    180 count for every prone player, so the aim turns all the way round while lying. How the body lies then (back, sides) is
 *    in omni_clips.inc, with the 4.0.0 animations.
 *
 * Suit pointers: 192 slots at img+0xecb2288 (cleared by 0x4502654, set by 0x4502688). They change when the assets are
 * loaded again, so the table is walked each time; a suit is only put back while it is in the table. The table is empty for a
 * moment between a match and the menu while the suits stay in memory with our byte, so what we changed is remembered until it
 * is put back (test f4: the match after one with the rule still had sideways sprint). */
enum { OMNI_SUITS = 192, OMNI_ANYDIR = 0x240 };
/* Android compiles this file too (tools/android/omni/omni_android.c): there rt_call goes straight to the game's original
 * function, so a hook never meets itself and needs no thread variable. */
#ifndef OMNI_INSIDE
#define OMNI_INSIDE static __thread int inside
#endif
volatile int rt_omni_guest = -1;   /* lan:lobby_move: the host's rule while we are its guest */
static volatile int omni_on, omni_lying;   /* omni_lying: the poses for lying on the back and sides are in use (omni_clips.inc) */
/* rt_fn_hook 0x4596524: slide step(pm x0, pml x1), run on the server and in the client's prediction. Runs the original, then
 * turns the forced forward input to the current horizontal velocity. Only the player state and the command are read, so
 * host and client come to the same result. */
int omni_slide_hook(Ctx *c) {
    OMNI_INSIDE;
    if (inside || !omni_on) return 0;
    uint64_t pm = c->x[0], pml = c->x[1], lr = c->x[30], sv[31]; memcpy(sv, c->x, sizeof sv);
    inside = 1; rt_call(c, IMG(0x4596524)); inside = 0;
    memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr;
    uint64_t ps = *(uint64_t *)HP(pm + 8); if (!ps) return 1;
    int8_t *fm = (int8_t *)HP(pm + 0x104), *rm = (int8_t *)HP(pm + 0x105);
    if (*fm != 127 || !(*(uint8_t *)HP(ps + 0x1c) & 2)) return 1;             /* not sliding */
    uint64_t suit = *(uint64_t *)HP(IMG(0xecb2288) + 8 * (uint64_t)(*(uint32_t *)HP(ps + 0x528) % OMNI_SUITS)); if (!suit) return 1;
    int t = *(int32_t *)HP(pm + 0x28) - *(int32_t *)HP(ps + 0x5b0);
    if (t < 0 || t > *(int32_t *)HP(suit + 0x19c)) return 1;                  /* the forced push is over */
    const float *v = (const float *)HP(ps + 0x4c);
    if (v[0] * v[0] + v[1] * v[1] < 100.0f) return 1;
    double a = __builtin_atan2(v[1], v[0]) - *(const float *)HP(ps + 0x2d0) * 0.017453292519943295;   /* 0 forward, + left */
    /* The game speeds a slide up only along the view's forward axis: a sideways slide got no push, a diagonal one was pulled
     * to the front (13 degrees, test t6). So turn the axes of this movement step (pml +0 forward, +0xc right, made anew each
     * step) to the movement and keep the full forward input: every direction gets the push a forward slide gets. */
    float *ax = (float *)HP(pml); double y = *(const float *)HP(ps + 0x2d0) * 0.017453292519943295, n = __builtin_sqrt(ax[0] * ax[0] + ax[1] * ax[1]);
    static int said; int ok = n > 0.05 && n < 1.01 && (ax[0] * __builtin_cos(y) + ax[1] * __builtin_sin(y)) / n > 0.98 && ax[3] * __builtin_sin(y) - ax[4] * __builtin_cos(y) > 0.98;
    if (!said) { said = 1; fprintf(stderr, "[omni] slide axes %s: forward %.3f %.3f %.3f right %.3f %.3f %.3f yaw %.1f\n", ok ? "turned to the movement" : "NOT as expected, only the input is turned", ax[0], ax[1], ax[2], ax[3], ax[4], ax[5], y * 57.29577951308232); fflush(stderr); }
    if (ok) {
        double q = __builtin_atan2(v[1], v[0]), cq = __builtin_cos(q), sq = __builtin_sin(q);
        ax[0] = (float)(n * cq); ax[1] = (float)(n * sq); ax[3] = (float)sq; ax[4] = (float)-cq; *rm = 0;
        return 1;
    }
    *fm = (int8_t)__builtin_lrint(127.0 * __builtin_cos(a)); *rm = (int8_t)-__builtin_lrint(127.0 * __builtin_sin(a));
    return 1;
}
/* What the turning on the spot remembers for each player state: a place of its own for every player (up to 200 on the server, and
 * the client's own copies). It was 8 places for all, emptied when the 9th standing player came: with more than 8 standing still,
 * the legs forgot in every frame that they were turning and stopped 60 degrees off. Players are worked on by several threads: a place is
 * taken with a compare-and-swap, afterwards only its player's thread writes to it. All 16 places from the hash on in use by others
 * (old matches): the one not used for longest goes (level time, so one from an older match may stay a little longer). */
typedef struct { uint64_t ps; uint32_t t; int turn; } OmLeg;
static OmLeg om_leg[1024];
static OmLeg *om_leg_of(uint64_t ps, uint32_t now) {
    unsigned h = (unsigned)((ps >> 3) * 0x9E3779B97F4A7C15ull >> 54), old = h; uint32_t age = 0;
    for (unsigned i = 0; i < 16; i++) {
        OmLeg *e = &om_leg[(h + i) & 1023]; uint64_t p = __atomic_load_n(&e->ps, __ATOMIC_ACQUIRE);
        if (p == ps || (!p && __sync_bool_compare_and_swap(&e->ps, 0, ps)) || __atomic_load_n(&e->ps, __ATOMIC_ACQUIRE) == ps) return e;
        if (now - e->t >= age) { age = now - e->t; old = (h + i) & 1023; }
    }
    OmLeg *e = &om_leg[old]; e->turn = 0; e->t = now; __atomic_store_n(&e->ps, ps, __ATOMIC_RELEASE); return e;
}
/* rt_fn_hook 0x455f720: direction of the player's body for the animation (pm x0). ps +0x1f0 is that direction in the world, 256
 * steps. With byte +0x240 the game draws the body from the finer copy ps +0x1f4 (0..360 degrees on 16 bits) instead, clears it
 * at the start of this function and fills it only for walking and sprinting: in slides and dives the body stood at 0, facing
 * north whatever the view (test h3). 3.10 never sets the byte, so nobody noticed. Fill it there too. */
int omni_body_hook(Ctx *c) {
    OMNI_INSIDE;
    if (inside || !omni_on) return 0;
    uint64_t pm = c->x[0], lr = c->x[30], sv[31]; memcpy(sv, c->x, sizeof sv);
    inside = 1; rt_call(c, IMG(0x455f720)); inside = 0;
    memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr;
    uint64_t ps = *(uint64_t *)HP(pm + 8); if (!ps || *(uint32_t *)HP(ps + 0x200) != 0x7ff) return 1;   /* 0x7ff: the function did its work */
    uint32_t *fine = (uint32_t *)HP(ps + 0x1f4); int lie = omni_on && (*(uint32_t *)HP(ps + 0x18) & 1);   /* prone: the body is drawn facing the view, also without the 4.0.0 clips */
    int upright = !lie && !(*(uint32_t *)HP(ps + 0x1c) & 0x12);   /* standing, walking, sprinting: not sliding (bit 1) or diving (0x10) */
    if (*fine && !lie && !upright) return 1;
    uint64_t suit = *(uint64_t *)HP(IMG(0xecb2288) + 8 * (uint64_t)(*(uint32_t *)HP(ps + 0x528) % OMNI_SUITS)); if (!suit || !*(uint8_t *)HP(suit + OMNI_ANYDIR)) return 1;
    double dir = (*(uint32_t *)HP(ps + 0x1f0) & 255) * 1.40625, yaw = *(const float *)HP(ps + 0x2d0), d = yaw - dir;
    if (lie) { *(uint32_t *)HP(ps + 0x1f0) = (uint32_t)__builtin_lrint(yaw / 1.40625) & 255; d = 0; }   /* the prone poses are made around the aim: no turning steps */
    if (upright) {
        d = 0;   /* the body faces the view, as 3.10 draws it (Luka 2026-12-22: the torso turned late, behind the legs; see omni_angles_hook) */
        /* Standing still, the game no longer turns the legs (+0x1f0) with the suit byte: in third person the hips stayed where the
         * last run ended and the upper body twisted up to 90 degrees against them. Turn them in place as 3.10 does: once the view is
         * 60 degrees away, they follow it at 240 degrees a second (measured on the Ally 2026-12-22, rule off: about 210). */
        const float *v = (const float *)HP(ps + 0x4c);
        if (v[0] * v[0] + v[1] * v[1] < 30.f * 30.f) {
            uint32_t now = *(uint32_t *)HP(ps); OmLeg *l = om_leg_of(ps, now);
            uint32_t dt = l->t ? now - l->t : 0; if (dt > 100) dt = 100;
            l->t = now;
            double g = yaw - dir; g -= 360.0 * __builtin_floor(g / 360.0 + 0.5);
            if (g > 60 || g < -60) l->turn = 1;
            if (l->turn) {
                double step = 0.24 * dt;
                if (g <= step && g >= -step) { dir = yaw; if (g < 3 && g > -3) l->turn = 0; } else dir += g > 0 ? step : -step;
                dir -= 360.0 * __builtin_floor(dir / 360.0);
                *(uint32_t *)HP(ps + 0x1f0) = (*(uint32_t *)HP(ps + 0x1f0) & ~255u) | ((uint32_t)__builtin_lrint(dir / 1.40625) & 255);
            }
            dir = yaw;
        }
    }
    d -= 360.0 * __builtin_floor(d / 360.0 + 0.5); if (d < 1.5 && d > -1.5) dir = yaw;   /* it is the view direction: take it exactly, no steps */
    dir -= 360.0 * __builtin_floor(dir / 360.0);
    *fine = (uint32_t)(dir / 360.0 * 65535.0 + 0.5);
    return 1;
}
/* rt_fn_hook 0x46aa094: the player state's angles for its entity (ps x0, entity state x1, w2, x3), run for every player on the
 * server (0x46aa3f4) and for the own player on the client (0x43ccc40). The entity's angles turn the drawn body: 3.10 gives the view
 * angles (ps +0x2cc..+0x2d4). With suit byte +0x240 it gives yaw = ps +0x1f4 and pitch = roll = 0 instead (0x46aa22c), and +0x1f4
 * is the legs' direction, which follows the view late and in steps: turning, the upper body came after the view and in first
 * person you stood in front of yourself (Luka, 2026-12-22, PC and Android). So with the rule the angles are the view's again, as
 * in 3.10, while standing, walking and sprinting. Slides, dives and lying keep the byte's direction (tested that way, see
 * omni_body_hook). The byte's path is known by its zero pitch and roll and the yaw of +0x1f4; the original's rounding to whole
 * degrees (w2 bit 0) is kept. */
int omni_angles_hook(Ctx *c) {
    OMNI_INSIDE;
    if (inside || !omni_on) return 0;
    uint64_t ps = c->x[0], es = c->x[1], lr = c->x[30], sv[31]; int round = c->x[2] & 1; memcpy(sv, c->x, sizeof sv);
    inside = 1; rt_call(c, IMG(0x46aa094)); inside = 0;
    memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr;
    if (!ps || !es) return 1;
    if ((*(uint32_t *)HP(ps + 0x18) & 1) || (*(uint32_t *)HP(ps + 0x1c) & 0x12)) return 1;   /* prone, slide (bit 1), dive (bit 0x10) */
    uint64_t suit = *(uint64_t *)HP(IMG(0xecb2288) + 8 * (uint64_t)(*(uint32_t *)HP(ps + 0x528) % OMNI_SUITS)); if (!suit || !*(uint8_t *)HP(suit + OMNI_ANYDIR)) return 1;
    float *a = (float *)HP(es + 0x38); const float *v = (const float *)HP(ps + 0x2cc);
    uint32_t p, r; memcpy(&p, &a[0], 4); memcpy(&r, &a[2], 4); if ((p << 1) || (r << 1)) return 1;   /* not the byte's path */
    double fy = (*(uint32_t *)HP(ps + 0x1f4) & 0xffff) * (360.0 / 65536.0), d = a[1] - fy; d -= 360.0 * __builtin_floor(d / 360.0 + 0.5);
    if (d > 1.01 || d < -1.01) return 1;
    { static volatile int n; if (!n++) { fprintf(stderr, "[omni] the body turns with the view: yaw %.1f, was %.1f (legs)\n", v[1], a[1]); fflush(stderr); } }
    for (int i = 0; i < 3; i++) a[i] = round ? (float)(int)v[i] : v[i];
    return 1;
}
/* rt_fn_hook 0x458f308: how far the view may turn against the body while prone (pm x0, ps x1, cmd x2, s0). With ps +0x1c bit 0x10
 * (the dive) the limit is 180 instead of 85 degrees: no limit. Set the bit for this one call. */
int omni_prone_hook(Ctx *c) {
    OMNI_INSIDE;
    if (inside || !omni_on) return 0;
    uint64_t ps = c->x[1], lr = c->x[30], sv[31]; if (!ps || (*(uint32_t *)HP(ps + 0x1c) & 0x10)) return 0;
    memcpy(sv, c->x, sizeof sv); *(uint32_t *)HP(ps + 0x1c) |= 0x10;
    inside = 1; rt_call(c, IMG(0x458f308)); inside = 0;
    *(uint32_t *)HP(ps + 0x1c) &= ~0x10u; memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr;
    return 1;
}
/* rt_fn_hook 0x43c3230: draw one player (client w0, entity x1), on a worker thread. While prone the game pushes the own body 12 units
 * back against the view: lying on the belly that brings the head under the camera, and 3.10 keeps the view within 85 degrees of it.
 * With the view turned towards the feet the same push brings the hips under the camera and they fill the picture. So with the rule the
 * own lying body is drawn with its head under the camera, whichever way it lies (hanging it on the neck or chest fills the picture again). First person only (ps +0x5174 bit 0 = third person,
 * as 0x451654c). Only the drawn position of this frame changes (the game writes it anew every frame), no hit box and no movement.
 * The position (+0x1a8) is read and written with the game's own functions (+0x1a0 and +0x198, scrambled; another pair at every start);
 * +0x17b = it holds 1/4096 steps instead of floats. The head is measured after drawing and used in the next frame. */
static int om_bone(Ctx *c, uint64_t ent, uint32_t name, float *at) {   /* x, y of a bone of this entity, without the world offset */
    uint64_t tab = *(uint64_t *)HP(IMG(0x5658188)), objs = *(uint64_t *)HP(IMG(0x5658190)); int h;
    if (!tab || !objs || (h = *(int16_t *)HP(tab + 2 * *(int16_t *)HP(ent + 0x40))) <= 0 || !(objs = *(uint64_t *)HP(objs))) return 0;
    float out[16] __attribute__((aligned(16))); Ctx t = *c; t.x[0] = ent + 0x178; t.x[1] = objs + 0x178ull * h; t.x[2] = name; t.x[3] = (uint64_t)(uintptr_t)out;
    rt_call(&t, IMG(0x1514574)); if (!(t.x[0] & 1)) return 0;
    at[0] = out[4]; at[1] = out[5]; return 1;
}
static uint64_t om_pose_fn(uint64_t e, int at, int by, uint32_t key) {
    uint64_t k = *(uint64_t *)HP(IMG(key)), f = k ? *(uint64_t *)HP(e + at) ^ (e + by) ^ *(uint32_t *)HP(k) : 0; return f - rt_img_base < 0x5600000 ? f : 0;
}
#if WZM_DEV && defined(_WIN32)
/* development: [debug] torso_log=1 writes torso_log.csv next to wzm.exe while the own body is drawn: the view's yaw, the direction
 * the drawn shoulders and hips face (from the bones of the last drawn pose), the legs' direction ps +0x1f0, +0x1f4. Used to measure
 * how late the torso follows the view (2026-12-22). */
static void om_torso_log(Ctx *c, uint64_t e, uint64_t ps) {
    static int on = -1; static FILE *f; static uint64_t last;
    extern int rt_setting_int(const char *, const char *, int);
    if (on < 0) { on = rt_setting_int("debug", "torso_log", 0) == 1; if (on && (f = fopen("torso_log.csv", "wb"))) fprintf(f, "ms,view,shoulders,hips,legs,fine,third,rule\n"); }
    if (!on || !f) return;
    uint64_t t = GetTickCount64(); if (t - last < 15) return; last = t;
    float l[2], r[2], hl[2], hr[2];
    if (!om_bone(c, e, 0xb6cb016du, l) || !om_bone(c, e, 0x867f812bu, r) || !om_bone(c, e, 0x9eab7f6fu, hl) || !om_bone(c, e, 0x86a6dc79u, hr)) return;
    double sh = __builtin_atan2(r[0] - l[0], -(r[1] - l[1])) * 57.29578, hp = __builtin_atan2(hr[0] - hl[0], -(hr[1] - hl[1])) * 57.29578;
    fprintf(f, "%llu,%.1f,%.1f,%.1f,%.1f,%.1f,%d,%d\n", (unsigned long long)t, *(float *)HP(ps + 0x2d0), sh, hp, (*(uint32_t *)HP(ps + 0x1f0) & 255) * 1.40625,
            (*(uint32_t *)HP(ps + 0x1f4) & 0xffff) * (360.0 / 65536.0), *(uint32_t *)HP(ps + 0x5174) & 1, omni_on);
    static int n; if (++n % 20 == 0) fflush(f);
}
#endif
int omni_draw_hook(Ctx *c) {
    OMNI_INSIDE; static float w, head[2]; static int known; static uint64_t last, prone;
#if WZM_DEV && defined(_WIN32)
    if (!inside && !(uint32_t)c->x[0] && c->x[1]) { uint64_t cg0 = *(uint64_t *)HP(IMG(0x5657898)); if (cg0 && (cg0 = *(uint64_t *)HP(cg0))) {
        uint64_t ps0 = cg0 + 0x107a70; if (*(uint16_t *)HP(c->x[1] + 0x48) == 1 && *(int16_t *)HP(c->x[1] + 0x40) == *(int32_t *)HP(ps0 + 0x2c0)) om_torso_log(c, c->x[1], ps0); } }
#endif
    if (inside || (uint32_t)c->x[0] || (!omni_on && w <= 0)) return 0;
    uint64_t e = c->x[1], cg = *(uint64_t *)HP(IMG(0x5657898)); if (!e || !cg || !(cg = *(uint64_t *)HP(cg))) return 0;
    uint64_t ps = cg + 0x107a70; if (*(uint16_t *)HP(e + 0x48) != 1 || *(int16_t *)HP(e + 0x40) != *(int32_t *)HP(ps + 0x2c0)) return 0;
    uint64_t t = GetTickCount64(); float dt = t - last > 200 ? 0.2f : (float)(t - last) / 1000.0f; last = t;
    int first = !(*(uint32_t *)HP(ps + 0x5174) & 1); if (*(uint32_t *)HP(ps + 0x18) & 1) prone = t;
    int lie = omni_on && first && t - prone < 100;   /* the prediction may be at work on the player state right now */
    w += lie ? dt * 4 : -dt * 5; if (w > 1) w = 1; if (w < 0 || !first) w = 0;
    if (!lie && w <= 0) { known = 0; return 0; }
    uint64_t get = om_pose_fn(e, 0x1a0, 0x198, 0x56580b0), set = om_pose_fn(e, 0x198, 0x1a0, 0x5658240); if (!get || !set) return 0;
    if (known) {
        union { float f[4]; int32_t i[4]; } v = { { 0 } }; int fix = *(uint8_t *)HP(e + 0x17b) != 0; Ctx a = *c; float d2 = 0, n[2];
        a.x[0] = e + 0x1a8; a.x[1] = (uint64_t)(uintptr_t)&v; rt_call(&a, get);
        for (int i = 0; i < 2; i++) {   /* the camera, scrambled with its address */
            uint64_t q = cg + 0x115d10 + 4 * i; uint32_t k = *(uint32_t *)HP(cg + 0x115d78) ^ (uint32_t)q, u = *(uint32_t *)HP(q) ^ k * (k + 2); float cam; memcpy(&cam, &u, 4);
            float at = fix ? (float)v.i[i] / 4096.0f : v.f[i], d = cam - head[i] - at; d2 += d * d; n[i] = at + d * w;
        }
        if (d2 < 2500.0f) {
            for (int i = 0; i < 2; i++) if (fix) v.i[i] = (int32_t)(n[i] * 4096.0f); else v.f[i] = n[i];
            a = *c; a.x[0] = (uint64_t)(uintptr_t)&v; a.x[1] = e + 0x1a8; rt_call(&a, set);
        }
    }
    uint64_t lr = c->x[30], sv[31]; float b[2], o[2]; memcpy(sv, c->x, sizeof sv);
    inside = 1; rt_call(c, IMG(0x43c3230));
    if (om_bone(c, e, 0x119cd9b0u /* j_head */, b) && om_bone(c, e, 0xa74295eeu /* tag_origin */, o)) {
        float x = b[0] - o[0], y = b[1] - o[1], s = known && dt < 0.1f ? dt * 10 : 1;
        if (x * x + y * y < 900.0f) { head[0] += (x - head[0]) * s; head[1] += (y - head[1]) * s; known = 1; }
    }
    inside = 0; memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr;
    return 1;
}
/* [moremodes] DMZ plays with MWII's movement instead of 3.10's (2026-12-18, Luka: "for dmz, make the movement just like
 * MWII"): other values in every suit while the match is DMZ, the suits' own values back afterwards; Omnimovement is off
 * there. Host and guest predict with the same suit, so a guest gets lan:lobby_move=2 from its host. */
#ifdef __ANDROID__   /* the phone does this in wzm_android.js (mwTick) */
static int mw_want(void) { return 0; }
static void mw_tick(void) {}
#else
static int mw_want(void) { extern int rt_dmz_exfil_n; int g = rt_omni_guest; return g >= 0 ? g == 2 : rt_dmz_exfil_n > 0; }
/* The values are Warzone Mobile 2.6.1's (2023-06-21, MWII Season 4): its iw9_defaultsuit_mp next to 3.10's differs only in the
 * slide; run, sprint, dive and jump numbers are the same. 3.10 -> 2.6.1 (here / in 2.6.1's shorter struct):
 *  +0x180/+0x150 bytes 01 00 01 01 -> 01 00 00 01, +0x184/+0x154 01 01 01 01 -> 0: crouch and jump no longer end a slide
 *  +0x190/+0x160 slide length 690 -> 800 ms, +0x1a0, +0x1a4 slide speed 2.11, 2.09 -> 1.8, 1.9, +0x1a8 friction 0.245 -> 0.26
 *  +0xe4 750 -> 0: the sprint factor for 750 ms after a slide is new in 3.10 (+0xe8, the jump slowdown switch, is new too, but
 *  how 2.6.1 handled jumps in a row is not known, so it stays). The same table is MW_TAB in wzm_android.js. */
static const struct { uint32_t off, val; } mw_tab[] = { { 0x180, 0x01000001 }, { 0x184, 0 }, { 0x190, 800 }, { 0x1a0, 0x3fe66666 },
    { 0x1a4, 0x3ff33333 }, { 0x1a8, 0x3e851eb8 }, { 0xe4, 0 } };
#define mw_n (int)(sizeof mw_tab / sizeof mw_tab[0])
static void mw_tick(void) {
    extern uint64_t rt_img_base;
    static struct { uint64_t s, id; uint32_t old[sizeof mw_tab / sizeof mw_tab[0]]; } ch[OMNI_SUITS]; static int nch, last;
    int on = mw_want(); if (!on && !nch) { last = 0; return; }
    const volatile uint64_t *tab = (const volatile uint64_t *)(uintptr_t)(rt_img_base + 0xecb2288); int set = 0, back = 0;
    if (!on) {
        for (int k = 0; k < nch; k++) {
            if (IsBadWritePtr((void *)(uintptr_t)ch[k].s, 0x400) || *(volatile uint64_t *)(uintptr_t)ch[k].s != ch[k].id) continue;
            for (int i = 0; i < mw_n; i++) { volatile uint32_t *w = (volatile uint32_t *)(uintptr_t)(ch[k].s + mw_tab[i].off); if (*w == mw_tab[i].val) *w = ch[k].old[i]; }
            back++;
        }
        nch = 0;
    } else for (int i = 0; i < OMNI_SUITS; i++) {
        uint64_t s = tab[i]; if (!s || IsBadWritePtr((void *)(uintptr_t)s, 0x400)) continue;
        uint64_t id = *(volatile uint64_t *)(uintptr_t)s; int k = 0; while (k < nch && ch[k].s != s) k++;
        if (k < nch && ch[k].id == id) continue;   /* done (or another suit of the same definition) */
        if (k == nch) { if (nch == OMNI_SUITS) break; nch++; }
        ch[k].s = s; ch[k].id = id; set++;
        for (int j = 0; j < mw_n; j++) { volatile uint32_t *w = (volatile uint32_t *)(uintptr_t)(s + mw_tab[j].off); ch[k].old[j] = *w; *w = mw_tab[j].val; }
    }
    static int nl;
    if ((on != last || set || back) && nl++ < 60) { fprintf(stderr, "[omni] MWII movement %s: %d suits set, %d put back\n", on ? "on" : "off", set, back); fflush(stderr); }
    last = on;
}
#endif
static void omni_tick(void) {
    extern uint64_t rt_img_base; extern int rt_setting_int(const char *, const char *, int);
    static struct { uint64_t s, id; } changed[4 * OMNI_SUITS];   /* suits whose byte we set (it was 0), id = first 8 bytes */
    static int nchanged, last = -1, dive_off;
    if (!rt_img_base) return;
    mw_tick();
    int g = rt_omni_guest, on = !mw_want() && (g >= 0 ? g == 1 : rt_setting_int("rules", "movement", -1) == 1);
    omni_on = on;
    if (!on && !nchanged && !dive_off) { last = last < 0 ? last : 0; return; }
    const volatile uint64_t *tab = (const volatile uint64_t *)(uintptr_t)(rt_img_base + 0xecb2288);
    int seen = 0, set = 0, back = 0;
    for (int i = 0; i < OMNI_SUITS; i++) {
        uint64_t s = tab[i]; if (!s || IsBadReadPtr((void *)(uintptr_t)s, OMNI_ANYDIR + 1)) continue;
        int dup = 0; for (int k = 0; k < i && !dup; k++) dup = tab[k] == s;
        if (dup) continue;
        seen++;
        volatile uint8_t *b = (volatile uint8_t *)(uintptr_t)(s + OMNI_ANYDIR);
        uint64_t id = *(volatile uint64_t *)(uintptr_t)s; int k = 0; while (k < nchanged && changed[k].s != s) k++;
        if (on) {
            if (*b || (k == nchanged && nchanged == 4 * OMNI_SUITS)) continue;
            changed[k].s = s; changed[k].id = id; if (k == nchanged) nchanged++;
            *b = 1; set++;
        } else if (k < nchanged) {
            if (changed[k].id == id && *b == 1) { *b = 0; back++; }
            changed[k] = changed[--nchanged];
        }
    }
    uint8_t *d = dvar_bucket_find(0xea6e9aa9400563daull); char msg[128] = "not registered"; int dw = 0;
    if (d && on) { dw = dvar_write(d, "0", msg, sizeof msg); if (dw == 1) dive_off = 1; }
    else if (d && dive_off) { dw = dvar_write(d, "1", msg, sizeof msg); dive_off = 0; }
    static int nl;
    if ((on != last || set || back || dw == 1) && nl++ < 100) {
        fprintf(stderr, "[omni] omnimovement %s%s: %d suits, %d set, %d put back, dive direction check %s\n", on ? "on" : "off",
                g >= 0 ? " (the host's rule)" : "", seen, set, back, msg); fflush(stderr);
    }
    last = on;
}
#if WZM_DEV && defined(_WIN32)
/* development: [debug] move_log=1 writes the host player's movement to move_log.csv every 16 ms while in a match (server
 * copy of the player state): ms, position, speed, angle of the velocity against the view (0 forward, 90 left, 180 back),
 * sprint / slide / dive / on the ground, the raw flag words, the view direction. move_poke.txt next to wzm.exe: lines "<hex offset> <hex value>
 * [<hex mask>]" are written into that player state every tick (read again every 0.5 s), e.g. the third-person state. */
static DWORD WINAPI omni_log_thread(LPVOID a) {
    (void)a; extern uint64_t rt_img_base; extern int rt_in_frontend(void);
    FILE *f = fopen("move_log.csv", "wb"); if (!f) return 0;
    fprintf(f, "ms,x,y,z,speed,vz,dir,sprint,slide,dive,ground,f18,f1c,yaw,dive_t\n");
    uint64_t last = 0; int flush = 0;
    for (;;) {
        Sleep(16);
        if (!rt_img_base || rt_in_frontend()) { if (flush) { fflush(f); flush = 0; } continue; }
        #define OM_RD(p) (!IsBadReadPtr((void *)(uintptr_t)(p), 8) ? *(volatile uint64_t *)(uintptr_t)(p) : 0)
        uint64_t e = OM_RD(rt_img_base + 0x56579d0); if (e) e = OM_RD(e);
        uint64_t ps = e ? OM_RD(e + 0x168) : 0;
        #undef OM_RD
        if (!ps || IsBadReadPtr((void *)(uintptr_t)ps, 0x700)) continue;
        { static struct { unsigned o, v, m; } pk[16]; static int npk; static uint64_t tp;
          if (GetTickCount64() - tp > 500) { tp = GetTickCount64(); npk = 0; FILE *t = fopen("move_poke.txt", "rb"); char l[120];
              if (t) { while (npk < 16 && fgets(l, sizeof l, t)) { pk[npk].m = ~0u; if (sscanf(l, "%x %x %x", &pk[npk].o, &pk[npk].v, &pk[npk].m) >= 2 && pk[npk].o < 0x8000) npk++; } fclose(t); } }
          for (int i = 0; i < npk; i++) { volatile uint32_t *w = (volatile uint32_t *)(uintptr_t)(ps + (pk[i].o & ~3u)); if (!IsBadWritePtr((void *)w, 4)) *w = (*w & ~pk[i].m) | (pk[i].v & pk[i].m); } }
        const volatile float *o = (const volatile float *)(uintptr_t)(ps + 0x40), *v = (const volatile float *)(uintptr_t)(ps + 0x4c);
        const volatile uint32_t *fl = (const volatile uint32_t *)(uintptr_t)(ps + 0x18);
        float sp = (float)__builtin_sqrt(v[0] * v[0] + v[1] * v[1]);
        float d = sp > 1 ? (float)(__builtin_atan2(v[1], v[0]) * 57.29578) - *(volatile float *)(uintptr_t)(ps + 0x2d0) : 0;
        while (d > 180) d -= 360; while (d <= -180) d += 360;
        fprintf(f, "%llu,%.1f,%.1f,%.1f,%.0f,%.0f,%.0f,%d,%d,%d,%d,%x,%x,%.1f,%d\n", (unsigned long long)GetTickCount64(), o[0], o[1], o[2], sp, v[2], d,
                fl[0] >> 23 & 1, fl[1] >> 1 & 1, fl[1] >> 4 & 1, *(volatile uint16_t *)(uintptr_t)(ps + 0x3aa) != 0x7ff, fl[0], fl[1], (double)*(volatile float *)(uintptr_t)(ps + 0x2d0), *(volatile int32_t *)(uintptr_t)(ps + 0x6c8));
        flush = 1; if (GetTickCount64() - last > 500) { last = GetTickCount64(); fflush(f); }
    }
}
static void omni_log_start(void) {
    extern int rt_setting_int(const char *, const char *, int); static int done;
    if (!done && rt_setting_int("debug", "move_log", 0) == 1) { HANDLE t = CreateThread(NULL, 0, omni_log_thread, NULL, 0, NULL); if (t) CloseHandle(t); done = 1; }
}
#else
static void omni_log_start(void) {}
#endif
