/* [helmetcam] Helmet camera + video recording (2026-12-18, Luka: "a shortcut that records a video from the helmet camera so i can get
 * some cinematic shots", "it should run parallel to the normal in game view"; internal use, Windows only). Included by main.c after
 * omni.inc and tpp.inc. F9 ([record] key) or View + RB on a controller starts and stops it in a match; the MP4 goes to
 * Videos\WZM Recomp (record.c). notes/progress/2026-12-18-helmet-camera.md
 *
 * Two views: the main loop draws a frame with 0x209f754 (called at 0x144b1c4). While recording, hc_scr_hook calls it a second time
 * after the normal one, [record] fps times a second. No game time passes between the two (as in a paused game), so the match is
 * the same. In the second one (hc_frame = 1):
 *  - hc_view_hook, 0x42d848c (calculates the view of a frame, client in w0): the player state's third-person bit (+0x5174 bit 0) is
 *    on for the rest of this frame, so the game draws the whole body with the world model of the gun and no first-person arms. Then
 *    the camera position (client +0x115d10, three floats scrambled with their own address and the key at +0x115d78) goes from
 *    behind the shoulder to the front of the helmet, and the angle of view (+0x115d08 / +0x115d0c, tangents of half the width /
 *    height) is widened.
 *  - hc_draw_hook, 0x43c3230 (draws one player, see omni_draw_hook): after the own body is drawn, where its head bone is against its
 *    position. The next frame adds that to the body's position of then, so the camera bobs with the steps but does not lag behind.
 *  - hc_hud_skip: the HUD is not drawn.
 *  - hc_cmd_hook, 0x205ea88: no player command, so the stick and mouse movement of the frame is not applied a second time.
 *  - hc_give_hook, 0x1349ca8, notes which view a frame is when its data goes to the render thread (that is while the frame is
 *    still being made, the render thread waits for the rest of it; hc_issue_hook, 0x127d530, is the end of the frame), hc_render_hook, 0x24e053c, finds
 *    the note there and the swapchain image it gets carries it on (rt_hc_acquired): the present runs on a third thread (0x24e0094),
 *    at high frame rates after the render thread has begun the next frame. shims_vulkan.c copies a helmet frame for the recorder
 *    and does not show it.
 * [record] helmet_style 0 (default) = the game's own helmet camera, 1 = the camera on the head described above. The game's own one is
 * for spectators only (0x42cafa0 says whether it is on): the first-person view from the right side of the operator's helmet, with the
 * helmet drawn at the edge (0x43c0be8, model 0x808, kept ready for every player by 0x43c7580) and a sound filter (0x430a024, submix
 * iw8_camera_submix; left out, it would change the player's own sound). hc_own_hook, 0x42cafa0, says yes to the drawing in the
 * helmet's frame only. With the angle of view here the helmet is just outside the picture: [record] helmet_edge moves it forward.
 * hc_mount puts the camera where that helmet has it, beside and above the eye ([record] helmet_side, helmet_above), after the arms
 * and the gun were placed against the eye (in 0x42d848c).
 *
 * The cinematic camera (2026-12-19, Luka: "records on the left side of the gun, that should record simultaneously") is a third view of
 * the same moment, hc_frame = 2, with a video of its own (cinematic_*.mp4): beside the gun on its left and turned towards it
 * ([record] cinematic 0 = off, cinematic_left / _forward / _above in inches from the eye, _turn / _tilt degrees to the right / down,
 * _wide, _body 1 = the whole body instead of the first-person arms). The front camera (Luka: "at the front of the barrel but that should
 * face towards the operator") is hc_frame = 3 with front_*.mp4: before the muzzle, looking back at the whole body ([record] front 0 = off,
 * front_left / _forward / _above / _turn / _tilt / _wide / _body). All videos begin with the same moment.
 * Both are fixed to the gun (Luka: "it should be steep down the barrel each time"; [record] cinematic_gun / front_gun 0 = against the eye,
 * as above): the cinematic camera beside the receiver of the first-person gun (tag_weapon of the view model, handle 0x800, its pose at
 * client +0x10f090), looking along the barrel; the front camera at the muzzle of the body's gun (tag_flash, taken when the body is
 * drawn, kept against the view so that it does not lag), looking back over the barrel at the head. Their _left / _forward / _above are
 * then inches from there along the gun. Without a gun they go back to the eye. After the extra views the
 * camera data of the normal one goes back (hc_keep_view): the next frame's aiming reads it before it is calculated again.
 *
 * The player's own view with the HUD (2026-12-20, Luka: "also add a normal player camera that also shows the hud") is a fourth video,
 * player_*.mp4, [record] player 0 = off. Nothing is drawn for it: the normal frame right before the extra ones is marked (hc_same) and
 * copied before it is shown (h_queue_present). [record] helmet 0 = off: with the player's view alone no extra frame is drawn at all. */
#include "record.h"
#ifndef _WIN32   /* the camera is for Windows only, but this file is compiled everywhere */
#include <sched.h>
#include <unistd.h>
#include <sys/syscall.h>
#ifndef SwitchToThread   /* linux_compat.h may have it (as a macro or a function, both are fine) */
#define SwitchToThread() sched_yield()
#endif
#ifndef YieldProcessor   /* linux_compat.h may have it (as a macro or a function, both are fine) */
#define YieldProcessor() sched_yield()
#endif
#ifndef GetCurrentThreadId   /* linux_compat.h may have it (as a macro or a function, both are fine) */
#define GetCurrentThreadId() ((DWORD)syscall(SYS_gettid))
#endif
#endif
volatile int rt_hc_on;                    /* the shortcut is on */
static volatile int hc_frame;             /* the frame being made is the helmet's (1), the cinematic camera's (2) or the front camera's (3), 0 = the normal one (main thread; the jobs of a frame end with it) */
static volatile uint64_t hc_bit;          /* player state whose third-person bit hc_view_hook set */
/* Front camera, one picture in 50 to 100 (runs 20 to 23): the scene drawn as first person from the camera: no gun, the own first-person body (legs, torso bent
 * away, no head or arms) placed in front of the camera with its back to it. 0x451654c answers "third person?" with no while the bit is set but the time of the
 * last switch (ps +0x5178, the game's smooth change between the views, dvar 8399b67e2c8ca957) is still ahead of the player's time (ps +4). Setting the bit for
 * one view and taking it away again is such a switch for the movement step, which writes that time. So for a whole-body view the time is set to 0 (no switch
 * going on) and put back afterwards. [debug] helmet_body 0 = bit only (as before). */
static int hc_body_fix; static volatile int hc_t5178_set; static int32_t hc_t5178; static volatile int hc_ahead;   /* saved; switch time was ahead of the player's time this often */
/* Run 39: every odd front picture is a view in which the game drew the own body with its first-person flags (scene entry +0x56c 0x9244 instead of 0x1240) and the gun in the
 * hands (entity 0x807), although the pose is the third-person one. The client frame asks "third person?" (0x451654c) in many places before 0x42d848c, where hc_view_hook sets
 * the state. [debug] helmet_early 1 = the state is set before the view begins, and the switch time is cleared again if the game writes it during the view.
 * Run 40: 1 gives no odd picture (0 of 3274, without it 57 of 2022), but zooms the player's normal view in: a step of the client frame before 0x42d848c works out the angle of
 * view as third person and the next normal frame goes on from there. In odd views the workers' questions (caller 0x451797c) came before the state was set. So later:
 * 2 = the state stays as it was, but a worker that asks before it is set gets "yes"; 3 = set at 0x43e3690 (last step before 0x42d848c); 4 = set at 0x43f6ed4 (sends the jobs off).
 * Run 41: 2 and 3 give no odd picture and leave the normal view alone, 4 zooms it like 1. 2 is the default (it changes the least); 0 = as before. */
static int hc_early_on; static DWORD hc_main_tid; static volatile int hc_yes = 1, hc_yes_n; static float hc_fov_n[2]; static int hc_fov_far; static float hc_fov_ref;   /* 2: the last answer with the state set; answers changed. Normal view: smallest and largest angle, frames away from the first one's */
static volatile int hc_again, hc_fp_v, hc_fp_n, hc_fp_all;   /* time cleared again; the view being made drew the body as first person; such views */
static void hc_hold(uint64_t ps) {   /* the whole body for the view being made */
    uint32_t *f = (uint32_t *)HP(ps + 0x5174); int32_t *t = (int32_t *)HP(ps + 0x5178);
    if (!(__atomic_load_n(f, __ATOMIC_SEQ_CST) & 1)) { hc_bit = ps; __atomic_or_fetch(f, 1, __ATOMIC_SEQ_CST); }
    if (hc_bit == ps && !__atomic_exchange_n(&hc_t5178_set, 1, __ATOMIC_SEQ_CST)) { hc_t5178 = *t; if (*t && *t > *(int32_t *)HP(ps + 4)) hc_ahead++; if (hc_body_fix) __atomic_store_n(t, 0, __ATOMIC_SEQ_CST); }
    else if (hc_early_on && hc_body_fix && hc_bit == ps && *t) { hc_t5178 = *t; __atomic_store_n(t, 0, __ATOMIC_SEQ_CST); __atomic_add_fetch(&hc_again, 1, __ATOMIC_RELAXED); }
}
static void hc_unhold(void) {
    uint64_t b = hc_bit; hc_bit = 0; if (!b) return;
    if (__atomic_exchange_n(&hc_t5178_set, 0, __ATOMIC_SEQ_CST) && hc_body_fix) { int32_t z = 0; __atomic_compare_exchange_n((int32_t *)HP(b + 0x5178), &z, hc_t5178, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); }   /* unless the game wrote it meanwhile */
    __atomic_and_fetch((uint32_t *)HP(b + 0x5174), ~1u, __ATOMIC_SEQ_CST);
}
static volatile int hc_live;              /* frames since the camera was last put on the head: 0 = not (yet) */
static volatile uint64_t hc_ent, hc_seen; /* the own body, when it was last drawn (ms) */
static float hc_head[3], hc_cfg[5] = { 7, 0, 5, 1.0f, 0 };   /* forward, left, up (units = inches), zoom out, log */
static int hc_style; static volatile int hc_rim;   /* [record] helmet_style; the helmet model was asked for */
static volatile int hc_lk;                /* the player is drawn on a worker thread */
#define HC_LOCK() while (__atomic_exchange_n(&hc_lk, 1, __ATOMIC_ACQUIRE))
#define HC_UNLOCK() __atomic_store_n(&hc_lk, 0, __ATOMIC_RELEASE)

