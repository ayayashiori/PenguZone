/* [helmetcam] Video recorder for the helmet camera (2026-12-18, Luka: "a shortcut that records a video from the helmet camera").
 * One thread per video (record.h) takes the frames shims_vulkan.c copied (rec_frame_*), turns them into NV12 and encodes AV1, HEVC or H.264
 * ([record] codec: hevc, av1, h264; the next simpler one if the graphics card cannot) into an MP4
 * without sound. The sound of the game goes into one file of its own, sound_*.wav (Luka: "the audio should be recorded once cleanly and be turned off
 * inside the videos"): uncompressed, beginning with the first picture of the videos.
 * Windows: Media Foundation (loaded at run time, so the game still starts on Windows N without it), the GPU's encoder when there
 * is one. Internal use, Windows only (Luka). The view itself is in helmet_cam.inc, notes in notes/progress/2026-12-18-helmet-camera.md. */
#include "rt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <pthread.h>
#include "record.h"
#include "rt_dev.h"
extern const char *rt_setting(const char *, const char *, const char *); extern int rt_setting_int(const char *, const char *, int);

volatile int rt_rec_on;                 /* frames are being copied (shims_vulkan.c) and sound is kept (shims_audio.c) */
static struct Rec {
    volatile int busy, stop;            /* the encoder thread runs; asked to end */
    char path[600];
    int mbps, codec, vw, vh;      /* vw, vh: size of the video */
    const char *enc;                    /* AV1, HEVC or H.264 */
#ifdef _WIN32
    struct IMFSinkWriter *w; unsigned long vs; struct RecGpu *g; int nogpu;   /* record_gpu.inc; nogpu: it failed in this recording */
#endif
} rec[REC_V];
static volatile int64_t rec_t0;         /* time of the first frame, the same for all videos: they fit together in an editor */
static int64_t rec_begin; static volatile int64_t rec_go; static volatile int rec_want, rec_ready;   /* when the shortcut was pressed; when all encoders were open; bit per video: wanted / its encoder is open */
static void rec_off(struct Rec *r) { __atomic_and_fetch(&rt_rec_on, ~(1 << (r - rec)), __ATOMIC_SEQ_CST); }

int64_t rt_rec_now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec; }

