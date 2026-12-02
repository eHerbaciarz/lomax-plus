/* Lomax Plus: render Vulkan - Herbaciarz
 *
 * Klatka (W x 240, albo po filtrze z procesora) trafia do bufora pomocniczego,
 * stamtad do tekstury na karcie; jeden przebieg z shaderem (shader_core.glsl:
 * bez filtra / linie / CRT / ostre wygladzanie) rysuje ja w prostokacie
 * docelowym. Lancuch wymiany w trybie FIFO = synchronizacja pionowa.
 * Tylko Vulkan 1.0 i rozszerzenia powierzchni Win32 - bez naglowkow SDK.
 */
typedef unsigned long DWORD;
typedef void *HANDLE;
typedef void *HWND;
typedef unsigned u32;
typedef unsigned long long u64;
typedef int i32;

void __cdecl lw_log(const char *fmt, ...);
HWND lw_child(HWND parent);
const unsigned *lw_overlay(const unsigned *img, int iw, int ih, int dh, const char *t1, const unsigned short *t2, int *stride);
typedef HANDLE (__stdcall *GetModuleHandleA_t)(const char *);
typedef void *(__stdcall *GetProcAddress_t)(HANDLE, const char *);
#define I_GetModuleHandleA (*(GetModuleHandleA_t *)0x5a878c)
#define I_GetProcAddress   (*(GetProcAddress_t *)0x5a8800)
#include "shaders.h"

#define TEX_W 2048
#define TEX_H 1024
typedef void *VkInstance, *VkPhysicalDevice, *VkDevice, *VkQueue, *VkCommandBuffer;
typedef u64 VkSurfaceKHR, VkSwapchainKHR, VkImage, VkImageView, VkRenderPass, VkFramebuffer, VkDeviceMemory, VkBuffer,
    VkSampler, VkDescriptorSetLayout, VkPipelineLayout, VkDescriptorPool, VkDescriptorSet, VkShaderModule, VkPipeline,
    VkCommandPool, VkFence, VkSemaphore;
typedef void *(__stdcall *PFN_gipa)(VkInstance, const char *);
typedef void *(__stdcall *PFN_gdpa)(VkDevice, const char *);
typedef int (__stdcall *PFN)();     /* wywolania przez rzutowanie */

static PFN_gipa vkGIPA;
static PFN_gdpa vkGDPA;
static VkInstance inst;
static VkPhysicalDevice pdev;
static VkDevice dev;
static VkQueue queue;
static u32 qfam;
static VkSurfaceKHR surf;
static VkSwapchainKHR swch;
static u32 sw_n, sw_w, sw_h, sw_fmt;
static VkImage sw_img[8];
static VkImageView sw_view[8];
static VkFramebuffer sw_fb[8];
static VkRenderPass rpass;
static VkImage timg; static VkDeviceMemory tmem; static VkImageView tview;
static VkBuffer sbuf; static VkDeviceMemory smem; static unsigned *smap;
static VkSampler samp;
static VkDescriptorSetLayout dsl; static VkPipelineLayout plo; static VkDescriptorPool dpool; static VkDescriptorSet dset;
static VkPipeline pipe;
static VkCommandPool cpool; static VkCommandBuffer cbuf;
static VkFence fence; static VkSemaphore sem_acq, sem_done;
static int tex_ready;
static HWND vk_wnd, vk_parent;
static int vk_state, vk_cw, vk_ch, vk_own;