static int hc_bone(Ctx *c, uint64_t ent, uint32_t name, float *q) {   /* a bone of this entity: turn (4), position (3) without the world offset; as om_bone */
    uint64_t tab = *(uint64_t *)HP(IMG(0x5658188)), objs = *(uint64_t *)HP(IMG(0x5658190)); int h;
    if (!tab || !objs || (h = *(int16_t *)HP(tab + 2 * *(int16_t *)HP(ent + 0x40))) <= 0 || !(objs = *(uint64_t *)HP(objs))) return 0;
    float out[16] __attribute__((aligned(16))); Ctx t = *c; t.x[0] = ent + 0x178; t.x[1] = objs + 0x178ull * h; t.x[2] = name; t.x[3] = (uint64_t)(uintptr_t)out;
    rt_call(&t, IMG(0x1514574)); if (!(t.x[0] & 1)) return 0;
    memcpy(q, out, 7 * sizeof(float)); return 1;
}
static uint64_t hc_client(void) { uint64_t cg = *(uint64_t *)HP(IMG(0x5657898)); return cg ? *(uint64_t *)HP(cg) : 0; }
static struct { float tan[2], pos[3], ax[9]; } hc_nv;   /* the normal view of this moment */
static float hc_muz[3], hc_mhead[3], hc_mdir[3]; static volatile uint64_t hc_muz_t;   /* muzzle and head of the body against the eye, barrel direction, all along the view; when */
static int hc_body_pos(Ctx *c, uint64_t e, float *o) {   /* where the game has this player */
    uint64_t get = om_pose_fn(e, 0x1a0, 0x198, 0x56580b0); if (!get) return 0;
    union { float f[4]; int32_t i[4]; } p = { { 0 } }; Ctx a = *c; a.x[0] = e + 0x1a8; a.x[1] = (uint64_t)(uintptr_t)&p; rt_call(&a, get);
    for (int i = 0; i < 3; i++) o[i] = *(uint8_t *)HP(e + 0x17b) ? (float)p.i[i] / 4096.0f : p.f[i];
    return 1;
}
static void hc_axes(const float *q, float *m) {   /* turn of a bone -> forward, left, up */
    float n = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3], k = n > 1e-6f ? 2 / n : 0, x = q[0], y = q[1], z = q[2], w = q[3];
    m[0] = 1 - k * (y * y + z * z); m[1] = k * (x * y + z * w); m[2] = k * (x * z - y * w);
    m[3] = k * (x * y - z * w); m[4] = 1 - k * (x * x + z * z); m[5] = k * (y * z + x * w);
    m[6] = k * (x * z + y * w); m[7] = k * (y * z - x * w); m[8] = 1 - k * (x * x + y * y);
}
static void hc_muzzle(Ctx *c, uint64_t e, const float *head, const float *org) {   /* the body of the front camera's frame was drawn */
    float b[7], p[3], m[9], v[3][3]; static int said;
    int ok = hc_bone(c, e, 0x3a002036u /* tag_flash */, b) || hc_bone(c, e, 0x40110ef2u /* tag_flash_silenced */, b);
    if (said != 1 + ok) { said = 1 + ok; fprintf(stderr, "[helmetcam] front camera: muzzle of the body's gun %s\n", ok ? "found" : "not found"); fflush(stderr); }
    if (!ok || !hc_body_pos(c, e, p)) return;
    hc_axes(b, m); for (int i = 0; i < 3; i++) { v[0][i] = p[i] + b[4 + i] - org[4 + i] - hc_nv.pos[i]; v[1][i] = p[i] + head[4 + i] - org[4 + i] - hc_nv.pos[i]; v[2][i] = m[i]; }
    if (v[0][0] * v[0][0] + v[0][1] * v[0][1] + v[0][2] * v[0][2] > 150.0f * 150.0f) return;
    float s = GetTickCount64() - hc_muz_t > 300 ? 1 : 0.5f;
    HC_LOCK(); for (int k = 0; k < 3; k++) for (int j = 0; j < 3; j++) {
        const float *a = hc_nv.ax + 3 * j; float d = v[k][0] * a[0] + v[k][1] * a[1] + v[k][2] * a[2], *t = (k == 0 ? hc_muz : k == 1 ? hc_mhead : hc_mdir) + j; *t += (d - *t) * s; }
    hc_muz_t = GetTickCount64(); HC_UNLOCK();
    if (hc_cfg[4]) { static int n; if (n++ % 30 == 0) fprintf(stderr, "[helmetcam] muzzle %.1f %.1f %.1f head %.1f %.1f %.1f barrel %.2f %.2f %.2f\n", hc_muz[0], hc_muz[1], hc_muz[2], hc_mhead[0], hc_mhead[1], hc_mhead[2], hc_mdir[0], hc_mdir[1], hc_mdir[2]); }
}
/* The front camera showed, in 1 to 2 of 100 pictures, the first-person body (legs and belly, no head, arms or gun) instead of the whole one (runs 20 to 22). The bodies
 * are drawn by workers (job 0xeb, sent off by 0x43f6ed4, before the view is worked out in 0x42d848c), so one can come before hc_view_hook has set the third-person state.
 * Run 22 did not count those: it looked only after the hook. Now the state is set by whoever comes first, and counted. [debug] helmet_body 0 = only counted. */
static volatile int hc_want, hc_lost[6], hc_drew;   /* this view shows the whole body; lost: before the drawing, after it, at the end of the view, head bone missing, views, views with no drawing after the hook */
static int hc_whole(void);   /* the view being made shows the whole body */
static volatile int hc_early;   /* drawn before the hook */
static int hc_body_fix = 1;
/* The odd front pictures (runs 20 to 28): the pose is the first-person one (legs, torso bent away, head hidden, no gun). An entity has one object for all views;
 * its pose belongs to a serial number (img+0xbc73798, a new one per frame; object +0xd4 = the pose's, +0xd8 its matrices, +0x40 / +0xa0 bits of the bones
 * done; 0x20570e8 starts a new pose when the numbers differ). Whoever asks for a bone first works it out with the animation the object has right then. When
 * that happens after the front view began but before its drawing has set the whole body's animation (a late job of the view before, an effect), the
 * first-person pose of the view before counts as done for the front view. Counted; [debug] helmet_skel 1 = the drawing starts the pose anew first, 2 = also
 * after it. (Run 28 cleared the bits at the matrices instead of at the object: that said nothing.) */
