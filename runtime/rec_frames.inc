/* [helmetcam] video recording (record.c): while rt_rec_on, every presented frame (at most [record] fps of them) is copied at the
 * game's render size into one of REC_N host buffers, in a command buffer of its own between the game's rendering and the
 * present. The encoder thread waits for the fence and reads the buffer, so the game never waits; no free buffer = frame left out. */
#include "record.h"
static struct RecSlot { void *dev, *cmd, *ptr, *cmd2; uint64_t pool, fence, sem, buf, mem, size, pool2, sem2, vbuf, vmem, simg, smem; uint32_t fam, w, h, fmt; int64_t t; int shared; volatile int st; } rec_sv[REC_V][REC_N];   /* st: 0 free, 1 submitted, 2 being read */
static volatile uint32_t rec_w[REC_V], rec_r[REC_V]; static volatile int rec_drop[REC_V];   /* per video (record.h) */
static volatile int rec_live[REC_V]; static int rec_test, rec_sdma;   /* [debug] rec_test 1: after the first pictures nothing is copied (what does the copy cost?); [record] copy_queue */
void rt_rec_vk_start(void) { extern int rt_setting_int(const char *, const char *, int); for (int v = 0; v < REC_V; v++) rec_live[v] = rec_drop[v] = 0; rec_test = WZM_DEV ? rt_setting_int("debug", "rec_test", 0) : 0; rec_sdma = rt_setting_int("record", "copy_queue", 1); }
void rt_rec_vk_reset(int v) { rec_drop[v] = 0; rec_live[v] = 1; }
/* [record] copy_queue (2026-12-20, Luka: "we need to achieve steady 60"): 15 MB per picture have to cross PCI Express. On the game's own queue the card draws
 * nothing during that. Now the picture is copied inside the card's memory there, and the card's copy engine (a queue of a family that can only copy)
 * brings it out next to the drawing. Only for cards with memory of their own; 0 = on the game's queue as before. */