#define FN_I(name) static int (__stdcall *name)()
FN_I(vkCreateInstance); FN_I(vkEnumeratePhysicalDevices); FN_I(vkGetPhysicalDeviceQueueFamilyProperties);
FN_I(vkGetPhysicalDeviceSurfaceSupportKHR); FN_I(vkCreateDevice); FN_I(vkCreateWin32SurfaceKHR);
FN_I(vkGetPhysicalDeviceSurfaceCapabilitiesKHR); FN_I(vkGetPhysicalDeviceSurfaceFormatsKHR);
FN_I(vkGetPhysicalDeviceMemoryProperties); FN_I(vkGetPhysicalDeviceProperties);
FN_I(vkGetDeviceQueue); FN_I(vkCreateSwapchainKHR); FN_I(vkDestroySwapchainKHR); FN_I(vkGetSwapchainImagesKHR);
FN_I(vkCreateImageView); FN_I(vkDestroyImageView); FN_I(vkCreateRenderPass); FN_I(vkCreateFramebuffer); FN_I(vkDestroyFramebuffer);
FN_I(vkCreateImage); FN_I(vkGetImageMemoryRequirements); FN_I(vkAllocateMemory); FN_I(vkBindImageMemory);
FN_I(vkCreateBuffer); FN_I(vkGetBufferMemoryRequirements); FN_I(vkBindBufferMemory); FN_I(vkMapMemory);
FN_I(vkCreateSampler); FN_I(vkCreateDescriptorSetLayout); FN_I(vkCreatePipelineLayout); FN_I(vkCreateDescriptorPool);
FN_I(vkAllocateDescriptorSets); FN_I(vkUpdateDescriptorSets); FN_I(vkCreateShaderModule); FN_I(vkCreateGraphicsPipelines);
FN_I(vkCreateCommandPool); FN_I(vkAllocateCommandBuffers); FN_I(vkCreateFence); FN_I(vkCreateSemaphore);
FN_I(vkWaitForFences); FN_I(vkResetFences); FN_I(vkAcquireNextImageKHR); FN_I(vkBeginCommandBuffer); FN_I(vkEndCommandBuffer);
FN_I(vkResetCommandBuffer); FN_I(vkCmdPipelineBarrier); FN_I(vkCmdCopyBufferToImage); FN_I(vkCmdBeginRenderPass);
FN_I(vkCmdEndRenderPass); FN_I(vkCmdBindPipeline); FN_I(vkCmdBindDescriptorSets); FN_I(vkCmdPushConstants);
FN_I(vkCmdSetViewport); FN_I(vkCmdSetScissor); FN_I(vkCmdDraw); FN_I(vkQueueSubmit); FN_I(vkQueuePresentKHR);
FN_I(vkDeviceWaitIdle);
#define LI(n) n = (void *)vkGIPA(inst, #n)
#define LD(n) n = (void *)vkGDPA(dev, #n)

static void zero(void *p, int n) { char *c = p; while (n--) *c++ = 0; }
static void cpy(void *d, const void *s, int n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; }

static u32 mem_type(u32 bits, u32 want) {
    static unsigned char mp[520]; static int got;
    if (!got) { vkGetPhysicalDeviceMemoryProperties(pdev, mp); got = 1; }
    u32 n = *(u32 *)mp;
    for (u32 i = 0; i < n; i++)
        if ((bits & (1u << i)) && ((*(u32 *)(mp + 4 + i * 8)) & want) == want) return i;
    return 0xffffffff;
}

typedef struct { u32 sType; const void *pNext; u32 flags; VkImage image; u32 viewType, format; u32 comp[4]; u32 range[5]; } ImageViewCI;
static VkImageView make_view(VkImage im, u32 fmt) {
    ImageViewCI ci; zero(&ci, sizeof ci);
    ci.sType = 15; ci.image = im; ci.viewType = 1; ci.format = fmt;
    ci.range[0] = 1; ci.range[2] = 1; ci.range[4] = 1;
    VkImageView v = 0;
    if (vkCreateImageView(dev, &ci, 0, &v)) return 0;
    return v;
}

static void destroy_swapchain(void) {
    for (u32 i = 0; i < sw_n; i++) {
        if (sw_fb[i]) vkDestroyFramebuffer(dev, sw_fb[i], 0);
        if (sw_view[i]) vkDestroyImageView(dev, sw_view[i], 0);
        sw_fb[i] = 0; sw_view[i] = 0;
    }
    sw_n = 0;
}