static volatile int hc_skel_early, hc_skel_n, hc_skel_busy; static int hc_skel_fix;
static uint64_t hc_obj(uint64_t e) {
    uint64_t tab = *(uint64_t *)HP(IMG(0x5658188)), objs = *(uint64_t *)HP(IMG(0x5658190)); int h;
    if (!tab || !objs || (h = *(int16_t *)HP(tab + 2 * *(int16_t *)HP(e + 0x40))) <= 0 || !(objs = *(uint64_t *)HP(objs))) return 0;
    return objs + 0x178ull * h;
}
static int hc_pose_done(uint64_t o) {   /* bones already worked out for the frame being made */
    if (*(volatile uint32_t *)HP(o + 0xd4) != *(volatile uint32_t *)HP(IMG(0xbc73798)) || !*(uint64_t *)HP(o + 0xd8)) return 0;
    int n = 0; for (int i = 0; i < 8; i++) n += __builtin_popcount(*(volatile uint32_t *)HP(o + 0x40 + 4 * i)); return n;
}
static void hc_pose_anew(uint64_t o) {   /* under the object's own lock (+0x3c, 0x14991e8), so nobody is in the middle of it */
    uint32_t *l = (uint32_t *)HP(o + 0x3c), z = 0; int64_t t0 = rt_rec_now();
    while (!__atomic_compare_exchange_n(l, &z, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) { z = 0; if (rt_rec_now() - t0 > 2000000) { __atomic_add_fetch(&hc_skel_busy, 1, __ATOMIC_RELAXED); return; } YieldProcessor(); }
    *(volatile uint32_t *)HP(o + 0xd4) = *(volatile uint32_t *)HP(IMG(0xbc73798)) - 1;
    __atomic_store_n(l, 0, __ATOMIC_RELEASE);
}
/* [debug] helmet_pose 1 (a test, standing still): is the pose of the odd front picture already wrong in the game's memory, or only in the picture? The matrices
 * of the body (turn 4, position 3, 0 per bone) are copied after its drawing and at the end of the view and compared: with the last front picture's (standing,
 * a bone hardly moves) and with each other. One line per picture in helmet_pose_<n>.csv, the first odd ones in full in helmet_pose_<n>_odd.csv. */
#define HC_PB 256
static struct { float m[HC_PB][8]; uint8_t on[HC_PB]; int n; uint32_t ser; } hc_pa, hc_pz, hc_pl;   /* after the drawing, end of the view, end of the last whole-body view */
static FILE *hc_pf, *hc_po; static volatile int hc_pa_n; static int hc_po_n, hc_pl_ok; static uint64_t hc_pobj; static float hc_ph[3], hc_pg[3]; static int hc_pg_ok;
static void hc_pose_copy(uint64_t o, void *to) {
    __typeof__(hc_pa) *p = to; uint64_t m = *(uint64_t *)HP(o + 0xd8); p->n = 0; p->ser = *(uint32_t *)HP(o + 0xd4); if (!m) return;
    int n = *(uint8_t *)HP(o + 0x10) + (*(uint8_t *)HP(o + 0x14) & 8 ? *(uint16_t *)HP(o + 0x16) : 0); if (n > HC_PB) n = HC_PB;
    for (int i = 0; i < n; i++) p->on[i] = *(uint32_t *)HP(o + 0x40 + 4 * (i >> 5)) >> (31 - (i & 31)) & 1;
    memcpy(p->m, HP(m), 32 * n); p->n = n;
}
static float hc_pose_diff(const void *x, const void *y, int *bone, int *both, int *nan) {   /* the largest move of a bone that both have */
    const __typeof__(hc_pa) *a = x, *b = y; float w = 0; *bone = -1; *both = *nan = 0;
    for (int i = 0; i < a->n; i++) { if (!a->on[i]) continue; int bad = 0; for (int k = 0; k < 7; k++) if (!(fabsf(a->m[i][k]) < 1e6f)) bad = 1; *nan += bad; if (bad || i >= b->n || !b->on[i]) continue;
        float d = 0; for (int k = 4; k < 7; k++) d += (a->m[i][k] - b->m[i][k]) * (a->m[i][k] - b->m[i][k]); (*both)++; if (d > w) { w = d; *bone = i; } }
    return sqrtf(w);
}
static void hc_pose_dump(const char *what, const void *x, double ms) { const __typeof__(hc_pa) *a = x; for (int i = 0; i < a->n; i++) if (a->on[i]) fprintf(hc_po, "%.3f,%s,%d,%.4f,%.4f,%.4f,%.4f,%.3f,%.3f,%.3f\n", ms, what, i, a->m[i][0], a->m[i][1], a->m[i][2], a->m[i][3], a->m[i][4], a->m[i][5], a->m[i][6]); }
static void hc_pose_end(double ms) {   /* main thread, end of a whole-body view */
    int na = __atomic_exchange_n(&hc_pa_n, 0, __ATOMIC_ACQUIRE); uint64_t o = hc_pobj; if (!hc_pf || !na || !o) return;
    hc_pose_copy(o, &hc_pz); int ba, bz, bc, k, na1, nz1, x, on = 0; for (int i = 0; i < hc_pz.n; i++) on += hc_pz.on[i];
    float da = hc_pl_ok ? hc_pose_diff(&hc_pa, &hc_pl, &ba, &k, &na1) : (ba = na1 = 0, 0), dz = hc_pl_ok ? hc_pose_diff(&hc_pz, &hc_pl, &bz, &k, &nz1) : (bz = nz1 = 0, 0), dc = hc_pose_diff(&hc_pa, &hc_pz, &bc, &x, &k);
    fprintf(hc_pf, "%.3f,%d,%d,%d,%d,%.2f,%d,%.2f,%d,%.2f,%d,%d,%.1f,%.1f,%.1f,%d,%.1f,%.1f,%.1f\n", ms, na, on, na1, nz1, da, ba, dz, bz, dc, bc, hc_pa.ser == hc_pz.ser, hc_ph[0], hc_ph[1], hc_ph[2], hc_pg_ok, hc_pg[0], hc_pg[1], hc_pg[2]);
    if (hc_po && hc_pl_ok && hc_po_n < 8 && (da > 6 || dz > 6 || dc > 1 || na1 || nz1)) { hc_po_n++; hc_pose_dump("last", &hc_pl, ms); hc_pose_dump("drawn", &hc_pa, ms); hc_pose_dump("end", &hc_pz, ms); }
    hc_pl = hc_pz; hc_pl_ok = 1;
}
int hc_draw_hook(Ctx *c) {   /* 1 = drawn here */
    OMNI_INSIDE; if (inside || !hc_frame || (uint32_t)c->x[0]) return 0;
    uint64_t e = c->x[1], cg = hc_client(); if (!e || !cg) return 0;
    uint64_t ps = cg + 0x107a70; if (*(uint16_t *)HP(e + 0x48) != 1 || *(int16_t *)HP(e + 0x40) != *(int32_t *)HP(ps + 0x2c0)) return 0;
    uint64_t obj = hc_whole() ? hc_obj(e) : 0;
    if (obj) { int k = hc_pose_done(obj); __atomic_add_fetch(&hc_skel_n, 1, __ATOMIC_RELAXED);
        if (k) { int n = __atomic_add_fetch(&hc_skel_early, 1, __ATOMIC_RELAXED); extern int64_t rt_rec_t0(void);
            if (n <= 60) { fprintf(stderr, "[helmetcam] front view: %d bones done before the drawing at %.3f s\n", k, (double)(rt_rec_now() - rt_rec_t0()) / 1e9); fflush(stderr); } }
        if (hc_skel_fix) hc_pose_anew(obj); }
    uint32_t *third = (uint32_t *)HP(ps + 0x5174);
    if (hc_whole()) { if (hc_want) __atomic_add_fetch(&hc_drew, 1, __ATOMIC_RELAXED); else __atomic_add_fetch(&hc_early, 1, __ATOMIC_RELAXED); }
    if (hc_whole() && !(__atomic_load_n(third, __ATOMIC_SEQ_CST) & 1)) { __atomic_add_fetch(&hc_lost[0], 1, __ATOMIC_RELAXED); hc_hold(ps); }
    if (!(*third & 1)) return 0;
    uint64_t lr = c->x[30], sv[31]; float b[7], o[7]; memcpy(sv, c->x, sizeof sv);
    inside = 1; rt_call(c, IMG(0x43c3230)); if (hc_whole() && !(__atomic_load_n(third, __ATOMIC_SEQ_CST) & 1)) __atomic_add_fetch(&hc_lost[1], 1, __ATOMIC_RELAXED);
    if (obj && hc_skel_fix == 2) hc_pose_anew(obj);
    int head = hc_bone(c, e, 0x119cd9b0u /* j_head */, b); if (hc_want && !head) __atomic_add_fetch(&hc_lost[3], 1, __ATOMIC_RELAXED);
    if (head && hc_bone(c, e, 0xa74295eeu /* tag_origin */, o)) {
        if (hc_frame == 3) hc_muzzle(c, e, b, o);
        float d[3]; for (int i = 0; i < 3; i++) d[i] = b[4 + i] - o[4 + i];
        if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] < 120.0f * 120.0f) {
            HC_LOCK(); int fresh = GetTickCount64() - hc_seen > 300; float s = fresh ? 1 : 0.6f;   /* a little calmer than the bone */
            for (int i = 0; i < 3; i++) hc_head[i] += (d[i] - hc_head[i]) * s;
            hc_ent = e; hc_seen = GetTickCount64(); HC_UNLOCK();
            if (hc_cfg[4]) { static int n; if (n++ % 60 == 0) fprintf(stderr, "[helmetcam] head %.1f %.1f %.1f turn %.2f %.2f %.2f %.2f\n", d[0], d[1], d[2], b[0], b[1], b[2], b[3]); }
        }
    }
    if (hc_pf && obj) {   /* [debug] helmet_pose */
        float g[7]; hc_pg_ok = head && hc_bone(c, e, 0x3a002036u /* tag_flash */, g); for (int i = 0; i < 3; i++) { hc_ph[i] = head ? b[4 + i] - o[4 + i] : 0; hc_pg[i] = hc_pg_ok ? g[4 + i] - o[4 + i] : 0; }
        hc_pose_copy(obj, &hc_pa); hc_pobj = obj; __atomic_add_fetch(&hc_pa_n, 1, __ATOMIC_RELEASE);
    }
    inside = 0; memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr;
    return 1;
}
static void hc_place(Ctx *c) {
    uint64_t cg = hc_client(); if (!cg) { hc_live = 0; return; }
    uint64_t ps = cg + 0x107a70, e = hc_ent; float off[3];
    if (!(*(uint32_t *)HP(ps + 0x5174) & 1) || !e || GetTickCount64() - hc_seen > 300 || *(uint16_t *)HP(e + 0x48) != 1 || *(int16_t *)HP(e + 0x40) != *(int32_t *)HP(ps + 0x2c0)) { hc_live = 0; return; }
    uint64_t get = om_pose_fn(e, 0x1a0, 0x198, 0x56580b0); if (!get) { hc_live = 0; return; }
    union { float f[4]; int32_t i[4]; } p = { { 0 } }; Ctx a = *c; a.x[0] = e + 0x1a8; a.x[1] = (uint64_t)(uintptr_t)&p; rt_call(&a, get);
    if (*(uint8_t *)HP(e + 0x17b)) for (int i = 0; i < 3; i++) p.f[i] = (float)p.i[i] / 4096.0f;
    HC_LOCK(); memcpy(off, hc_head, sizeof off); HC_UNLOCK();
    const float *ax = (const float *)HP(cg + 0x115d1c); uint32_t key = *(uint32_t *)HP(cg + 0x115d78); float n[3], d2 = 0;
    for (int i = 0; i < 3; i++) {
        uint64_t q = cg + 0x115d10 + 4 * i; uint32_t k = key ^ (uint32_t)q, u = *(uint32_t *)HP(q) ^ k * (k + 2); float cam; memcpy(&cam, &u, 4);
        n[i] = p.f[i] + off[i] + ax[i] * hc_cfg[0] + ax[3 + i] * hc_cfg[1] + ax[6 + i] * hc_cfg[2]; d2 += (cam - n[i]) * (cam - n[i]);
    }
    if (!(d2 < 400.0f * 400.0f)) { hc_live = 0; return; }   /* the game looks somewhere else (killstreak, drone, killcam) */
    for (int i = 0; i < 3; i++) { uint64_t q = cg + 0x115d10 + 4 * i; uint32_t k = key ^ (uint32_t)q, u; memcpy(&u, &n[i], 4); *(uint32_t *)HP(q) = u ^ k * (k + 2); }
    if (hc_cfg[3] > 0.5f && hc_cfg[3] < 2.0f) { *(float *)HP(cg + 0x115d08) *= hc_cfg[3]; *(float *)HP(cg + 0x115d0c) *= hc_cfg[3]; }
    if (!hc_live) { fprintf(stderr, "[helmetcam] camera on the head\n"); fflush(stderr); }
    hc_live = 1;
}
static float hc_own[3], hc_tan[REC_V + 1][2]; static int hc_zoom;   /* style 0: camera against the eye (back, right, up), angle of view without aiming (per view), [record] helmet_zoom */
static void hc_mount(uint64_t cg) {   /* the arms and the gun are placed against the eye by now: a camera beside the helmet sees them from the side, also while aiming */
    const float *ax = (const float *)HP(cg + 0x115d1c); uint32_t key = *(uint32_t *)HP(cg + 0x115d78); float *t = (float *)HP(cg + 0x115d08);
    for (int i = 0; i < 3; i++) {
        uint64_t q = cg + 0x115d10 + 4 * i; uint32_t k = key ^ (uint32_t)q, u = *(uint32_t *)HP(q) ^ k * (k + 2); float cam; memcpy(&cam, &u, 4);
        cam += -ax[i] * hc_own[0] - ax[3 + i] * hc_own[1] + ax[6 + i] * hc_own[2]; memcpy(&u, &cam, 4); *(uint32_t *)HP(q) = u ^ k * (k + 2);
    }
    if (!hc_zoom) { float *z = hc_tan[hc_frame]; if (t[0] >= z[0]) { z[0] = t[0]; z[1] = t[1]; } else { t[0] = z[0]; t[1] = z[1]; } }   /* a helmet does not zoom in */
    if (hc_cfg[3] > 0.5f && hc_cfg[3] < 2.0f) { t[0] *= hc_cfg[3]; t[1] *= hc_cfg[3]; }
}
static int hc_mask, hc_views; static struct HcCam { float left, fwd, up, turn, tilt, wide; int body, gun; } hc_cam[2];   /* bit per extra view, how many; [record] cinematic_*, front_* */
static int hc_whole(void) { int f = hc_frame; return f > 1 && f < 4 ? hc_cam[f - 2].body : f == 1 && hc_style; }
/* The aim assist (0x3d57644, called with the stick by 0x2060b54) turns the stick into degrees with the angle of view it noted at the end of
 * the last frame, in its own state: [img+0xe1a2c00] + 0x13b0 * client. A recorded frame is wider and does not zoom, so the next player
 * command turned as much too fast as that view is wider (1.3 times from the hip, 1.8 aiming). Its state goes back after the recorded frames. */
