/* dv-engine-vk alone, headless: GPU cost of tunnel pictures with the film in a
 * rectangle of the canvas and a full-screen overlay (the desktop) over it,
 * the case of docs/research/media-following-colour.md (M2). No OpenCL, no
 * display, no audio: VAAPI decode on the render node, the engine writing
 * into 4 linear GBM buffers as mpv-yblod's tunnel does, frames submitted
 * asynchronously at a fixed rate. Run with DVVK_PROFILE=1 for the engine's
 * GPU time per pass (printed every 120 frames).
 *
 *   dvvk-bench [options] FILE
 *     --frames N         pictures (default 240)
 *     --start S          seconds into the file
 *     --rate HZ          submit rate (default 23.976; 0: as fast as possible)
 *     --settle MS        MS ms without a picture before the last one (the
 *                        pipelines the engine asked for made meanwhile)
 *     --canvas W,H       the engine's canvas (dvvk_create_canvas; default
 *                        3840,2160): the output buffers', the overlay
 *                        file's and the dumps' size
 *     --dest X,Y,W,H     the film's rectangle (default: aspect-fit full screen)
 *     --fel 0|1          FEL off/on (default 1)
 *     --el-scaler M      annexb (1, the default) or bilinear (2): the FEL's
 *                        EL upsampling (dvvk_plan_in.el_scaler); --cb1 is Annex B
 *     --scaler M         bilinear (0, the default), easu (1) or rcas (2): the
 *                        upscaler of an enlarged picture (dvvk_set_scaler;
 *                        FSR 1 EASU, EASU + RCAS); another number is passed
 *                        on as it is (the engine refuses it: exit 1)
 *     --scaler-from N    the upscaler from picture N on (bilinear before)
 *     --view X,Y,W,H     the part of the picture --dest shows (dvvk_set_view's
 *                        crop, in the picture's pixels; fractions taken)
 *     --brightness B, --contrast C
 *                        dvvk_set_view's (Kodi's: 0 and 1 change nothing)
 *     --view-dest X,Y,W,H the destination that comes with the view (from
 *                        --view-from on; --dest's before), as Kodi sends it;
 *                        a crop also ends --cb1's contract, as there
 *     --view-from N      the view from picture N on (none before); the
 *                        summary then gives submit's longest call from
 *                        picture N on (with --scaler-from: from the earlier)
 *     --view-every K     with --view-from: the view taken off and set
 *                        again every K pictures (dvvk_set_view NULL)
 *     --overlay FILE     the overlay: raw BGRA of the canvas's size (ARGB8888 bytes, as
 *                        `ffmpeg -i shot.png -vf scale=3840:2160 -pix_fmt bgra
 *                        -f rawvideo FILE`), premultiplied; pixels inside
 *                        --dest are made transparent (the hole)
 *     --overlay-from N   the overlay from picture N on (none before; the
 *                        summary's longest submit as --view-from's)
 *     --mode M           none: no overlay; static: the same overlay every
 *                        frame; change: every pixel changes every frame (two
 *                        buffers alternating); rect: only a 256x256 square
 *                        changes every frame (focus, cursor)
 *     --rect X,Y,W,H     rect's square instead (a seek bar: a wide, low one)
 *     --white NITS       overlay white (default 203)
 *     --flip             the overlay's rows stored bottom first and set with
 *                        DVVK_OVERLAY_FLIP_Y (Kodi's GUI framebuffer, read in
 *                        place): the output must equal the run without it
 *     --fp16             the overlay as linear half float (AB4H, 1.0 = the
 *                        overlay's white), as a compositor's HDR-capable
 *                        desktop: the same picture, sRGB decoded
 *     --desktop          desktop mode: static graphics display management
 *                        (DVVK_FRAME_DESKTOP; DVVK_DESKTOP_L1=MIN,MAX,AVG)
 *     --cb1              CB1's Master Reference contract as mpv-yblod's
 *                        engine_vulkan.c sets it (--dv-cb1, the default):
 *                        unscaled pictures in a siting the engine does get
 *                        cb1_contract, the Annex B EL scaler, CB1's siting and
 *                        refresh rule (first picture, a step back or a gap
 *                        over 0.1 s); a film in a box stays yblod's
 *     --cm4 MODE         CM4 metadata (dvvk_plan_in.dm_options): off, no-l2,
 *                        always, auto, auto2 (mpv-yblod's --dv-cm4)
 *     --cm4-trigger T    auto's trigger: source (the TV peak), 1000, 2000,
 *                        4000, 10000
 *     --cm4-headroom P   auto2's headroom, 0..50 (default 20)
 *     --tv-peak NITS     the TV's peak (0: unknown)
 *     --output MODE      dv (the tunnel, default), hdr10 or hdr10plus: the
 *                        engine converts to HDR10 / HDR10+ (dvvk_set_output_mode;
 *                        the dumps are then 12-bit 4:2:2 BT.2020 PQ Y'CbCr in
 *                        the tunnel's bytes). hdr10plus prints each picture's
 *                        dvvk_hdr10plus_packet as a JSON line ("hdr10plus":
 *                        right after submit, "late" statistics allowed; and
 *                        for dumped pictures once done, "own")
 *                        sdr: the engine converts to an SDR display's picture
 *                        (the dumps are then 8-bit R'G'B' XRGB8888)
 *                        lldv: player-led Dolby Vision for the display below
 *                        (the dumps: the tunnel's 12-bit 4:2:2 layout)
 *     --target           hdr10: HDR10 Rendering Reference for the display
 *                        below (DVVK_HDR10_TARGET)
 *     --hdr10-source     hdr10: untone-mapped, signalled with the source's
 *                        static metadata (DVVK_HDR10_SOURCE)
 *     --peak NITS        lldv, --target: the display's peak (default 1000);
 *                        its black is --black (default 0)
 *     --gamut G          lldv, --target: 709, p3 or 2020 (default: the mode's,
 *                        P3-D65 for --target, BT.2020 for lldv)
 *     --primaries rx,ry,gx,gy,bx,by  lldv: the display's own primaries
 *                        (dvvk_set_display_primaries), --edid-version N its
 *                        VSVDB's version (default 2)
 *     --bits 10          lldv: 10 useful bits in the carrier (DVVK_LLDV_10BIT)
 *     --l8-target N      a test: the stream's L8 (CM4.0) trims retargeted to
 *                        target display N (the parsed index and its raw byte),
 *                        as CB1's tests retarget theirs (49: 1000 cd/m2
 *                        BT.2020, 48: 1000 P3, 27: 600 P3), so that the Expert
 *                        map's CM4 path has trims a display takes; --metadata
 *                        writes the retargeted metadata
 *     --white NITS       sdr: the display's white (default 203); also the
 *                        overlay's white in the other modes
 *     --black NITS       sdr: the display's black (default white / 1000)
 *     --gamma22          sdr: a 2.2 power instead of BT.1886
 *     --gamma G          sdr: a pure power G, 1.8 to 2.8 (DVVK_SDR_POWER)
 *     --exact-black NITS sdr: the display's black as given, 0 a true zero
 *                        (DVVK_SDR_BLACK; CB1's presets: --gamma 2.4
 *                        --exact-black 0 --white 100 is Reference)
 *     --bt2020           sdr: BT.2020 primaries (DVVK_SDR_BT2020)
 *     --limited          sdr: codes 16..235
 *     --no-dither        sdr: rounded codes
 *     --source KIND      hdr10 or hlg: the video played as a plain one, its
 *                        Dolby Vision metadata and enhancement layer left
 *                        aside (a Dolby Vision file's base layer stands in
 *                        for an HDR10 video; hlg reads the same codes as
 *                        HLG): every picture takes dvvk_hdr10_to_dovi's
 *                        metadata, made from the stream's mastering display
 *                        and light levels (hlg: none), and hlg sets
 *                        DVVK_SDR_HLG. For --output sdr
 *                        hdr10plus: as hdr10, but a picture with HDR10+
 *                        (ST 2094-40 side data) takes dvvk_hdr10plus_to_dovi's
 *                        metadata as Kodi's decoder makes it for the SDR
 *                        output (the previous picture's HDR10+ for the
 *                        scene test; one that can't be converted keeps the
 *                        last converted picture's); a line per change of L1
 *                        sdr: an ordinary SDR video (dvvk_sdr_to_dovi's
 *                        metadata from the stream's matrix, range and
 *                        depth; DVVK_SDR_VIDEO). For --output sdr
 *     --t35-country      hdr10plus: set AVDynamicHDRPlus.itu_t_t35_country_code
 *                        to 0xB5 before the conversion, as CB1's patched FFmpeg
 *                        does (stock FFmpeg 9.0.2 leaves it 0, and
 *                        cb1_hdr10plus_dovi_describe refuses that)
 *     --hdr10plus-v0     HDR10+ application version 0 (default 1)
 *     --no-l2            L2 trims left out of the metadata
 *     --no-picture       the frames without their picture
 *                        (DVVK_FRAME_NO_PICTURE): the source's black under
 *                        the overlay
 *     --dump FILE        the last picture's XRGB8888 bytes
 *     --dump-at N[,M..]  dump picture N instead of the last; with several,
 *                        picture N goes to FILE.N
 *     --lean             the lean pass (DVVK_FRAME_LEAN): the outputs are
 *                        images (dvvk_set_output_image) allocated as a
 *                        player's scanout buffers: GBM picks among the
 *                        modifiers the card's primary plane takes for
 *                        ARGB8888 (IN_FORMATS; printed); dumps are read
 *                        back through gbm_bo_map, so with --dump the
 *                        modifiers with an auxiliary (compression) plane
 *                        are left out; a picture the lean pass refuses
 *                        (-2) is drawn without the flag into a linear
 *                        buffer of its slot, and a change of pass prints
 *                        the picture, its submit time and how long after
 *                        the submit it was done
 *     --lean-modifier M  --lean with images of modifier M (hex; 0: linear)
 *     --overlay-modifier M  the overlay buffers ABGR8888 of modifier M (hex),
 *                        as Kodi's GUI buffer or Qt's pages, drawn by GLES
 *                        (EGL, loaded at run time)
 *     --planes PREFIX    each dumped picture's decoded planes as PREFIX.N
 *                        (the luma, then the chroma's Cb, Cr pairs, a sample
 *                        a byte, or two little-endian bytes for a 10-bit
 *                        video as decoded: the code << 6): dvvk-map-test
 *                        --lean's input
 *     --metadata PREFIX  write the first --metadata-frames (default 2)
 *                        pictures' AVDOVIMetadata to PREFIX.N.bin and a line
 *                        each (N width height has_el nv12 top_left bytes) to
 *                        PREFIX.txt: plan.c's fixtures (src/plan.rs tests)
 */