static int make_swapchain(void) {
    u32 caps[13];
    if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(pdev, surf, caps)) return 0;
    u32 w = caps[2], h = caps[3];
    if (w == 0xffffffff) { w = (u32)vk_cw; h = (u32)vk_ch; }
    if (!w || !h) return 0;
    u32 cnt = caps[0] + 1; if (caps[1] && cnt > caps[1]) cnt = caps[1]; if (cnt > 8) cnt = 8;
    struct { u32 sType; const void *pNext; u32 flags; VkSurfaceKHR surface; u32 minImageCount, imageFormat, imageColorSpace, w, h,
             layers, usage, sharing, qfiCount; const u32 *qfi; u32 preTransform, compositeAlpha, presentMode, clipped; VkSwapchainKHR old; } ci;
    zero(&ci, sizeof ci);
    ci.sType = 1000001000; ci.surface = surf; ci.minImageCount = cnt; ci.imageFormat = sw_fmt; ci.imageColorSpace = 0;
    ci.w = w; ci.h = h; ci.layers = 1; ci.usage = 0x10; /* COLOR_ATTACHMENT */
    ci.preTransform = caps[10]; ci.compositeAlpha = (caps[11] & 1) ? 1 : caps[11] & -caps[11];
    ci.presentMode = 2; /* FIFO */ ci.clipped = 1; ci.old = swch;
    VkSwapchainKHR ns = 0;
    if (vkCreateSwapchainKHR(dev, &ci, 0, &ns)) return 0;
    if (swch) { destroy_swapchain(); vkDestroySwapchainKHR(dev, swch, 0); }
    swch = ns; sw_w = w; sw_h = h;
    u32 n = 8;
    vkGetSwapchainImagesKHR(dev, swch, &n, sw_img);
    sw_n = n;
    for (u32 i = 0; i < n; i++) {
        sw_view[i] = make_view(sw_img[i], sw_fmt);
        struct { u32 sType; const void *pNext; u32 flags; VkRenderPass rp; u32 cnt; const VkImageView *att; u32 w, h, layers; } fb;
        zero(&fb, sizeof fb);
        fb.sType = 37; fb.rp = rpass; fb.cnt = 1; fb.att = &sw_view[i]; fb.w = w; fb.h = h; fb.layers = 1;
        if (vkCreateFramebuffer(dev, &fb, 0, &sw_fb[i])) return 0;
    }
    return 1;
}