static int hc_aimkeep = 1;   /* [debug] helmet_aimkeep 0 = the aim assist's state is not put back (a test: the first recording of a match held the turn and ended at yaw -180) */
static void hc_keep_aim(int back) {
    static uint8_t was[0x13b0]; static uint64_t of; uint64_t a = *(uint64_t *)HP(IMG(0xe1a2c00)); if (!hc_aimkeep) return;
    if (!back) { of = a; if (a) memcpy(was, HP(a), sizeof was); return; }
    if (!a || of != a) return;
    if (hc_cfg[4]) { static int n; if (n++ % 150 == 0) for (int i = 0, k = 0; i < 0x13b0 && k < 20; i += 4) if (memcmp(was + i, HP(a + i), 4)) { float x, y; memcpy(&x, was + i, 4); memcpy(&y, HP(a + i), 4); k++;
        fprintf(stderr, "[helmetcam] aim assist +0x%x in the recorded frames: %.5g -> %.5g\n", i, x, y); } }
    memcpy(HP(a), was, sizeof was);
}
static void hc_keep_view(int back) {
    hc_keep_aim(back);
    uint64_t cg = hc_client(); if (!cg) return; uint32_t key = *(uint32_t *)HP(cg + 0x115d78);
    if (back) { memcpy(HP(cg + 0x115d08), hc_nv.tan, 8); memcpy(HP(cg + 0x115d1c), hc_nv.ax, 36); } else { memcpy(hc_nv.tan, HP(cg + 0x115d08), 8); memcpy(hc_nv.ax, HP(cg + 0x115d1c), 36); }
    for (int i = 0; i < 3; i++) { uint64_t q = cg + 0x115d10 + 4 * i; uint32_t k = key ^ (uint32_t)q, u;
        if (back) { memcpy(&u, &hc_nv.pos[i], 4); *(uint32_t *)HP(q) = u ^ k * (k + 2); } else { u = *(uint32_t *)HP(q) ^ k * (k + 2); memcpy(&hc_nv.pos[i], &u, 4); } }
}
static int hc_gun_base(Ctx *c, uint64_t cg, int front, float *pos, float *n) {   /* where the gun is and how it points: 1 = found */
    if (front) {
        if (GetTickCount64() - hc_muz_t > 300) return 0;
        float mz[3], hd[3], dr[3], f[3], l; HC_LOCK(); memcpy(mz, hc_muz, 12); memcpy(hd, hc_mhead, 12); memcpy(dr, hc_mdir, 12); HC_UNLOCK();
        for (int i = 0; i < 3; i++) { pos[i] = hc_nv.pos[i]; n[i] = 0; for (int j = 0; j < 3; j++) { pos[i] += hc_nv.ax[3 * j + i] * mz[j]; n[i] += hc_nv.ax[3 * j + i] * dr[j]; } f[i] = n[i]; }
        l = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); if (l < 0.1f) return 0; for (int i = 0; i < 3; i++) n[i] = f[i] / l;
        l = sqrtf(n[0] * n[0] + n[1] * n[1]); if (l < 0.05f) return 0;   /* level: left = up x forward */
        n[3] = -n[1] / l; n[4] = n[0] / l; n[5] = 0; n[6] = n[1] * n[5] - n[2] * n[4]; n[7] = n[2] * n[3] - n[0] * n[5]; n[8] = n[0] * n[4] - n[1] * n[3];
        return 1;
    }
    uint64_t tab = *(uint64_t *)HP(IMG(0x5658188)), objs = *(uint64_t *)HP(IMG(0x5658190)), off = *(uint64_t *)HP(IMG(0x565b0b0)); int h;
    if (!tab || !objs || !off || (h = *(int16_t *)HP(tab + 0x1000)) <= 0 || !(objs = *(uint64_t *)HP(objs)) || !(off = *(uint64_t *)HP(off))) return 0;
    float b[16] __attribute__((aligned(16))), d2 = 0; Ctx t = *c; t.x[0] = cg + 0xc6a50 /* the pose of the gun in the hands (0x42df038); a wrong one only shows when this call is the first to work the bones out: after a weapon change */; t.x[1] = objs + 0x178ull * h; t.x[2] = 0xa7bf6ee8u /* tag_weapon */; t.x[3] = (uint64_t)(uintptr_t)b;
    rt_call(&t, IMG(0x1514574)); int ok = t.x[0] & 1; static int said;
    if (ok) { hc_axes(b, n); for (int i = 0; i < 3; i++) { pos[i] = b[4 + i] + *(float *)HP(off + 0x88 + 4 * i); float d = pos[i] - hc_nv.pos[i]; d2 += d * d; } }
    if (hc_cfg[4]) { static int k; if (k++ % 30 == 0) { float v[2][3]; for (int j = 0; j < 3; j++) { v[0][j] = v[1][j] = 0; if (ok) for (int i = 0; i < 3; i++) { v[0][j] += (pos[i] - hc_nv.pos[i]) * hc_nv.ax[3 * j + i]; v[1][j] += n[i] * hc_nv.ax[3 * j + i]; } }
        fprintf(stderr, "[helmetcam] gun %d: %.1f %.1f %.1f barrel %.2f %.2f %.2f\n", ok, v[0][0], v[0][1], v[0][2], v[1][0], v[1][1], v[1][2]); } }
    if (d2 > 80.0f * 80.0f) ok = 0;
    if (said != 1 + ok) { said = 1 + ok; fprintf(stderr, "[helmetcam] cinematic camera: gun %s\n", ok ? "found" : "not found"); fflush(stderr); }
    return ok;
}
static float hc_calm; static void hc_level(float *ax, float part);
static void hc_beside(Ctx *c, uint64_t cg, const struct HcCam *m, int front) {   /* the cinematic and the front camera */
    static const struct HcCam eye[2] = { { 8, -4, -1, 15, 3, 1, 0, 0 }, { 0, 45, -4, 180, 0, 1.25f, 1, 0 } }; float base[3], gn[9]; const float *from = hc_nv.pos; int gun = m->gun && hc_gun_base(c, cg, front, base, gn);
    if (m->gun && !gun) m = &eye[front]; if (gun) from = base;
    if (gun && !front) hc_level(gn, hc_calm);   /* [record] steady: a reload rolls the gun by 50 degrees; place and direction together, so the gun stays where it is in the picture */
    float *ax = (float *)HP(cg + 0x115d1c), *t = (float *)HP(cg + 0x115d08); uint32_t key = *(uint32_t *)HP(cg + 0x115d78); const float *n = gun ? gn : hc_nv.ax;
    float at[3], a = m->turn * 0.01745329f, b = m->tilt * 0.01745329f, ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b);
    for (int i = 0; i < 3; i++) {
        uint64_t q = cg + 0x115d10 + 4 * i; uint32_t k = key ^ (uint32_t)q, u; float p = from[i] + n[i] * m->fwd + n[3 + i] * m->left + n[6 + i] * m->up; memcpy(&u, &p, 4); *(uint32_t *)HP(q) = u ^ k * (k + 2);
        at[i] = p; float f = n[i] * ca - n[3 + i] * sa; ax[3 + i] = n[3 + i] * ca + n[i] * sa; ax[i] = f * cb - n[6 + i] * sb; ax[6 + i] = n[6 + i] * cb + f * sb;
    }
    if (gun && front) {   /* over the barrel at the head, upright; _turn and _tilt move the point: inches to the left of it / below it */
        float hd[3], f[3], l; HC_LOCK(); memcpy(hd, hc_mhead, 12); HC_UNLOCK();
        for (int i = 0; i < 3; i++) { f[i] = hc_nv.pos[i] - at[i] + gn[3 + i] * m->turn - gn[6 + i] * m->tilt; for (int j = 0; j < 3; j++) f[i] += hc_nv.ax[3 * j + i] * hd[j]; }
        l = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]); float h = sqrtf(f[0] * f[0] + f[1] * f[1]) / (l > 0 ? l : 1);
        if (l > 1 && h > 0.05f) { for (int i = 0; i < 3; i++) ax[i] = f[i] / l; ax[3] = -ax[1] / h; ax[4] = ax[0] / h; ax[5] = 0; ax[6] = -ax[2] * ax[4]; ax[7] = ax[2] * ax[3]; ax[8] = ax[0] * ax[4] - ax[1] * ax[3]; }
    }
    float *z = hc_tan[hc_frame]; if (t[0] >= z[0]) { z[0] = t[0]; z[1] = t[1]; } else { t[0] = z[0]; t[1] = z[1]; }   /* no zoom while aiming */
    if (m->wide > 0.3f && m->wide < 2.0f) { t[0] *= m->wide; t[1] *= m->wide; }
}
/* Steady cameras (2026-12-20, Luka: "make the cameras less shakie"). The direction of a recorded view is split into the direction the player
 * looks in (player state +0x2cc pitch, +0x2d0 yaw: what the person does) and the rest against it (steps, recoil, gun sway, the pose):
 *  - the player's turning passes a light filter only (twice 0.025 s at 60), so it starts and stops softly and trails 1.5 degrees at 30 degrees / s;
 *  - the rest passes a slow one (twice 0.12 s at 60; twice, because the real shaking of a match is recoil at 8 to 16 a second: one filter leaves
 *    a tenth of it, two a hundredth). It gets up to three times as fast while the view is more than 20 degrees behind.
 * The place works the same way against the player's position (+0x40) and yaw, which do not bob. The cameras at the gun stay within 1
 * (cinematic; it also catches up from 8 degrees on and twice as fast, because the gun fills its picture) and 2 inches (front) of their place, otherwise they would get into the gun. [record] steady 0..100, default 0 = off (Luka, 2026-12-20, after the clips: "revert that to 0 steadyyness looks cleaner"). [debug] helmet_track 1 writes every
 * picture's numbers to helmet_track.csv (tools/record/steady_sim.c plays them again). */
static int64_t hc_t;                      /* the moment the recorded frames show (ns) */
static float hc_calm; static FILE *hc_track; static struct HcSteady { int64_t t; float look[2][9], ax[2][9], rel[2][3], lax[2][9], w[2][3], shake[2], lrel[2][2][3], jolt[2]; int n; } hc_st[REC_V + 1];
static void hc_turn_between(const float *a, const float *b, float *e) {   /* rotation vector (radians) that turns the axes a into b */
    e[0] = e[1] = e[2] = 0; float tr = 0;
    for (int k = 0; k < 9; k += 3) { const float *x = a + k, *y = b + k; e[0] += x[1] * y[2] - x[2] * y[1]; e[1] += x[2] * y[0] - x[0] * y[2]; e[2] += x[0] * y[1] - x[1] * y[0]; tr += x[0] * y[0] + x[1] * y[1] + x[2] * y[2]; }
    float l = sqrtf(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]), g = atan2f(l * 0.5f, (tr - 1) * 0.5f), k = l > 1e-9f ? g / l : 0; for (int i = 0; i < 3; i++) e[i] *= k;
}
static void hc_turn_by(float *ax, const float *e, float part) {   /* turns the axes by a part of e, then makes them square again */
    float g = sqrtf(e[0] * e[0] + e[1] * e[1] + e[2] * e[2]); if (g < 1e-9f) return;
    float u[3] = { e[0] / g, e[1] / g, e[2] / g }, c = cosf(g * part), s = sinf(g * part);
    for (int k = 0; k < 9; k += 3) { float *v = ax + k, d = (u[0] * v[0] + u[1] * v[1] + u[2] * v[2]) * (1 - c), x[3] = { u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] }; for (int i = 0; i < 3; i++) v[i] = v[i] * c + x[i] * s + u[i] * d; }
    float l = sqrtf(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]); for (int i = 0; i < 3; i++) ax[i] /= l;
    float d = ax[0] * ax[3] + ax[1] * ax[4] + ax[2] * ax[5]; for (int i = 0; i < 3; i++) ax[3 + i] -= d * ax[i];
    l = sqrtf(ax[3] * ax[3] + ax[4] * ax[4] + ax[5] * ax[5]); for (int i = 0; i < 3; i++) ax[3 + i] /= l;
    ax[6] = ax[1] * ax[5] - ax[2] * ax[4]; ax[7] = ax[2] * ax[3] - ax[0] * ax[5]; ax[8] = ax[0] * ax[4] - ax[1] * ax[3];
}
static void hc_level(float *ax, float part) {   /* takes a part of the roll out of axes */
    float h = sqrtf(ax[0] * ax[0] + ax[1] * ax[1]), g; if (h < 0.3f || part <= 0) return;
    g = atan2f(ax[5], ax[8]) * -part; float x[3] = { ax[0] * g, ax[1] * g, ax[2] * g }; hc_turn_by(ax, x, 1);
}
static void hc_shaking(struct HcSteady *m, int k, const float *ax) {   /* how much the turning changes from picture to picture, for the log: without what the player turns, a soft start of a turn is no shaking */
    float w[3], d = 0; hc_turn_between(m->lax[k], ax, w); if (m->n > 2) { for (int i = 0; i < 3; i++) d += (w[i] - m->w[k][i]) * (w[i] - m->w[k][i]); m->shake[k] += sqrtf(d); }
    memcpy(m->w[k], w, sizeof w); memcpy(m->lax[k], ax, 9 * sizeof(float));
}
static void hc_into(const float *a, const float *v, float *o, int back) {   /* the axes v seen from the axes a; back: from there into the world again */
    for (int k = 0; k < 9; k += 3) for (int i = 0; i < 3; i++) o[k + i] = back ? v[k] * a[i] + v[k + 1] * a[3 + i] + v[k + 2] * a[6 + i] : v[k] * a[3 * i] + v[k + 1] * a[3 * i + 1] + v[k + 2] * a[3 * i + 2];
}
static float hc_len(const float *v) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
static void hc_jolting(struct HcSteady *m, int k, const float *p) {   /* the same for the place, inches */
    float x[3]; for (int i = 0; i < 3; i++) { x[i] = p[i] - 2 * m->lrel[k][0][i] + m->lrel[k][1][i]; m->lrel[k][1][i] = m->lrel[k][0][i]; m->lrel[k][0][i] = p[i]; } if (m->n > 2) m->jolt[k] += hc_len(x);
}
static void hc_steady(uint64_t cg, int view, int at_gun) {
    if (view < 1 || view > REC_V) return;
    struct HcSteady *m = &hc_st[view]; uint64_t ps = cg + 0x107a70; float *ax = (float *)HP(cg + 0x115d1c), raw[9], own[9], own0[9], pos[3], rel[3], org[3], e[3], l[3], d[3]; uint32_t key = *(uint32_t *)HP(cg + 0x115d78);
    float pit = *(float *)HP(ps + 0x2cc) * 0.01745329f, yaw = *(float *)HP(ps + 0x2d0) * 0.01745329f, cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pit), sp = sinf(pit); memcpy(raw, ax, sizeof raw); memcpy(org, HP(ps + 0x40), sizeof org);
    const float look[9] = { cp * cy, cp * sy, -sp, -sy, cy, 0, sp * cy, sp * sy, cp }; hc_into(look, raw, own, 0); memcpy(own0, own, sizeof own);
    for (int i = 0; i < 3; i++) { uint64_t q = cg + 0x115d10 + 4 * i; uint32_t k = key ^ (uint32_t)q, u = *(uint32_t *)HP(q) ^ k * (k + 2); memcpy(&pos[i], &u, 4); }
    float dx = pos[0] - org[0], dy = pos[1] - org[1]; rel[0] = dx * cy + dy * sy; rel[1] = dy * cy - dx * sy; rel[2] = pos[2] - org[2];
    if (hc_track) { fprintf(hc_track, "%d,%d,%.6f,%.5f,%.5f,%.4f,%.4f,%.4f", view, at_gun, hc_t * 1e-9, pit * 57.29578f, yaw * 57.29578f, org[0], org[1], org[2]); for (int i = 0; i < 9; i++) fprintf(hc_track, ",%.6f", raw[i]); fprintf(hc_track, ",%.4f,%.4f,%.4f\n", pos[0], pos[1], pos[2]); }
    float dt = (float)((hc_t - m->t) * 1e-9), out[9]; hc_turn_between(m->ax[1], own, e); hc_turn_between(m->look[1], look, l); for (int i = 0; i < 3; i++) d[i] = rel[i] - m->rel[1][i];
    if (!(dt >= 0 && dt < 0.3f) || !(hc_len(d) < 30) || !(hc_len(e) < 1.5f) || !(hc_len(l) < 1)) {   /* the first picture, a respawn, another camera of the game */
        for (int k = 0; k < 2; k++) { memcpy(m->look[k], look, sizeof look); memcpy(m->ax[k], own, sizeof own); memcpy(m->rel[k], rel, sizeof rel); memcpy(m->lax[k], k ? own : own0, sizeof own); } memset(m->w, 0, sizeof m->w); m->t = hc_t; m->n = 0; }
    else if (dt > 0) {
        if (dt > 0.05f) dt = 0.05f;
        float g = hc_len(e) / (view == 2 ? 0.14f : 0.35f), most = view == 2 ? 5 : 2, a = hc_calm > 0.01f ? 1 - expf(-dt / (0.042f * hc_calm)) : 1, b = hc_calm > 0.01f ? 1 - expf(-dt * (1 + (g * g < most ? g * g : most)) / (0.2f * hc_calm)) : 1, limit = !at_gun ? 3.0f : view == 3 ? 2.0f : 1.0f;   /* the front camera has more room around it */
       
        const float *al = look, *ao = own, *ar = rel;
        for (int k = 0; k < 2; k++) { hc_turn_between(m->look[k], al, l); hc_turn_by(m->look[k], l, a); al = m->look[k]; hc_turn_between(m->ax[k], ao, e); hc_turn_by(m->ax[k], e, b); ao = m->ax[k]; for (int i = 0; i < 3; i++) m->rel[k][i] += (ar[i] - m->rel[k][i]) * b; ar = m->rel[k]; }
        for (int i = 0; i < 3; i++) d[i] = rel[i] - m->rel[1][i]; float far_ = hc_len(d); if (far_ > limit) for (int i = 0; i < 3; i++) m->rel[1][i] += d[i] * (1 - limit / far_);
        hc_shaking(m, 0, own0); hc_shaking(m, 1, m->ax[1]); hc_jolting(m, 0, rel); hc_jolting(m, 1, m->rel[1]); m->n++; m->t = hc_t;
    }
    hc_into(m->look[1], m->ax[1], out, 1);
    memcpy(ax, out, sizeof out);
    pos[0] = org[0] + m->rel[1][0] * cy - m->rel[1][1] * sy; pos[1] = org[1] + m->rel[1][0] * sy + m->rel[1][1] * cy; pos[2] = org[2] + m->rel[1][2];
    for (int i = 0; i < 3; i++) { uint64_t q = cg + 0x115d10 + 4 * i; uint32_t k = key ^ (uint32_t)q, u; memcpy(&u, &pos[i], 4); *(uint32_t *)HP(q) = u ^ k * (k + 2); }
}
/* end of the steadying (steady_sim.c) */
/* rt_fn_hook 0x42a2050(client, entity, out vec3): the offset of the own body in first person, worked out from the view of the frame (reads the client's view
 * axes). Runs 23 to 25: in about 1 of 55 front pictures the own body stands behind its place with its back to the camera, bent, without head and gun, as if
 * placed for a first-person view looking along the front camera; it is drawn in third person in every one of those views (counted) and no other frame's data
 * mixes in (helmet_sync). A test: count when this gives an offset in a whole-body view; [debug] helmet_off 1 = no offset there. */