/* ---- sound: what the game sends to the output device, as 16-bit stereo ---- */
#define AUR (48000 * 4)
static int16_t au[AUR][2]; static int au_w, au_n, au_rate; static int64_t au_end; static pthread_mutex_t au_mu = PTHREAD_MUTEX_INITIALIZER;
void rt_rec_audio(const void *data, int frames, int rate, int ch, int is_float) {
    if (ch < 2) return;   /* the game opens a second stream with one channel (voice): only the stereo one is the game sound */
    if (!rt_rec_on) { au_rate = rate; return; }
    if (frames <= 0 || ch < 1) return;
    const float *f = data; const int16_t *s = data; int r = ch > 1 ? 1 : 0;
    pthread_mutex_lock(&au_mu);
    if (au_rate != rate) { au_rate = rate; au_n = 0; }
    for (int i = 0; i < frames; i++) {
        for (int k = 0; k < 2; k++) {
            float v = is_float ? f[i * ch + (k ? r : 0)] * 32767.0f : s[i * ch + (k ? r : 0)];
            if (ch >= 6) { float c = is_float ? f[i * ch + 2] * 32767.0f : s[i * ch + 2], b = is_float ? f[i * ch + 4 + k] * 32767.0f : s[i * ch + 4 + k]; v = (v + 0.707f * (c + b)) * 0.6f; }   /* 5.1 */
            au[au_w][k] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
        au_w = (au_w + 1) % AUR; if (au_n < AUR) au_n++;
    }
    au_end = rt_rec_now();
    pthread_mutex_unlock(&au_mu);
}
static int au_take(int16_t (*out)[2], int max, int64_t *end) {   /* oldest first; end = when the newest one kept came in */
    pthread_mutex_lock(&au_mu);
    int n = au_n < max ? au_n : max, p = (au_w - au_n + 2 * AUR) % AUR;
    for (int i = 0; i < n; i++) { out[i][0] = au[p][0]; out[i][1] = au[p][1]; p = (p + 1) % AUR; }
    au_n -= n; *end = au_end;
    pthread_mutex_unlock(&au_mu); return n;
}

/* ---- RGBA / BGRA -> NV12 (BT.709, 16..235) ---- */
#if defined(__x86_64__)
#define REC_FAST __attribute__((target("avx2"), noinline))
#else
#define REC_FAST __attribute__((noinline))
#endif
REC_FAST static void row_y(uint8_t *restrict y, const uint8_t *restrict p, int w, int cr, int cb) {
    const uint16_t a = (uint16_t)cr, b = (uint16_t)cb;
    for (int x = 0; x < w; x++) y[x] = (uint8_t)((uint16_t)(p[4 * x] * a + p[4 * x + 1] * 157 + p[4 * x + 2] * b + 4224) >> 8);
}
REC_FAST static void row_uv(uint8_t *restrict uv, const uint8_t *restrict p, const uint8_t *restrict q, int w, int bgra) {
    for (int x = 0; x < w / 2; x++) {
        int c0 = p[8 * x] + p[8 * x + 4] + q[8 * x] + q[8 * x + 4], g = p[8 * x + 1] + p[8 * x + 5] + q[8 * x + 1] + q[8 * x + 5], c2 = p[8 * x + 2] + p[8 * x + 6] + q[8 * x + 2] + q[8 * x + 6];
        int r = bgra ? c2 : c0, b = bgra ? c0 : c2;
        uv[2 * x] = (uint8_t)((-26 * r - 86 * g + 112 * b + 131584) >> 10); uv[2 * x + 1] = (uint8_t)((112 * r - 102 * g - 10 * b + 131584) >> 10);
    }
}
static void to_nv12(uint8_t *out, const RecFrame *f, int w, int h) {
    for (int y = 0; y < h; y++) row_y(out + (size_t)y * w, f->px + (size_t)y * f->w * 4, w, f->bgra ? 16 : 47, f->bgra ? 47 : 16);
    for (int y = 0; y < h / 2; y++) row_uv(out + (size_t)w * h + (size_t)y * w, f->px + (size_t)(2 * y) * f->w * 4, f->px + (size_t)(2 * y + 1) * f->w * 4, w, f->bgra);
}

/* ---- the file: enc_open / enc_video / enc_close ---- */
#ifdef _WIN32
#define COBJMACROS
#define INITGUID
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <shlobj.h>
/* Paths are UTF-8 here. [record] folder (the launcher's "Save recordings in", Game page) is UTF-8; a value written by hand in the code page works too. */
static void rec_wide(const char *u, WCHAR *w, int n) { if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, u, -1, w, n)) MultiByteToWideChar(CP_ACP, 0, u, -1, w, n); for (WCHAR *q = w; *q; q++) if (*q == L'/') *q = L'\\'; }   /* the shell wants \\ */
static FILE *rec_fopen(const char *p, const char *m) { WCHAR w[700], wm[8]; rec_wide(p, w, 700); MultiByteToWideChar(CP_ACP, 0, m, -1, wm, 8); return _wfopen(w, wm); }
static void *rec_sh(const char *fn) { static HMODULE sh; if (!sh) sh = LoadLibraryA("shell32.dll"); return sh ? (void *)GetProcAddress(sh, fn) : NULL; }   /* the game does not link shell32 */
static const GUID enc_mode = { 0x1c0608e9, 0x370c, 0x4710, { 0x8a, 0x58, 0xcb, 0x61, 0x81, 0xc4, 0x24, 0x23 } }, enc_rate = { 0xf7222374, 0x2144, 0x4815, { 0xb5, 0x50, 0xa3, 0x7f, 0x8e, 0x12, 0xee, 0x52 } };   /* CODECAPI_AVEncCommonRateControlMode, _AVEncCommonMeanBitRate */
static const GUID enc_gop = { 0x95f31b26, 0x95a4, 0x41aa, { 0x93, 0x03, 0x24, 0x6a, 0x7f, 0xc6, 0xee, 0xf1 } };   /* CODECAPI_AVEncMPVGOPSize: a key picture every so many; without it only the first one was (jumping to a later spot decoded everything before it) */
static HRESULT (WINAPI *p_start)(ULONG, DWORD), (WINAPI *p_type)(IMFMediaType **), (WINAPI *p_sample)(IMFSample **), (WINAPI *p_buf)(DWORD, IMFMediaBuffer **),
               (WINAPI *p_attr)(IMFAttributes **, UINT32), (WINAPI *p_writer)(LPCWSTR, IMFByteStream *, IMFAttributes *, IMFSinkWriter **);