static int vk_init(HWND parent) {
    HANDLE kk = I_GetModuleHandleA("KERNEL32.dll");
    HANDLE (__stdcall *LL)(const char *) = (void *)I_GetProcAddress(kk, "LoadLibraryA");
    HANDLE lib = LL ? LL("vulkan-1.dll") : 0;
    if (!lib) { lw_log("Vulkan: brak vulkan-1.dll"); return 0; }
    vkGIPA = (PFN_gipa)I_GetProcAddress(lib, "vkGetInstanceProcAddr");
    if (!vkGIPA) return 0;
    LI(vkCreateInstance);
    struct { u32 sType; const void *pNext; const char *app; u32 appv; const char *eng; u32 engv; u32 api; } ai =
        {0, 0, "Lomax Plus", 6, "lomax", 1, (1u << 22)};
    const char *exts[2] = {"VK_KHR_surface", "VK_KHR_win32_surface"};
    struct { u32 sType; const void *pNext; u32 flags; const void *ai; u32 nl; const char *const *l; u32 ne; const char *const *e; } ic =
        {1, 0, 0, &ai, 0, 0, 2, exts};
    if (!vkCreateInstance || vkCreateInstance(&ic, 0, &inst)) { lw_log("Vulkan: vkCreateInstance nie powiodl sie"); return 0; }
    LI(vkEnumeratePhysicalDevices); LI(vkGetPhysicalDeviceQueueFamilyProperties); LI(vkGetPhysicalDeviceSurfaceSupportKHR);
    LI(vkCreateDevice); LI(vkCreateWin32SurfaceKHR); LI(vkGetPhysicalDeviceSurfaceCapabilitiesKHR);
    LI(vkGetPhysicalDeviceSurfaceFormatsKHR); LI(vkGetPhysicalDeviceMemoryProperties); LI(vkGetPhysicalDeviceProperties);
    vkGDPA = (PFN_gdpa)vkGIPA(inst, "vkGetDeviceProcAddr");

    vk_wnd = lw_child(parent); vk_parent = parent;
    if (!vk_wnd) return 0;
    struct { u32 sType; const void *pNext; u32 flags; HANDLE hinst; HWND hwnd; } sc = {1000009000, 0, 0, I_GetModuleHandleA(0), vk_wnd};
    int e = vkCreateWin32SurfaceKHR(inst, &sc, 0, &surf);
    if (e) {   /* niektore sterowniki (np. Wine) nie obsluguja okien potomnych - rysuj w oknie gry */
        lw_log("Vulkan: powierzchnia w oknie potomnym niedostepna (%d), proba w oknie gry", e);
        sc.hwnd = parent; vk_own = 1;
        e = vkCreateWin32SurfaceKHR(inst, &sc, 0, &surf);
        if (e) { lw_log("Vulkan: brak powierzchni Win32 (%d)", e); return 0; }
    }

    VkPhysicalDevice pds[8]; u32 npd = 8;
    vkEnumeratePhysicalDevices(inst, &npd, pds);
    pdev = 0;
    for (u32 i = 0; i < npd && !pdev; i++) {
        u32 nq = 16; u32 qp[16 * 6];
        vkGetPhysicalDeviceQueueFamilyProperties(pds[i], &nq, qp);
        for (u32 q = 0; q < nq; q++) {
            u32 sup = 0;
            vkGetPhysicalDeviceSurfaceSupportKHR(pds[i], q, surf, &sup);
            if ((qp[q * 6] & 1) && sup) { pdev = pds[i]; qfam = q; break; }
        }
    }
    if (!pdev) { lw_log("Vulkan: brak karty z grafika i wyswietlaniem"); return 0; }
    { unsigned char pp[824]; zero(pp, sizeof pp); vkGetPhysicalDeviceProperties(pdev, pp);
      lw_log("Vulkan: %s (API %u.%u)", (char *)pp + 20, *(u32 *)pp >> 22, (*(u32 *)pp >> 12) & 0x3ff); }

    float prio = 1.0f;
    struct { u32 sType; const void *pNext; u32 flags, qf, cnt; const float *pr; } qci = {2, 0, 0, qfam, 1, &prio};
    const char *dext[1] = {"VK_KHR_swapchain"};
    struct { u32 sType; const void *pNext; u32 flags, nq; const void *q; u32 nl; const char *const *l; u32 ne; const char *const *e; const void *feat; } dci =
        {3, 0, 0, 1, &qci, 0, 0, 1, dext, 0};
    if (vkCreateDevice(pdev, &dci, 0, &dev)) { lw_log("Vulkan: vkCreateDevice nie powiodl sie"); return 0; }
    LD(vkGetDeviceQueue); LD(vkCreateSwapchainKHR); LD(vkDestroySwapchainKHR); LD(vkGetSwapchainImagesKHR);
    LD(vkCreateImageView); LD(vkDestroyImageView); LD(vkCreateRenderPass); LD(vkCreateFramebuffer); LD(vkDestroyFramebuffer);
    LD(vkCreateImage); LD(vkGetImageMemoryRequirements); LD(vkAllocateMemory); LD(vkBindImageMemory);
    LD(vkCreateBuffer); LD(vkGetBufferMemoryRequirements); LD(vkBindBufferMemory); LD(vkMapMemory);
    LD(vkCreateSampler); LD(vkCreateDescriptorSetLayout); LD(vkCreatePipelineLayout); LD(vkCreateDescriptorPool);
    LD(vkAllocateDescriptorSets); LD(vkUpdateDescriptorSets); LD(vkCreateShaderModule); LD(vkCreateGraphicsPipelines);
    LD(vkCreateCommandPool); LD(vkAllocateCommandBuffers); LD(vkCreateFence); LD(vkCreateSemaphore);
    LD(vkWaitForFences); LD(vkResetFences); LD(vkAcquireNextImageKHR); LD(vkBeginCommandBuffer); LD(vkEndCommandBuffer);
    LD(vkResetCommandBuffer); LD(vkCmdPipelineBarrier); LD(vkCmdCopyBufferToImage); LD(vkCmdBeginRenderPass);
    LD(vkCmdEndRenderPass); LD(vkCmdBindPipeline); LD(vkCmdBindDescriptorSets); LD(vkCmdPushConstants);
    LD(vkCmdSetViewport); LD(vkCmdSetScissor); LD(vkCmdDraw); LD(vkQueueSubmit); LD(vkQueuePresentKHR); LD(vkDeviceWaitIdle);
    vkGetDeviceQueue(dev, qfam, 0, &queue);

    /* format lancucha wymiany: BGRA8 (UNORM lub SRGB) */
    u32 nf = 32, fm[64];
    vkGetPhysicalDeviceSurfaceFormatsKHR(pdev, surf, &nf, fm);
    sw_fmt = 44; /* B8G8R8A8_UNORM */
    if (nf && fm[0] != 0) { int ok = 0; for (u32 i = 0; i < nf; i++) if (fm[i * 2] == 44) ok = 1; if (!ok) sw_fmt = fm[0]; }

    /* render pass */
    u32 att[9] = {0, sw_fmt, 1, 1 /* CLEAR */, 0 /* STORE */, 2, 1, 0 /* UNDEFINED */, 1000001002 /* PRESENT_SRC */};
    u32 aref[2] = {0, 2 /* COLOR_ATTACHMENT_OPTIMAL */};
    struct { u32 flags, bp, ni; const void *in; u32 nc; const void *c, *res, *ds; u32 np; const u32 *pr; } sub = {0, 0, 0, 0, 1, aref, 0, 0, 0, 0};
    u32 dep[7] = {0xffffffff, 0, 0x400, 0x400, 0, 0x100, 0};
    struct { u32 sType; const void *pNext; u32 flags, na; const void *a; u32 ns; const void *s; u32 nd; const void *d; } rp =
        {38, 0, 0, 1, att, 1, &sub, 1, dep};
    if (vkCreateRenderPass(dev, &rp, 0, &rpass)) return 0;

    /* tekstura TEX_W x TEX_H BGRA8 + bufor pomocniczy */
    struct { u32 sType; const void *pNext; u32 flags, type, fmt, w, h, d, mips, layers, samples, tiling, usage, sharing, nq; const u32 *q; u32 layout; } ii =
        {14, 0, 0, 1, 44, TEX_W, TEX_H, 1, 1, 1, 1, 0, 0x4 | 0x2 /* SAMPLED | TRANSFER_DST */, 0, 0, 0, 0};
    if (vkCreateImage(dev, &ii, 0, &timg)) return 0;
    struct { u64 size, align; u32 bits; } mr;
    vkGetImageMemoryRequirements(dev, timg, &mr);
    struct { u32 sType; const void *pNext; u64 size; u32 type; } ma = {5, 0, mr.size, mem_type(mr.bits, 1 /* DEVICE_LOCAL */)};
    if (ma.type == 0xffffffff) ma.type = mem_type(mr.bits, 0);
    if (vkAllocateMemory(dev, &ma, 0, &tmem) || vkBindImageMemory(dev, timg, tmem, (u64)0)) return 0;
    tview = make_view(timg, 44);
    struct { u32 sType; const void *pNext; u32 flags; u64 size; u32 usage, sharing, nq; const u32 *q; } bi =
        {12, 0, 0, (u64)TEX_W * TEX_H * 4, 0x1 /* TRANSFER_SRC */, 0, 0, 0};
    if (vkCreateBuffer(dev, &bi, 0, &sbuf)) return 0;
    vkGetBufferMemoryRequirements(dev, sbuf, &mr);
    ma.size = mr.size; ma.type = mem_type(mr.bits, 0x2 | 0x4 /* HOST_VISIBLE | HOST_COHERENT */);
    if (ma.type == 0xffffffff || vkAllocateMemory(dev, &ma, 0, &smem) || vkBindBufferMemory(dev, sbuf, smem, (u64)0)) return 0;
    if (vkMapMemory(dev, smem, (u64)0, mr.size, 0, (void **)&smap) || !smap) return 0;

    /* sampler dwuliniowy (shader sam wybiera efekt) */
    struct { u32 sType; const void *pNext; u32 flags, mag, min, mip, au, av, aw; float bias; u32 aniso; float maxAniso;
             u32 cmp, cmpOp; float minLod, maxLod; u32 border, unnorm; } sci =
        {31, 0, 0, 1, 1, 0, 2, 2, 2, 0.0f, 0, 1.0f, 0, 0, 0.0f, 0.0f, 0, 0};
    if (vkCreateSampler(dev, &sci, 0, &samp)) return 0;

    /* deskryptory i uklad potoku */
    struct { u32 binding, type, cnt, stages; const void *imm; } lb = {0, 1 /* COMBINED_IMAGE_SAMPLER */, 1, 0x10, 0};
    struct { u32 sType; const void *pNext; u32 flags, n; const void *b; } dli = {32, 0, 0, 1, &lb};
    if (vkCreateDescriptorSetLayout(dev, &dli, 0, &dsl)) return 0;
    u32 pcr[3] = {0x1 | 0x10, 0, 32};
    struct { u32 sType; const void *pNext; u32 flags, ns; const VkDescriptorSetLayout *s; u32 np; const void *p; } pli = {30, 0, 0, 1, &dsl, 1, pcr};
    if (vkCreatePipelineLayout(dev, &pli, 0, &plo)) return 0;
    u32 ps[2] = {1, 1};
    struct { u32 sType; const void *pNext; u32 flags, max, n; const void *p; } dpi = {33, 0, 0, 1, 1, ps};
    if (vkCreateDescriptorPool(dev, &dpi, 0, &dpool)) return 0;
    struct { u32 sType; const void *pNext; VkDescriptorPool pool; u32 n; const VkDescriptorSetLayout *l; } dai = {34, 0, dpool, 1, &dsl};
    if (vkAllocateDescriptorSets(dev, &dai, &dset)) return 0;
    struct { VkSampler s; VkImageView v; u32 layout; } dii = {samp, tview, 5 /* SHADER_READ_ONLY */};
    struct { u32 sType; const void *pNext; VkDescriptorSet set; u32 binding, elem, cnt, type; const void *img, *buf, *tb; } wds =
        {35, 0, dset, 0, 0, 1, 1, &dii, 0, 0};
    vkUpdateDescriptorSets(dev, 1, &wds, 0, 0);

    /* shadery i potok */
    struct { u32 sType; const void *pNext; u32 flags; u32 size; const u32 *code; } smi = {16, 0, 0, sizeof vk_vert_spv, vk_vert_spv};
    VkShaderModule vs = 0, fs = 0;
    if (vkCreateShaderModule(dev, &smi, 0, &vs)) return 0;
    smi.size = sizeof vk_frag_spv; smi.code = vk_frag_spv;
    if (vkCreateShaderModule(dev, &smi, 0, &fs)) return 0;
    struct { u32 sType; const void *pNext; u32 flags, stage; VkShaderModule m; const char *name; const void *spec; } st[2];
    zero(st, sizeof st);
    st[0].sType = 18; st[0].stage = 0x1; st[0].m = vs; st[0].name = "main";
    st[1].sType = 18; st[1].stage = 0x10; st[1].m = fs; st[1].name = "main";
    struct { u32 sType; const void *pNext; u32 flags, nb; const void *b; u32 na; const void *a; } vin = {19, 0, 0, 0, 0, 0, 0};
    struct { u32 sType; const void *pNext; u32 flags, topo, restart; } ias = {20, 0, 0, 4 /* TRIANGLE_STRIP */, 0};
    struct { u32 sType; const void *pNext; u32 flags, nv; const void *v; u32 ns; const void *s; } vps = {22, 0, 0, 1, 0, 1, 0};
    struct { u32 sType; const void *pNext; u32 flags, clamp, discard, poly, cull, front, bias; float bc, bcl, bs, lw; } ras =
        {23, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 1.0f};
    struct { u32 sType; const void *pNext; u32 flags, samples, sshade; float minss; const u32 *mask; u32 a2c, a2o; } msa =
        {24, 0, 0, 1, 0, 0.0f, 0, 0, 0};
    u32 cba[8] = {0, 0, 0, 0, 0, 0, 0, 0xf};
    struct { u32 sType; const void *pNext; u32 flags, logic, op, n; const void *a; float bc[4]; } cbs = {26, 0, 0, 0, 0, 1, cba, {0, 0, 0, 0}};
    u32 dyn[2] = {0 /* VIEWPORT */, 1 /* SCISSOR */};
    struct { u32 sType; const void *pNext; u32 flags, n; const u32 *d; } dys = {27, 0, 0, 2, dyn};
    struct { u32 sType; const void *pNext; u32 flags, ns; const void *st, *vi, *ia, *ts, *vp, *rs, *ms, *ds, *cb, *dy;
             VkPipelineLayout layout; VkRenderPass rp; u32 sub; VkPipeline base; i32 baseIdx; } gp;
    zero(&gp, sizeof gp);
    gp.sType = 28; gp.ns = 2; gp.st = st; gp.vi = &vin; gp.ia = &ias; gp.vp = &vps; gp.rs = &ras; gp.ms = &msa; gp.cb = &cbs; gp.dy = &dys;
    gp.layout = plo; gp.rp = rpass; gp.baseIdx = -1;
    if (vkCreateGraphicsPipelines(dev, (u64)0, 1, &gp, 0, &pipe)) { lw_log("Vulkan: blad potoku graficznego"); return 0; }

    /* polecenia i synchronizacja */
    struct { u32 sType; const void *pNext; u32 flags, qf; } cpi = {39, 0, 0x2 /* RESET_COMMAND_BUFFER */, qfam};
    if (vkCreateCommandPool(dev, &cpi, 0, &cpool)) return 0;
    struct { u32 sType; const void *pNext; VkCommandPool pool; u32 level, n; } cba2 = {40, 0, cpool, 0, 1};
    if (vkAllocateCommandBuffers(dev, &cba2, &cbuf)) return 0;
    u32 fci[3] = {8, 0, 1 /* SIGNALED */}, sci2[3] = {9, 0, 0};
    if (vkCreateFence(dev, fci, 0, &fence) || vkCreateSemaphore(dev, sci2, 0, &sem_acq) || vkCreateSemaphore(dev, sci2, 0, &sem_done)) return 0;
    lw_log("Vulkan: gotowy (filtry na karcie, VSync FIFO)");
    return 1;
}