extern int64_t rt_rec_t0(void); static volatile int hc_off_calls, hc_off_set; static int hc_off_skip;
/* [debug] helmet_skin 1 (a test): the step from a pose to a drawn body, 0x19aef50(scene entry, object, matrices), on workers, for the player's own entity and the
 * special ones (number 0x7fe and up: gun in the hands, gear). One entry per call: which scene entry, flags (+0x568 entity number, +0x56c), hidden models (+0x70, 7 = hidden),
 * the size of the pose, what it wrote (+0x68, +0x584, record at +0x5e4) and the matrices for the card (memory from 0x197d054), compared again at the end of the view.
 * Kept in memory, written to helmet_skin_<n>.csv at the end of the recording. Marks (view -1) from the main thread: start and end of every frame / view. */
struct HcSk { double ms; int frame, tid, mark, ser, gser, ent, state, f568, f56c, nb, nm, ret, u584, same, np, chg; uint8_t hide[24]; int rec0[3], rec1[3]; uint64_t se, obj, surf, up[8]; uint32_t us[8]; float z0, z1, b0[3]; uint64_t h; };
#define HC_SKN 200000
static struct HcSk *hc_sk; static volatile int hc_sk_n, hc_sk_on; static int hc_sk_v0; 
static uint64_t hc_sk_hash(const struct HcSk *k) {   /* (np is 0 since the hook on the matrices' memory, 0x197d054, is gone) */ uint64_t h = 1469598103934665603ull; for (int i = 0; i < k->np; i++) { const uint32_t *p = (const uint32_t *)HP(k->up[i]); for (uint32_t j = 0; j < k->us[i] / 4; j++) h = (h ^ p[j]) * 1099511628211ull; } return h; }
static struct HcSk *hc_sk_new(void) { int i = __atomic_fetch_add(&hc_sk_n, 1, __ATOMIC_SEQ_CST); if (i >= HC_SKN) { __atomic_store_n(&hc_sk_n, HC_SKN, __ATOMIC_SEQ_CST); return NULL; } struct HcSk *k = &hc_sk[i]; memset(k, 0, sizeof *k);
    extern int64_t rt_rec_t0(void); k->ms = (double)(rt_rec_now() - rt_rec_t0()) / 1e6; k->frame = hc_frame; k->tid = (int)GetCurrentThreadId(); k->gser = *(int32_t *)HP(IMG(0xbc73798)); return k; }
static void hc_sk_mark(int view, int end, double ms) { struct HcSk *k; if (!hc_sk_on || !(k = hc_sk_new())) return; k->mark = 1 + end; k->frame = view; k->z0 = (float)ms;
    if (!end) { hc_sk_v0 = (int)(k - hc_sk); return; }
    int n = __atomic_load_n(&hc_sk_n, __ATOMIC_SEQ_CST); if (n > HC_SKN) n = HC_SKN;
    for (int i = hc_sk_v0; i < n; i++) { struct HcSk *q = &hc_sk[i]; if (q->mark || !q->state) continue; q->chg = 1 | (hc_sk_hash(q) != q->h) << 1 | (*(uint64_t *)HP(q->se + 0x68) != q->surf) << 2 | (*(int32_t *)HP(q->se + 0x568) != q->f568) << 3 | (*(uint64_t *)HP(q->se + 0x570) != q->obj) << 4; } }