#define U64(a, b) ((UINT64)(a) << 32 | (UINT32)(b))
static int mf_load1(void) {
    static int st; if (st) return st > 0;
    HMODULE a = LoadLibraryA("mfplat.dll"), b = LoadLibraryA("mfreadwrite.dll"); st = -1;
    if (!a || !b) { fprintf(stderr, "[rec] Media Foundation is missing (Windows N: install the Media Feature Pack)\n"); return 0; }
    p_start = (void *)GetProcAddress(a, "MFStartup"); p_type = (void *)GetProcAddress(a, "MFCreateMediaType"); p_sample = (void *)GetProcAddress(a, "MFCreateSample");
    p_buf = (void *)GetProcAddress(a, "MFCreateMemoryBuffer"); p_attr = (void *)GetProcAddress(a, "MFCreateAttributes"); p_writer = (void *)GetProcAddress(b, "MFCreateSinkWriterFromURL");
    if (!p_start || !p_type || !p_sample || !p_buf || !p_attr || !p_writer || FAILED(p_start(MF_VERSION, MFSTARTUP_FULL))) return 0;
    st = 1; return 1;
}
static int mf_load(void) { static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; pthread_mutex_lock(&m); int ok = mf_load1(); pthread_mutex_unlock(&m); return ok; }
static void vtype(IMFMediaType *t, const GUID *sub, int w, int h, int fps) {
    IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, &MFMediaType_Video); IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, sub);
    IMFMediaType_SetUINT64(t, &MF_MT_FRAME_SIZE, U64(w, h)); IMFMediaType_SetUINT64(t, &MF_MT_FRAME_RATE, U64(fps, 1)); IMFMediaType_SetUINT64(t, &MF_MT_PIXEL_ASPECT_RATIO, U64(1, 1));
    IMFMediaType_SetUINT32(t, &MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive); IMFMediaType_SetUINT32(t, &MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709);
    IMFMediaType_SetUINT32(t, &MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709); IMFMediaType_SetUINT32(t, &MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709);
    IMFMediaType_SetUINT32(t, &MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235);
}
#include "record_gpu.inc"
static int enc_try(struct Rec *r, int w, int h, int fps, int mbps, int hw, int codec) {   /* codec: 0 H.264, 1 HEVC, 2 AV1 */
    static const char *const cn[3] = { "H.264", "HEVC", "AV1" }; const GUID *const cg[3] = { &MFVideoFormat_H264, &MFVideoFormat_HEVC, &MFVideoFormat_AV1 };
    WCHAR wp[600]; rec_wide(r->path, wp, 600);
    IMFAttributes *at = NULL; IMFMediaType *vo = NULL, *vi = NULL; HRESULT hr; const char *at_step = "writer";
    p_attr(&at, 4); if (r->g) IMFAttributes_SetUnknown(at, &MF_SINK_WRITER_D3D_MANAGER, (IUnknown *)r->g->man); IMFAttributes_SetUINT32(at, &MF_SINK_WRITER_DISABLE_THROTTLING, 1); IMFAttributes_SetUINT32(at, &MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, hw);
    hr = p_writer(wp, NULL, at, &r->w); IMFAttributes_Release(at);
    if (SUCCEEDED(hr)) { at_step = "video"; p_type(&vo); vtype(vo, cg[codec], w, h, fps); IMFMediaType_SetUINT32(vo, &MF_MT_AVG_BITRATE, mbps * 1000000u); IMFMediaType_SetUINT32(vo, &MF_MT_MAX_KEYFRAME_SPACING, fps); IMFMediaType_SetUINT32(vo, &MF_MT_MPEG2_PROFILE, codec ? 1 : 100);   /* Main / High */
                         hr = IMFSinkWriter_AddStream(r->w, vo, &r->vs); }
    if (SUCCEEDED(hr)) { at_step = "NV12 input"; p_type(&vi); vtype(vi, &MFVideoFormat_NV12, w, h, fps); if (!r->g) IMFMediaType_SetUINT32(vi, &MF_MT_DEFAULT_STRIDE, w); IMFAttributes *ep = NULL; p_attr(&ep, 3);   /* AMD's HEVC encoder does not look at the bitrate of the type (always ~5 Mbit/s): it has to be told */
                         if (ep) { IMFAttributes_SetUINT32(ep, &enc_mode, 0 /* constant */); IMFAttributes_SetUINT32(ep, &enc_rate, mbps * 1000000u); IMFAttributes_SetUINT32(ep, &enc_gop, fps); }
                         hr = IMFSinkWriter_SetInputMediaType(r->w, r->vs, vi, ep); if (ep) IMFAttributes_Release(ep); }
    if (SUCCEEDED(hr)) { at_step = "start"; hr = r->g && !gpu_pool(r, vi, w, h) ? E_FAIL : IMFSinkWriter_BeginWriting(r->w); }
    if (vo) IMFMediaType_Release(vo); if (vi) IMFMediaType_Release(vi);
    if (SUCCEEDED(hr)) { r->enc = cn[codec]; r->codec = codec; r->mbps = mbps; r->vw = w; r->vh = h; return 1; }
    fprintf(stderr, "[rec] %s encoder (%s), %s: failed (%#lx)\n", hw ? "GPU" : "software", cn[codec], at_step, (unsigned long)hr);
    if (r->w) { IMFSinkWriter_Release(r->w); r->w = NULL; } DeleteFileA(r->path); return 0;
}
static int rec_mbps(int w, int h, int fps, int bpp) { int m = (int)((double)w * h * fps * bpp / 1e8); return m < 8 ? 8 : m > 100 ? 100 : m; }
static int enc_open(struct Rec *r, int w, int h, int bgra, int fps, int mbps, int below) {   /* mbps 0: by the size of the picture; below: only codecs under this one (3 = all) */
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (!mf_load()) return 0;
    int hw = rt_setting_int("record", "gpu_encoder", 1) != 0;
    const char *c = rt_setting("record", "codec", "hevc"); int best = !strcmp(c, "h264") ? 0 : !strcmp(c, "av1") ? 2 : 1;
    static const int share[3] = { 25, 20, 18 };   /* bits per pixel and frame, in hundredths, when [record] mbps is not set */
    for (int on = hw ? gpu_begin(r, w, h, bgra) : 0; ; on = 0, gpu_end(r)) {   /* with the pictures on the card, then through the CPU */
    for (int k = best < below ? best : below - 1; hw && k >= 0; k--) {
        int vw = w, vh = h; if (k == 2) { vw &= ~63; if (vh != 1080) vh &= ~15; }   /* AMD's AV1 encoder takes steps of 64 x 16 only (and 1080) and says so at the first picture: the edges are left out */
        if (vw >= 128 && vh >= 128 && enc_try(r, vw, vh, fps, mbps > 0 ? mbps : rec_mbps(vw, vh, fps, share[k]), 1, k)) return 1; }
    if (!on) break; }
    return enc_try(r, w, h, fps, mbps > 0 ? mbps : rec_mbps(w, h, fps, share[0]), 0, 0);
}
static int enc_put(struct Rec *r, DWORD stream, const void *data, size_t n, int64_t t, int64_t dur, uint8_t **map, IMFMediaBuffer **mb) {   /* data NULL: give the buffer to fill; then call again with *mb */
    IMFSample *s = NULL; HRESULT hr = S_OK;
    if (!*mb) { if (FAILED(p_buf((DWORD)n, mb)) || FAILED(IMFMediaBuffer_Lock(*mb, map, NULL, NULL))) return 0; if (!data) return 1; memcpy(*map, data, n); }
    IMFMediaBuffer_Unlock(*mb); IMFMediaBuffer_SetCurrentLength(*mb, (DWORD)n);
    hr = p_sample(&s); if (SUCCEEDED(hr)) { IMFSample_AddBuffer(s, *mb); IMFSample_SetSampleTime(s, t / 100); IMFSample_SetSampleDuration(s, dur / 100); hr = IMFSinkWriter_WriteSample(r->w, stream, s); IMFSample_Release(s); }
    IMFMediaBuffer_Release(*mb); *mb = NULL;
    if (FAILED(hr)) { static int k; if (k++ < 5) fprintf(stderr, "[rec] write failed (%#lx)\n", (unsigned long)hr); return 0; }
    return 1;
}
static int enc_video(struct Rec *r, const RecFrame *in, int64_t t, int64_t dur) {   /* a smaller video gets the middle of the picture */
    int w = r->vw, h = r->vh; if (in->shared) return gpu_video(r, in, t, dur);
    RecFrame cut = *in, *f = &cut; cut.px += ((size_t)(((int)in->h - h) / 2) * in->w + (size_t)(((int)in->w - w) / 2)) * 4;
    uint8_t *m = NULL; IMFMediaBuffer *b = NULL; size_t n = (size_t)w * h * 3 / 2;
    if (!enc_put(r, r->vs, NULL, n, 0, 0, &m, &b)) return 0;
    to_nv12(m, f, w, h); return enc_put(r, r->vs, m, n, t, dur, &m, &b);
}
static int enc_close(struct Rec *r) {
    HRESULT hr = IMFSinkWriter_Finalize(r->w); IMFSinkWriter_Release(r->w); r->w = NULL;
    if (FAILED(hr)) fprintf(stderr, "[rec] the file could not be finished (%#lx)\n", (unsigned long)hr);
    return SUCCEEDED(hr);
}
static int rec_usable(const char *d) {   /* the folder is there (made if needed, with its parents) and a file can be written into it */
    WCHAR w[600], t[640]; rec_wide(d, w, 600); int (WINAPI *mk)(HWND, LPCWSTR, void *) = rec_sh("SHCreateDirectoryExW"); if (mk) mk(NULL, w, NULL); else CreateDirectoryW(w, NULL); DWORD a = GetFileAttributesW(w);
    if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) return 0;
    swprintf(t, 640, L"%ls\\wzm_write_test.tmp", w); HANDLE h = CreateFileW(t, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0; CloseHandle(h); return 1;
}
static void rec_dir(char *o, size_t n) {
    const char *d = rt_setting("record", "folder", ""); WCHAR v[MAX_PATH] = L"";
    if (d && *d) { if (rec_usable(d)) { snprintf(o, n, "%s", d); return; } fprintf(stderr, "[rec] the folder %s cannot be used (missing drive, no rights?): the default folder is used\n", d); }
    HRESULT (WINAPI *gf)(HWND, int, HANDLE, DWORD, LPWSTR) = rec_sh("SHGetFolderPathW");
    if (gf && SUCCEEDED(gf(NULL, CSIDL_MYVIDEO, NULL, 0, v)) && v[0]) { char u[500]; WideCharToMultiByte(CP_UTF8, 0, v, -1, u, sizeof u, NULL, NULL); snprintf(o, n, "%s\\WZM Recomp", u); }
    else snprintf(o, n, "videos");
    rec_usable(o);
}
static double rec_free_gb(const char *d) { WCHAR w[600]; ULARGE_INTEGER f; rec_wide(d, w, 600); return GetDiskFreeSpaceExW(w, &f, NULL, NULL) ? f.QuadPart / 1073741824.0 : -1; }
#define REC_SEP "\\"
#else
/* internal tool, Windows only (Luka, 2026-12-18): elsewhere nothing is recorded */
static void rec_dir(char *o, size_t n) { snprintf(o, n, "."); }
static FILE *rec_fopen(const char *p, const char *m) { return fopen(p, m); }
static double rec_free_gb(const char *d) { (void)d; return -1; }
static void gpu_end(struct Rec *r) { (void)r; }
static int enc_open(struct Rec *r, int w, int h, int bgra, int fps, int mbps, int below) { (void)r; (void)w; (void)h; (void)bgra; (void)fps; (void)mbps; (void)below; return 0; }
static int enc_video(struct Rec *r, const RecFrame *f, int64_t t, int64_t dur) { (void)r; (void)f; (void)t; (void)dur; return 0; }
static int enc_close(struct Rec *r) { (void)r; return 0; }
#define REC_SEP "/"
#endif