typedef struct { u32 sType; const void *pNext; u32 srcA, dstA, oldL, newL, srcQ, dstQ; VkImage image; u32 range[5]; } ImgBarrier;
static void barrier(VkImage im, u32 oldL, u32 newL, u32 srcA, u32 dstA, u32 srcS, u32 dstS) {
    ImgBarrier b; zero(&b, sizeof b);
    b.sType = 45; b.srcA = srcA; b.dstA = dstA; b.oldL = oldL; b.newL = newL; b.srcQ = b.dstQ = 0xffffffff; b.image = im;
    b.range[0] = 1; b.range[2] = 1; b.range[4] = 1;
    vkCmdPipelineBarrier(cbuf, srcS, dstS, 0, 0, 0, 0, 0, 1, &b);
}

void vk_hide(void) { if (vk_state == 1 && vk_wnd && !vk_own) ((int (__stdcall *)(HWND, int))I_GetProcAddress(I_GetModuleHandleA("USER32.dll"), "ShowWindow"))(vk_wnd, 0); }

int vk_present(HWND parent, const unsigned *img, int iw, int ih, int dx, int dy, int dw, int dh, int cw, int ch, int smooth,
               const char *t1, const unsigned short *t2, int mode) {
    if (vk_state == 0) { vk_cw = cw; vk_ch = ch; vk_state = vk_init(parent) ? 1 : -1; }
    if (vk_state != 1 || parent != vk_parent || iw > TEX_W || ih > TEX_H) return 0;
    HANDLE u = I_GetModuleHandleA("USER32.dll");
    if (cw != vk_cw || ch != vk_ch || !swch) {
        if (!vk_own) ((int (__stdcall *)(HWND, int, int, int, int, int))I_GetProcAddress(u, "MoveWindow"))(vk_wnd, 0, 0, cw, ch, 0);
        vk_cw = cw; vk_ch = ch;
        vkDeviceWaitIdle(dev);
        if (!make_swapchain()) return 0;
    }
    if (!vk_own) ((int (__stdcall *)(HWND, int))I_GetProcAddress(u, "ShowWindow"))(vk_wnd, 8);

    VkFence f = fence;
    vkWaitForFences(dev, 1, &f, 1, ~(u64)0);
    u32 idx = 0;
    int r = vkAcquireNextImageKHR(dev, swch, ~(u64)0, sem_acq, (u64)0, &idx);
    if (r == -1000001004 /* OUT_OF_DATE */) { vkDeviceWaitIdle(dev); make_swapchain(); return 1; }
    if (r < 0) return 0;
    vkResetFences(dev, 1, &f);

    /* obraz (z napisami) do bufora pomocniczego */
    int stride;
    const unsigned *src = lw_overlay(img, iw, ih, dh, t1, t2, &stride);
    for (int y = 0; y < ih; y++) cpy(smap + y * TEX_W, src + y * stride, iw * 4);

    vkResetCommandBuffer(cbuf, 0);
    u32 bi[4] = {42, 0, 1 /* ONE_TIME_SUBMIT */, 0};
    vkBeginCommandBuffer(cbuf, bi);
    barrier(timg, tex_ready ? 5 : 0, 7 /* TRANSFER_DST */, 0x20, 0x1000, tex_ready ? 0x80 : 0x1, 0x1000);
    struct { u64 off; u32 rowLen, imgH; u32 sub[4]; i32 o[3]; u32 e[3]; } reg;
    zero(&reg, sizeof reg);
    reg.rowLen = TEX_W; reg.sub[0] = 1; reg.sub[3] = 1; reg.e[0] = (u32)iw; reg.e[1] = (u32)ih; reg.e[2] = 1;
    vkCmdCopyBufferToImage(cbuf, sbuf, timg, 7, 1, &reg);
    barrier(timg, 7, 5, 0x1000, 0x20, 0x1000, 0x80);
    tex_ready = 1;

    float clear[4] = {0, 0, 0, 1};
    struct { u32 sType; const void *pNext; VkRenderPass rp; VkFramebuffer fb; i32 x, y; u32 w, h; u32 nc; const void *c; } rbi =
        {43, 0, rpass, sw_fb[idx], 0, 0, sw_w, sw_h, 1, clear};
    vkCmdBeginRenderPass(cbuf, &rbi, 0);
    /* prostokat docelowy przeliczony na rozmiar lancucha wymiany */
    float sx = (float)sw_w / cw, sy = (float)sw_h / ch;
    float vp[6] = {dx * sx, dy * sy, dw * sx, dh * sy, 0.0f, 1.0f};
    i32 sc[4] = {0, 0, (i32)sw_w, (i32)sw_h};
    vkCmdSetViewport(cbuf, 0, 1, vp);
    vkCmdSetScissor(cbuf, 0, 1, sc);
    vkCmdBindPipeline(cbuf, 0, pipe);
    vkCmdBindDescriptorSets(cbuf, 0, plo, 0, 1, &dset, 0, 0);
    float pc[8] = {(float)iw, (float)ih, (float)TEX_W, (float)TEX_H, dw * sx, dh * sy, (float)mode, smooth ? 1.0f : 0.0f};
    vkCmdPushConstants(cbuf, plo, 0x1 | 0x10, 0, 32, pc);
    vkCmdDraw(cbuf, 4, 1, 0, 0);
    vkCmdEndRenderPass(cbuf);
    vkEndCommandBuffer(cbuf);

    u32 stage = 0x400; /* COLOR_ATTACHMENT_OUTPUT */
    VkSemaphore wa = sem_acq, sd = sem_done; VkCommandBuffer cb = cbuf;
    struct { u32 sType; const void *pNext; u32 nw; const VkSemaphore *w; const u32 *st; u32 nc; const VkCommandBuffer *c; u32 ns; const VkSemaphore *s; } si =
        {4, 0, 1, &wa, &stage, 1, &cb, 1, &sd};
    if (vkQueueSubmit(queue, 1, &si, fence)) return 0;
    VkSwapchainKHR sw = swch;
    struct { u32 sType; const void *pNext; u32 nw; const VkSemaphore *w; u32 n; const VkSwapchainKHR *s; const u32 *i; int *res; } pi =
        {1000001001, 0, 1, &sd, 1, &sw, &idx, 0};
    r = vkQueuePresentKHR(queue, &pi);
    if (r == -1000001004 || r == 1000001003 /* SUBOPTIMAL */) { vkDeviceWaitIdle(dev); make_swapchain(); }
    return 1;
}

/* kontrola ukladu struktur (32 bit, uchwyty 64-bitowe wyrownane do 8) */
typedef struct { u32 sType; const void *pNext; u32 flags; VkSurfaceKHR surface; u32 x; } _chk1;
_Static_assert(__builtin_offsetof(_chk1, surface) == 16, "uklad");
_Static_assert(sizeof(ImgBarrier) == 72 || sizeof(ImgBarrier) == 64, "uklad2");