int hc_skin_hook(Ctx *c) {   /* 0x19aef50; 1 = done here */
    OMNI_INSIDE; if (inside || (!hc_sk_on && !hc_whole())) return 0;
    uint64_t se = c->x[0], obj = c->x[1], pose = c->x[2], cl = hc_client(); if (!se || !obj || !pose || !cl) return 0;
    int f = *(int32_t *)HP(se + 0x568), ent = f >> 10 & 0xfff; if (ent != *(int32_t *)HP(cl + 0x107a70 + 0x2c0) && ent < 0x7fe) return 0;
    if (hc_whole() && (ent == 0x807 || (ent < 0x7fe && *(int32_t *)HP(se + 0x56c) & 0x8000))) hc_fp_v = 1;
    if (!hc_sk_on) return 0;
    struct HcSk *k = hc_sk_new(); if (!k) return 0;
    k->se = se; k->obj = obj; k->f568 = f; k->ent = ent; k->f56c = *(int32_t *)HP(se + 0x56c); k->ser = *(int32_t *)HP(obj + 0xd4); k->same = pose == *(uint64_t *)HP(obj + 0xd8); memcpy(k->hide, HP(se + 0x70), 24);
    k->nb = *(uint8_t *)HP(obj + 0x10) + (*(uint8_t *)HP(obj + 0x14) & 8 ? *(uint16_t *)HP(obj + 0x16) : 0); k->nm = *(uint8_t *)HP(obj + 0xf);
    const float *m = (const float *)HP(pose); k->z0 = 1e9f; k->z1 = -1e9f; memcpy(k->b0, m + 4, 12); for (int i = 0; i < k->nb && i < 256; i++) if (*(uint32_t *)HP(obj + 0x40 + 4 * (i >> 5)) >> (31 - (i & 31)) & 1) { float z = m[8 * i + 6]; if (z < k->z0) k->z0 = z; if (z > k->z1) k->z1 = z; }
    uint64_t id = *(uint64_t *)HP(se + 0x578) + 0x6c; memcpy(k->rec0, HP(id), 12);
    uint64_t lr = c->x[30], sv[31]; memcpy(sv, c->x, sizeof sv);
    inside = 1; rt_call(c, IMG(0x19aef50)); inside = 0;
    k->ret = (int)c->x[0]; k->surf = *(uint64_t *)HP(se + 0x68); k->u584 = *(int32_t *)HP(se + 0x584); memcpy(k->rec1, HP(id), 12); k->h = hc_sk_hash(k); __atomic_store_n(&k->state, 1, __ATOMIC_RELEASE);
    memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr; return 1;
}
int hc_step_hook(Ctx *c) {   /* 0x43e3690(client's data, 0 before the view / 1 after it) from the client frame: helmet_early 3 */
    if (hc_early_on == 3 && hc_whole() && c->x[30] == IMG(0x43e10d4)) { uint64_t cl = hc_client(); if (cl) hc_hold(cl + 0x107a70); }
    return 0;
}
int hc_third_hook(Ctx *c) {   /* 0x451654c(client, player state): third person? Who asks in a whole-body view, and the answer; 1 = done here */
    OMNI_INSIDE; if (inside || !hc_whole()) return 0;
    if (hc_early_on == 2) { uint64_t cl = hc_client(), ps = c->x[1];
        if (cl && ps == cl + 0x107a70) { int set = *(volatile uint32_t *)HP(ps + 0x5174) & 1, worker = GetCurrentThreadId() != hc_main_tid;
            if (!set && worker && hc_yes) { __atomic_add_fetch(&hc_yes_n, 1, __ATOMIC_RELAXED); c->x[0] = 1; return 1; }
            if (set && hc_want && !worker && !hc_sk_on) { uint64_t lr = c->x[30], sv[31]; memcpy(sv, c->x, sizeof sv); inside = 1; rt_call(c, IMG(0x451654c)); inside = 0; hc_yes = c->x[0] & 1; memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr; return 1; } } }
    if (!hc_sk_on) return 0;
    uint64_t lr = c->x[30], ps = c->x[1], cl = hc_client(), sv[31]; memcpy(sv, c->x, sizeof sv); struct HcSk *k = cl ? hc_sk_new() : NULL; if (!k) return 0;
    k->mark = 3; k->se = lr; k->obj = ps - cl - 0x107a70; k->f568 = *(int32_t *)HP(ps + 0x5174) & 1; k->rec0[0] = *(int32_t *)HP(ps + 0x5178); k->rec0[1] = *(int32_t *)HP(ps + 4); k->ent = hc_want;
    inside = 1; rt_call(c, IMG(0x451654c)); inside = 0; k->ret = (int)c->x[0] & 1; if (hc_want && k->f568 && !k->obj && k->tid == (int)hc_main_tid) hc_yes = k->ret; k->rec1[0] = *(int32_t *)HP(ps + 0x5174) & 1;
    memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr; return 1;
}
static void hc_sk_write(void) {
    if (!hc_sk_on) return; hc_sk_on = 0; Sleep(50); static int no; char fn[64]; snprintf(fn, sizeof fn, "helmet_skin_%d.csv", ++no); FILE *f = fopen(fn, "w"); if (!f) return; int n = hc_sk_n; if (n > HC_SKN) n = HC_SKN;
    uint64_t base = *(uint64_t *)HP(IMG(0x5657628));
    fprintf(f, "ms,mark,view,view_ms,thread,ent,entry,object,serial,serial_now,f568,f56c,bones,models,hidden,pose_is_objects,z_min,z_max,x0,y0,z0,ret,surfs,u584,rec_before,rec_after,parts,part_size,end_check\n");
    for (int i = 0; i < n; i++) { const struct HcSk *k = &hc_sk[i];
        if (k->mark == 3) { fprintf(f, "%.3f,ask,%d,,%d,%d,%llx,%llx,%d,%d,%d,%d,%d,%d\n", k->ms, k->frame, k->tid, k->ent, (unsigned long long)(k->se - IMG(0)), (unsigned long long)k->obj, k->ret, k->f568, k->rec1[0], k->rec0[0], k->rec0[1], k->gser); continue; }   /* hook ran, caller, player state against the client's, answer, bit before, after, switch time, time */
        if (k->mark) { fprintf(f, "%.3f,%s,%d,%.3f,%d,,,,,%d\n", k->ms, k->mark == 1 ? "start" : "end", k->frame, k->z0, k->tid, k->gser); continue; }
        char hd[25]; for (int j = 0; j < 24; j++) hd[j] = j < k->nm ? '0' + (k->hide[j] & 15) : '.'; hd[24] = 0;
        fprintf(f, "%.3f,,%d,,%d,%#x,%lld,%llx,%d,%d,%#x,%#x,%d,%d,%s,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%llx,%d,%d/%d/%d,%d/%d/%d,%d,%u,%d\n", k->ms, k->frame, k->tid, k->ent, (long long)(k->se - base), (unsigned long long)k->obj, k->ser, k->gser, k->f568, k->f56c, k->nb, k->nm, hd, k->same, k->z0, k->z1, k->b0[0], k->b0[1], k->b0[2],
                k->ret, (unsigned long long)k->surf, k->u584, k->rec0[0], k->rec0[1], k->rec0[2], k->rec1[0], k->rec1[1], k->rec1[2], k->np, k->np ? k->us[0] : 0, k->chg); }
    fclose(f); fprintf(stderr, "[helmetcam] %s: %d lines\n", fn, n); fflush(stderr);
}
int hc_body_off_hook(Ctx *c) {   /* 1 = done here */
    OMNI_INSIDE; if (inside || !hc_frame || !hc_whole()) return 0;
    uint64_t lr = c->x[30], sv[31], out = c->x[2]; memcpy(sv, c->x, sizeof sv); __atomic_add_fetch(&hc_off_calls, 1, __ATOMIC_RELAXED);
    if (hc_off_skip) { float *o = (float *)HP(out); o[0] = o[1] = o[2] = 0; return 1; }
    inside = 1; rt_call(c, IMG(0x42a2050)); inside = 0;
    float *o = (float *)HP(out); if (o[0] != 0 || o[1] != 0 || o[2] != 0) { int n = __atomic_add_fetch(&hc_off_set, 1, __ATOMIC_RELAXED);
        if (n <= 12) { fprintf(stderr, "[helmetcam] own-body offset %.1f %.1f %.1f in view %d at %.3f s\n", o[0], o[1], o[2], hc_frame, (double)(hc_t - rt_rec_t0()) / 1e9); fflush(stderr); } }
    memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr; return 1;
}
int hc_view_hook(Ctx *c) {   /* 1 = done here */
    OMNI_INSIDE; if (inside || !hc_frame || (uint32_t)c->x[0]) return 0;
    uint64_t lr = c->x[30], sv[31], cl = hc_client(); memcpy(sv, c->x, sizeof sv);
    const struct HcCam *cam = hc_frame > 1 ? &hc_cam[hc_frame - 2] : NULL; int body = cam ? cam->body : hc_style;
    if (cl && body) { uint32_t *f = (uint32_t *)HP(cl + 0x107a70 + 0x5174); (void)f; hc_hold(cl + 0x107a70); hc_want = 1; }
    inside = 1; rt_call(c, IMG(0x42d848c));
    if (cam) { if (cl) hc_beside(c, cl, cam, hc_frame == 3); } else if (hc_style) hc_place(c); else if (cl) hc_mount(cl);
    if (cl) hc_steady(cl, hc_frame, cam && cam->gun);
    inside = 0;
    memcpy(c->x + 19, sv + 19, 10 * sizeof(uint64_t)); c->x[30] = lr;
    return 1;
}
static float *hc_off, hc_off0; static float hc_rim_in;   /* the operator's helmet offset (forward), moved for one helmet frame */
static void hc_rim_back(void) { if (hc_off) *hc_off = hc_off0; hc_off = NULL; }
int hc_own_hook(Ctx *c) {   /* 0x42cafa0: is the game's own helmet camera on? 1 = answered here */
    if (hc_frame != 1 || hc_style || (uint32_t)c->x[0] || c->x[30] != IMG(0x427670c)) return 0;   /* asked by the drawing of the helmet, and only if the helmet models are loaded */
    uint64_t tab = *(uint64_t *)HP(IMG(0x5658188)), cl = hc_client(), p = 0, info = 0; int there = tab && *(int16_t *)HP(tab + 0x1010), n = cl ? *(int32_t *)HP(cl + 0x107d30) : -1;
    if (n >= 0 && n < 256) {   /* the player's operator, as 0x43c0be8 finds it: +0x28 has a helmet camera, +0x2c camera against the helmet (inches), +0x38 angles */
        uint64_t l = *(uint64_t *)HP(cl + 0x196aa0); p = l ? l + 0x13ca0ull * n : n < 1 ? cl + 0x19f600 : 0; int op = p ? *(int32_t *)HP(p + 0x13918) : -1;
        if (op >= 0 && op < 4096) info = *(uint64_t *)HP(IMG(0xecb0000) + 0x20e8 + 0x1a0 + 8ull * op);
    }
    if (info && *(uint8_t *)HP(info + 0x28) && !hc_off) { hc_off = (float *)HP(info + 0x2c); hc_off0 = *hc_off; *hc_off = hc_off0 - hc_rim_in; }
    if (!hc_rim) { hc_rim = 1; fprintf(stderr, "[helmetcam] the game's own helmet camera: helmet model %s\n", there && info && *(uint8_t *)HP(info + 0x28) ? "there" : "missing for this operator"); fflush(stderr); }
    c->x[0] = 1; return 1;
}
int hc_cmd_hook(Ctx *c) {   /* 0x205ea88: may this frame build a player command (stick, mouse, buttons)? Asked by 0x43def38. Not the helmet's: the look input of the frame would be added twice */
    static int on = -1, gen = -1; extern int rt_settings_gen(void), rt_setting_int(const char *, const char *, int);
    if (!hc_frame || c->x[30] != IMG(0x43df774)) return 0;
    if (gen != rt_settings_gen()) { gen = rt_settings_gen(); on = !rt_setting_int("debug", "helmet_cmd", 0); }
    if (!on) return 0;
    c->x[0] = 0; return 1;
}
/* The player's minimap was turned around in single pictures while recording (run 42, 43): the HUD of a normal frame runs early on a worker ([perf] ui_early) and read the map's
 * direction now and then before that frame had set it, so it still was the front camera's. The first normal frame after recorded views makes its HUD at the usual place instead
 * (0 turned maps of 2997 with ui_early 0, 81 of 6280 without). [debug] helmet_hud 0 = as before. */
static int hc_after, hc_hud_on = 1, hc_ear_on = 0, hc_hud_n, hc_ear_n;   /* main thread */
int rt_hc_hud_late(void) { int r = hc_after; hc_after = 0; if (!r || !hc_hud_on || hc_frame) return 0; hc_hud_n++; return 1; }
/* The client frame also tells the sound where the listener is and where they look (0x202b188 clears the places, 0x202b280 sets the first), from the view's camera: with the front
 * camera left and right changed places for every recorded view. Left out there, so the listener of the normal frame stays. Off by default: no difference could
 * be found in the sound (run 45). [debug] helmet_ear 1 = on, 2 = a test: kept and moved in turn, 0.25 s each, beginning with kept at the first picture (= the start of the sound file). */
int hc_ear_hook(Ctx *c, uint32_t fn) {   /* 1 = left out */
    if (!hc_frame || !hc_ear_on || c->x[30] != IMG(fn == 0x202b188 ? 0x43e2f04 : 0x43e2fbc)) return 0;
    if (hc_ear_on == 2) { extern int64_t rt_rec_t0(void); int64_t z = rt_rec_t0(); if (z && hc_t > z && ((hc_t - z) / 250000000) & 1) return 0; }
    hc_ear_n++; return 1;
}
int rt_hc_hud_skip(int part) {   /* 1 = this part of the HUD is not drawn in this frame */
    static int mask = -1, gen = -1; extern int rt_settings_gen(void), rt_setting_int(const char *, const char *, int); if (!hc_frame) return 0;
    if (gen != rt_settings_gen()) { gen = rt_settings_gen(); mask = rt_setting_int("debug", "helmet_skip", 15); }   /* 1, 2, 4 = parts of its drawing, 8 = its update (0x1cb830c, ~25 % of the main thread) */
    return (mask >> part) & 1;
}
/* Steady 60 with all cameras (Luka, 2026-12-20): a recorded view costs the main thread 3 to 5 ms, about 60 % of it in the client frame (0x43def38), which
 * works out the same moment again: no game time has passed since the normal frame. [debug] helmet_lean = bits: these steps are left out of the recorded
 * views (called from the client frame only; none of them returns anything). Default 22 = bits 1, 2, 4: no difference in any picture (run 19), 1 to 3 fps more
 * once the encoding was cheap (run 21). Bit 0 widens the cinematic view, 3 may turn the head, 5 and one of 6 to 15 take the gun or the body away. tools/record/rec_lean_plan.py measures them one by one. */