static uint64_t rec_q2; static uint32_t rec_fam2;
static int rec_find_q2(void) {
    static void *dev; static int ok; if (dev == last_device) return ok;
    dev = last_device; ok = 0; uint8_t pp[1024]; memset(pp, 0, sizeof pp); ((void (*)(void *, void *))GVK("vkGetPhysicalDeviceProperties"))(last_phys, pp);
    uint32_t n = 32, fp[32 * 6]; ((void (*)(void *, uint32_t *, void *))GVK("vkGetPhysicalDeviceQueueFamilyProperties"))(last_phys, &n, fp);
    if (*(uint32_t *)(pp + 16) == 2) for (int k = 0; k < ndev_queues; k++) if (dev_queue_fam[k] < n && (fp[dev_queue_fam[k] * 6] & 0x67) == 4) { rec_q2 = dev_queues[k]; rec_fam2 = dev_queue_fam[k]; ok = 1; }   /* TRANSFER without graphics, compute, video */
    fprintf(stderr, "[rec] pictures leave the card %s\n", ok ? "through its copy engine" : "on the game's queue"); fflush(stderr); return ok;
}
int rt_rec_vk_dropped(int v) { return rec_drop[v]; }
int rt_rec_vk_next(int v, RecFrame *f, int ms) {
    struct RecSlot *s = &rec_sv[v][rec_r[v] % REC_N];
    if (__atomic_load_n(&s->st, __ATOMIC_ACQUIRE) != 1) { struct timespec q = { 0, 2000000 }; nanosleep(&q, NULL); return 0; }
    if (((VkResult (*)(void *, uint32_t, uint64_t *, uint32_t, uint64_t))VKF("vkWaitForFences"))(s->dev, 1, &s->fence, 1, (uint64_t)ms * 1000000ull) != 0) return 0;
    s->st = 2; f->px = s->ptr; f->w = s->w; f->h = s->h; f->bgra = s->fmt == 44 || s->fmt == 50; f->t = s->t; f->shared = s->shared; f->slot = (int)(rec_r[v] % REC_N); return 1;
}
void rt_rec_vk_done(int v, const RecFrame *f) { rec_r[v]++; __atomic_store_n(&rec_sv[v][f->slot].st, 0, __ATOMIC_RELEASE); }
static void rec_buf_free(void *dev, uint64_t *buf, uint64_t *mem) {
    if (*buf) ((void (*)(void *, uint64_t, void *))VKF("vkDestroyBuffer"))(dev, *buf, NULL); if (*mem) ((void (*)(void *, uint64_t, void *))VKF("vkFreeMemory"))(dev, *mem, NULL); *buf = *mem = 0;
}
static int rec_buf(void *dev, uint64_t size, const uint32_t *fams, uint64_t *buf, uint64_t *mem) {   /* fams: a buffer in the card's memory that two queue families use; NULL: one that the CPU reads */
    uint8_t bi[56]; memset(bi, 0, sizeof bi); *(int32_t *)bi = 12; *(uint64_t *)(bi + 24) = size; *(uint32_t *)(bi + 32) = fams ? 3 : 2;   /* TRANSFER_SRC | DST */
    if (fams) { *(uint32_t *)(bi + 36) = 1; *(uint32_t *)(bi + 40) = 2; *(uint64_t *)(bi + 48) = (uint64_t)(uintptr_t)fams; }
    *mem = 0; if (((PFN_Create)VKF("vkCreateBuffer"))(dev, bi, NULL, buf) != 0) { *buf = 0; return 0; }
    uint64_t rq[3]; ((void (*)(void *, uint64_t, void *))VKF("vkGetBufferMemoryRequirements"))(dev, *buf, rq);
    int t = mem_type((uint32_t)rq[2], fams ? 1 : 2 | 4 | 8); if (t < 0 && !fams) t = mem_type((uint32_t)rq[2], 2 | 4);
    uint8_t ai[32]; memset(ai, 0, sizeof ai); *(int32_t *)ai = 5; *(uint64_t *)(ai + 16) = rq[0]; *(uint32_t *)(ai + 24) = (uint32_t)t;
    if (t < 0 || ((PFN_Create)VKF("vkAllocateMemory"))(dev, ai, NULL, mem) != 0) {
        *mem = 0; rec_buf_free(dev, buf, mem); return 0; }
    ((VkResult (*)(void *, uint64_t, uint64_t, uint64_t))VKF("vkBindBufferMemory"))(dev, *buf, *mem, 0); return 1;
}
static int rec_cmd(void *dev, uint32_t fam, uint64_t *pool, void **cmd, uint64_t *sem) {
    uint8_t pci[24]; memset(pci, 0, sizeof pci); *(int32_t *)pci = 39; *(uint32_t *)(pci + 16) = 2; *(uint32_t *)(pci + 20) = fam;
    uint8_t ca[32]; memset(ca, 0, sizeof ca); *(int32_t *)ca = 40; *(uint32_t *)(ca + 28) = 1; uint8_t si[24]; memset(si, 0, sizeof si); *(int32_t *)si = 9;
    *pool = 0; if (((PFN_Create)VKF("vkCreateCommandPool"))(dev, pci, NULL, pool) != 0) { *pool = 0; return 0; }
    *(uint64_t *)(ca + 16) = *pool;
    if (((VkResult (*)(void *, void *, void **))VKF("vkAllocateCommandBuffers"))(dev, ca, cmd) != 0 || ((PFN_Create)VKF("vkCreateSemaphore"))(dev, si, NULL, sem) != 0) { *pool = 0; return 0; }
    return 1;
}
static int rec_slot_ready(struct RecSlot *s, void *dev, uint32_t fam, uint64_t size, int q2) {   /* 2: with the copy engine's part */
    if (!s->pool || s->dev != dev || s->fam != fam) {
        uint8_t fi[24]; memset(fi, 0, sizeof fi); *(int32_t *)fi = 8;
        s->buf = s->mem = s->vbuf = s->vmem = 0; s->size = 0; s->pool2 = 0;
        if (!rec_cmd(dev, fam, &s->pool, &s->cmd, &s->sem)) return 0;
        if (((PFN_Create)VKF("vkCreateFence"))(dev, fi, NULL, &s->fence) != 0) { s->pool = 0; return 0; }
        s->dev = dev; s->fam = fam;
    }
    if (s->size < size) {
        if (s->buf) ((void (*)(void *, uint64_t))VKF("vkUnmapMemory"))(dev, s->mem);
        rec_buf_free(dev, &s->buf, &s->mem); rec_buf_free(dev, &s->vbuf, &s->vmem); s->size = 0;
        if (!rec_buf(dev, size, NULL, &s->buf, &s->mem)) return 0;
        if (((VkResult (*)(void *, uint64_t, uint64_t, uint64_t, uint32_t, void **))VKF("vkMapMemory"))(dev, s->mem, 0, ~0ull, 0, &s->ptr) != 0) { rec_buf_free(dev, &s->buf, &s->mem); return 0; }
        s->size = size;
    }
    if (!q2 || (!s->pool2 && !rec_cmd(dev, rec_fam2, &s->pool2, &s->cmd2, &s->sem2))) return 1;
    if (!s->vbuf) { uint32_t fams[2] = { fam, rec_fam2 }; if (!rec_buf(dev, s->size, fams, &s->vbuf, &s->vmem)) return 1; }
    return 2;
}
/* ---- [record] gpu_path (2026-12-20): the picture stays on the card. Encoding through the processor's memory cost four videos 6 to 7 of 61 fps (run 20) and more than
 * one core. record_gpu.inc makes one Direct3D 11 texture per slot, here they become images of the game's device, and rec_frame copies into them. ---- */
