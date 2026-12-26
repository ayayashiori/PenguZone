/* [helmetcam] video recorder: record.c (encoder), shims_vulkan.c (frames), shims_audio.c (sound), helmet_cam.inc (view, shortcut) */
#pragma once
#include <stdint.h>
typedef struct { const uint8_t *px; uint32_t w, h; int bgra, slot, shared; int64_t t; } RecFrame;   /* 4 bytes per pixel, rows without gaps; t in ns */
#define REC_N 6                          /* pictures on their way, per video */
#define REC_V 4                          /* videos at once: 0 the helmet camera, 1 the cinematic camera, 2 the front camera, 3 the player's own view with the HUD */
#define REC_PLAYER 4                     /* view number (video + 1) of the player's own view: the normal frame, not an extra one */
extern volatile int rt_rec_on;           /* bit per video: its frames are being copied */
int64_t rt_rec_now(void);
int rt_rec_start(int mask); void rt_rec_stop(int wait_ms); int rt_rec_active(void);
int rt_rec_space_low(void);   /* less than 1 GB left in the recording folder (checked by helmet_cam.inc every 2 s) */ int rt_rec_seconds(void);
void rt_rec_audio(const void *data, int frames, int rate, int ch, int is_float);
int rt_rec_vk_next(int v, RecFrame *f, int ms); void rt_rec_vk_done(int v, const RecFrame *f); void rt_rec_vk_reset(int v); void rt_rec_vk_start(void); int rt_rec_vk_dropped(int v);   /* shims_vulkan.c */
int rt_rec_vk_luid(uint8_t luid[8]); int rt_rec_vk_share(int v, void *const *h, uint32_t w, uint32_t ht, int bgra); void rt_rec_vk_unshare(int v);   /* RecFrame.shared: the picture is in the slot's Direct3D texture (record_gpu.inc), px is not valid */