#define _GNU_SOURCE
#include "decode.h"
#include "../include/dv_engine_vk.h"
#include <libavutil/hdr_dynamic_metadata.h>
#include <libavutil/mastering_display_metadata.h>
#include <gbm.h>
#include <drm_fourcc.h>
#include <xf86drm.h>
#include <linux/dma-buf.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <xf86drmMode.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int W = 3840, H = 2160;   /* the canvas */
#define SLOTS 4

/* One dvvk_hdr10plus_packet as a JSON line. */
static void print_hdr10plus(dvvk_engine *e, int n, uint64_t ticket, uint32_t flags, const char *when)
{
    dvvk_hdr10plus_metadata m;
    memset(&m, 0, sizeof(m));
    int st = dvvk_hdr10plus_packet(e, ticket, flags, &m);
    printf("{\"hdr10plus\":\"%s\",\"picture\":%d,\"ticket\":%llu,\"status\":%d", when, n,
           (unsigned long long)ticket, st);
    if (st == 0 || st == DVVK_HDR10PLUS_FALLBACK) {
        printf(",\"statistics_ticket\":%llu,\"pixels\":%llu,\"average_maxrgb\":%.4f,\"maxscl\":[%.4f,%.4f,%.4f]"
               ",\"coverage\":%u,\"reason\":%u,\"l1\":[%u,%u,%u],\"l3\":%u,\"curve_error\":%.6f,\"color_error\":%.6f,\"vsif\":\"",
               (unsigned long long)m.statistics_ticket, (unsigned long long)m.pixels, m.average_maxrgb, m.maxscl[0],
               m.maxscl[1], m.maxscl[2], m.coverage, m.reason, m.effective_l1[0], m.effective_l1[1], m.effective_l1[2],
               m.l3_used, m.maximum_curve_pq_error, m.maximum_color_pq_error);
        for (int i = 0; i < 31; i++)
            printf("%02x", m.vsif[i]);
        printf("\"");
    }
    printf("}\n");
}

static double now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
}

struct bo {
    struct gbm_bo *bo;
    int fd;
    uint32_t stride;
    int linear;
};

static uint32_t bo_format = GBM_FORMAT_ARGB8888;

static uint16_t half(float f)
{
    union { float f; uint32_t u; } v = {f};
    uint32_t sign = (v.u >> 16) & 0x8000, e = (v.u >> 23) & 0xff, m = v.u & 0x7fffff;
    if (e == 0xff)
        return sign | 0x7c00 | (m ? 0x200 : 0);
    int ne = (int)e - 127 + 15;
    if (ne >= 31)
        return sign | 0x7c00;
    if (ne <= 0) {
        if (ne < -10)
            return sign;
        m |= 0x800000;
        return sign | (uint16_t)((m >> (14 - ne)) + ((m >> (13 - ne)) & 1));
    }
    return sign | (uint16_t)(ne << 10 | m >> 13) + ((m >> 12) & 1);
}

static float srgb_linear(float c)
{
    return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
}

static int make_bo(struct gbm_device *gbm, struct bo *b)
{
    b->bo = gbm_bo_create(gbm, W, H, bo_format, GBM_BO_USE_LINEAR | GBM_BO_USE_RENDERING);
    if (!b->bo)
        return -1;
    b->fd = gbm_bo_get_fd(b->bo);
    b->stride = gbm_bo_get_stride(b->bo);
    b->linear = 1;
    return b->fd < 0 ? -1 : 0;
}

/* The modifiers a primary plane of the card behind the render node takes
 * for ARGB8888 (IN_FORMATS); 0 if none is found. */
static int plane_modifiers(int render, uint64_t *mods, int max)
{
    drmDevicePtr dev = NULL, card_dev = NULL;
    int n = 0;
    if (drmGetDevice2(render, 0, &dev))
        return 0;
    for (int c = 0; c < 8 && !n; c++) {
        char path[32];
        snprintf(path, sizeof path, "/dev/dri/card%d", c);
        int fd = open(path, O_RDWR | O_CLOEXEC);
        if (fd < 0)
            continue;
        if (!drmGetDevice2(fd, 0, &card_dev) && drmDevicesEqual(dev, card_dev) &&
            !drmSetClientCap(fd, DRM_CLIENT_CAP_UNIVERSAL_PLANES, 1)) {
            drmModePlaneResPtr res = drmModeGetPlaneResources(fd);
            for (uint32_t i = 0; res && i < res->count_planes && !n; i++) {
                drmModeObjectPropertiesPtr props =
                    drmModeObjectGetProperties(fd, res->planes[i], DRM_MODE_OBJECT_PLANE);
                uint64_t type = 0, blob = 0;
                for (uint32_t k = 0; props && k < props->count_props; k++) {
                    drmModePropertyPtr pr = drmModeGetProperty(fd, props->props[k]);
                    if (pr && !strcmp(pr->name, "type"))
                        type = props->prop_values[k];
                    else if (pr && !strcmp(pr->name, "IN_FORMATS"))
                        blob = props->prop_values[k];
                    drmModeFreeProperty(pr);
                }
                drmModeFreeObjectProperties(props);
                drmModePropertyBlobPtr b = type == DRM_PLANE_TYPE_PRIMARY && blob
                                               ? drmModeGetPropertyBlob(fd, (uint32_t)blob) : NULL;
                drmModeFormatModifierIterator it = {0};
                while (b && n < max && drmModeFormatModifierBlobIterNext(b, &it))
                    if (it.fmt == DRM_FORMAT_ARGB8888)
                        mods[n++] = it.mod;
                drmModeFreePropertyBlob(b);
            }
            drmModeFreePlaneResources(res);
        }
        drmFreeDevice(&card_dev);
        close(fd);
    }
    drmFreeDevice(&dev);
    return n;
}

/* --lean's output image: GBM's choice among `mods`; its planes as
 * dvvk_set_output_image takes them */
static int make_image(struct gbm_device *gbm, struct bo *b, const uint64_t *mods, int count, dvvk_dmabuf *db)
{
    b->bo = gbm_bo_create_with_modifiers2(gbm, W, H, GBM_FORMAT_ARGB8888, mods, (unsigned)count,
                                          GBM_BO_USE_RENDERING | (count > 1 ? GBM_BO_USE_SCANOUT : 0));
    if (!b->bo)
        return -1;
    int planes = gbm_bo_get_plane_count(b->bo);
    if (planes < 1 || planes > 4)
        return -1;
    *db = (dvvk_dmabuf){.width = (uint32_t)W, .height = (uint32_t)H, .format = DRM_FORMAT_ARGB8888,
                        .modifier = gbm_bo_get_modifier(b->bo), .num_planes = (uint32_t)planes, .fd = {-1, -1, -1, -1}};
    for (int i = 0; i < planes; i++) {
        db->fd[i] = gbm_bo_get_fd_for_plane(b->bo, i);
        db->offset[i] = gbm_bo_get_offset(b->bo, i);
        db->stride[i] = gbm_bo_get_stride_for_plane(b->bo, i);
        if (db->fd[i] < 0)
            return -1;
    }
    b->fd = db->fd[0];
    b->stride = db->stride[0];
    b->linear = db->modifier == DRM_FORMAT_MOD_LINEAR;
    return 0;
}

/* --planes: a decoded picture's planes as the GPU reads them */
static void dump_planes(const AVFrame *hw, const char *path)
{
    AVFrame *sw = av_frame_alloc();
    FILE *f = NULL;
    if (sw && av_hwframe_transfer_data(sw, hw, 0) == 0 && (f = fopen(path, "wb"))) {
        int bytes = sw->format == AV_PIX_FMT_P010 ? 2 : 1;
        for (int y = 0; y < hw->height; y++)
            fwrite(sw->data[0] + (size_t)y * sw->linesize[0], 1, (size_t)hw->width * bytes, f);
        for (int y = 0; y < hw->height / 2; y++)
            fwrite(sw->data[1] + (size_t)y * sw->linesize[1], 1, (size_t)hw->width * bytes, f);
        fclose(f);
    } else
        fprintf(stderr, "planes %s failed\n", path);
    av_frame_free(&sw);
}