static volatile int rec_sh_on[REC_V]; static uint32_t rec_sh_w[REC_V], rec_sh_h[REC_V]; static int rec_sh_bgra[REC_V];
int rt_rec_vk_luid(uint8_t luid[8]) {   /* which card the game uses */
    uint8_t id[64], p2[1024]; memset(id, 0, sizeof id); memset(p2, 0, sizeof p2); *(int32_t *)id = 1000071004; *(int32_t *)p2 = 1000059001; *(uint64_t *)(p2 + 8) = (uint64_t)(uintptr_t)id;
    void (*f)(void *, void *) = (void (*)(void *, void *))VKF("vkGetPhysicalDeviceProperties2"); if (!rec_ext || !f || !last_phys) return 0;
    f(last_phys, p2); memcpy(luid, id + 48, 8); return *(uint32_t *)(id + 60) != 0;
}
void rt_rec_vk_unshare(int v) {
    pthread_mutex_lock(&vk_mu); rec_sh_on[v] = 0; pthread_mutex_unlock(&vk_mu);
    for (int i = 0; i < REC_N; i++) { struct RecSlot *s = &rec_sv[v][i]; if (!s->simg && !s->smem) continue;
        if (s->st == 1 && s->shared) ((VkResult (*)(void *, uint32_t, uint64_t *, uint32_t, uint64_t))VKF("vkWaitForFences"))(s->dev, 1, &s->fence, 1, 1000000000ull);
        if (s->simg) ((void (*)(void *, uint64_t, void *))VKF("vkDestroyImage"))(last_device, s->simg, NULL); if (s->smem) ((void (*)(void *, uint64_t, void *))VKF("vkFreeMemory"))(last_device, s->smem, NULL);
        s->simg = s->smem = 0; }
}
int rt_rec_vk_share(int v, void *const *h, uint32_t w, uint32_t ht, int bgra) {   /* h: REC_N shared handles (the old kind, without a name) */
    const uint32_t kmt = 0x10; void *dev = last_device; int ok = 1; if (!rec_ext || !dev) return 0;
    VkResult (*props)(void *, uint32_t, void *, void *) = (VkResult (*)(void *, uint32_t, void *, void *))((void *(*)(void *, const char *))VKF("vkGetDeviceProcAddr"))(dev, "vkGetMemoryWin32HandlePropertiesKHR"); if (!props) return 0;
    pthread_mutex_lock(&vk_mu);
    for (int i = 0; i < REC_N && ok; i++) { struct RecSlot *s = &rec_sv[v][i]; s->simg = s->smem = 0;
        uint8_t ex[24]; memset(ex, 0, sizeof ex); *(int32_t *)ex = 1000072001; *(uint32_t *)(ex + 16) = kmt;
        uint8_t ii[88]; memset(ii, 0, sizeof ii); *(int32_t *)ii = 14; *(uint64_t *)(ii + 8) = (uint64_t)(uintptr_t)ex; *(uint32_t *)(ii + 20) = 1; *(uint32_t *)(ii + 24) = bgra ? 44 : 37;
        *(uint32_t *)(ii + 28) = w; *(uint32_t *)(ii + 32) = ht; *(uint32_t *)(ii + 36) = *(uint32_t *)(ii + 40) = *(uint32_t *)(ii + 44) = *(uint32_t *)(ii + 48) = 1; *(uint32_t *)(ii + 56) = 2 | 4;   /* TRANSFER_DST, SAMPLED */
        if (((PFN_Create)VKF("vkCreateImage"))(dev, ii, NULL, &s->simg) != 0) { s->simg = 0; ok = 0; break; }
        uint64_t rq[3]; ((void (*)(void *, uint64_t, void *))VKF("vkGetImageMemoryRequirements"))(dev, s->simg, rq);
        uint8_t hp[24]; memset(hp, 0, sizeof hp); *(int32_t *)hp = 1000073002; if (props(dev, kmt, h[i], hp) != 0) *(uint32_t *)(hp + 16) = ~0u;
        int t = mem_type((uint32_t)rq[2] & *(uint32_t *)(hp + 16), 1); if (t < 0) t = mem_type((uint32_t)rq[2] & *(uint32_t *)(hp + 16), 0); if (t < 0) { ok = 0; break; }
        uint8_t de[32]; memset(de, 0, sizeof de); *(int32_t *)de = 1000127001; *(uint64_t *)(de + 16) = s->simg;
        uint8_t im[40]; memset(im, 0, sizeof im); *(int32_t *)im = 1000073000; *(uint64_t *)(im + 8) = (uint64_t)(uintptr_t)de; *(uint32_t *)(im + 16) = kmt; *(uint64_t *)(im + 24) = (uint64_t)(uintptr_t)h[i];
        uint8_t ai[32]; memset(ai, 0, sizeof ai); *(int32_t *)ai = 5; *(uint64_t *)(ai + 8) = (uint64_t)(uintptr_t)im; *(uint64_t *)(ai + 16) = rq[0]; *(uint32_t *)(ai + 24) = (uint32_t)t;
        if (((PFN_Create)VKF("vkAllocateMemory"))(dev, ai, NULL, &s->smem) != 0) { s->smem = 0; ok = 0; break; }
        if (((VkResult (*)(void *, uint64_t, uint64_t, uint64_t))VKF("vkBindImageMemory"))(dev, s->simg, s->smem, 0) != 0) ok = 0;
    }
    if (ok) { rec_sh_w[v] = w; rec_sh_h[v] = ht; rec_sh_bgra[v] = bgra; rec_sh_on[v] = 1; }
    pthread_mutex_unlock(&vk_mu); if (!ok) rt_rec_vk_unshare(v); return ok;
}
static void rec_to_shared(void *cmd, uint64_t src, uint64_t dst, uint32_t w, uint32_t h, uint32_t fam) {   /* src is in TRANSFER_SRC already */
    uint8_t b[72]; memset(b, 0, sizeof b); *(int32_t *)b = 45; *(uint32_t *)(b + 20) = 0x1000; *(uint32_t *)(b + 28) = 7; *(uint32_t *)(b + 32) = *(uint32_t *)(b + 36) = ~0u; *(uint64_t *)(b + 40) = dst;
    *(uint32_t *)(b + 48) = 1; *(uint32_t *)(b + 56) = 1; *(uint32_t *)(b + 64) = 1;   /* UNDEFINED -> TRANSFER_DST: the old picture is not needed */
    void (*pb)(void *, uint32_t, uint32_t, uint32_t, uint32_t, void *, uint32_t, void *, uint32_t, void *) = (void (*)(void *, uint32_t, uint32_t, uint32_t, uint32_t, void *, uint32_t, void *, uint32_t, void *))VKF("vkCmdPipelineBarrier");
    pb(cmd, 0x1000, 0x1000, 0, 0, NULL, 0, NULL, 1, b);
    uint32_t r[17]; memset(r, 0, sizeof r); r[0] = 1; r[3] = 1; r[7] = 1; r[10] = 1; r[14] = w; r[15] = h; r[16] = 1;
    ((void (*)(void *, uint64_t, uint32_t, uint64_t, uint32_t, uint32_t, void *))VKF("vkCmdCopyImage"))(cmd, src, 6, dst, 7, 1, r);
    *(uint32_t *)(b + 16) = 0x1000; *(uint32_t *)(b + 20) = 0; *(uint32_t *)(b + 24) = 7; *(uint32_t *)(b + 28) = 1; *(uint32_t *)(b + 32) = fam; *(uint32_t *)(b + 36) = 0xFFFFFFFEu;   /* GENERAL, handed over to Direct3D (QUEUE_FAMILY_EXTERNAL) */
    pb(cmd, 0x1000, 0x2000, 0, 0, NULL, 0, NULL, 1, b);
}
static void rec_frame(int video, uint64_t queue, uint8_t *pi, int64_t now) {   /* pi: our copy of the game's VkPresentInfoKHR; its wait semaphores become ours; now: when the frame was made */
    static int said;
    uint32_t nsc = *(uint32_t *)(pi + 32); if (!nsc) return;
    uint64_t sc = *(const uint64_t *)(uintptr_t)*(uint64_t *)(pi + 40); uint32_t idx = *(const uint32_t *)(uintptr_t)*(uint64_t *)(pi + 48);
    if (rec_test == 1 && rec_live[video]) return;
    struct RecSlot *s = &rec_sv[video][rec_w[video] % REC_N]; if (__atomic_load_n(&s->st, __ATOMIC_ACQUIRE) != 0) { rec_drop[video]++; return; }
    pthread_mutex_lock(&vk_mu);
    void *dev = NULL; uint64_t img = 0; uint32_t w = 0, h = 0, fmt = 0, fam = 0; VSwap *v = vswap_find(sc);
    for (int k = 0; k < ndev_queues; k++) if (dev_queues[k] == queue) fam = dev_queue_fam[k];
    if (v) { if (idx < v->n) { dev = v->dev; img = v->virt[idx]; w = v->gw; h = v->gh; fmt = v->fmt; } }
    else if (plain_dev && plain_src && sc == plain_sc) {
        uint32_t n = 16; uint64_t im[16]; VkResult r = ((VkResult (*)(void *, uint64_t, uint32_t *, uint64_t *))VKF("vkGetSwapchainImagesKHR"))(plain_dev, plain_sc, &n, im);
        if (r >= 0 && idx < n) { dev = plain_dev; img = im[idx]; w = plain_w; h = plain_h; fmt = plain_fmt; }
    }
    int ready = 0;
    int sh = img && rec_sh_on[video] && s->simg && w == rec_sh_w[video] && h == rec_sh_h[video] && rec_sh_bgra[video] == (fmt == 44 || fmt == 50);
    if (!img || !(fmt == 37 || fmt == 43 || fmt == 44 || fmt == 50) || !(ready = rec_slot_ready(s, dev, fam, sh ? 0 : (uint64_t)w * h * 4, !sh && rec_sdma && rec_find_q2()))) {
        pthread_mutex_unlock(&vk_mu); if (!said++) { fprintf(stderr, "[rec] this picture cannot be copied (format %u, %ux%u)\n", fmt, w, h); fflush(stderr); } return; }
    uint8_t bi[32]; memset(bi, 0, sizeof bi); *(int32_t *)bi = 42; *(uint32_t *)(bi + 16) = 1;
    ((VkResult (*)(void *, uint32_t))VKF("vkResetCommandBuffer"))(s->cmd, 0); ((VkResult (*)(void *, void *))VKF("vkBeginCommandBuffer"))(s->cmd, bi);
    barrier(s->cmd, img, 0x100, 0x800, 1000001002, 6, 0x10000, 0x1000);       /* PRESENT_SRC -> TRANSFER_SRC */
    if (sh) rec_to_shared(s->cmd, img, s->simg, w, h, fam);
    else {
    uint8_t r[56]; memset(r, 0, sizeof r); *(uint32_t *)(r + 16) = 1; *(uint32_t *)(r + 28) = 1; *(uint32_t *)(r + 44) = w; *(uint32_t *)(r + 48) = h; *(uint32_t *)(r + 52) = 1;
    ((void (*)(void *, uint64_t, uint32_t, uint64_t, uint32_t, void *))VKF("vkCmdCopyImageToBuffer"))(s->cmd, img, 6, ready == 2 ? s->vbuf : s->buf, 1, r); }
    barrier(s->cmd, img, 0x800, 0x100, 6, 1000001002, 0x1000, 0x10000);       /* back to PRESENT_SRC */
    void *last = s->cmd;
    if (ready == 2) {   /* the second half, on the copy engine */
        last = s->cmd2; ((VkResult (*)(void *, uint32_t))VKF("vkResetCommandBuffer"))(last, 0); ((VkResult (*)(void *, void *))VKF("vkBeginCommandBuffer"))(last, bi);
        uint64_t bc[3] = { 0, 0, (uint64_t)w * h * 4 }; ((void (*)(void *, uint64_t, uint64_t, uint32_t, void *))VKF("vkCmdCopyBuffer"))(last, s->vbuf, s->buf, 1, bc);
    }
    uint8_t mb[24]; memset(mb, 0, sizeof mb); *(int32_t *)mb = 46; *(uint32_t *)(mb + 16) = 0x1000; *(uint32_t *)(mb + 20) = 0x2000;   /* the copy -> read by the CPU */
    ((void (*)(void *, uint32_t, uint32_t, uint32_t, uint32_t, void *, uint32_t, void *, uint32_t, void *))VKF("vkCmdPipelineBarrier"))(last, 0x1000, 0x4000, 0, 1, mb, 0, NULL, 0, NULL);
    ((VkResult (*)(void *))VKF("vkEndCommandBuffer"))(s->cmd); if (ready == 2) ((VkResult (*)(void *))VKF("vkEndCommandBuffer"))(last);
    ((VkResult (*)(void *, uint32_t, uint64_t *))VKF("vkResetFences"))(dev, 1, &s->fence);
    uint32_t nw = *(uint32_t *)(pi + 16), st[16]; if (nw > 16) { pthread_mutex_unlock(&vk_mu); return; } for (uint32_t k = 0; k < nw; k++) st[k] = 0x1000;
    uint8_t sub[72]; memset(sub, 0, sizeof sub); *(int32_t *)sub = 4; *(uint32_t *)(sub + 16) = nw; *(uint64_t *)(sub + 24) = *(uint64_t *)(pi + 24); *(uint64_t *)(sub + 32) = (uint64_t)(uintptr_t)st;
    *(uint32_t *)(sub + 40) = 1; *(uint64_t *)(sub + 48) = (uint64_t)(uintptr_t)&s->cmd; uint64_t sg[2] = { s->sem, s->sem2 }; *(uint32_t *)(sub + 56) = ready; *(uint64_t *)(sub + 64) = (uint64_t)(uintptr_t)sg;
    VkResult sr = ((VkResult (*)(uint64_t, uint32_t, void *, uint64_t))VKF("vkQueueSubmit"))(queue, 1, sub, ready == 2 ? 0 : s->fence);
    if (sr == 0 && ready == 2) {
        uint32_t ws = 0x1000; memset(sub, 0, sizeof sub); *(int32_t *)sub = 4; *(uint32_t *)(sub + 16) = 1; *(uint64_t *)(sub + 24) = (uint64_t)(uintptr_t)&s->sem2; *(uint64_t *)(sub + 32) = (uint64_t)(uintptr_t)&ws;
        *(uint32_t *)(sub + 40) = 1; *(uint64_t *)(sub + 48) = (uint64_t)(uintptr_t)&s->cmd2;
        if (((VkResult (*)(uint64_t, uint32_t, void *, uint64_t))VKF("vkQueueSubmit"))(rec_q2, 1, sub, s->fence) != 0) {   /* the game's queue goes on, this picture is lost; from now on the old way */
            rec_sdma = 0; rec_drop[video]++; s->pool = 0; pthread_mutex_unlock(&vk_mu); fprintf(stderr, "[rec] the copy engine refused a picture: back to the game's queue\n"); fflush(stderr);
            *(uint32_t *)(pi + 16) = 1; *(uint64_t *)(pi + 24) = (uint64_t)(uintptr_t)&s->sem; return; }
    }
    pthread_mutex_unlock(&vk_mu);
    if (sr != 0) { if (!said++) { fprintf(stderr, "[rec] submit failed (%d)\n", sr); fflush(stderr); } return; }
    *(uint32_t *)(pi + 16) = 1; *(uint64_t *)(pi + 24) = (uint64_t)(uintptr_t)&s->sem;
    s->w = w; s->h = h; s->fmt = fmt; s->t = now; s->shared = sh; rec_w[video]++; __atomic_store_n(&s->st, 1, __ATOMIC_RELEASE);
}
