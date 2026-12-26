/* [helmetcam] [record] gpu_path (default 1; Windows): the pictures stay on the graphics card (included by record.c). Every video has a Direct3D 11 device of its
 * own on the game's card, REC_N shared textures that the game's Vulkan device copies into (rec_frames.inc), a video processor (RGB -> NV12, BT.709, 16..235) and
 * a pool of NV12 textures that Media Foundation hands to the card's encoder. Anything that fails: gpu_end, and the pictures go through the CPU as before. */
#include <d3d11.h>
#include <dxgi.h>
#include <d3d10.h>
struct RecGpu {
    ID3D11Device *dev; ID3D11DeviceContext *ctx; ID3D11VideoDevice *vd; ID3D11VideoContext *vc; ID3D11VideoProcessorEnumerator *en; ID3D11VideoProcessor *vp; ID3D11Query *done;
    ID3D11Texture2D *tex[REC_N]; ID3D11VideoProcessorInputView *in[REC_N]; IMFDXGIDeviceManager *man; IMFVideoSampleAllocatorEx *pool; int shared, vw, vh;
};
static HRESULT (WINAPI *p_man)(UINT *, IMFDXGIDeviceManager **), (WINAPI *p_pool)(REFIID, void **);
#ifndef MF_E_SAMPLEALLOCATOR_EMPTY
#define MF_E_SAMPLEALLOCATOR_EMPTY ((HRESULT)0xC00D4A3E)
#endif
#define G_REL(p) do { if (p) { ((IUnknown *)(p))->lpVtbl->Release((IUnknown *)(p)); (p) = NULL; } } while (0)
static void gpu_end(struct Rec *r) {
    struct RecGpu *g = r->g; if (!g) return; r->g = NULL;
    if (g->shared) rt_rec_vk_unshare((int)(r - rec));
    if (g->pool) IMFVideoSampleAllocatorEx_UninitializeSampleAllocator(g->pool);
    G_REL(g->pool); G_REL(g->man); G_REL(g->done); for (int i = 0; i < REC_N; i++) { G_REL(g->in[i]); G_REL(g->tex[i]); }
    G_REL(g->vp); G_REL(g->en); G_REL(g->vc); G_REL(g->vd); G_REL(g->ctx); G_REL(g->dev); free(g);
}
static int gpu_begin(struct Rec *r, int w, int h, int bgra) {   /* w, h: the game's picture */
    if (r->g) return 1; if (r->nogpu || !rt_setting_int("record", "gpu_path", 1)) return 0;
    const char *step = "card"; HRESULT hr = E_FAIL; uint8_t luid[8]; struct RecGpu *g = NULL; void *hd[REC_N] = { 0 }; IDXGIFactory1 *fa = NULL; IDXGIAdapter *ad = NULL; LARGE_INTEGER t0, t1; (void)t0; (void)t1;
    HMODULE d3 = LoadLibraryA("d3d11.dll"), dx = LoadLibraryA("dxgi.dll"), mf = LoadLibraryA("mfplat.dll");
    HRESULT (WINAPI *mkf)(REFIID, void **) = dx ? (void *)GetProcAddress(dx, "CreateDXGIFactory1") : NULL; PFN_D3D11_CREATE_DEVICE mkd = d3 ? (void *)GetProcAddress(d3, "D3D11CreateDevice") : NULL;
    p_man = mf ? (void *)GetProcAddress(mf, "MFCreateDXGIDeviceManager") : NULL; p_pool = mf ? (void *)GetProcAddress(mf, "MFCreateVideoSampleAllocatorEx") : NULL;
    if (!mkf || !mkd || !p_man || !p_pool || !rt_rec_vk_luid(luid)) goto bad;
    if (FAILED(hr = mkf(&IID_IDXGIFactory1, (void **)&fa))) goto bad;
    for (UINT i = 0; IDXGIFactory1_EnumAdapters(fa, i, &ad) == S_OK; i++) { DXGI_ADAPTER_DESC de; IDXGIAdapter_GetDesc(ad, &de); if (!memcmp(&de.AdapterLuid, luid, 8)) break; G_REL(ad); }
    if (!ad) { hr = E_FAIL; goto bad; }
    g = r->g = calloc(1, sizeof *g); if (!g) goto bad;
    step = "Direct3D device"; if (FAILED(hr = mkd(ad, D3D_DRIVER_TYPE_UNKNOWN, NULL, D3D11_CREATE_DEVICE_VIDEO_SUPPORT | D3D11_CREATE_DEVICE_BGRA_SUPPORT, NULL, 0, D3D11_SDK_VERSION, &g->dev, NULL, &g->ctx))) goto bad;
    { ID3D10Multithread *mt = NULL; if (SUCCEEDED(ID3D11Device_QueryInterface(g->dev, &IID_ID3D10Multithread, (void **)&mt))) { ID3D10Multithread_SetMultithreadProtected(mt, TRUE); G_REL(mt); } }
    step = "video device"; if (FAILED(hr = ID3D11Device_QueryInterface(g->dev, &IID_ID3D11VideoDevice, (void **)&g->vd)) || FAILED(hr = ID3D11DeviceContext_QueryInterface(g->ctx, &IID_ID3D11VideoContext, (void **)&g->vc))) goto bad;
    D3D11_VIDEO_PROCESSOR_CONTENT_DESC cd = { D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE, { 60, 1 }, (UINT)w, (UINT)h, { 60, 1 }, (UINT)w, (UINT)h, D3D11_VIDEO_USAGE_OPTIMAL_SPEED };
    step = "video processor"; if (FAILED(hr = ID3D11VideoDevice_CreateVideoProcessorEnumerator(g->vd, &cd, &g->en)) || FAILED(hr = ID3D11VideoDevice_CreateVideoProcessor(g->vd, g->en, 0, &g->vp))) goto bad;
    DXGI_FORMAT fm = bgra ? DXGI_FORMAT_B8G8R8A8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM; UINT fl = 0;
    if (FAILED(hr = ID3D11VideoProcessorEnumerator_CheckVideoProcessorFormat(g->en, fm, &fl)) || !(fl & D3D11_VIDEO_PROCESSOR_FORMAT_SUPPORT_INPUT)) { step = "video processor: picture format"; goto bad; }
    { D3D11_VIDEO_PROCESSOR_COLOR_SPACE ic = { 0 }, oc = { 0 }; ic.Usage = 1; ic.RGB_Range = 0; ic.YCbCr_Matrix = 1; oc.Usage = 1; oc.YCbCr_Matrix = 1; oc.Nominal_Range = D3D11_VIDEO_PROCESSOR_NOMINAL_RANGE_16_235;
      ID3D11VideoContext_VideoProcessorSetStreamColorSpace(g->vc, g->vp, 0, &ic); ID3D11VideoContext_VideoProcessorSetOutputColorSpace(g->vc, g->vp, &oc);
      ID3D11VideoContext_VideoProcessorSetStreamFrameFormat(g->vc, g->vp, 0, D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE); ID3D11VideoContext_VideoProcessorSetStreamAutoProcessingMode(g->vc, g->vp, 0, FALSE); }
    D3D11_QUERY_DESC qd = { D3D11_QUERY_EVENT, 0 }; if (FAILED(hr = ID3D11Device_CreateQuery(g->dev, &qd, &g->done))) goto bad;
    step = "shared textures";
    for (int i = 0; i < REC_N; i++) {
        D3D11_TEXTURE2D_DESC td = { (UINT)w, (UINT)h, 1, 1, fm, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET, 0, D3D11_RESOURCE_MISC_SHARED };
        if (FAILED(hr = ID3D11Device_CreateTexture2D(g->dev, &td, NULL, &g->tex[i]))) goto bad;
        IDXGIResource *re = NULL; if (FAILED(hr = ID3D11Texture2D_QueryInterface(g->tex[i], &IID_IDXGIResource, (void **)&re))) goto bad;
        hr = IDXGIResource_GetSharedHandle(re, &hd[i]); G_REL(re); if (FAILED(hr)) goto bad;
        D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC vd = { 0 }; vd.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
        if (FAILED(hr = ID3D11VideoDevice_CreateVideoProcessorInputView(g->vd, (ID3D11Resource *)g->tex[i], g->en, &vd, &g->in[i]))) goto bad;
    }
    step = "device manager"; UINT tok = 0; if (FAILED(hr = p_man(&tok, &g->man)) || FAILED(hr = IMFDXGIDeviceManager_ResetDevice(g->man, (IUnknown *)g->dev, tok))) goto bad;
    ID3D11DeviceContext_Flush(g->ctx);
    step = "Vulkan import"; hr = E_FAIL; if (!rt_rec_vk_share((int)(r - rec), hd, (uint32_t)w, (uint32_t)h, bgra)) goto bad;
    g->shared = 1; G_REL(ad); G_REL(fa); return 1;
bad:
    fprintf(stderr, "[rec] the pictures go through the CPU: %s (%#lx)\n", step, (unsigned long)hr); fflush(stderr); G_REL(ad); G_REL(fa); gpu_end(r); r->nogpu = 1; return 0;
}
static int gpu_pool(struct Rec *r, IMFMediaType *vi, int w, int h) {   /* the NV12 textures, once the size of the video is known */
    struct RecGpu *g = r->g; IMFAttributes *at = NULL; HRESULT hr; if (g->pool && g->vw == w && g->vh == h) return 1;
    if (g->pool) IMFVideoSampleAllocatorEx_UninitializeSampleAllocator(g->pool); G_REL(g->pool);
    if (FAILED(hr = p_pool(&IID_IMFVideoSampleAllocatorEx, (void **)&g->pool)) || FAILED(hr = IMFVideoSampleAllocatorEx_SetDirectXManager(g->pool, (IUnknown *)g->man))) goto bad;
    p_attr(&at, 2); IMFAttributes_SetUINT32(at, &MF_SA_D3D11_BINDFLAGS, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE); IMFAttributes_SetUINT32(at, &MF_SA_D3D11_USAGE, D3D11_USAGE_DEFAULT);
    hr = IMFVideoSampleAllocatorEx_InitializeSampleAllocatorEx(g->pool, 4, 16, at, vi); G_REL(at); if (FAILED(hr)) goto bad;
    g->vw = w; g->vh = h; return 1;
bad: fprintf(stderr, "[rec] NV12 textures: failed (%#lx)\n", (unsigned long)hr); return 0;
}
static int gpu_video(struct Rec *r, const RecFrame *f, int64_t t, int64_t dur) {   /* a smaller video gets the middle of the picture */
    struct RecGpu *g = r->g; IMFSample *s = NULL; IMFMediaBuffer *b = NULL; IMFDXGIBuffer *db = NULL; ID3D11Texture2D *out = NULL; ID3D11VideoProcessorOutputView *ov = NULL; UINT sub = 0; HRESULT hr; const char *step = "sample";
    struct timespec q = { 0, 500000 }; if (!g) return 0;
    for (int k = 0; (hr = IMFVideoSampleAllocatorEx_AllocateSample(g->pool, &s)) == MF_E_SAMPLEALLOCATOR_EMPTY && k < 400; k++) nanosleep(&q, NULL);   /* all are with the encoder */
    if (FAILED(hr) || FAILED(hr = IMFSample_GetBufferByIndex(s, 0, &b)) || FAILED(hr = IMFMediaBuffer_QueryInterface(b, &IID_IMFDXGIBuffer, (void **)&db)) || FAILED(hr = IMFDXGIBuffer_GetResource(db, &IID_ID3D11Texture2D, (void **)&out))) goto end;
    IMFDXGIBuffer_GetSubresourceIndex(db, &sub); D3D11_TEXTURE2D_DESC td; ID3D11Texture2D_GetDesc(out, &td);
    D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC od; memset(&od, 0, sizeof od); od.ViewDimension = td.ArraySize > 1 ? D3D11_VPOV_DIMENSION_TEXTURE2DARRAY : D3D11_VPOV_DIMENSION_TEXTURE2D; if (td.ArraySize > 1) { od.Texture2DArray.FirstArraySlice = sub; od.Texture2DArray.ArraySize = 1; }
    step = "output view"; if (FAILED(hr = ID3D11VideoDevice_CreateVideoProcessorOutputView(g->vd, (ID3D11Resource *)out, g->en, &od, &ov))) goto end;
    int x = ((int)f->w - r->vw) / 2, y = ((int)f->h - r->vh) / 2; RECT sr = { x, y, x + r->vw, y + r->vh }, dr = { 0, 0, r->vw, r->vh };
    ID3D11VideoContext_VideoProcessorSetStreamSourceRect(g->vc, g->vp, 0, TRUE, &sr); ID3D11VideoContext_VideoProcessorSetStreamDestRect(g->vc, g->vp, 0, TRUE, &dr); ID3D11VideoContext_VideoProcessorSetOutputTargetRect(g->vc, g->vp, TRUE, &dr);
    D3D11_VIDEO_PROCESSOR_STREAM st; memset(&st, 0, sizeof st); st.Enable = TRUE; st.pInputSurface = g->in[f->slot];
    step = "conversion"; if (FAILED(hr = ID3D11VideoContext_VideoProcessorBlt(g->vc, g->vp, ov, 0, 1, &st))) goto end;
    ID3D11DeviceContext_End(g->ctx, (ID3D11Asynchronous *)g->done); ID3D11DeviceContext_Flush(g->ctx);
    for (int k = 0; k < 1000 && (hr = ID3D11DeviceContext_GetData(g->ctx, (ID3D11Asynchronous *)g->done, NULL, 0, 0)) == S_FALSE; k++) nanosleep(&q, NULL);   /* then the game may draw into this slot again */
    if (hr != S_OK) { if (SUCCEEDED(hr)) hr = E_FAIL; goto end; }
    { IMF2DBuffer *b2 = NULL; DWORD n = (DWORD)(r->vw * r->vh * 3 / 2); if (SUCCEEDED(IMFMediaBuffer_QueryInterface(b, &IID_IMF2DBuffer, (void **)&b2))) { IMF2DBuffer_GetContiguousLength(b2, &n); G_REL(b2); } IMFMediaBuffer_SetCurrentLength(b, n); }
    step = "encoder"; IMFSample_SetSampleTime(s, t / 100); IMFSample_SetSampleDuration(s, dur / 100); hr = IMFSinkWriter_WriteSample(r->w, r->vs, s);
end:
    G_REL(ov); G_REL(out); G_REL(db); G_REL(b); G_REL(s);
    if (FAILED(hr)) { static int k; if (k++ < 5) { fprintf(stderr, "[rec] a picture on the card was lost: %s (%#lx)\n", step, (unsigned long)hr); fflush(stderr); } return 0; }
    return 1;
}