static int fill_bo(struct bo *b, const uint8_t *src)
{
    uint32_t stride = 0;
    void *map = NULL;
    uint8_t *m = NULL, *p;
    size_t len = 0;
    /* a linear buffer through its dma-buf, as read_bo */
    if (b->linear) {
        size_t off = gbm_bo_get_offset(b->bo, 0);
        len = off + (size_t)b->stride * H;
        m = mmap(NULL, len, PROT_READ | PROT_WRITE, MAP_SHARED, b->fd, 0);
        if (m == MAP_FAILED)
            return -1;
        struct dma_buf_sync sync = {DMA_BUF_SYNC_START | DMA_BUF_SYNC_WRITE};
        ioctl(b->fd, DMA_BUF_IOCTL_SYNC, &sync);
        p = m + off;
        stride = b->stride;
    } else if (!(p = gbm_bo_map(b->bo, 0, 0, W, H, GBM_BO_TRANSFER_WRITE, &stride, &map)))
        return -1;
    if (bo_format == GBM_FORMAT_ABGR16161616F) {
        /* BGRA8 premultiplied sRGB -> RGBA half, premultiplied linear */
        for (int y = 0; y < H; y++) {
            uint16_t *row = (uint16_t *)(p + (size_t)y * stride);
            const uint8_t *s = src + (size_t)y * W * 4;
            for (int x = 0; x < W; x++) {
                float a = s[4 * x + 3] / 255.0f;
                float rgb[3] = {s[4 * x + 2], s[4 * x + 1], s[4 * x + 0]};
                for (int c = 0; c < 3; c++)
                    row[4 * x + c] = half(a > 0 ? srgb_linear(rgb[c] / 255.0f / a) * a : 0);
                row[4 * x + 3] = half(a);
            }
        }
    } else
        for (int y = 0; y < H; y++)
            memcpy(p + (size_t)y * stride, src + (size_t)y * W * 4, W * 4);
    if (m) {
        struct dma_buf_sync sync = {DMA_BUF_SYNC_END | DMA_BUF_SYNC_WRITE};
        ioctl(b->fd, DMA_BUF_IOCTL_SYNC, &sync);
        munmap(m, len);
    } else
        gbm_bo_unmap(b->bo, map);
    return 0;
}

/* --overlay-modifier: a buffer the CPU cannot write (a tiled or compressed
 * layout), drawn by GLES: `bgra` uploaded, then blitted into the buffer
 * imported as an EGL image. `db` describes the buffer for the engine. */