static const struct { uint32_t fn, lr; } hc_steps[] = {
    { 0x43f6ed4, 0x43e10c8 },   /* bit 0 */
    { 0x43cc348, 0x43e0500 },
    { 0x43e3488, 0x43df200 },
    { 0x43dd8b8, 0x43e29c4 },
    { 0x471a02c, 0x43e332c },   /* bit 4 */
    { 0x42effa4, 0x42d9110 },
    { 0x43d3f68, 0x43dee48 },
    { 0x43cda74, 0x43df654 },
    { 0x42e94f8, 0x43e05ec },   /* bit 8 */
    { 0x2d1ccf0, 0x43df620 },
    { 0x4274a18, 0x43e1114 },
    { 0x42bcb04, 0x43df568 },
    { 0x42e1a0c, 0x43e29d4 },   /* bit 12 */
    { 0x430a024, 0x43e1334 },
    { 0x4120bec, 0x43e1350 },
    { 0x1abf250, 0x43e2880 },
};
int hc_lean_hook(Ctx *c, uint32_t fn) {   /* 1 = left out */
    if (hc_early_on == 4 && fn == 0x43f6ed4 && hc_whole() && c->x[30] == IMG(0x43e10c8)) { uint64_t cl = hc_client(); if (cl) hc_hold(cl + 0x107a70); }
    static int mask, gen = -1; extern int rt_settings_gen(void), rt_setting_int(const char *, const char *, int); if (!hc_frame) return 0;
    for (int i = 0; i < (int)(sizeof hc_steps / sizeof *hc_steps); i++) if (hc_steps[i].fn == fn && c->x[30] == IMG(hc_steps[i].lr)) {   /* the return address is in the client frame: main thread */
        if (gen != rt_settings_gen()) { gen = rt_settings_gen(); mask = rt_setting_int("debug", "helmet_lean", 22); }
        return mask >> i & 1; }
    return 0;
}
/* which view a frame is, from its end on the main thread to its present on the render thread: kept with the frame's data */
static struct { volatile uint64_t data; volatile int helmet; volatile int64_t t; } hc_tag[16]; static int64_t hc_t0;
static volatile uint32_t hc_shown;        /* normal frames shown since the recording began */
static volatile int hc_cur; static volatile int64_t hc_cur_t;   /* render thread: the frame it is working on */
static int hc_same;                      /* the normal frame being made goes into the player's video (main thread) */
static int hc_mark(uint64_t d) {
    int i, k = -1, tag = hc_frame ? hc_frame : hc_same ? REC_PLAYER : 0;
    for (i = 0; i < 16; i++) { if (hc_tag[i].data == d) break; if (k < 0 && !hc_tag[i].data) k = i; }
    if (i == 16) { if (!tag || !d) return 0; i = k < 0 ? (int)(d >> 8 & 15) : k; }   /* known data gets every mark, unknown data only a helmet's */
    hc_tag[i].helmet = tag; hc_tag[i].t = hc_t; __atomic_store_n(&hc_tag[i].data, d, __ATOMIC_RELEASE); return 0;
}
int hc_give_hook(Ctx *c) { return hc_mark(c->x[0]); }   /* 0x1349ca8(data): the render thread gets the frame's data, from 0x127d45c in the middle of the frame or at its end */
int hc_issue_hook(Ctx *c) { (void)c; return hc_mark(*(uint64_t *)HP(IMG(0x5f94cf0))); }   /* 0x127d530: end of the frame; without a render thread the frame is drawn from here */
int hc_render_hook(Ctx *c) {   /* 0x24e053c(data): the render thread draws and presents a frame */
    int h = 0; for (int i = 0; i < 16; i++) if (hc_tag[i].data == c->x[0] && c->x[0]) { h = hc_tag[i].helmet; hc_cur_t = hc_tag[i].t; }
    hc_cur = h; return 0;
}
int rt_hc_drawing_helmet(void) { return hc_cur && hc_cur != REC_PLAYER; }   /* render thread: the frame it draws is a recorded view, not the player's (FSR 4 leaves it out, shims_vulkan.c fx_*) */
static struct { volatile int helmet; volatile int64_t t; } hc_img[16];   /* per swapchain image */
void rt_hc_acquired(uint32_t i) { if (i < 16) { hc_img[i].t = hc_cur_t; __atomic_store_n(&hc_img[i].helmet, hc_cur, __ATOMIC_RELEASE); } }   /* render thread: the frame it is working on gets image i */
int rt_hc_next_helmet(uint32_t i) { int v = i < 16 ? __atomic_load_n(&hc_img[i].helmet, __ATOMIC_ACQUIRE) : 0; return v && v != REC_PLAYER; }   /* present thread: image i is the helmet's */
static volatile int64_t hc_pres_t[REC_V + 1];   /* the frame time of the last picture of each view the present thread had */
int rt_hc_presented(uint32_t i, int64_t *t) { if (!rt_hc_next_helmet(i)) { hc_shown++; return 0; } *t = hc_img[i].t; int v = hc_img[i].helmet; if (v > 0 && v <= REC_V) __atomic_store_n(&hc_pres_t[v], *t, __ATOMIC_RELEASE); return v; }   /* which view */
int rt_hc_player(uint32_t i, int64_t *t) { if (i >= 16 || __atomic_load_n(&hc_img[i].helmet, __ATOMIC_ACQUIRE) != REC_PLAYER) return 0; *t = hc_img[i].t; return 1; }   /* present thread: the normal frame in image i goes into the player's video */
static int hc_yaw_log, hc_yaw_n; static float hc_yaw(void) { uint64_t cl = hc_client(); return cl ? *(float *)HP(cl + 0x107a70 + 0x2d0) : -999; }   /* [debug] helmet_yaw: the player's yaw before and after each view (the first recording of a match turned it to -180) */
static int hc_sync, hc_sync_late, hc_sync_n; static double hc_sync_ms; static FILE *hc_ticks;
static int hc_fps(void) { extern int rt_setting_int(const char *, const char *, int); int v = rt_setting_int("record", "fps", 60); return v < 10 ? 10 : v > 120 ? 120 : v; }
int rt_hc_extra_fps(void) { return rt_hc_on && rt_rec_active() ? hc_fps() * hc_views : 0; }   /* the game's frame limiter counts the recorded frames too: gfx_settings.c raises the limit by them */
static int hc_wait;   /* [debug] helmet_wait (tests): 1 = before a whole-body view the view before it must have reached the present, 2 = at its end it must have itself, before the third-person state goes; 4 = every recorded view must be finished on the graphics card before the next one starts, 8 = only the whole-body view (does the card still read a pose that the next views write over?) */
static volatile int64_t hc_done_t[REC_V + 1]; static int hc_done_n, hc_done_late;
int rt_hc_want_idle(void) { return hc_wait & 12; }
void rt_hc_done(int v, int64_t t) { if (v > 0 && v <= REC_V) __atomic_store_n(&hc_done_t[v], t, __ATOMIC_RELEASE); }   /* present thread: the card is idle after this view */
static void hc_wait_done(int v) { int64_t t0 = rt_rec_now(); hc_done_n++; while (__atomic_load_n(&hc_done_t[v], __ATOMIC_ACQUIRE) != hc_t) { if (rt_rec_now() - t0 > 100000000) { hc_done_late++; break; } SwitchToThread(); } }
static int hc_view_whole(int v) { return v > 1 && v < 4 ? hc_cam[v - 2].body : v == 1 && hc_style; }
static void hc_wait_present(int v) { int64_t t0 = rt_rec_now(); while (__atomic_load_n(&hc_pres_t[v], __ATOMIC_ACQUIRE) != hc_t && rt_rec_now() - t0 < 30000000) SwitchToThread(); }
int hc_scr_hook(Ctx *c) {   /* 1 = drawn here */
    extern int rt_in_frontend(void); static int in; static int64_t due;
    if (c->x[30] != IMG(0x144b1c8) || in || !rt_hc_on || !rt_rec_active() || rt_in_frontend()) return 0;
    uint64_t sv[31]; memcpy(sv, c->x, sizeof sv);
    int fps = hc_fps(), rec; int64_t now = rt_rec_now(), step = 1000000000ll / fps;
    if ((rec = now >= due - 4000000)) { due = now - due > 3 * step ? now + step : due + step; hc_t = now; }   /* the same moment for the normal frame and the extra ones */
    if (hc_yaw_log && hc_yaw_n < 400) { static float last = -999; float y = hc_yaw(); if (y != last && last != -999) { hc_yaw_n++; fprintf(stderr, "[helmetcam] yaw between frames at %.3f s: %.3f -> %.3f\n", (double)(now - hc_t0) / 1e9, last, y); } last = y; }
    in = 1; hc_same = rec && hc_mask >> (REC_PLAYER - 1) & 1; { extern int rt_jt_on(void); extern int64_t rt_jt_view(int, int64_t); int64_t j = rt_jt_on() ? rt_jt_view(0, 0) : 0; hc_sk_mark(0, 0, 0); rt_call(c, IMG(0x209f754)); hc_sk_mark(0, 1, 0); if (j) rt_jt_view(0, j); } hc_same = 0; hc_main_tid = GetCurrentThreadId();
    { float a = *(float *)HP(IMG(0x5f94dd8)); if (a > 0) { if (hc_fov_ref <= 0) hc_fov_ref = hc_fov_n[0] = hc_fov_n[1] = a; if (a < hc_fov_n[0]) hc_fov_n[0] = a; if (a > hc_fov_n[1]) hc_fov_n[1] = a; if (fabsf(a - hc_fov_ref) > 0.05f * hc_fov_ref) hc_fov_far++; } }
    if (rec && hc_views) {
        /* img+0x5f94dd8: tan of half the vertical angle of view of the frame drawn last. The mouse's aim speed reads it (shims_window.c dl_aim_factor), and
         * after the views it held the last camera's, which does not zoom: aiming turned about 10 % too fast while recording (Luka, beta f6010a4). Put back. */
        float *fov = (float *)HP(IMG(0x5f94dd8)), fov0 = *fov;
        hc_keep_view(0);
        for (int v = 1; v < REC_PLAYER; v++) if (hc_mask >> (v - 1) & 1) {
            if (hc_wait & 1 && hc_view_whole(v)) for (int q = v - 1; q > 0; q--) if (hc_mask >> (q - 1) & 1) { hc_wait_present(q); break; }
            memcpy(c->x, sv, sizeof sv); hc_frame = v; float yaw0 = hc_yaw(); { extern int rt_jt_on(void); extern int64_t rt_jt_view(int, int64_t); int64_t j = rt_jt_on() ? rt_jt_view(v, 0) : 0; extern int64_t rt_rec_t0(void); hc_sk_mark(v, 0, (double)(hc_t - rt_rec_t0()) / 1e6); hc_fp_v = 0; if (hc_early_on == 1 && hc_view_whole(v)) { uint64_t cl = hc_client(); if (cl) hc_hold(cl + 0x107a70); } rt_call(c, IMG(0x209f754)); if (j) rt_jt_view(v, j); hc_sk_mark(v, 1, (double)(hc_t - rt_rec_t0()) / 1e6); }
            if (hc_view_whole(v)) { hc_fp_all++; if (hc_fp_v) hc_fp_n++; }
            if (hc_wait & 2 && hc_view_whole(v)) hc_wait_present(v);
            if (hc_wait & 4 || (hc_wait & 8 && hc_view_whole(v))) hc_wait_done(v);
            if (hc_pf && hc_view_whole(v)) { extern int64_t rt_rec_t0(void); hc_pose_end((double)(hc_t - rt_rec_t0()) / 1e6); }
            { float y1 = hc_yaw(); if (hc_yaw_log && hc_yaw_n < 400 && (y1 != yaw0 || hc_yaw_n < 12)) { hc_yaw_n++; fprintf(stderr, "[helmetcam] yaw in view %d at %.3f s: %.3f -> %.3f\n", v, (double)(hc_t - hc_t0) / 1e9, yaw0, y1); } }
            if (hc_want) { uint64_t cl = hc_client(); hc_lost[4]++; if (cl && !(*(uint32_t *)HP(cl + 0x107a70 + 0x5174) & 1)) hc_lost[2]++; if (!__atomic_exchange_n(&hc_drew, 0, __ATOMIC_SEQ_CST)) hc_lost[5]++; } hc_want = 0; hc_frame = 0; hc_rim_back();
            hc_unhold();
        }
        hc_keep_view(1); *fov = fov0; hc_after = 1;
        if (hc_sync > 0) {   /* [debug] helmet_sync: wait until the last recorded view of this moment reached the present (a test: does the next frame's data mix into it?) */
            int last = 0; for (int v = 1; v < REC_PLAYER; v++) if (hc_mask >> (v - 1) & 1) last = v; int64_t t0 = rt_rec_now();
            while (last && __atomic_load_n(&hc_pres_t[last], __ATOMIC_ACQUIRE) != hc_t) { if (rt_rec_now() - t0 > hc_sync * 1000000ll) { hc_sync_late++; break; } SwitchToThread(); }
            hc_sync_ms += (rt_rec_now() - t0) / 1e6; hc_sync_n++;
        }
    }
    if (hc_ticks && rt_hc_on) { extern int64_t rt_rec_t0(void); int64_t z = rt_rec_t0(); if (z) fprintf(hc_ticks, "%.3f,%d,%.3f\n", (double)(hc_t - z) / 1e6, rec, (double)(rt_rec_now() - z) / 1e6); }   /* [debug] helmet_ticks: every frame: moment of the views (ms from the videos' start), recorded or not, now */
    in = 0; memcpy(c->x + 19, sv + 19, 12 * sizeof(uint64_t));
    return 1;
}
/* the shortcut, from the window thread (F9) or the controller loop (View + RB) */
static volatile int hc_press; static int hc_space;
int rt_hc_have(void) { extern const char *wzm_channel(void); return !strcmp(wzm_channel(), "beta"); }   /* builds of the beta channel only (Luka); a test build: [net] channel=beta */
void rt_hc_toggle(void) { if (rt_hc_have()) hc_press = 1; }
static void hc_tick(void) {   /* 0.1 s */
    extern int rt_in_frontend(void); extern double rt_setting_num(const char *, const char *, double);
    int press = __atomic_exchange_n(&hc_press, 0, __ATOMIC_SEQ_CST);
    if (!rt_hc_on) {
        if (!press) return;
        if (rt_in_frontend()) { fprintf(stderr, "[helmetcam] only in a match\n"); fflush(stderr); return; }
        hc_style = (int)rt_setting_num("record", "helmet_style", 0); hc_rim = 0;
        hc_cfg[0] = (float)rt_setting_num("record", "helmet_forward", 8); hc_cfg[1] = (float)rt_setting_num("record", "helmet_left", 0); hc_cfg[2] = (float)rt_setting_num("record", "helmet_up", 3);
        hc_cfg[3] = (float)rt_setting_num("record", "helmet_wide", hc_style ? 1.45 : 1.1); hc_rim_in = (float)rt_setting_num("record", "helmet_edge", 2); hc_cfg[4] = (float)rt_setting_num("debug", "helmet_log", 0);
        hc_own[0] = (float)rt_setting_num("record", "helmet_back", 0); hc_own[1] = (float)rt_setting_num("record", "helmet_side", 1.5); hc_own[2] = (float)rt_setting_num("record", "helmet_above", 2);
        hc_zoom = (int)rt_setting_num("record", "helmet_zoom", 0); memset(hc_tan, 0, sizeof hc_tan);
        static const struct HcCam def[2] = { { 2.5f, 4, 1.5f, 3, 0, 1, 0, 1 }, { 2, 3, 1.5f, 0, 2, 1.3f, 1, 1 } }; static const char *const nm[2] = { "cinematic", "front" };
        hc_calm = (float)rt_setting_num("record", "steady", 0) / 100; hc_calm = hc_calm < 0 ? 0 : hc_calm > 1 ? 1 : hc_calm; memset(hc_st, 0, sizeof hc_st);
        if (hc_track) { fclose(hc_track); hc_track = NULL; }   /* here and not at the stop: the main thread may still write then */
        if (rt_setting_num("debug", "helmet_track", 0) != 0) hc_track = fopen("helmet_track.csv", "w");
        hc_sk_write(); if (rt_setting_num("debug", "helmet_skin", 0) != 0) { if (!hc_sk) hc_sk = calloc(HC_SKN, sizeof *hc_sk); hc_sk_n = 0; hc_sk_v0 = 0; hc_sk_on = hc_sk != NULL; }
        if (hc_pf) { fclose(hc_pf); hc_pf = NULL; } if (hc_po) { fclose(hc_po); hc_po = NULL; } hc_pa_n = hc_pl_ok = hc_po_n = 0;
        if (rt_setting_num("debug", "helmet_pose", 0) != 0) { static int n; char fn[64]; snprintf(fn, sizeof fn, "helmet_pose_%d.csv", ++n); FILE *f = fopen(fn, "w"); snprintf(fn, sizeof fn, "helmet_pose_%d_odd.csv", n); hc_po = fopen(fn, "w");
            if (hc_po) fprintf(hc_po, "ms,when,bone,qx,qy,qz,qw,x,y,z\n");
            if (f) { fprintf(f, "ms,drawings,bones_end,nan_drawn,nan_end,move_drawn,bone,move_end,bone,changed_after_drawing,bone,same_serial,head_x,head_y,head_z,muzzle,muzzle_x,muzzle_y,muzzle_z\n"); hc_pf = f; } }
        if (hc_ticks) { fclose(hc_ticks); hc_ticks = NULL; } if (rt_setting_num("debug", "helmet_ticks", 0) != 0) { char tn[64]; static int k; snprintf(tn, sizeof tn, "helmet_ticks_%d.csv", ++k); hc_ticks = fopen(tn, "w"); }
        hc_sync = (int)rt_setting_num("debug", "helmet_sync", 0); hc_wait = (int)rt_setting_num("debug", "helmet_wait", 0); { extern volatile int rt_hc_barrier; rt_hc_barrier = (int)rt_setting_num("debug", "helmet_barrier", 0); } hc_yaw_log = (int)rt_setting_num("debug", "helmet_yaw", 0); hc_yaw_n = 0; hc_aimkeep = (int)rt_setting_num("debug", "helmet_aimkeep", 1); hc_early_on = (int)rt_setting_num("debug", "helmet_early", 2); hc_hud_on = rt_setting_num("debug", "helmet_hud", 1) != 0; hc_ear_on = (int)rt_setting_num("debug", "helmet_ear", 0); hc_hud_n = hc_ear_n = 0; hc_again = hc_fp_n = hc_fp_all = 0; hc_yes = 1; hc_yes_n = 0; hc_fov_ref = 0; hc_fov_far = 0; hc_sync_late = hc_sync_n = 0; hc_sync_ms = 0;
        hc_mask = rt_setting_num("record", "helmet", 1) != 0; hc_views = hc_mask; if (rt_setting_num("record", "player", 1) != 0) hc_mask |= 1 << (REC_PLAYER - 1);
        for (int k = 0; k < 2; k++) {
            float v[8]; const float d[8] = { def[k].left, def[k].fwd, def[k].up, def[k].turn, def[k].tilt, def[k].wide, (float)def[k].body, (float)def[k].gun }; static const char *const part[8] = { "left", "forward", "above", "turn", "tilt", "wide", "body", "gun" };
            for (int i = 0; i < 8; i++) { char key[40]; snprintf(key, sizeof key, "%s_%s", nm[k], part[i]); v[i] = (float)rt_setting_num("record", key, d[i]); }
            hc_cam[k] = (struct HcCam){ v[0], v[1], v[2], v[3], v[4], v[5], v[6] != 0, v[7] != 0 };
            if (rt_setting_num("record", nm[k], 1) != 0) { hc_mask |= 2 << k; hc_views++; }
        }
        if (!hc_mask) hc_mask = hc_views = 1;
        hc_live = 0; hc_ent = 0; hc_seen = 0; hc_muz_t = 0; hc_shown = 0; memset((void *)hc_lost, 0, sizeof hc_lost); hc_early = hc_drew = hc_ahead = 0; hc_off_calls = hc_off_set = 0; hc_skel_early = hc_skel_n = hc_skel_busy = 0; hc_done_n = hc_done_late = 0; hc_skel_fix = (int)rt_setting_num("debug", "helmet_skel", 0); hc_off_skip = (int)rt_setting_num("debug", "helmet_off", 0); { extern int rt_setting_int(const char *, const char *, int); hc_body_fix = rt_setting_int("debug", "helmet_body", 1); } hc_t0 = rt_rec_now(); if (rt_rec_start(hc_mask)) rt_hc_on = 1;
    } else if (press || rt_in_frontend() || !rt_rec_active() || (++hc_space % 20 == 0 && rt_rec_space_low())) {
        rt_hc_on = 0; hc_live = 0; hc_sk_write(); rt_rec_stop(0); if (hc_track) fflush(hc_track); if (hc_ticks) fflush(hc_ticks); if (hc_pf) fflush(hc_pf); if (hc_po) fflush(hc_po);
        fprintf(stderr, "[helmetcam] pose: bones done before the drawing in %d of %d whole-body drawings%s, %d times the object was busy\n", hc_skel_early, hc_skel_n, hc_skel_fix ? " (started anew)" : "", hc_skel_busy);
        { extern void rt_hc_queues(char *, int); char b[256]; rt_hc_queues(b, sizeof b); fprintf(stderr, "[helmetcam] submits per graphics queue since the start: %s\n", b); }
        if (hc_views) fprintf(stderr, "[helmetcam] HUD at its usual place in %d normal frames, listener kept %d times\n", hc_hud_n, hc_ear_n / 2);
        if (hc_fp_all) fprintf(stderr, "[helmetcam] early %d: body drawn as first person in %d of %d whole-body views, switch time cleared again %d times, %d answers changed; normal view: angle (tan) %.4f at the start, %.4f to %.4f, %d frames more than 5 %% away from it\n", hc_early_on, hc_fp_n, hc_fp_all, hc_again, hc_yes_n, hc_fov_ref, hc_fov_n[0], hc_fov_n[1], hc_fov_far);
        if (hc_done_n) fprintf(stderr, "[helmetcam] waited for the graphics card after %d views, %d times in vain\n", hc_done_n, hc_done_late);
        fprintf(stderr, "[helmetcam] own-body offset asked %d times in whole-body views, %d of them gave one%s\n", hc_off_calls, hc_off_set, hc_off_skip ? " (left out)" : "");
        if (hc_sync_n) fprintf(stderr, "[helmetcam] waited for the present %d times, %.2f ms on average, %d times longer than %d ms\n", hc_sync_n, hc_sync_ms / hc_sync_n, hc_sync_late, hc_sync);
        if (hc_lost[4]) fprintf(stderr, "[helmetcam] whole body in %d views: third-person state gone %d times before the drawing%s, %d after it, %d at the end; no head %d times; drawn before the hook %d times, %d views not drawn after it; switch time ahead %d times%s\n", hc_lost[4], hc_lost[0], hc_body_fix ? " (set again)" : "", hc_lost[1], hc_lost[2], hc_lost[3], hc_early, hc_lost[5], hc_ahead, hc_body_fix ? " (cleared for the view)" : "");
        fprintf(stderr, "[helmetcam] off: the normal view ran at %.0f fps next to it\n", hc_shown * 1e9 / (double)(rt_rec_now() - hc_t0 + 1));
        for (int v = 1; v <= REC_V; v++) if (hc_st[v].n > 3) fprintf(stderr, "[helmetcam] camera %d: shaking %.3f degrees per picture, %.3f after steadying; place %.3f inches, %.3f after (%d pictures)\n", v, hc_st[v].shake[0] * 57.2958f / (float)hc_st[v].n, hc_st[v].shake[1] * 57.2958f / (float)hc_st[v].n, hc_st[v].jolt[0] / (float)hc_st[v].n, hc_st[v].jolt[1] / (float)hc_st[v].n, hc_st[v].n);
        fflush(stderr); }
}