static int rec_all_open(int64_t t) {
    int64_t none = 0, now = rt_rec_now(); if (!rec_go && (rec_ready == rec_want || now - rec_begin > 3000000000ll)) __atomic_compare_exchange_n(&rec_go, &none, now, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
    return rec_go && t >= rec_go;
}
#if WZM_DEV
/* [debug] flicker 1: does the normal view flicker (Luka, 2026-12-20: "inside a match and when not recording its flickering")? Looks at the player's
 * video: alone ([record] helmet, cinematic, front 0) nothing extra is drawn for it, so it shows what the screen shows without a recording.
 * A spot (one of 64 x 36) flickers when one picture differs by more than FLK_T of 255 from the one before and the one after it, and those two are the
 * same. The first pictures with many such spots go to the videos' folder as flicker_<n>_<k>.bmp (a quarter of the size; k = 0 before, 1, 2 after). */
#define FLK_T 6
static struct { uint8_t *px[3]; float g[3][36][64]; int n, w, h, hits, pics, saved; uint32_t spot[36][64]; float most; } flk;
static void flk_end(void) {
    if (flk.pics) {
        fprintf(stderr, "[flicker] %d of %d pictures flicker (at least 4 of 2304 spots), biggest step %.0f of 255\n", flk.hits, flk.pics, flk.most);
        for (int y = 0; y < 36; y += 4) { char l[200]; int k = 0; for (int x = 0; x < 64; x += 4) { uint32_t q = 0; for (int i = 0; i < 16; i++) q += flk.spot[y + i / 4][x + i % 4]; k += snprintf(l + k, sizeof l - k, "%6u", q); } fprintf(stderr, "[flicker] %s\n", l); }
        fflush(stderr);
    }
    for (int i = 0; i < 3; i++) free(flk.px[i]);
    memset(&flk, 0, sizeof flk);
}
static void flk_bmp(const char *vid, int n, int k, const uint8_t *px, int w, int h) {
    char p[700]; snprintf(p, sizeof p, "%s", vid); char *e = p; for (char *q = p; *q; q++) if (*q == '/' || *q == '\\') e = q + 1;
    snprintf(e, sizeof p - (size_t)(e - p), "flicker_%d_%d.bmp", n, k); FILE *f = rec_fopen(p, "wb"); if (!f) return;
    uint8_t hd[54] = { 'B', 'M' }; uint32_t v[6] = { 54 + (uint32_t)(w * h * 4), 0, 54, 40, (uint32_t)w, (uint32_t)-h }; memcpy(hd + 2, v, 24); hd[26] = 1; hd[28] = 32; fwrite(hd, 1, 54, f); fwrite(px, 4, (size_t)w * h, f); fclose(f);
}
static void flk_picture(const RecFrame *f, const char *vid) {
    int w = (int)f->w / 4, h = (int)f->h / 4, k = flk.n % 3; if (w < 64 || h < 36) return;
    if (flk.w != w || flk.h != h) { flk_end(); flk.w = w; flk.h = h; for (int i = 0; i < 3; i++) if (!(flk.px[i] = malloc((size_t)w * h * 4))) { flk.w = 0; return; } k = 0; }
    static uint32_t cnt[36][64]; float (*g)[64] = flk.g[k]; memset(g, 0, sizeof flk.g[k]); memset(cnt, 0, sizeof cnt);
    for (int y = 0; y < h; y++) { const uint8_t *s = (const uint8_t *)f->px + (size_t)y * 4 * f->w * 4; uint8_t *d = flk.px[k] + (size_t)y * w * 4; int cy = y * 36 / h;
        for (int x = 0; x < w; x++, s += 16, d += 4) { d[0] = s[f->bgra ? 0 : 2]; d[1] = s[1]; d[2] = s[f->bgra ? 2 : 0]; d[3] = 255; int cx = x * 64 / w; g[cy][cx] += d[0] * 0.11f + d[1] * 0.59f + d[2] * 0.3f; cnt[cy][cx]++; } }
    for (int y = 0; y < 36; y++) for (int x = 0; x < 64; x++) g[y][x] /= (float)cnt[y][x];
    if (++flk.n < 3) return;
    int a = (k + 1) % 3, b = (k + 2) % 3, c = k, n = 0; flk.pics++;   /* a, b, c = the last three in order */
    for (int y = 0; y < 36; y++) for (int x = 0; x < 64; x++) {
        float p = flk.g[b][y][x] - flk.g[a][y][x], q = flk.g[b][y][x] - flk.g[c][y][x], m = p * q > 0 ? (p < 0 ? -p : p) : 0, o = q < 0 ? -q : q; if (o < m) m = o;
        if (m > FLK_T && (p - q < 0 ? q - p : p - q) < m / 3) { n++; flk.spot[y][x]++; if (m > flk.most) flk.most = m; }
    }
    if (n >= 4) { flk.hits++; static int no; if (flk.saved < 3 && (flk.hits % 20 == 1)) { flk.saved++; flk_bmp(vid, no, 0, flk.px[a], w, h); flk_bmp(vid, no, 1, flk.px[b], w, h); flk_bmp(vid, no, 2, flk.px[c], w, h);
        fprintf(stderr, "[flicker] flicker_%d_*.bmp: %d spots\n", no++, n); fflush(stderr); } }
}
#endif
static void *rec_thread(void *arg) {
    struct Rec *r = arg; int v = (int)(r - rec); RecFrame f; int w = 0, h = 0, open = 0, fail = 0; int64_t vmax = 0, last = 0, frames = 0, gmax = 0; int gaps = 0; int64_t tbeg = rt_rec_now(); double conv = 0;
    int fps = rt_setting_int("record", "fps", 60); if (fps < 10) fps = 10; if (fps > 120) fps = 120;
    for (;;) {
        int got = rt_rec_vk_next(v, &f, 50);
        if (got && f.t < rec_begin) { rt_rec_vk_done(v, &f); continue; }   /* a last frame of the recording before this one */
        if (got) {
            if (!open && !fail) {
                w = (int)f.w & ~1; h = (int)f.h & ~1; int mb = rt_setting_int("record", "mbps", 0); if (mb > 100) mb = 100;
                open = enc_open(r, w, h, f.bgra, fps, mb, 3); fail = !open; __atomic_or_fetch(&rec_ready, 1 << v, __ATOMIC_SEQ_CST); last = 0;
                if (open) fprintf(stderr, "[rec] recording %s %dx%d, up to %d fps, %d Mbit/s: %s\n", r->enc, r->vw, r->vh, fps, r->mbps, r->path);
                fflush(stderr);
            }
            if (open && (((int)f.w & ~1) != w || ((int)f.h & ~1) != h)) { fprintf(stderr, "[rec] the picture size changed: recording ends\n"); r->stop = 1; rec_off(r); }
            else if (open && !frames && !rec_all_open(f.t)) ;   /* opening an encoder takes a moment and frames are lost: all videos begin with the first frame after the last one is open */
            else if (open) {
                if (!frames) { int64_t none = 0; __atomic_compare_exchange_n(&rec_t0, &none, f.t, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST); rt_rec_vk_reset(v); }
                int64_t t = f.t - rec_t0, a = rt_rec_now(); if (t < 0) t = 0; if (frames && t <= last) t = last + 1000000;
                if (frames) { int64_t gp = t - last; if (gp > gmax) gmax = gp; if (gp > 1500000000 / fps && gaps++ < 12) { fprintf(stderr, "[rec] %s: gap of %.0f ms at %.1f s\n", r->path, (double)gp / 1e6, (double)t / 1e9); fflush(stderr); } }   /* a picture is missing: the video stutters there */
#if WZM_DEV
                if (v == REC_PLAYER - 1 && rt_setting_int("debug", "flicker", 0)) flk_picture(&f, r->path);
#endif
                int ok = (WZM_DEV && frames > 30 && rt_setting_int("debug", "rec_test", 0) == 2) || enc_video(r, &f, t, 1000000000 / fps);   /* rec_test 2: copied, not encoded */
#ifdef _WIN32
                if (!ok && !frames && r->g) { fprintf(stderr, "[rec] the encoder does not take pictures on the card: they go through the CPU\n"); enc_close(r); gpu_end(r); r->nogpu = 1; int mb = rt_setting_int("record", "mbps", 0);
                    open = enc_open(r, w, h, f.bgra, fps, mb > 100 ? 100 : mb, 3); if (!open) fail++; rt_rec_vk_done(v, &f); continue; }
                if (!frames) fprintf(stderr, "[rec] %s: the pictures %s\n", r->path, f.shared ? "stay on the graphics card" : "go through the CPU");
#endif
                while (!ok && !frames && r->codec > 0) {   /* an encoder can open and then refuse the first picture: the next simpler codec */
                    fprintf(stderr, "[rec] the %s encoder does not take this picture\n", r->enc); enc_close(r); int mb = rt_setting_int("record", "mbps", 0); if (mb > 100) mb = 100;
                    open = enc_open(r, w, h, f.bgra, fps, mb, r->codec); if (!open) break;
                    ok = enc_video(r, &f, t, 1000000000 / fps); if (ok) fprintf(stderr, "[rec] recording %s %dx%d instead\n", r->enc, r->vw, r->vh);
                }
                if (!ok) fail++; else fail = 0;
                a = rt_rec_now() - a; if (a > vmax) vmax = a; conv += (double)a / 1e6; last = t; frames++;
            }
            rt_rec_vk_done(v, &f);
        }
        if (fail > 30 || (fail && !open)) { r->stop = 1; rec_off(r); }
        if (!open && !r->stop && rt_rec_now() - tbeg > 10000000000ll) { fprintf(stderr, "[rec] no picture came in 10 s: given up\n"); r->stop = 1; }
        if (r->stop && !got) break;
    }
#if WZM_DEV
    if (v == REC_PLAYER - 1) flk_end();
#endif
    rec_off(r);
    if (open) { int ok = enc_close(r); fprintf(stderr, "[rec] %s: %lld frames, %.1f s, %d dropped, %.1f ms per frame in the encoder thread (longest %.0f ms), %d gaps (longest %.0f ms): %s\n", ok ? "saved" : "NOT saved", (long long)frames, (double)last / 1e9, rt_rec_vk_dropped(v), frames ? conv / frames : 0, (double)vmax / 1e6, gaps, (double)gmax / 1e6, r->path); }
    gpu_end(r);
    fflush(stderr); r->busy = 0; return NULL;
}
/* ---- the sound: one WAV file (16 bit, stereo, the rate of the game) for all videos ---- */
static struct { volatile int busy; char path[600]; } snd;
static void wav_head(FILE *f, int rate, uint64_t bytes) {
    uint32_t n = bytes > 0xFFFFFF00u ? 0xFFFFFF00u : (uint32_t)bytes, h[11] = { 0x46464952, n + 36, 0x45564157, 0x20746D66, 16, 1 | 2 << 16, (uint32_t)rate, (uint32_t)rate * 4, 4 | 16 << 16, 0x61746164, n };
    fseek(f, 0, SEEK_SET); fwrite(h, 1, sizeof h, f); fseek(f, 0, SEEK_END);
}
static void *snd_thread(void *arg) {
    (void)arg; static int16_t b[AUR][2]; static const int16_t none[480][2]; FILE *f = NULL; int rate = 0, gaps = 0; int64_t pos = 0, head = 0;
    for (;;) {
        int on = rt_rec_active(); int64_t end; struct timespec q = { 0, 20000000 }; int n = au_take(b, AUR, &end), from = 0;
        if (n && rec_t0) {
            if (!f) { rate = au_rate; f = rate > 0 ? rec_fopen(snd.path, "wb") : NULL; if (!f) { fprintf(stderr, "[rec] the sound file cannot be written: %s\n", snd.path); fflush(stderr); break; } wav_head(f, rate, 0); }
            if (rate == au_rate) {   /* at = where these samples belong, counted from the first picture */
                int64_t at = (end - rec_t0) / 1000 * rate / 1000000 - n;
                if (!pos && at < 0) { from = at < -(int64_t)n ? n : (int)-at; at = 0; }   /* from before the first picture */
                if (from < n) {
                    if (at > pos + (pos ? rate * 12 / 100 : 0)) { if (pos) gaps++; while (pos < at) { int k = at - pos > 480 ? 480 : (int)(at - pos); fwrite(none, 4, (size_t)k, f); pos += k; } }   /* the game sent nothing for a while: silence, so the rest stays in time */
                    pos += (int64_t)fwrite(b + from, 4, (size_t)(n - from), f);
                }
            }
            if (pos - head > rate) { head = pos; wav_head(f, rate, (uint64_t)pos * 4); fflush(f); }   /* every second: the file is good even if the game ends here */
        }
        if (!on && !n) break;
        nanosleep(&q, NULL);
    }
    if (f) { wav_head(f, rate, (uint64_t)pos * 4); int bad = ferror(f); if (fclose(f)) bad = 1; fprintf(stderr, "[rec] sound %s: %.1f s, %d Hz, %d pauses filled: %s\n", bad ? "NOT saved" : "saved", (double)pos / rate, rate, gaps, snd.path); }
    else fprintf(stderr, "[rec] no sound came from the game\n");
    fflush(stderr); snd.busy = 0; return NULL;
}
static char rec_where[400];   /* the folder being recorded into */
int rt_rec_space_low(void) {   /* less than 1 GB left there: the caller stops (a full drive would end the files unfinished) */
    double gb = rt_rec_active() && rec_where[0] ? rec_free_gb(rec_where) : -1;
    if (gb < 0 || gb >= 1.0) return 0; fprintf(stderr, "[rec] only %.2f GB left in %s: recording stopped\n", gb, rec_where); fflush(stderr); return 1;
}
int rt_rec_active(void) { for (int v = 0; v < REC_V; v++) if (rec[v].busy && !rec[v].stop) return 1; return 0; }
int64_t rt_rec_t0(void) { return rec_t0; }   /* time of the videos' first picture (0 = not yet) */
int rt_rec_seconds(void) { return rt_rec_active() && rec_t0 ? (int)((rt_rec_now() - rec_t0) / 1000000000) : 0; }
int rt_rec_start(int mask) {   /* bit per video; how many began */
    for (int v = 0; v < REC_V; v++) if (rec[v].busy) return 0;
    if (snd.busy) return 0;
    rt_rec_vk_start();
    static const char *const name[REC_V] = { "helmet", "cinematic", "front", "player" }; int n = 0;
    char dir[400]; rec_dir(dir, sizeof dir); double gb = rec_free_gb(dir);
    if (gb >= 0 && gb < 1.5) { fprintf(stderr, "[rec] only %.1f GB free in %s: not recording (the launcher's Game page chooses the folder)\n", gb, dir); fflush(stderr); return 0; }
    snprintf(rec_where, sizeof rec_where, "%s", dir); time_t t = time(NULL); struct tm *m = localtime(&t); char ts[40]; strftime(ts, sizeof ts, "%Y-%m-%d_%H-%M-%S", m);
    rec_t0 = 0; rec_begin = rt_rec_now(); pthread_mutex_lock(&au_mu); au_n = 0; pthread_mutex_unlock(&au_mu); rec_go = 0; rec_ready = 0; rec_want = mask & ((1 << REC_V) - 1);
    for (int v = 0; v < REC_V; v++) if (mask >> v & 1) {
        struct Rec *r = &rec[v]; snprintf(r->path, sizeof r->path, "%s" REC_SEP "%s_%s.mp4", dir, name[v], ts);
        r->stop = 0; r->busy = 1; 
#ifdef _WIN32
        r->g = NULL; r->nogpu = rt_setting_int("debug", "flicker", 0);   /* the flicker test reads the pictures */
#endif
        __atomic_or_fetch(&rt_rec_on, 1 << v, __ATOMIC_SEQ_CST);
        pthread_t th; if (pthread_create(&th, NULL, rec_thread, r) != 0) { r->busy = 0; rec_off(r); } else { pthread_detach(th); n++; }
    }
    if (n) { pthread_t th; snprintf(snd.path, sizeof snd.path, "%s" REC_SEP "sound_%s.wav", dir, ts); snd.busy = 1; if (pthread_create(&th, NULL, snd_thread, NULL) != 0) snd.busy = 0; else pthread_detach(th); }
    return n;
}
void rt_rec_stop(int wait_ms) {   /* the files are finished in the background; wait_ms: at most this long for them (the game is closing) */
    rt_rec_on = 0; for (int v = 0; v < REC_V; v++) rec[v].stop = 1;
    for (; wait_ms > 0; wait_ms -= 20) { int b = snd.busy; for (int v = 0; v < REC_V; v++) b |= rec[v].busy; if (!b) break; struct timespec s = { 0, 20000000 }; nanosleep(&s, NULL); }
}