static int draw_bo(struct gbm_device *gbm, struct bo *b, uint64_t modifier, const uint8_t *bgra, dvvk_dmabuf *db)
{
    static EGLDisplay dpy = EGL_NO_DISPLAY;
    static PFNEGLCREATEIMAGEKHRPROC create_image;
    static PFNEGLDESTROYIMAGEKHRPROC destroy_image;
    static PFNGLEGLIMAGETARGETTEXTURE2DOESPROC image_texture;
    static void (*gen_textures)(GLsizei, GLuint *), (*bind_texture)(GLenum, GLuint), (*gen_framebuffers)(GLsizei, GLuint *),
        (*bind_framebuffer)(GLenum, GLuint), (*finish)(void),
        (*framebuffer_texture)(GLenum, GLenum, GLenum, GLuint, GLint),
        (*tex_image)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *),
        (*blit)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum),
        (*delete_textures)(GLsizei, const GLuint *), (*delete_framebuffers)(GLsizei, const GLuint *);
    static GLenum (*status)(GLenum);
    if (dpy == EGL_NO_DISPLAY) {
        void *egl = dlopen("libEGL.so.1", RTLD_NOW);
        void *(*proc)(const char *) = egl ? (void *(*)(const char *))dlsym(egl, "eglGetProcAddress") : NULL;
        if (!proc)
            return fprintf(stderr, "dvvk-bench: --overlay-modifier: no libEGL.so.1\n"), -1;
#define P(v, name) (*(void **)&v = dlsym(egl, name) ? dlsym(egl, name) : (void *)proc(name))
        PFNEGLGETPLATFORMDISPLAYEXTPROC platform_display;
        EGLBoolean (*init)(EGLDisplay, EGLint *, EGLint *), (*bind_api)(EGLenum),
            (*make_current)(EGLDisplay, EGLSurface, EGLSurface, EGLContext);
        EGLContext (*create_context)(EGLDisplay, EGLConfig, EGLContext, const EGLint *);
        P(platform_display, "eglGetPlatformDisplayEXT"), P(init, "eglInitialize"), P(bind_api, "eglBindAPI");
        P(create_context, "eglCreateContext"), P(make_current, "eglMakeCurrent");
        P(create_image, "eglCreateImageKHR"), P(destroy_image, "eglDestroyImageKHR");
        P(image_texture, "glEGLImageTargetTexture2DOES"), P(gen_textures, "glGenTextures");
        P(bind_texture, "glBindTexture"), P(gen_framebuffers, "glGenFramebuffers"), P(bind_framebuffer, "glBindFramebuffer");
        P(finish, "glFinish"), P(framebuffer_texture, "glFramebufferTexture2D"), P(tex_image, "glTexImage2D");
        P(blit, "glBlitFramebuffer"), P(delete_textures, "glDeleteTextures"), P(delete_framebuffers, "glDeleteFramebuffers");
        P(status, "glCheckFramebufferStatus");
#undef P
        const EGLint ctx_attribs[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_NONE};
        EGLDisplay d = platform_display ? platform_display(EGL_PLATFORM_GBM_KHR, gbm, NULL) : EGL_NO_DISPLAY;
        EGLContext ctx = d != EGL_NO_DISPLAY && init(d, NULL, NULL) && bind_api(EGL_OPENGL_ES_API)
                             ? create_context(d, EGL_NO_CONFIG_KHR, EGL_NO_CONTEXT, ctx_attribs) : EGL_NO_CONTEXT;
        if (ctx == EGL_NO_CONTEXT || !make_current(d, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx) || !create_image || !blit)
            return fprintf(stderr, "dvvk-bench: --overlay-modifier: no surfaceless GLES 3 context\n"), -1;
        dpy = d;
    }
    b->bo = gbm_bo_create_with_modifiers2(gbm, W, H, GBM_FORMAT_ABGR8888, &modifier, 1, GBM_BO_USE_RENDERING);
    if (!b->bo)
        return fprintf(stderr, "dvvk-bench: --overlay-modifier: GBM cannot allocate %#llx\n",
                       (unsigned long long)modifier), -1;
    int planes = gbm_bo_get_plane_count(b->bo);
    *db = (dvvk_dmabuf){.width = (uint32_t)W, .height = (uint32_t)H, .format = DRM_FORMAT_ABGR8888,
                        .modifier = modifier, .num_planes = (uint32_t)planes, .fd = {-1, -1, -1, -1}};
    EGLint attribs[64];
    int n = 0;
    attribs[n++] = EGL_WIDTH, attribs[n++] = W, attribs[n++] = EGL_HEIGHT, attribs[n++] = H;
    attribs[n++] = EGL_LINUX_DRM_FOURCC_EXT, attribs[n++] = DRM_FORMAT_ABGR8888;
    static const EGLint names[4][5] = {
        {EGL_DMA_BUF_PLANE0_FD_EXT, EGL_DMA_BUF_PLANE0_OFFSET_EXT, EGL_DMA_BUF_PLANE0_PITCH_EXT,
         EGL_DMA_BUF_PLANE0_MODIFIER_LO_EXT, EGL_DMA_BUF_PLANE0_MODIFIER_HI_EXT},
        {EGL_DMA_BUF_PLANE1_FD_EXT, EGL_DMA_BUF_PLANE1_OFFSET_EXT, EGL_DMA_BUF_PLANE1_PITCH_EXT,
         EGL_DMA_BUF_PLANE1_MODIFIER_LO_EXT, EGL_DMA_BUF_PLANE1_MODIFIER_HI_EXT},
        {EGL_DMA_BUF_PLANE2_FD_EXT, EGL_DMA_BUF_PLANE2_OFFSET_EXT, EGL_DMA_BUF_PLANE2_PITCH_EXT,
         EGL_DMA_BUF_PLANE2_MODIFIER_LO_EXT, EGL_DMA_BUF_PLANE2_MODIFIER_HI_EXT},
        {EGL_DMA_BUF_PLANE3_FD_EXT, EGL_DMA_BUF_PLANE3_OFFSET_EXT, EGL_DMA_BUF_PLANE3_PITCH_EXT,
         EGL_DMA_BUF_PLANE3_MODIFIER_LO_EXT, EGL_DMA_BUF_PLANE3_MODIFIER_HI_EXT}};
    for (int i = 0; i < planes && i < 4; i++) {
        db->fd[i] = gbm_bo_get_fd_for_plane(b->bo, i);
        db->offset[i] = gbm_bo_get_offset(b->bo, i);
        db->stride[i] = gbm_bo_get_stride_for_plane(b->bo, i);
        attribs[n++] = names[i][0], attribs[n++] = db->fd[i];
        attribs[n++] = names[i][1], attribs[n++] = db->offset[i];
        attribs[n++] = names[i][2], attribs[n++] = db->stride[i];
        attribs[n++] = names[i][3], attribs[n++] = (EGLint)(modifier & 0xffffffff);
        attribs[n++] = names[i][4], attribs[n++] = (EGLint)(modifier >> 32);
    }
    attribs[n] = EGL_NONE;
    EGLImageKHR image = create_image(dpy, EGL_NO_CONTEXT, EGL_LINUX_DMA_BUF_EXT, NULL, attribs);
    if (image == EGL_NO_IMAGE_KHR)
        return fprintf(stderr, "dvvk-bench: --overlay-modifier: EGL cannot import %#llx\n",
                       (unsigned long long)modifier), -1;
    /* ABGR8888 is R, G, B, A in memory: GL's RGBA */
    uint8_t *rgba = malloc((size_t)W * H * 4);
    for (size_t i = 0; i < (size_t)W * H; i++)
        rgba[i * 4 + 0] = bgra[i * 4 + 2], rgba[i * 4 + 1] = bgra[i * 4 + 1], rgba[i * 4 + 2] = bgra[i * 4 + 0],
        rgba[i * 4 + 3] = bgra[i * 4 + 3];
    GLuint tex[2], fbo[2];
    gen_textures(2, tex);
    gen_framebuffers(2, fbo);
    bind_texture(GL_TEXTURE_2D, tex[0]);
    tex_image(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    bind_texture(GL_TEXTURE_2D, tex[1]);
    image_texture(GL_TEXTURE_2D, image);
    bind_framebuffer(GL_READ_FRAMEBUFFER, fbo[0]);
    framebuffer_texture(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[0], 0);
    bind_framebuffer(GL_DRAW_FRAMEBUFFER, fbo[1]);
    framebuffer_texture(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[1], 0);
    int ok = status(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE && status(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (ok)
        blit(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    finish();
    bind_framebuffer(GL_READ_FRAMEBUFFER, 0);
    bind_framebuffer(GL_DRAW_FRAMEBUFFER, 0);
    delete_framebuffers(2, fbo);
    delete_textures(2, tex);
    destroy_image(dpy, image);
    free(rgba);
    b->fd = db->fd[0];
    b->stride = db->stride[0];
    return ok ? 0 : (fprintf(stderr, "dvvk-bench: --overlay-modifier: framebuffer incomplete\n"), -1);
}

static int read_bo(struct bo *b, uint8_t *dst)
{
    uint32_t stride = 0;
    void *map = NULL;
    /* a linear buffer through its dma-buf (gbm_bo_map crashes in some
     * drivers' GBM, e.g. LibreELEC's radeonsi) */
    if (b->linear) {
        size_t off = gbm_bo_get_offset(b->bo, 0), len = off + (size_t)b->stride * H;
        uint8_t *m = mmap(NULL, len, PROT_READ, MAP_SHARED, b->fd, 0);
        if (m == MAP_FAILED)
            return -1;
        struct dma_buf_sync sync = {DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ};
        ioctl(b->fd, DMA_BUF_IOCTL_SYNC, &sync);
        for (int y = 0; y < H; y++)
            memcpy(dst + (size_t)y * W * 4, m + off + (size_t)y * b->stride, W * 4);
        sync.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ;
        ioctl(b->fd, DMA_BUF_IOCTL_SYNC, &sync);
        munmap(m, len);
        return 0;
    }
    uint8_t *p = gbm_bo_map(b->bo, 0, 0, W, H, GBM_BO_TRANSFER_READ, &stride, &map);
    if (!p)
        return -1;
    for (int y = 0; y < H; y++)
        memcpy(dst + (size_t)y * W * 4, p + (size_t)y * stride, W * 4);
    gbm_bo_unmap(b->bo, map);
    return 0;
}

/* mpv-yblod tunnel.c cb1_siting(): 0 left, 1 top-left, -1 another. */
static int cb1_siting(enum AVChromaLocation coded, const AVDOVIMetadata *m)
{
    const AVDOVIRpuDataHeader *hdr = av_dovi_get_header(m);
    int profile7 = hdr->vdr_rpu_profile == 1 && !hdr->disable_residual_flag;
    switch (coded) {
    case AVCHROMA_LOC_UNSPECIFIED: return profile7 ? 1 : 0;
    case AVCHROMA_LOC_TOPLEFT:     return 1;
    case AVCHROMA_LOC_CENTER:
    case AVCHROMA_LOC_TOP:
    case AVCHROMA_LOC_BOTTOMLEFT:
    case AVCHROMA_LOC_BOTTOM:      return -1;
    default:                       return 0;
    }
}

#define MAX_DUMPS 64

static void dump_bo(struct bo *b, const char *path)
{
    uint8_t *buf = malloc((size_t)W * H * 4);
    FILE *df = buf && !read_bo(b, buf) ? fopen(path, "wb") : NULL;
    if (df) {
        fwrite(buf, 1, (size_t)W * H * 4, df);
        fclose(df);
    } else
        fprintf(stderr, "dump %s failed\n", path);
    free(buf);
}

static void sleep_until(double t_ms)
{
    double d = t_ms - now_ms();
    if (d <= 0)
        return;
    struct timespec ts = {(time_t)(d / 1e3), (long)(fmod(d, 1e3) * 1e6)};
    nanosleep(&ts, NULL);
}

int main(int argc, char **argv)
{
    int frames = 240, fel = 1, scaler = DVVK_EL_ANNEXB, have_dest = 0, desktop = 0, fp16 = 0, cb1 = 0, flip = 0;
    int no_picture = 0;
    unsigned cm4 = 0, cm4_trigger = 0, cm4_headroom = 20, tv_peak = 0, no_l2 = 0, output = DVVK_OUTPUT_DV;
    int hdr10plus_v0 = 0, upscaler = DVVK_SCALER_BILINEAR, scaler_from = 0, have_view = 0, view_from = 0,
        view_every = 0, overlay_from = 0, have_view_dest = 0;
    unsigned vdx = 0, vdy = 0, vdw = 0, vdh = 0;
    dvvk_view view = {{0, 0, 0, 0}, 0.0f, 1.0f, {0, 0}};
    uint32_t last_dm_status = UINT32_MAX;
    int dump_at[MAX_DUMPS], dumps = 0, dumped = 0, metadata_frames = 2;
    const char *metadata_prefix = NULL, *planes_prefix = NULL;
    int lean = 0;
    uint64_t lean_modifier = DRM_FORMAT_MOD_INVALID, ov_modifier = DRM_FORMAT_MOD_INVALID;
    double start = 0, rate = 23.976, white = 203.0, black = 0, settle = 0;
    unsigned sdr_flags = 0, sdr_gamma = 0;
    /* lldv, --target: the display */
    double peak = 1000.0;
    unsigned target = 0, target_gamut = DVVK_GAMUT_DEFAULT, bits10 = 0;
    dvvk_display_primaries display = {0};
    int l8_target = -1;
    static _Alignas(16) uint8_t l8_md[SLOTS][16384];
    int source = 0;   /* 1 hdr10, 2 hlg: dvvk_hdr10_to_dovi's metadata; 3 hdr10plus */
    static _Alignas(16) uint8_t plain[DVVK_HDR10PLUS_DOVI_BYTES];
    size_t plain_size = 0;
    /* --source hdr10plus: the stream's static metadata, a converted picture's metadata per
     * slot (the engine reads it until the frame is done), the last one and the previous
     * picture's HDR10+ */
    static dvvk_hdr10_static hstatic;
    static _Alignas(16) uint8_t h10p_md[SLOTS][DVVK_HDR10PLUS_DOVI_BYTES], h10p_last[DVVK_HDR10PLUS_DOVI_BYTES];
    static _Alignas(16) uint8_t h10p_prev[sizeof(AVDynamicHDRPlus)], h10p_cur[sizeof(AVDynamicHDRPlus)];
    int t35_country = 0;
    size_t h10p_last_size = 0, h10p_prev_size = 0;
    int h10p_converted = 0, h10p_failed = 0;
    dvvk_hdr10plus_dovi_info h10p_shown = {0};
    unsigned dx = 0, dy = 0, dwid = 0, dhei = 0;
    const char *file = NULL, *overlay_path = NULL, *mode = "none", *dump = NULL;
    unsigned rect_area[4] = {0, 0, 0, 0}; /* --rect (W 0: the default square) */
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc)
            frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--canvas") && i + 1 < argc) {
            if (sscanf(argv[++i], "%d,%d", &W, &H) != 2 || W <= 0 || H <= 0)
                return fprintf(stderr, "--canvas W,H\n"), 2;
        }
        else if (!strcmp(argv[i], "--start") && i + 1 < argc)
            start = atof(argv[++i]);
        else if (!strcmp(argv[i], "--rate") && i + 1 < argc)
            rate = atof(argv[++i]);
        else if (!strcmp(argv[i], "--settle") && i + 1 < argc)
            settle = atof(argv[++i]);
        else if (!strcmp(argv[i], "--dest") && i + 1 < argc) {
            if (sscanf(argv[++i], "%u,%u,%u,%u", &dx, &dy, &dwid, &dhei) != 4)
                return fprintf(stderr, "--dest X,Y,W,H\n"), 2;
            have_dest = 1;
        } else if (!strcmp(argv[i], "--fel") && i + 1 < argc)
            fel = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--el-scaler") && i + 1 < argc)
        {
            const char *m = argv[++i];
            scaler = !strcmp(m, "bilinear") || !strcmp(m, "2") ? DVVK_EL_BILINEAR
                     : !strcmp(m, "annexb") || !strcmp(m, "1") ? DVVK_EL_ANNEXB
                                                                : -1;
            if (scaler < 0) {
                fprintf(stderr, "--el-scaler: annexb or bilinear\n");
                return 2;
            }
        }
        else if (!strcmp(argv[i], "--scaler") && i + 1 < argc) {
            const char *m = argv[++i];
            char *end;
            long v = strtol(m, &end, 10);
            upscaler = !strcmp(m, "bilinear") ? DVVK_SCALER_BILINEAR
                       : !strcmp(m, "easu") ? DVVK_SCALER_FSR1_EASU
                       : !strcmp(m, "rcas") ? DVVK_SCALER_FSR1_RCAS
                       : *m && !*end && v >= 0 && v <= 0xffff ? (int)v : -1;
            if (upscaler < 0)
                return fprintf(stderr, "--scaler: bilinear, easu, rcas or a number\n"), 2;
        } else if (!strcmp(argv[i], "--scaler-from") && i + 1 < argc)
            scaler_from = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--view") && i + 1 < argc) {
            if (sscanf(argv[++i], "%f,%f,%f,%f", &view.crop[0], &view.crop[1], &view.crop[2], &view.crop[3]) != 4)
                return fprintf(stderr, "--view X,Y,W,H\n"), 2;
            have_view = 1;
        } else if (!strcmp(argv[i], "--view-dest") && i + 1 < argc) {
            if (sscanf(argv[++i], "%u,%u,%u,%u", &vdx, &vdy, &vdw, &vdh) != 4)
                return fprintf(stderr, "--view-dest X,Y,W,H\n"), 2;
            have_view_dest = 1;
        } else if (!strcmp(argv[i], "--view-from") && i + 1 < argc)
            view_from = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--view-every") && i + 1 < argc)
            view_every = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--brightness") && i + 1 < argc)
            view.brightness = (float)atof(argv[++i]), have_view = 1;
        else if (!strcmp(argv[i], "--contrast") && i + 1 < argc)
            view.contrast = (float)atof(argv[++i]), have_view = 1;
        else if (!strcmp(argv[i], "--overlay") && i + 1 < argc)
            overlay_path = argv[++i];
        else if (!strcmp(argv[i], "--overlay-from") && i + 1 < argc)
            overlay_from = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--mode") && i + 1 < argc)
            mode = argv[++i];
        else if (!strcmp(argv[i], "--rect") && i + 1 < argc) {
            if (sscanf(argv[++i], "%u,%u,%u,%u", &rect_area[0], &rect_area[1], &rect_area[2], &rect_area[3]) != 4)
                return fprintf(stderr, "dvvk-bench: --rect X,Y,W,H\n"), 2;
        }
        else if (!strcmp(argv[i], "--white") && i + 1 < argc)
            white = atof(argv[++i]);
        else if (!strcmp(argv[i], "--dump") && i + 1 < argc)
            dump = argv[++i];
        else if (!strcmp(argv[i], "--dump-at") && i + 1 < argc) {
            for (char *t = strtok(argv[++i], ","); t && dumps < MAX_DUMPS; t = strtok(NULL, ","))
                dump_at[dumps++] = atoi(t);
        } else if (!strcmp(argv[i], "--metadata") && i + 1 < argc)
            metadata_prefix = argv[++i];
        else if (!strcmp(argv[i], "--lean"))
            lean = 1;
        else if (!strcmp(argv[i], "--lean-modifier") && i + 1 < argc)
            lean = 1, lean_modifier = strtoull(argv[++i], NULL, 16);
        else if (!strcmp(argv[i], "--overlay-modifier") && i + 1 < argc)
            ov_modifier = strtoull(argv[++i], NULL, 16);
        else if (!strcmp(argv[i], "--planes") && i + 1 < argc)
            planes_prefix = argv[++i];
        else if (!strcmp(argv[i], "--metadata-frames") && i + 1 < argc)
            metadata_frames = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--cm4") && i + 1 < argc) {
            static const char *const modes[] = {"off", "no-l2", "always", "auto", "auto2"};
            const char *m = argv[++i];
            for (cm4 = 0; cm4 < 5 && strcmp(m, modes[cm4]); cm4++)
                ;
            if (cm4 == 5)
                return fprintf(stderr, "--cm4: off, no-l2, always, auto or auto2\n"), 2;
        } else if (!strcmp(argv[i], "--cm4-trigger") && i + 1 < argc) {
            static const char *const triggers[] = {"source", "1000", "2000", "4000", "10000"};
            const char *t = argv[++i];
            for (cm4_trigger = 0; cm4_trigger < 5 && strcmp(t, triggers[cm4_trigger]); cm4_trigger++)
                ;
            if (cm4_trigger == 5)
                return fprintf(stderr, "--cm4-trigger: source, 1000, 2000, 4000 or 10000\n"), 2;
        } else if (!strcmp(argv[i], "--cm4-headroom") && i + 1 < argc)
            cm4_headroom = (unsigned)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--tv-peak") && i + 1 < argc)
            tv_peak = (unsigned)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--output") && i + 1 < argc)
        {
            const char *m = argv[++i];
            output = !strcmp(m, "hdr10") ? DVVK_OUTPUT_HDR10 : !strcmp(m, "hdr10plus") ? DVVK_OUTPUT_HDR10PLUS
                     : !strcmp(m, "sdr") ? DVVK_OUTPUT_SDR : !strcmp(m, "lldv") ? DVVK_OUTPUT_LLDV : DVVK_OUTPUT_DV;
        }
        else if (!strcmp(argv[i], "--target"))
            target = 1;
        else if (!strcmp(argv[i], "--hdr10-source"))
            target = 2;
        else if (!strcmp(argv[i], "--peak") && i + 1 < argc)
            peak = atof(argv[++i]);
        else if (!strcmp(argv[i], "--gamut") && i + 1 < argc) {
            const char *g = argv[++i];
            target_gamut = !strcmp(g, "709") ? DVVK_GAMUT_BT709 : !strcmp(g, "p3") ? DVVK_GAMUT_P3D65
                           : !strcmp(g, "2020") ? DVVK_GAMUT_BT2020 : 99;
            if (target_gamut == 99)
                return fprintf(stderr, "--gamut: 709, p3 or 2020\n"), 2;
        } else if (!strcmp(argv[i], "--primaries") && i + 1 < argc) {
            float *xy = &display.xy[0][0];
            if (sscanf(argv[++i], "%f,%f,%f,%f,%f,%f", xy, xy + 1, xy + 2, xy + 3, xy + 4, xy + 5) != 6)
                return fprintf(stderr, "--primaries rx,ry,gx,gy,bx,by\n"), 2;
            if (!display.edid_version)
                display.edid_version = 2;
        } else if (!strcmp(argv[i], "--edid-version") && i + 1 < argc)
            display.edid_version = (uint32_t)atoi(argv[++i]);
        else if (!strcmp(argv[i], "--bits") && i + 1 < argc)
            bits10 = atoi(argv[++i]) == 10;
        else if (!strcmp(argv[i], "--l8-target") && i + 1 < argc)
            l8_target = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--black") && i + 1 < argc)
            black = atof(argv[++i]);
        else if (!strcmp(argv[i], "--gamma22"))
            sdr_flags |= DVVK_SDR_GAMMA22;
        else if (!strcmp(argv[i], "--gamma") && i + 1 < argc) {
            sdr_flags |= DVVK_SDR_POWER;
            sdr_gamma = (unsigned)lround(atof(argv[++i]) * 1000.0);
        } else if (!strcmp(argv[i], "--exact-black") && i + 1 < argc) {
            sdr_flags |= DVVK_SDR_BLACK;
            black = atof(argv[++i]);
        } else if (!strcmp(argv[i], "--bt2020"))
            sdr_flags |= DVVK_SDR_BT2020;
        else if (!strcmp(argv[i], "--limited"))
            sdr_flags |= DVVK_SDR_LIMITED;
        else if (!strcmp(argv[i], "--no-dither"))
            sdr_flags |= DVVK_SDR_NO_DITHER;
        else if (!strcmp(argv[i], "--source") && i + 1 < argc) {
            const char *k = argv[++i];
            source = !strcmp(k, "hdr10") ? 1 : !strcmp(k, "hlg") ? 2 : !strcmp(k, "hdr10plus") ? 3
                     : !strcmp(k, "sdr")                                  ? 4
                                                                          : 0;
            if (!source)
                return fprintf(stderr, "--source: hdr10, hdr10plus, hlg or sdr\n"), 2;
            if (source == 2)
                sdr_flags |= DVVK_SDR_HLG;
            if (source == 4)
                sdr_flags |= DVVK_SDR_VIDEO;
        } else if (!strcmp(argv[i], "--t35-country"))
            t35_country = 1;
        else if (!strcmp(argv[i], "--hdr10plus-v0"))
            hdr10plus_v0 = 1;
        else if (!strcmp(argv[i], "--no-l2"))
            no_l2 = 1;
        else if (!strcmp(argv[i], "--no-picture"))
            no_picture = 1;
        else if (!strcmp(argv[i], "--cb1"))
            cb1 = 1;
        else if (!strcmp(argv[i], "--desktop"))
            desktop = 1;
        else if (!strcmp(argv[i], "--flip"))
            flip = 1;
        else if (!strcmp(argv[i], "--fp16"))
            fp16 = 1;
        else if (argv[i][0] != '-')
            file = argv[i];
        else
            return fprintf(stderr, "unknown option %s\n", argv[i]), 2;
    }
    int use_overlay = strcmp(mode, "none") != 0;
    if (!file || (use_overlay && !overlay_path))
        return fprintf(stderr, "usage: dvvk-bench [options] FILE (see the source)\n"), 2;
    if (have_dest)
        dx &= ~1u, dy &= ~1u, dwid &= ~1u, dhei &= ~1u;

    const char *node = getenv("DVVK_NODE") ? getenv("DVVK_NODE") : "/dev/dri/renderD128";
    struct dv_decoder dec;
    if (dv_decoder_open(&dec, file, node, start) < 0)
        return fprintf(stderr, "can't decode %s\n", file), 1;
    int drm = open(node, O_RDWR | O_CLOEXEC);
    struct gbm_device *gbm = gbm_create_device(drm);
    /* with --lean, full[i]: slot i's linear buffer (engine slot SLOTS + i) */
    struct bo out[SLOTS], full[SLOTS], ov[2] = {0};
    dvvk_dmabuf ov_db[2] = {0};
    dvvk_dmabuf images[SLOTS];
    uint64_t mods[64] = {lean_modifier};
    int nmods = 1;
    if (lean && lean_modifier == DRM_FORMAT_MOD_INVALID && !(nmods = plane_modifiers(drm, mods, 64)))
        return fprintf(stderr, "dvvk-bench: --lean: no primary plane's modifiers (--lean-modifier)\n"), 1;
    /* gbm_bo_map does not resolve compression another API wrote: dumps
     * leave out the modifiers with an auxiliary plane */
    if (lean && dump && lean_modifier == DRM_FORMAT_MOD_INVALID) {
        int kept = 0;
        for (int i = 0; i < nmods; i++)
            if (gbm_device_get_format_modifier_plane_count(gbm, GBM_FORMAT_ARGB8888, mods[i]) == 1)
                mods[kept++] = mods[i];
        if (!(nmods = kept))
            return fprintf(stderr, "dvvk-bench: --lean: no modifier without an auxiliary plane to dump\n"), 1;
    }
    for (int i = 0; i < SLOTS; i++)
        if (lean ? make_image(gbm, &out[i], mods, nmods, &images[i]) || make_bo(gbm, &full[i])
                 : make_bo(gbm, &out[i]))
            return fprintf(stderr, "gbm_bo_create failed\n"), 1;
    if (lean)
        printf("dvvk-bench: --lean: output images of modifier %#llx, %u plane(s)\n",
               (unsigned long long)images[0].modifier, images[0].num_planes);

    dvvk_engine *e = NULL;
    if (W == 3840 && H == 2160 ? dvvk_create(drm, dec.display, &e)
                               : dvvk_create_canvas(drm, dec.display, (uint32_t)W, (uint32_t)H, &e))
        return fprintf(stderr, "dvvk_create failed\n"), 1;
    if (output != DVVK_OUTPUT_DV) {
        dvvk_output_mode om = {.mode = output};
        if (output == DVVK_OUTPUT_SDR) {
            om.flags = sdr_flags;
            om.peak_nits = (float)white;
            om.min_nits = (float)black;
            om.reserved[DVVK_SDR_GAMMA_WORD] = sdr_gamma;
        }
        if (output == DVVK_OUTPUT_HDR10 && target == 2)
            om.flags = DVVK_HDR10_SOURCE;
        else if (output == DVVK_OUTPUT_LLDV || (output == DVVK_OUTPUT_HDR10 && target)) {
            om.flags = output == DVVK_OUTPUT_LLDV ? (bits10 ? DVVK_LLDV_10BIT : 0) : DVVK_HDR10_TARGET;
            om.peak_nits = (float)peak;
            om.min_nits = (float)black;
            om.reserved[DVVK_TARGET_GAMUT_WORD] = target_gamut;
            if (output == DVVK_OUTPUT_LLDV && dvvk_set_display_primaries(e, &display))
                return fprintf(stderr, "dvvk_set_display_primaries failed\n"), 1;
        }
        if (dvvk_set_output_mode(e, &om))
            return fprintf(stderr, "dvvk_set_output_mode failed\n"), 1;
    }
    if (upscaler && !scaler_from && dvvk_set_scaler(e, (uint32_t)upscaler))
        return fprintf(stderr, "dvvk_set_scaler failed\n"), 1;
    if (have_view && !view_from && dvvk_set_view(e, &view))
        return fprintf(stderr, "dvvk_set_view failed\n"), 1;
    for (int i = 0; i < SLOTS; i++)
        if (lean ? dvvk_set_output_image(e, (uint32_t)i, &images[i]) ||
                       dvvk_set_output(e, (uint32_t)(SLOTS + i), full[i].fd, full[i].stride)
                 : dvvk_set_output(e, (uint32_t)i, out[i].fd, out[i].stride))
            return fprintf(stderr, "dvvk_set_output failed\n"), 1;

    if (use_overlay) {
        uint8_t *a = malloc((size_t)W * H * 4), *b = malloc((size_t)W * H * 4);
        FILE *f = fopen(overlay_path, "rb");
        if (!f || fread(a, 1, (size_t)W * H * 4, f) != (size_t)W * H * 4)
            return fprintf(stderr, "can't read %s (%dx%d BGRA)\n", overlay_path, W, H), 1;
        fclose(f);
        if (have_dest)
            for (unsigned y = dy; y < dy + dhei && y < (unsigned)H; y++)
                memset(a + ((size_t)y * W + dx) * 4, 0, (size_t)dwid * 4);
        /* premultiplied: colour at most alpha */
        for (size_t i = 0; i < (size_t)W * H; i++)
            for (int c = 0; c < 3; c++)
                if (a[i * 4 + c] > a[i * 4 + 3])
                    a[i * 4 + c] = a[i * 4 + 3];
        memcpy(b, a, (size_t)W * H * 4);
        int rect = !strcmp(mode, "rect");
        if (!rect_area[2])
            rect_area[0] = (unsigned)W * 15 / 32, rect_area[1] = (unsigned)H * 5 / 54, rect_area[2] = rect_area[3] = 256;
        const unsigned rect_x = rect_area[0], rect_y = rect_area[1];
        for (size_t i = 0; i < (size_t)W * H; i++) {
            unsigned x = (unsigned)(i % (size_t)W), y = (unsigned)(i / (size_t)W);
            /* (1800, 200 in a 3840x2160 canvas) */
            if (rect && !(x >= rect_x && x < rect_x + rect_area[2] && y >= rect_y && y < rect_y + rect_area[3]))
                continue;
            uint8_t *p = b + i * 4;
            if (p[3] == 0)
                continue;
            for (int c = 0; c < 3; c++)  /* a one-code change, kept premultiplied */
                p[c] = p[c] > 0 ? p[c] - 1 : (p[c] < p[3] ? 1 : 0);
        }
        if (flip) {
            /* rows bottom first, as a GL framebuffer's texture */
            uint8_t *row = malloc((size_t)W * 4);
            for (uint8_t *p = a; p; p = p == a ? b : NULL)
                for (unsigned y = 0; y < (unsigned)H / 2; y++) {
                    memcpy(row, p + (size_t)y * W * 4, (size_t)W * 4);
                    memcpy(p + (size_t)y * W * 4, p + (size_t)(H - 1 - y) * W * 4, (size_t)W * 4);
                    memcpy(p + (size_t)(H - 1 - y) * W * 4, row, (size_t)W * 4);
                }
            free(row);
        }
        if (fp16)
            bo_format = GBM_FORMAT_ABGR16161616F;
        if (ov_modifier != DRM_FORMAT_MOD_INVALID ? draw_bo(gbm, &ov[0], ov_modifier, a, &ov_db[0]) || draw_bo(gbm, &ov[1], ov_modifier, b, &ov_db[1])
                                                  : make_bo(gbm, &ov[0]) || make_bo(gbm, &ov[1]) || fill_bo(&ov[0], a) || fill_bo(&ov[1], b))
            return fprintf(stderr, "overlay buffers failed\n"), 1;
        free(a);
        free(b);
    }

    /* mpv-yblod's GUI colour: BT.709 -> BT.2020 -> the common LMS */
    static const double rgb[9] = {.6274, .3293, .0433, .0691, .9195, .0114, .0164, .0880, .8956};
    static const double lms[9] = {7222, 8771, 390, 2654, 12430, 1300, 0, 422, 15962};
    double rgb_to_lms[9] = {0};
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            for (int k = 0; k < 3; k++)
                rgb_to_lms[3 * i + j] += lms[3 * i + k] * rgb[3 * k + j] / 16384.0;

    struct dv_pair held[SLOTS];
    uint64_t tickets[SLOTS] = {0};
    int have[SLOTS] = {0};
    /* --lean: the slot's picture is in its linear buffer; the last picture's pass */
    int drawn_full[SLOTS] = {0}, last_full = -1;
    memset(held, 0, sizeof(held));
    double period = rate > 0 ? 1000.0 / rate : 0, t_next = now_ms();
    double submit_sum = 0, submit_max = 0, wait_sum = 0, change_max = 0;
    int change_from = 0;
    for (int c = 0; c < 3; c++) {
        int from = c == 0 ? view_from : c == 1 ? scaler_from : overlay_from;
        if (from && (!change_from || from < change_from))
            change_from = from;
    }
    int n = 0, refused = 0, flagged = 0, ov_before = 0;
    unsigned packet_id = 0;
    int cb1_sent = 0, cb1_refresh = 0;
    int64_t cb1_pts = 0;
    double t0 = now_ms();
    struct dv_pair p;
    while (n < frames && dv_decoder_next(&dec, &p) == 1) {
        if (!p.dovi && !source) {
            dv_pair_free(&p);
            continue;
        }
        if (source == 4 && !plain_size) {
            /* the stream's matrix, range and depth, as Kodi's decoder reads them */
            const int nv12 = ((AVHWFramesContext *)p.bl->hw_frames_ctx->data)->sw_format == AV_PIX_FMT_NV12;
            dvvk_sdr_video v = {
                .matrix = p.bl->colorspace == AVCOL_SPC_BT2020_NCL ? DVVK_MATRIX_BT2020
                          : p.bl->colorspace == AVCOL_SPC_SMPTE170M || p.bl->colorspace == AVCOL_SPC_BT470BG
                              ? DVVK_MATRIX_BT601
                              : DVVK_MATRIX_BT709,
                .full_range = p.bl->color_range == AVCOL_RANGE_JPEG,
                .depth = nv12 ? 8 : 10,
            };
            if (dvvk_sdr_to_dovi(&v, plain, sizeof(plain), &plain_size) || !plain_size)
                return fprintf(stderr, "dvvk_sdr_to_dovi failed\n"), 1;
            printf("dvvk-bench: --source sdr: matrix %u, full range %u, %u-bit\n", v.matrix, v.full_range, v.depth);
        }
        if (source && !plain_size) {
            /* the stream's static metadata, as Kodi's adapter reads it */
            dvvk_hdr10_static st = {0};
            const AVFrameSideData *sd = av_frame_get_side_data(p.bl, AV_FRAME_DATA_MASTERING_DISPLAY_METADATA);
            if (sd) {
                const AVMasteringDisplayMetadata *md = (const AVMasteringDisplayMetadata *)sd->data;
                if (md->has_luminance) {
                    st.max_luminance = (float)av_q2d(md->max_luminance);
                    st.min_luminance = (float)av_q2d(md->min_luminance);
                }
                if (md->has_primaries) {
                    const double rx = av_q2d(md->display_primaries[0][0]), gy = av_q2d(md->display_primaries[1][1]);
                    st.primaries = fabs(rx - 0.680) < 0.01 && fabs(gy - 0.690) < 0.01 ? DVVK_PRIMARIES_P3D65
                                   : fabs(rx - 0.640) < 0.01 && fabs(gy - 0.600) < 0.01 ? DVVK_PRIMARIES_BT709
                                   : DVVK_PRIMARIES_BT2020;
                }
            }
            if ((sd = av_frame_get_side_data(p.bl, AV_FRAME_DATA_CONTENT_LIGHT_LEVEL))) {
                const AVContentLightMetadata *cl = (const AVContentLightMetadata *)sd->data;
                st.max_cll = (uint16_t)(cl->MaxCLL > 65535 ? 65535 : cl->MaxCLL);
                st.max_fall = (uint16_t)(cl->MaxFALL > 65535 ? 65535 : cl->MaxFALL);
            }
            hstatic = st;
            if (dvvk_hdr10_to_dovi(source == 2 ? NULL : &st, plain, sizeof(plain), &plain_size) || !plain_size)
                return fprintf(stderr, "dvvk_hdr10_to_dovi failed\n"), 1;
            printf("dvvk-bench: --source %s: mastering %.4g..%.4g cd/m2, MaxCLL %u, MaxFALL %u, primaries %u\n",
                   source == 2 ? "hlg" : source == 3 ? "hdr10plus" : "hdr10", (double)st.min_luminance, (double)st.max_luminance, st.max_cll,
                   st.max_fall, st.primaries);
        }
        const uint8_t *md_data = source ? plain : p.dovi->data;
        size_t md_size = source ? plain_size : (size_t)p.dovi->size;
        const int has_el = p.el != NULL && !source;
        int slot = n % SLOTS;
        if (have[slot]) {
            double tw = now_ms();
            dvvk_wait(e, tickets[slot], UINT64_MAX);
            int done = 0;
            uint32_t fl = 0;
            dvvk_poll(e, tickets[slot], &done, &fl);
            if (fl)
                flagged++;
            wait_sum += now_ms() - tw;
            dv_pair_free(&held[slot]);
            have[slot] = 0;
        }
        const AVFrameSideData *h10p = source == 3 ? av_frame_get_side_data(p.bl, AV_FRAME_DATA_DYNAMIC_HDR_PLUS) : NULL;
        if (h10p && h10p->size > sizeof(h10p_prev))
            return fprintf(stderr, "picture %d: HDR10+ side data of %zu bytes\n", n, (size_t)h10p->size), 1;
        if (h10p) {
            /* Kodi's CDVDVideoCodecFFmpeg::ConvertHDR10Plus for the SDR output */
            size_t size = 0;
            dvvk_hdr10plus_dovi_info info = {0};
            memcpy(h10p_cur, h10p->data, h10p->size);
            if (t35_country && !((AVDynamicHDRPlus *)h10p_cur)->itu_t_t35_country_code)
                ((AVDynamicHDRPlus *)h10p_cur)->itu_t_t35_country_code = 0xB5;
            int rv = dvvk_hdr10plus_to_dovi(h10p_cur, h10p->size, &hstatic, h10p_prev_size ? h10p_prev : NULL,
                                            h10p_md[slot], sizeof(h10p_md[slot]), &size, &info);
            memcpy(h10p_prev, h10p_cur, h10p->size);
            h10p_prev_size = h10p->size;
            if (rv == 0) {
                h10p_converted++;
                memcpy(h10p_last, h10p_md[slot], size);
                h10p_last_size = size;
                md_data = h10p_md[slot];
                md_size = size;
                if (h10p_converted == 1 || info.scene_refresh || info.l1_min != h10p_shown.l1_min ||
                    info.l1_max != h10p_shown.l1_max || info.l1_avg != h10p_shown.l1_avg)
                    printf("dvvk-bench: picture %d: hdr10plus L1 %u/%u/%u (12-bit PQ), source %u..%u PQ, "
                           "estimated %u, scene refresh %u, curve/saturation not translated %u/%u\n",
                           n, info.l1_min, info.l1_max, info.l1_avg, info.source_min_pq, info.source_max_pq,
                           info.estimated_fields, info.scene_refresh, info.untranslated_curve,
                           info.untranslated_saturation);
                h10p_shown = info;
            } else {
                if (h10p_failed++ < 3)
                    fprintf(stderr, "picture %d: dvvk_hdr10plus_to_dovi %d\n", n, rv);
                if (h10p_last_size) {
                    memcpy(h10p_md[slot], h10p_last, h10p_last_size);
                    md_data = h10p_md[slot];
                    md_size = h10p_last_size;
                }
            }
        } else if (source == 3 && h10p_last_size) {
            /* a picture without HDR10+ in a converted title keeps the last metadata */
            memcpy(h10p_md[slot], h10p_last, h10p_last_size);
            md_data = h10p_md[slot];
            md_size = h10p_last_size;
        }
        if (l8_target >= 0 && !source) {
            /* a copy a slot: the engine reads the metadata until the frame is done */
            if (md_size > sizeof(l8_md[slot]))
                return fprintf(stderr, "picture %d: metadata of %zu bytes\n", n, md_size), 1;
            memcpy(l8_md[slot], md_data, md_size);
            AVDOVIMetadata *m = (AVDOVIMetadata *)l8_md[slot];
            for (int k = 0; k < m->num_ext_blocks; k++) {
                AVDOVIDmData *b = av_dovi_get_ext(m, k);
                if (b->level == 8) {
                    b->l8.target_display_index = (uint8_t)l8_target;
                    b->dvbridge_original_bytes[0] = (uint8_t)l8_target;
                }
            }
            md_data = l8_md[slot];
        }
        unsigned w = (unsigned)p.bl->width, h = (unsigned)p.bl->height;
        unsigned x = dx, y = dy, dw = dwid, dh = dhei;
        if (!have_dest) {
            double scale = fmin((double)W / w, (double)H / h);
            int x0 = (int)lround((W - w * scale) / 2), y0 = (int)lround((H - h * scale) / 2);
            int x1 = (int)lround((W + w * scale) / 2), y1 = (int)lround((H + h * scale) / 2);
            x = (unsigned)x0 & ~1u, y = (unsigned)y0 & ~1u;
            dw = (unsigned)(x1 - (int)x) & ~1u, dh = (unsigned)(y1 - (int)y) & ~1u;
        }
        int nv12 = ((AVHWFramesContext *)p.bl->hw_frames_ctx->data)->sw_format == AV_PIX_FMT_NV12;
        int top_left = p.bl->chroma_location == AVCHROMA_LOC_TOPLEFT;
        if (metadata_prefix && n < metadata_frames) {
            char path[4096];
            snprintf(path, sizeof(path), "%s.%d.bin", metadata_prefix, n);
            FILE *mf = fopen(path, "wb");
            if (mf) {
                fwrite(md_data, 1, md_size, mf);
                fclose(mf);
            }
            snprintf(path, sizeof(path), "%s.txt", metadata_prefix);
            if ((mf = fopen(path, n ? "a" : "w"))) {
                fprintf(mf, "%d %u %u %d %d %d %zu\n", n, w, h, has_el, nv12, top_left, md_size);
                fclose(mf);
            }
        }
        /* as Kodi sends a view: its destination with it, a crop as a resize */
        int viewing = have_view && n >= view_from;
        int cropped = viewing && view.crop[2] > 0 && view.crop[3] > 0;
        if (viewing && have_view_dest)
            x = vdx, y = vdy, dw = vdw, dh = vdh;
        int resized = cropped || dw != w || dh != h;
        int siting = cb1_siting(p.bl->chroma_location, (const AVDOVIMetadata *)md_data);
        int contract = cb1 && !resized && siting >= 0;
        if (contract) {
            if (!cb1_sent)
                cb1_refresh = 1;
            else if (p.bl->pts != cb1_pts) {
                int64_t us = av_rescale_q(p.bl->pts - cb1_pts, dec.time_base, (AVRational){1, 1000000});
                cb1_refresh = p.bl->pts < cb1_pts || us > 100000;
            }
        }
        int changing = !strcmp(mode, "change") || !strcmp(mode, "rect");
        int shows = use_overlay && n >= overlay_from;
        if (shows && (changing || n == overlay_from)) {
            int which = changing ? (n & 1) : 0;
            /* rect: say where it changed (KWin's damage); change: nothing said
             * (everywhere) */
            if (!strcmp(mode, "rect") && n > 0) {
                const uint32_t r[4] = {rect_area[0], rect_area[1], rect_area[2], rect_area[3]};
                dvvk_set_overlay_damage(e, r, 1);
            }
            dvvk_dmabuf db = {.width = W, .height = H, .format = fp16 ? DRM_FORMAT_ABGR16161616F : DRM_FORMAT_ARGB8888, .modifier = DRM_FORMAT_MOD_LINEAR,
                              .num_planes = 1, .fd = {ov[which].fd, -1, -1, -1}, .stride = {ov[which].stride}};
            if (ov_modifier != DRM_FORMAT_MOD_INVALID)
                db = ov_db[which];
            if (dvvk_set_overlay_ex(e, &db, (uint64_t)n + 1, flip ? DVVK_OVERLAY_FLIP_Y : 0))
                return fprintf(stderr, "overlay refused\n"), 1;
        }
        dvvk_frame f = {.plan = {.width = w, .height = h, .x = x, .y = y, .dw = dw == w && dh == h && !cropped ? 0 : dw,
                                 .dh = dw == w && dh == h && !cropped ? 0 : dh,
                                 .chroma_top_left = (uint32_t)(contract ? siting == 1 : top_left),
                                 .has_el = (uint32_t)has_el, .nv12 = (uint32_t)nv12,
                                 .el_scaler = (uint32_t)(contract ? DVVK_EL_ANNEXB : scaler), .fel = (uint32_t)fel,
                                 .packet_id = packet_id, .refresh = (uint32_t)(contract ? cb1_refresh : n == 0),
                                 .cb1_contract = (uint32_t)contract, .overlay = (uint32_t)shows,
                                 .overlay_visible_before = (uint32_t)ov_before, .pts = p.bl->pts, .white_nits = white,
                                 .dm_options = DVVK_DM_OPTIONS(cm4, cm4_trigger, cm4_headroom, no_l2, tv_peak)},
                        .bl_surface = p.bl_surface, .el_surface = has_el ? p.el_surface : 0xffffffffu,
                        .metadata = md_data, .metadata_size = md_size, .output = (uint32_t)slot,
                        .flags = (shows ? DVVK_FRAME_AUTO_OVERLAY : 0) | (desktop ? DVVK_FRAME_DESKTOP : 0) |
                                 (lean ? DVVK_FRAME_LEAN : 0) | (no_picture ? DVVK_FRAME_NO_PICTURE : 0)};
        memcpy(f.plan.rgb_to_lms, rgb_to_lms, sizeof(rgb_to_lms));
        packet_id = (packet_id + 1) & 0xf;
        ov_before = shows;
        if (upscaler && scaler_from && n == scaler_from && dvvk_set_scaler(e, (uint32_t)upscaler))
            return fprintf(stderr, "dvvk_set_scaler failed\n"), 1;
        if (have_view && view_from && n >= view_from &&
            (view_every ? (n - view_from) % view_every == 0 : n == view_from) &&
            dvvk_set_view(e, view_every && (n - view_from) / view_every % 2 ? NULL : &view))
            return fprintf(stderr, "dvvk_set_view failed\n"), 1;
        if (settle > 0 && n == frames - 1) {
            sleep_until(now_ms() + settle);
            t_next = now_ms();
        }
        if (period > 0)
            sleep_until(t_next);
        t_next += period;
        double ts = now_ms();
        uint64_t ticket = 0;
        int rv = dvvk_submit(e, &f, &ticket);
        drawn_full[slot] = 0;
        if (lean && rv == -2) {
            f.flags &= ~DVVK_FRAME_LEAN;
            f.output = (uint32_t)(SLOTS + slot);
            rv = dvvk_submit(e, &f, &ticket);
            drawn_full[slot] = 1;
        }
        if (contract) {
            cb1_sent = rv == 0;
            cb1_pts = p.bl->pts;
        }
        double sub = now_ms() - ts;
        submit_sum += sub;
        if (sub > submit_max)
            submit_max = sub;
        if (change_from && n >= change_from && sub > change_max)
            change_max = sub;
        if (rv) {
            if (refused++ < 3)
                fprintf(stderr, "frame %d refused: %d\n", n, rv);
            dv_pair_free(&p);
            n++;
            continue;
        }
        if (cm4 || no_l2) {
            uint32_t st = dvvk_dm_status(e);
            if (st != last_dm_status)
                printf("dvvk-bench: picture %d: CM4 status %u, %u L2 removed\n", n, st & 255, st >> 8 & 255);
            last_dm_status = st;
        }
        tickets[slot] = ticket;
        held[slot] = p;
        have[slot] = 1;
        if (lean && last_full >= 0 && drawn_full[slot] != last_full) {
            dvvk_wait(e, ticket, UINT64_MAX);
            printf("dvvk-bench: picture %d: %s: submit %.2f ms, done %.2f ms after it\n", n,
                   drawn_full[slot] ? "lean -> full" : "full -> lean", sub, now_ms() - ts - sub);
        }
        if (lean)
            last_full = drawn_full[slot];
        uint32_t hflags = (hdr10plus_v0 ? 0 : DVVK_HDR10PLUS_V1) | DVVK_HDR10PLUS_NO_DELAY;
        if (output == DVVK_OUTPUT_HDR10PLUS)
            print_hdr10plus(e, n, ticket, hflags, "late");
        for (int k = 0; dump && k < dumps; k++)
            if (n == dump_at[k]) {
                dvvk_wait(e, ticket, UINT64_MAX);
                if (output == DVVK_OUTPUT_HDR10PLUS)
                    print_hdr10plus(e, n, ticket, hflags, "own");
                char path[4096];
                if (dumps == 1)
                    snprintf(path, sizeof(path), "%s", dump);
                else
                    snprintf(path, sizeof(path), "%s.%d", dump, n);
                dump_bo(drawn_full[slot] ? &full[slot] : &out[slot], path);
                if (planes_prefix) {
                    snprintf(path, sizeof(path), "%s.%d", planes_prefix, n);
                    dump_planes(p.bl, path);
                }
                dumped++;
            }
        n++;
    }
    for (int s = 0; s < SLOTS; s++)
        if (have[s]) {
            dvvk_wait(e, tickets[s], UINT64_MAX);
            dv_pair_free(&held[s]);
        }
    double total = now_ms() - t0;
    printf("dvvk-bench: %d pictures in %.0f ms (%.2f fps), refused %d, flagged %d; submit avg %.2f max %.2f ms; "
           "slot waits %.1f ms total\n", n, total, n * 1000.0 / total, refused, flagged,
           n ? submit_sum / n : 0, submit_max, wait_sum);
    if (change_from)
        printf("dvvk-bench: submit from picture %d: max %.2f ms\n", change_from, change_max);
    if (source == 3)
        printf("dvvk-bench: hdr10plus: %d pictures converted, %d not\n", h10p_converted, h10p_failed);
    if (dump && n && !dumps)
        dump_bo(drawn_full[(n - 1) % SLOTS] ? &full[(n - 1) % SLOTS] : &out[(n - 1) % SLOTS], dump);
    else if (dump && dumped < dumps)
        fprintf(stderr, "dvvk-bench: %d of %d dumps written\n", dumped, dumps);
    if (output != DVVK_OUTPUT_DV) {
        dvvk_hdr_signal sig;
        if (!dvvk_output_signal(e, &sig))
            printf("dvvk-bench: %s signal: mode %u eotf %u max %u cd/m2 min %u (1e-4) cll %u fall %u "
                   "R %u,%u G %u,%u B %u,%u W %u,%u\n",
                   output == DVVK_OUTPUT_SDR ? "SDR" : output == DVVK_OUTPUT_LLDV ? "LLDV" : "HDR10", sig.mode, sig.eotf, sig.max_luminance, sig.min_luminance, sig.max_cll, sig.max_fall,
                   sig.primaries[0][0], sig.primaries[0][1], sig.primaries[1][0], sig.primaries[1][1],
                   sig.primaries[2][0], sig.primaries[2][1], sig.white[0], sig.white[1]);
    }
    dvvk_destroy(e);
    dv_decoder_close(&dec);
    return 0;
}
