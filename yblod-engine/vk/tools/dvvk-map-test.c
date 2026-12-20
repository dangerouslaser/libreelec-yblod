/* The output colour mapping's CPU half on metadata fixtures
 * (yblod/fixtures/*.bin, AVDOVIMetadata as dvvk-bench --metadata writes
 * them): what dvvk_map_plan decides, and how far a 3D LUT of N points per
 * axis (trilinear, as the pack samples it) is from the exact mapping over
 * random 12-bit Y'CbCr, in output codes (12-bit Y'CbCr for HDR10, the
 * display's 8-bit R'G'B' for SDR).
 *
 *   dvvk-map-test [options] FIXTURE.bin...
 *     --n N              the 3D LUT's points per axis (default 65; SDR output's
 *                        LUT is the plan's: dvvk_map.h DVVK_MAP_SDR_NY, _NC)
 *     --samples K        random samples (default 200000)
 *     --output MODE      hdr10 (default) or sdr
 *     --white NITS       SDR: the display's white (default 203)
 *     --black NITS       SDR: its black (default white / 1000)
 *     --gamma22          SDR: a 2.2 power instead of BT.1886
 *     --gamma G          SDR: a pure power G (1.8..2.8, DVVK_SDR_POWER)
 *     --exact-black NITS SDR: the display's black as given, 0 a true zero
 *                        (DVVK_SDR_BLACK)
 *     --bt2020           SDR: BT.2020 primaries (DVVK_SDR_BT2020)
 *     --limited          SDR: codes 16..235
 *     --no-dither        SDR: rounded codes in --out
 *     --hlg              SDR: the source is HLG (DVVK_SDR_HLG; a fixture of
 *                        dvvk_hdr10_to_dovi: dvvk-bench --source hlg --metadata)
 *     --sdr-video        SDR: the source is an SDR video (DVVK_SDR_VIDEO; a
 *                        fixture of dvvk_sdr_to_dovi: dvvk-bench --source sdr)
 *     --frame DUMP       a Dolby Vision tunnel dump (dvvk-bench --dump, output
 *                        dv) mapped pixel by pixel: the share of its pixels
 *                        in cells the bake would mark, the LUT's error on it.
 *                        A pair's pixels both take its chroma sample, as the
 *                        HDR10 output carries it; for SDR the odd pixel takes
 *                        the mean of its pair's sample and the next pair's
 *                        (the row's last pair: its own), as the pack does
 *                        (--pair-chroma: the pair's for both)
 *     --size W,H         the dump's (the engine's canvas's) size (default
 *                        3840,2160)
 *     --out FILE         with --frame: the frame mapped exactly on the CPU, in
 *                        the engine's output bytes (the reference of
 *                        dvvk-hdr10-compare / dvvk-sdr-compare)
 *     --overlay FILE     SDR, with --out: an overlay blended over the mapped
 *                        frame as the pack blends the shell's layer (raw
 *                        BGRA of the frame's size, premultiplied sRGB, rows top first:
 *                        dvvk-bench's --overlay file)
 *     --oracle FILE      SDR: what tools/sdr-oracle (libplacebo itself)
 *                        needs to render the same frame: the RPU's matrices,
 *                        the source's luminance, L1, the primaries, the display
 *     --plain            with --oracle: the fixture is dvvk_hdr10_to_dovi's of
 *                        an HDR10 video, for libplacebo to decode as plain
 *                        BT.2020 Y'CbCr instead of with the RPU's matrices
 *                        (--hlg says so by itself)
 *   The fixture's metadata changed before the plan (the research harness's
 *   titles, SDR-OUTPUT-PLAN.md 0.3):
 *     --src NITS,NITS    the source display's minimum and maximum
 *     --l1 MAXPQ,AVGPQ   L1 maximum and average (0..1); --no-l1: none
 *     --l9 INDEX         L9's primaries (0 P3-D65, 1 BT.709, 2 BT.2020)
 *     --no-l6            no L6 (the output peak is the source's maximum)
 *   Sanity of the SDR map without a GPU (needs a BT.2020 fixture, i.e. not
 *   Profile 5: the map's input is then BT.2020 PQ R'G'B' itself):
 *     --ramp             a grey ramp 0.005 .. the source's maximum as the
 *                        display shows it (cd/m2), with the checks: monotonic,
 *                        white only at the source's peak, black at code 0
 *                        (16), greys neutral. An HLG source's levels are
 *                        what BT.2100's 1000 cd/m2 display shows (the
 *                        signal: its OETF of the grey with that light,
 *                        system gamma 1.2)
 *     --rgb              stdin lines of BT.2020 PQ (--hlg: HLG) R'G'B' (0..1) -> the
 *                        display's linear BT.709 light in cd/m2 (as the
 *                        research harness's ref printed) and the 8-bit codes
 *   Display-targeted outputs (CroqueMr's CB1 Expert recipe; --frame --out
 *   writes the engine's bytes: HDR10's pairs, or LLDV's 4:2:2 with its
 *   1-2-1 chroma and its overlay):
 *     --output lldv      player-led Dolby Vision (DVVK_OUTPUT_LLDV)
 *     --target           with --output hdr10: HDR10 Rendering Reference
 *                        (DVVK_HDR10_TARGET)
 *     --peak NITS        the display's peak (default 1000)
 *     --black NITS       its black (default 0)
 *     --gamut G          709, p3 or 2020 (default: the mode's, P3 / BT.2020)
 *     --primaries rx,ry,gx,gy,bx,by  LLDV: the display's own (EDID) primaries
 *     --edid-version N   ... and its VSVDB's version (default 2)
 *     --bits 10          LLDV: 10 useful bits (DVVK_LLDV_10BIT)
 *     --active X0,Y0,X1,Y1  the picture's active area in the frame: the
 *                        engine's output is black outside it (default: the
 *                        frame's L5, or all of it)
 *   The lean pass (DVVK_FRAME_LEAN: shaders/lean.frag), with --out and
 *   --output sdr --sdr-video, or --output hdr10 (a plain HDR10 video, limited
 *   range: its codes as they are): its picture computed on the CPU in double
 *   precision from the decoded planes, in the engine's output bytes, with
 *   --overlay's layer over it (HDR10: in --white's light, default 203):
 *     --lean PLANES      a picture's planes (dvvk-bench --planes)
 *     --picture W,H,BITS its size and depth (8 or 10)
 *     --dest X,Y,W,H     where it is in the canvas (--size; --active: the
 *                        film's area, default all of it)
 *     --top-left         its chroma is sited top left (default: left)
 *   THRESH=C: the marking threshold in output codes (the engine's defaults:
 *   0.5, SDR 0.35); POINTS=N: the points of a cell the marking looks at (7,
 *   SDR and the display-targeted outputs 19).
 */
#include "../include/dvvk_map.h"
#include <libavutil/dovi_meta.h>
/* The display-targeted map's CB1 and libplacebo sources: the library has
 * them as translation units of their own (build.rs); this tool is built
 * from dv_map.c and yblod/placebo's colour code alone (tools.sh), so it
 * takes them in here. */
#include "../../src/dvbridge_policy.c"
#include "../../src/dvbridge_placebo.c"
#include "../../src/dvbridge_creative.c"
#include "../../src/cb1_hdr10_expert.c"
#include "../yblod/placebo/libav_dovi.c"
#include "../yblod/placebo/cb1_expert_tone.c"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* --lean: sample (x, y) of component c of a plane of pw x ph samples of
 * `comps` components (edges clamped), as a 12-bit code */
static double lean_texel(const unsigned char *pl, int bytes, int pw, int ph, int comps, int c, int x, int y)
{
    x = x < 0 ? 0 : x >= pw ? pw - 1 : x;
    y = y < 0 ? 0 : y >= ph ? ph - 1 : y;
    const size_t i = ((size_t)y * pw + x) * comps + c;
    return bytes == 2 ? (pl[2 * i] | pl[2 * i + 1] << 8) / 16.0 : pl[i] * 16.0;
}

/* the bilinear sample at (u, v) in the plane's pixels (texel centres at
 * i + 0.5), as the GPU's sampler takes it */
static double lean_bilinear(const unsigned char *pl, int bytes, int pw, int ph, int comps, int c, double u, double v)
{
    u -= 0.5;
    v -= 0.5;
    const int x = (int)floor(u), y = (int)floor(v);
    const double fx = u - x, fy = v - y;
    return (1 - fy) * ((1 - fx) * lean_texel(pl, bytes, pw, ph, comps, c, x, y) +
                       fx * lean_texel(pl, bytes, pw, ph, comps, c, x + 1, y)) +
           fy * ((1 - fx) * lean_texel(pl, bytes, pw, ph, comps, c, x, y + 1) +
                 fx * lean_texel(pl, bytes, pw, ph, comps, c, x + 1, y + 1));
}

/* --lean --overlay: the layer's pixel (x clamped to the canvas), premultiplied
 * 8-bit sRGB as the pass reads it: R, G, B (at most A), A */
static void lean_layer(const unsigned char *layer, int W, int x, int y, int p[4])
{
    const unsigned char *lp = layer + ((size_t)y * W + (x < 0 ? 0 : x >= W ? W - 1 : x)) * 4;
    p[3] = lp[3];
    for (int k = 0; k < 3; k++)
        p[k] = lp[2 - k] < lp[3] ? lp[2 - k] : lp[3];
}

/* --lean, HDR10: the layer's pixel in the output's 12-bit codes, its
 * coverage in c[3]: sRGB decoded, BT.709 to BT.2020 (the matrix
 * dvvk-bench's GUI colour composes), `white` cd/m2 its white, PQ, BT.2020
 * Y'CbCr in limited range */
static void lean_layer_codes(const unsigned char *layer, int W, int x, int y, double white, double c[4])
{
    static const double m[9] = {.6274, .3293, .0433, .0691, .9195, .0114, .0164, .0880, .8956};
    int p[4];
    lean_layer(layer, W, x, y, p);
    c[0] = c[1] = c[2] = c[3] = 0;
    if (!p[3])
        return;
    double s[3], rgb[3];
    for (int k = 0; k < 3; k++) {
        const double v = (double)p[k] / p[3];
        s[k] = v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
    }
    for (int k = 0; k < 3; k++) {
        const double l = (m[3 * k] * s[0] + m[3 * k + 1] * s[1] + m[3 * k + 2] * s[2]) * white / 10000.0;
        const double e = pow(l < 0 ? 0 : l, 2610.0 / 16384.0);
        rgb[k] = pow((3424.0 / 4096.0 + 2413.0 / 128.0 * e) / (1.0 + 2392.0 / 128.0 * e), 2523.0 / 32.0);
    }
    const double yy = 0.2627 * rgb[0] + 0.6780 * rgb[1] + 0.0593 * rgb[2];
    c[0] = 256.0 + 3504.0 * yy;
    c[1] = 2048.0 + 3584.0 * (rgb[2] - yy) / 1.8814;
    c[2] = 2048.0 + 3584.0 * (rgb[0] - yy) / 1.4746;
    c[3] = p[3] / 255.0;
}

/* --lean, HDR10: the canvas (W x H) in the tunnel's 4:2:2 words as
 * lean.frag draws them: a pixel's luma, its pair's chroma sample at the
 * even pixel (Cb there, Cr on the odd one), the codes as they are; the
 * layer blended in 12-bit codes as the pack blends it (the luma by its own
 * pixel, the chroma 1-2-1 about the even one) */
static void lean_frame_hdr10(const unsigned char *planes, const int pic[3], const int dest[4], const int area[4],
                             int top_left, const uint32_t black[3], const unsigned char *layer, double white,
                             unsigned char *o, int W, int H)
{
    const int pw = pic[0], ph = pic[1], bytes = pic[2] > 8 ? 2 : 1;
    const unsigned char *chroma = planes + (size_t)pw * ph * bytes;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const int odd = x & 1, even = x & ~1;
            const int inside = x >= dest[0] && x >= area[0] && y >= dest[1] && y >= area[1] &&
                               x < dest[0] + dest[2] && x < area[2] && y < dest[1] + dest[3] && y < area[3];
            int yy = (int)black[0], c = (int)black[odd ? 2 : 1];
            if (inside) {
                const double u = (x - dest[0] + 0.5) * pw / dest[2], v = (y - dest[1] + 0.5) * ph / dest[3];
                const double ue = (even - dest[0] + 0.5) * pw / dest[2];
                yy = (int)floor(lean_bilinear(planes, bytes, pw, ph, 1, 0, u, v) + 0.5);
                c = (int)floor(lean_bilinear(chroma, bytes, pw / 2, ph / 2, 2, odd, ue * 0.5 + 0.25,
                                             v * 0.5 + (top_left ? 0.25 : 0.0)) + 0.5);
            }
            if (layer) {
                double l[4], m[4], r[4];
                lean_layer_codes(layer, W, even - 1, y, white, l);
                lean_layer_codes(layer, W, even, y, white, m);
                lean_layer_codes(layer, W, even + 1, y, white, r);
                const double *g = odd ? r : m;
                if (g[3] > 0)
                    yy = (int)floor(yy * (1 - g[3]) + g[0] * g[3] + 0.5);
                const double coverage = (l[3] + 2 * m[3] + r[3]) * 0.25;
                const int k = 1 + odd;
                if (coverage > 0)
                    c = (int)floor(c * (1 - coverage) + (l[k] * l[3] + 2 * m[k] * m[3] + r[k] * r[3]) * 0.25 + 0.5);
            }
            unsigned char *p = o + ((size_t)y * W + x) * 4;
            p[0] = (unsigned char)((c & 15) << 4 | (yy & 15));
            p[1] = (unsigned char)(yy >> 4);
            p[2] = (unsigned char)(c >> 4);
            p[3] = 0xff;
        }
}

/* --lean: the canvas (W x H, XRGB8888) as lean.frag draws it, with the
 * layer (premultiplied sRGB) over the display's codes before the dither */
static void lean_frame(const dvvk_map_gpu *g, const uint32_t *tables, const unsigned char *planes, const int pic[3],
                       const int dest[4], const int area[4], int top_left, const unsigned char *layer,
                       unsigned char *o, int W, int H)
{
    const int pw = pic[0], ph = pic[1], bytes = pic[2] > 8 ? 2 : 1;
    const unsigned char *chroma = planes + (size_t)pw * ph * bytes;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            double c[3];
            const int inside = x >= dest[0] && x >= area[0] && y >= dest[1] && y >= area[1] &&
                               x < dest[0] + dest[2] && x < area[2] && y < dest[1] + dest[3] && y < area[3];
            int black = 1;
            if (inside) {
                const double u = (x - dest[0] + 0.5) * pw / dest[2], v = (y - dest[1] + 0.5) * ph / dest[3];
                const double cu = u * 0.5 + 0.25, cv = v * 0.5 + (top_left ? 0.25 : 0.0);
                double codes[3] = {lean_bilinear(planes, bytes, pw, ph, 1, 0, u, v),
                                   lean_bilinear(chroma, bytes, pw / 2, ph / 2, 2, 0, cu, cv),
                                   lean_bilinear(chroma, bytes, pw / 2, ph / 2, 2, 1, cu, cv)};
                for (int k = 0; k < 3; k++)
                    black &= fabs(codes[k] - g->black_in[k]) < 0.25;
                if (!black) {
                    double rgb[3];
                    dvvk_map_sample(g, tables, codes, rgb);
                    for (int k = 0; k < 3; k++)
                        c[k] = g->out_code[0] * rgb[k] + g->out_code[1];
                }
            }
            int lp[4] = {0, 0, 0, 0};
            if (layer)
                lean_layer(layer, W, x, y, lp);
            unsigned char *p = o + ((size_t)y * W + x) * 4;
            for (int k = 0; k < 3; k++) {
                double v = black ? (double)g->black_out[k] : c[k];
                if (lp[3]) {
                    const double al = lp[3] / 255.0;
                    v = (g->out_code[0] * (lp[k] / 255.0) + g->out_code[1] * al) + (1.0 - al) * v;
                }
                p[2 - k] = (unsigned char)dvvk_map_sdr_code(g, tables, (v - g->out_code[1]) / g->out_code[0],
                                                            (uint32_t)x, (uint32_t)y);
            }
            p[3] = 0xff;
        }
}

static void *load(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    void *p = aligned_alloc(64, (n + 63) / 64 * 64);
    if (p && fread(p, 1, n, f) != (size_t)n) {
        free(p);
        p = NULL;
    }
    fclose(f);
    *size = n;
    return p;
}

static int W = 3840, H = 2160;   /* --frame's size */
static const dvvk_map_gpu *g;
static const uint32_t *tables;

/* The 3D LUT as map_bake.comp makes it: nn points an axis over the source's
 * nonlinear R'G'B', or for SDR output over the plan's box of the codes (luma,
 * Cb, Cr: dvvk_map.h). */
static int nn[3];
#define NODE(x, y, z) (((size_t)(z) * nn[1] + (y)) * nn[0] + (x))
#define CELL(x, y, z) (((size_t)(z) * (nn[1] - 1) + (y)) * (nn[0] - 1) + (x))

/* the LUT's point u (0..1 an axis) as the nonlinear source */
static void lut_point(const double u[3], double nl[3])
{
    if (!(g->flags & DVVK_MAP_SDR)) {
        memcpy(nl, u, 3 * sizeof(double));
        return;
    }
    const double c[3] = {u[0] * g->lut_box[0], 2048.0 + (2.0 * u[1] - 1.0) * g->lut_box[1],
                         2048.0 + (2.0 * u[2] - 1.0) * g->lut_box[1]};
    dvvk_map_nonlinear(g, c, nl);
}

/* where a sample (its codes, its nonlinear source) is in the LUT: the cell
 * and the place in it */
static void lut_place(const double c[3], const double nl[3], int i0[3], double f[3])
{
    for (int k = 0; k < 3; k++) {
        double u = nl[k];
        if (g->flags & DVVK_MAP_SDR)
            u = k ? (c[k] - 2048.0) * (0.5 / g->lut_box[1]) + 0.5 : c[0] / g->lut_box[0];
        const double t = fmin(fmax(u, 0.0), 1.0) * (nn[k] - 1);
        i0[k] = (int)fmin(floor(t), nn[k] - 2);
        f[k] = t - i0[k];
    }
}

/* dvvk_map_rgb's result as unrounded output codes: 12-bit limited-range
 * Y'CbCr, or the display's R'G'B' codes */
static void out_codes(const double rgb[3], double c[3])
{
    if (g->flags & DVVK_MAP_SDR) {
        for (int k = 0; k < 3; k++)
            c[k] = g->out_code[0] * rgb[k] + g->out_code[1];
        return;
    }
    double ycc[3];
    dvvk_map_ycc(rgb, ycc);
    c[0] = 256.0 + 3504.0 * ycc[0];
    c[1] = 2048.0 + 3584.0 * ycc[1];
    c[2] = 2048.0 + 3584.0 * ycc[2];
}

static double pq_oetf(double nits)
{
    const double m1 = 2610.0 / 16384, m2 = 2523.0 / 32, c1 = 3424.0 / 4096, c2 = 2413.0 / 128, c3 = 2392.0 / 128;
    double p = pow(fmax(nits, 0.0) / 10000.0, m1);
    return pow((c1 + c2 * p) / (1.0 + c3 * p), m2);
}

/* the light the display shows for R'G'B' v (the inverse of out_trc), cd/m2 */
static double shown(double v)
{
    return 10000.0 * (pow(v + g->out_trc[3], 1.0 / g->out_trc[2]) - g->out_trc[1]) / g->out_trc[0];
}

/* the source's signal of a grey with this light: PQ, or HLG's on BT.2100's
 * 1000 cd/m2 display (the OOTF's inverse for a grey, then the OETF) */
static double source_signal(double nits)
{
    if (!(g->flags & DVVK_MAP_HLG))
        return pq_oetf(nits);
    const double e = pow(fmin(nits, 1000.0) / 1000.0, 1.0 / 1.2);
    return e <= 1.0 / 12 ? sqrt(3.0 * e) : 0.17883277 * log(12.0 * e - 0.28466892) + 0.55991073;
}

static uint16_t pq12(double nits)
{
    return (uint16_t)lround(pq_oetf(nits) * 4095.0);
}

/* The fixture's metadata as the options ask. */
static void edit(void *md, const char *src, const char *l1, int no_l1, int l9, int no_l6)
{
    AVDOVIMetadata *m = md;
    AVDOVIColorMetadata *colour = (AVDOVIColorMetadata *)av_dovi_get_color(m);
    double a, b;
    if (src && sscanf(src, "%lf,%lf", &a, &b) == 2) {
        colour->source_min_pq = pq12(a);
        colour->source_max_pq = pq12(b);
    }
    for (int i = 0; i < m->num_ext_blocks; i++) {
        AVDOVIDmData *e = (AVDOVIDmData *)av_dovi_get_ext(m, i);
        if (e->level == 1 && no_l1)
            e->level = 254;   /* an unknown level: ignored */
        else if (e->level == 1 && l1 && sscanf(l1, "%lf,%lf", &a, &b) == 2) {
            e->l1.min_pq = 0;
            e->l1.max_pq = (uint16_t)lround(a * 4095.0);
            e->l1.avg_pq = (uint16_t)lround(b * 4095.0);
        } else if (e->level == 9 && l9 >= 0)
            e->l9.source_primary_index = (uint8_t)l9;
        else if (e->level == 6 && no_l6)
            e->level = 254;
        else if (e->level == 6 && src)
            e->l6.max_luminance = (uint16_t)lround(atof(strchr(src, ',') + 1));
    }
}

static int ramp(void)
{
    static const double levels[] = {0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1, 2, 5, 10, 18, 26, 50, 100, 203, 300,
                                    400, 600, 800, 1000, 1500, 2000, 4000, 10000};
    const double white = shown(1.0), black = shown(0.0);
    double peak = 10000.0 * pow(fmax(pow(g->tone_in[1], 32.0 / 2523) - 3424.0 / 4096, 0.0) /
                                (2413.0 / 128 - 2392.0 / 128 * pow(g->tone_in[1], 32.0 / 2523)), 16384.0 / 2610);
    int bad = 0;
    double last = -1;
    printf("  grey ramp (display %.4g..%.4g cd/m2; the curve's input ends at %.0f cd/m2)\n", black, white, peak);
    printf("      in cd/m2 |  shown cd/m2 |   R'G'B' codes (rounded)\n");
    for (size_t i = 0; i < sizeof(levels) / sizeof(*levels); i++) {
        if ((g->flags & DVVK_MAP_HLG) && levels[i] > 1000)
            break;
        double nl[3] = {source_signal(levels[i]), source_signal(levels[i]), source_signal(levels[i])}, rgb[3], c[3];
        dvvk_map_rgb(g, tables, nl, rgb);
        out_codes(rgb, c);
        double y = 0.2126 * shown(rgb[0]) + 0.7152 * shown(rgb[1]) + 0.0722 * shown(rgb[2]);
        printf("    %10g | %12.4f | %7.2f %7.2f %7.2f\n", levels[i], y, c[0], c[1], c[2]);
        if (y < last - 1e-9) {
            printf("    NOT MONOTONIC at %g\n", levels[i]);
            bad = 1;
        }
        if (levels[i] < peak * 0.999 && rgb[0] >= 1.0 && rgb[1] >= 1.0 && rgb[2] >= 1.0) {
            printf("    WHITE BELOW THE PEAK at %g\n", levels[i]);
            bad = 1;
        }
        /* libplacebo's gamut mapper works in float through a tabulated PQ
         * curve: a grey leaves it a few hundredths of a code off neutral */
        if (fabs(c[0] - c[1]) > 0.1 || fabs(c[1] - c[2]) > 0.1) {
            printf("    GREY NOT NEUTRAL at %g\n", levels[i]);
            bad = 1;
        }
        last = y;
    }
    /* signal black and the source's peak */
    const double t = g->flags & DVVK_MAP_HLG ? 1.0 : g->tone_in[1];
    double z[3] = {0, 0, 0}, top[3] = {t, t, t}, rz[3], rt[3], cz[3], ct[3];
    dvvk_map_rgb(g, tables, z, rz);
    dvvk_map_rgb(g, tables, top, rt);
    out_codes(rz, cz);
    out_codes(rt, ct);
    printf("  signal black -> codes %.3f %.3f %.3f; the curve's peak -> %.3f %.3f %.3f\n", cz[0], cz[1], cz[2], ct[0],
           ct[1], ct[2]);
    for (int k = 0; k < 3; k++) {
        if (floor(cz[k] + 0.5) != g->out_code[1]) {
            printf("    BLACK NOT AT CODE %g\n", g->out_code[1]);
            bad = 1;
        }
        if (floor(ct[k] + 0.5) != g->out_code[0] + g->out_code[1]) {
            printf("    PEAK NOT AT WHITE\n");
            bad = 1;
        }
    }
    printf("  ramp checks: %s\n", bad ? "FAILED" : "ok");
    return bad;
}

/* The display-targeted outputs: where the picture is (the engine's output is
 * black outside it): --active, else the frame's L5, else all of it. */
static void active_area(const AVDOVIMetadata *m, const int given[4], int area[4])
{
    area[0] = area[1] = 0;
    area[2] = W;
    area[3] = H;
    if (given[0] >= 0) {
        memcpy(area, given, 4 * sizeof(int));
        return;
    }
    for (int i = 0; i < m->num_ext_blocks; i++) {
        const AVDOVIDmData *e = av_dovi_get_ext(m, i);
        if (e->level == 5) {
            area[0] = e->l5.left_offset;
            area[1] = e->l5.top_offset;
            area[2] = W - e->l5.right_offset;
            area[3] = H - e->l5.bottom_offset;
        }
    }
}

/* A 12-bit code on the carrier's grid of `bits` useful bits */
static int carrier_code(double v, unsigned bits)
{
    const double step = (double)(1u << (12 - bits));
    return (int)(floor(v / step + 0.5) * step);
}

/* The display-targeted outputs' bytes of a tunnel dump, on the CPU (the
 * reference of dvvk-hdr10-compare): HDR10 as the pack's pairs (each
 * sample's luma with the pair's chroma, the chroma the even sample's), LLDV
 * as dvbridge_pack_player_led_422 packs CB1's player-led picture (each
 * pixel its pair's chroma, the overlay blended in the display's light, a
 * pair's chroma the 1-2-1 mean of the PQ R'G'B' at its even pixel). Black
 * outside the active area (HDR10: where the stream's black is, not an
 * overlay blended into it before the map). */
static void expert_frame(const unsigned char *fb, unsigned char *o, size_t stride, const unsigned char *layer,
                         const int area[4])
{
    const int lldv = (g->flags & DVVK_MAP_LLDV) != 0;
    const unsigned bits = lldv ? g->ex_bits : 12;
    double *ycc = malloc(sizeof(double) * 3 * W);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            const unsigned char *q = fb + y * stride + 4 * (x & ~1);
            const int yy = (q[4 * (x & 1) + 1] << 4) | (q[4 * (x & 1)] & 15);
            const int cb = (q[2] << 4) | (q[0] >> 4), cr = (q[6] << 4) | (q[4] >> 4);
            const int inside = x >= area[0] && x < area[2] && y >= area[1] && y < area[3];
            double c[3] = {yy, cb, cr}, nl[3], v[3] = {0, 0, 0}, pq[3];
            if (!lldv) {
                /* HDR10: the BT.2020 PQ R'G'B'; outside: PQ 0 */
                if (inside || (unsigned)yy != g->black_in[0] || (unsigned)cb != g->black_in[1] ||
                    (unsigned)cr != g->black_in[2])
                    dvvk_map_sample(g, tables, c, v);
                else
                    v[0] = v[1] = v[2] = 0.0;
                memcpy(ycc + 3 * x, v, sizeof(v));
                continue;
            }
            if (inside) {
                dvvk_map_nonlinear(g, c, nl);
                dvvk_map_expert_display(g, tables, nl, v);
            }
            if (layer) {
                const unsigned char *lp = layer + ((size_t)y * W + x) * 4;
                const uint8_t rgba[4] = {lp[2], lp[1], lp[0], lp[3]};
                dvvk_map_lldv_gui(g, rgba, v);
            }
            dvvk_map_lldv_encode(g, v, pq);
            dvvk_map_ycc(pq, ycc + 3 * x);
        }
        for (int x = 0; x < W; x += 2) {
            const double *e = ycc + 3 * x, *od = ycc + 3 * (x + 1), *l = ycc + 3 * (x ? x - 1 : 0);
            int Y0, Y1, Cb, Cr;
            if (lldv) {
                const double cbf = (l[1] + 2.0 * e[1] + od[1]) * 0.25, crf = (l[2] + 2.0 * e[2] + od[2]) * 0.25;
                Y0 = carrier_code(256.0 + 3504.0 * fmin(fmax(e[0], 0.0), 1.0), bits);
                Y1 = carrier_code(256.0 + 3504.0 * fmin(fmax(od[0], 0.0), 1.0), bits);
                Cb = carrier_code(2048.0 + 3584.0 * fmin(fmax(cbf, -0.5), 0.5), bits);
                Cr = carrier_code(2048.0 + 3584.0 * fmin(fmax(crf, -0.5), 0.5), bits);
            } else {
                Y0 = carrier_code(256.0 + 3504.0 * e[0], 12);
                Y1 = carrier_code(256.0 + 3504.0 * od[0], 12);
                Cb = carrier_code(2048.0 + 3584.0 * e[1], 12);
                Cr = carrier_code(2048.0 + 3584.0 * e[2], 12);
            }
            const int v[2][2] = {{Y0, Cb}, {Y1, Cr}};
            unsigned char *p = o + y * stride + 4 * x;
            for (int k = 0; k < 2; k++) {
                p[4 * k] = (unsigned char)(((v[k][1] & 15) << 4) | (v[k][0] & 15));
                p[4 * k + 1] = (unsigned char)(v[k][0] >> 4);
                p[4 * k + 2] = (unsigned char)(v[k][1] >> 4);
                p[4 * k + 3] = 0xff;
            }
        }
    }
    free(ycc);
}

int main(int argc, char **argv)
{
    int n = 65, samples = 200000, do_ramp = 0, do_rgb = 0, no_l1 = 0, l9 = -1, no_l6 = 0, pair_chroma = 0, plain = 0;
    const char *frame = NULL, *outpath = NULL, *src = NULL, *l1 = NULL, *overlay = NULL, *oracle = NULL;
    const char *lean = NULL;
    int picture[3] = {0, 0, 8}, dest[4] = {0, 0, 0, 0}, top_left = 0;
    dvvk_output_mode mode = {.mode = DVVK_OUTPUT_HDR10};
    /* the display-targeted outputs' display (--output lldv, --target) */
    float peak = 1000.0f, minimum = 0.0f;
    uint32_t gamut = DVVK_GAMUT_DEFAULT, bits10 = 0, target = 0;
    dvvk_display_primaries display = {0};
    int active[4] = {-1, -1, -1, -1};
    int i = 1, failed = 0;
    double gui_white = 203.0;   /* --lean, HDR10: the layer's white */
    for (; i < argc && argv[i][0] == '-'; i++) {
        if (!strcmp(argv[i], "--n") && i + 1 < argc)
            n = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--samples") && i + 1 < argc)
            samples = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--frame") && i + 1 < argc)
            frame = argv[++i];
        else if (!strcmp(argv[i], "--size") && i + 1 < argc)
            sscanf(argv[++i], "%d,%d", &W, &H);
        else if (!strcmp(argv[i], "--out") && i + 1 < argc)
            outpath = argv[++i];
        else if (!strcmp(argv[i], "--overlay") && i + 1 < argc)
            overlay = argv[++i];
        else if (!strcmp(argv[i], "--oracle") && i + 1 < argc)
            oracle = argv[++i];
        else if (!strcmp(argv[i], "--output") && i + 1 < argc) {
            i++;
            mode.mode = !strcmp(argv[i], "sdr") ? DVVK_OUTPUT_SDR : !strcmp(argv[i], "lldv") ? DVVK_OUTPUT_LLDV
                                                                                           : DVVK_OUTPUT_HDR10;
        } else if (!strcmp(argv[i], "--target"))
            target = 1;
        else if (!strcmp(argv[i], "--peak") && i + 1 < argc)
            peak = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--gamut") && i + 1 < argc) {
            i++;
            gamut = !strcmp(argv[i], "709") ? DVVK_GAMUT_BT709 : !strcmp(argv[i], "p3") ? DVVK_GAMUT_P3D65
                    : !strcmp(argv[i], "2020")                                            ? DVVK_GAMUT_BT2020
                                                                                          : 99;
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
        else if (!strcmp(argv[i], "--active") && i + 1 < argc)
            sscanf(argv[++i], "%d,%d,%d,%d", &active[0], &active[1], &active[2], &active[3]);
        else if (!strcmp(argv[i], "--white") && i + 1 < argc)
            gui_white = mode.peak_nits = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--black") && i + 1 < argc)
            minimum = mode.min_nits = (float)atof(argv[++i]);
        else if (!strcmp(argv[i], "--gamma22"))
            mode.flags |= DVVK_SDR_GAMMA22;
        else if (!strcmp(argv[i], "--gamma") && i + 1 < argc) {
            mode.flags |= DVVK_SDR_POWER;
            mode.reserved[DVVK_SDR_GAMMA_WORD] = (uint32_t)lround(atof(argv[++i]) * 1000.0);
        } else if (!strcmp(argv[i], "--exact-black") && i + 1 < argc) {
            mode.flags |= DVVK_SDR_BLACK;
            mode.min_nits = (float)atof(argv[++i]);
        } else if (!strcmp(argv[i], "--bt2020"))
            mode.flags |= DVVK_SDR_BT2020;
        else if (!strcmp(argv[i], "--limited"))
            mode.flags |= DVVK_SDR_LIMITED;
        else if (!strcmp(argv[i], "--no-dither"))
            mode.flags |= DVVK_SDR_NO_DITHER;
        else if (!strcmp(argv[i], "--hlg"))
            mode.flags |= DVVK_SDR_HLG;
        else if (!strcmp(argv[i], "--sdr-video"))
            mode.flags |= DVVK_SDR_VIDEO;
        else if (!strcmp(argv[i], "--src") && i + 1 < argc)
            src = argv[++i];
        else if (!strcmp(argv[i], "--l1") && i + 1 < argc)
            l1 = argv[++i];
        else if (!strcmp(argv[i], "--no-l1"))
            no_l1 = 1;
        else if (!strcmp(argv[i], "--no-l6"))
            no_l6 = 1;
        else if (!strcmp(argv[i], "--l9") && i + 1 < argc)
            l9 = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--plain"))
            plain = 1;
        else if (!strcmp(argv[i], "--pair-chroma"))
            pair_chroma = 1;
        else if (!strcmp(argv[i], "--lean") && i + 1 < argc)
            lean = argv[++i];
        else if (!strcmp(argv[i], "--picture") && i + 1 < argc)
            sscanf(argv[++i], "%d,%d,%d", &picture[0], &picture[1], &picture[2]);
        else if (!strcmp(argv[i], "--dest") && i + 1 < argc)
            sscanf(argv[++i], "%d,%d,%d,%d", &dest[0], &dest[1], &dest[2], &dest[3]);
        else if (!strcmp(argv[i], "--top-left"))
            top_left = 1;
        else if (!strcmp(argv[i], "--ramp"))
            do_ramp = 1;
        else if (!strcmp(argv[i], "--rgb"))
            do_rgb = 1;
        else
            return fprintf(stderr, "unknown option %s\n", argv[i]), 2;
    }
    const int sdr = mode.mode == DVVK_OUTPUT_SDR;
    /* --lean, HDR10: --white is the layer's (the plain HDR10 output has no display white) */
    if (lean && mode.mode == DVVK_OUTPUT_HDR10)
        mode.peak_nits = 0;
    const int lldv = mode.mode == DVVK_OUTPUT_LLDV, expert = lldv || target;
    if (expert) {
        mode.flags = lldv ? (bits10 ? DVVK_LLDV_10BIT : 0) : DVVK_HDR10_TARGET;
        mode.peak_nits = peak;
        mode.min_nits = minimum;
        mode.reserved[DVVK_TARGET_GAMUT_WORD] = gamut;
    }
    uint32_t *words = malloc(sizeof(uint32_t) * DVVK_MAP_TABLE_WORDS);
    uint64_t have_gamut = 0;
    for (; i < argc; i++) {
        size_t size;
        void *md = load(argv[i], &size);
        if (!md) {
            fprintf(stderr, "%s: can't read\n", argv[i]);
            return 1;
        }
        edit(md, src, l1, no_l1, l9, no_l6);
        static dvvk_map map;
        int r = dvvk_map_plan_display(&mode, &display, md, size, &map);
        printf("%s: plan %d flags %#x key %016llx\n", argv[i], r, map.gpu.flags, (unsigned long long)map.key);
        if (r)
            continue;
        g = &map.gpu;
        tables = words;
        if ((sdr || (g->flags & DVVK_MAP_GAMUT)) && (!have_gamut || have_gamut != map.gamut_key)) {
            struct timespec t0, t1;
            clock_gettime(CLOCK_MONOTONIC, &t0);
            dvvk_map_tables(&map, words);
            clock_gettime(CLOCK_MONOTONIC, &t1);
            printf("  tables: gamut key %016llx, input primaries R %.4f,%.4f G %.4f,%.4f B %.4f,%.4f, %.1f ms\n",
                   (unsigned long long)map.gamut_key, map.gamut_prim[0][0], map.gamut_prim[0][1],
                   map.gamut_prim[0][2], map.gamut_prim[0][3], map.gamut_prim[0][4], map.gamut_prim[0][5],
                   (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6);
            have_gamut = map.gamut_key;
        }
        /* the stream's black as yblod/plan.c has it (dvvk_plan.black): the
         * RPU's offsets as 12-bit codes */
        uint32_t stream_black[3];
        for (int k = 0; k < 3; k++)
            stream_black[k] = (uint32_t)floor(av_q2d(av_dovi_get_color((AVDOVIMetadata *)md)->ycc_to_rgb_offset[k]) *
                                              4096.0 + 1e-9);
        dvvk_map_set_black(&map.gpu, words, stream_black);
        printf("  tone in %.5f..%.5f out %.5f..%.5f (PQ); signal max %u min %u (1e-4) prim R %u,%u\n",
               g->tone_in[0], g->tone_in[1], g->tone_out[0], g->tone_out[1], map.signal.max_luminance,
               map.signal.min_luminance, map.signal.primaries[0][0], map.signal.primaries[0][1]);
        if ((g->flags & 1) && !expert)
            printf("  lut[0] %.5f lut[64] %.5f lut[128] %.5f lut[192] %.5f lut[255] %.5f\n", g->tone_lut[0],
                   g->tone_lut[64], g->tone_lut[128], g->tone_lut[192], g->tone_lut[255]);
        if (expert) {
            const unsigned ln = g->ex_lut_n;
            printf("  expert flags %#x (tone %u entries), chroma %.5f %.5f cap %.5f, scale %.6g %.6g ceiling %.6f, bits %u\n",
                   g->ex_flags, ln, g->ex_chroma[0], g->ex_chroma[1], g->ex_chroma[2], g->ex_scale[0], g->ex_scale[1],
                   g->ex_scale[2], g->ex_bits);
            if (ln)
                printf("  lut[0] %.5f lut[n/4] %.5f lut[n/2] %.5f lut[3n/4] %.5f lut[n-1] %.5f\n", g->ex_tone_lut[0],
                       g->ex_tone_lut[ln / 4], g->ex_tone_lut[ln / 2], g->ex_tone_lut[3 * ln / 4], g->ex_tone_lut[ln - 1]);
            if (g->ex_flags & DVVK_EX_CM4)
                printf("  cm4 sop %.5f %.5f %.5f peak %.1f shape %.5f %.5f %.5f %.5f flags %g %g %g %g\n", g->ex_cm4_sop[0],
                       g->ex_cm4_sop[1], g->ex_cm4_sop[2], g->ex_cm4_sop[3], g->ex_cm4_shape[0], g->ex_cm4_shape[1],
                       g->ex_cm4_shape[2], g->ex_cm4_shape[3], g->ex_cm4_flags[0], g->ex_cm4_flags[1],
                       g->ex_cm4_flags[2], g->ex_cm4_flags[3]);
        }
        printf("  ycc %.5f %.5f %.5f / %.5f %.5f %.5f / %.5f %.5f %.5f off %.5f %.5f %.5f\n", g->ycc[0], g->ycc[1],
               g->ycc[2], g->ycc[4], g->ycc[5], g->ycc[6], g->ycc[8], g->ycc[9], g->ycc[10], g->ycc_offset[0],
               g->ycc_offset[1], g->ycc_offset[2]);
        if (sdr)
            printf("  display: V = pow(max(%.6g L + %.6g, 0), %.5f) - %.6g; codes %g V + %g; gamut I at %.5f I + %.5f\n",
                   g->out_trc[0], g->out_trc[1], g->out_trc[2], g->out_trc[3], g->out_code[0], g->out_code[1],
                   g->gamut_at[0], g->gamut_at[1]);
        if (oracle && sdr) {
            const AVDOVIMetadata *dm = md;
            const AVDOVIColorMetadata *c = av_dovi_get_color(dm);
            FILE *f = fopen(oracle, "w");
            if (!f)
                return fprintf(stderr, "%s: can't write\n", oracle), 1;
            fprintf(f, "# sdr-oracle's parameters (dvvk-map-test --oracle) of %s\nycc_to_rgb", argv[i]);
            for (int k = 0; k < 9; k++)
                fprintf(f, " %.9g", av_q2d(c->ycc_to_rgb_matrix[k]));
            fprintf(f, "\nycc_offset %.9g %.9g %.9g\nrgb_to_lms", av_q2d(c->ycc_to_rgb_offset[0]),
                    av_q2d(c->ycc_to_rgb_offset[1]), av_q2d(c->ycc_to_rgb_offset[2]));
            for (int k = 0; k < 9; k++)
                fprintf(f, " %.9g", av_q2d(c->rgb_to_lms_matrix[k]));
            fprintf(f, "\nsource_pq %u %u\n", c->source_min_pq, c->source_max_pq);
            unsigned l1max = 0, l1avg = 0;
            for (int k = 0; k < dm->num_ext_blocks; k++) {
                const AVDOVIDmData *e = av_dovi_get_ext(dm, k);
                if (e->level == 1 && e->l1.min_pq <= e->l1.avg_pq && e->l1.avg_pq <= e->l1.max_pq &&
                    e->l1.max_pq <= 4095 && e->l1.max_pq && !l1max) {
                    l1max = e->l1.max_pq;
                    l1avg = e->l1.avg_pq;
                }
            }
            /* the curve follows L1 only if the plan took it */
            if (!(g->flags & DVVK_MAP_L1))
                l1max = l1avg = 0;
            fprintf(f, "l1 %u %u\nprimaries", l1max, l1avg);
            for (int k = 0; k < 8; k++)
                fprintf(f, " %.9g", map.gamut_prim[0][k]);
            /* the display as it was asked for, not as the curve's floats give
             * it back: libplacebo decides by "above 203 cd/m2" (an HLG
             * source's rendering), where a rounding error would change sides */
            const double dw = mode.peak_nits > 0 ? mode.peak_nits : 203.0;
            const double db = mode.flags & DVVK_SDR_BLACK ? fmax(mode.min_nits, 1e-6)
                              : mode.min_nits > 0       ? mode.min_nits
                                                        : dw / 1000.0;
            fprintf(f, "\ndisplay %.9g %.9g %d\n", dw, db, (mode.flags & DVVK_SDR_GAMMA22) != 0);
            /* CB1's other targets: a pure power's gamma, the primaries */
            if (mode.flags & (DVVK_SDR_POWER | DVVK_SDR_BT2020))
                fprintf(f, "target %.9g %d\n",
                        mode.flags & DVVK_SDR_POWER ? mode.reserved[DVVK_SDR_GAMMA_WORD] / 1000.0
                        : mode.flags & DVVK_SDR_GAMMA22 ? 2.2 : 0.0,
                        mode.flags & DVVK_SDR_BT2020 ? 2020 : 709);
            /* a plain video (dvvk_hdr10_to_dovi's metadata): 1 HLG, 2 HDR10 */
            if (plain || (g->flags & DVVK_MAP_HLG))
                fprintf(f, "plain %d\n", g->flags & DVVK_MAP_HLG ? 1 : 2);
            fclose(f);
        }
        if (do_ramp && sdr)
            failed |= ramp();
        if (do_rgb && sdr) {
            double nl[3], rgb[3];
            while (scanf("%lf %lf %lf", &nl[0], &nl[1], &nl[2]) == 3) {
                dvvk_map_rgb(g, tables, nl, rgb);
                printf("%.9g %.9g %.9g  %u %u %u\n", shown(rgb[0]), shown(rgb[1]), shown(rgb[2]),
                       (unsigned)floor(g->out_code[0] * rgb[0] + 0.5), (unsigned)floor(g->out_code[0] * rgb[1] + 0.5),
                       (unsigned)floor(g->out_code[0] * rgb[2] + 0.5));
            }
            free(md);
            continue;
        }
        /* the LUT: node values, then trilinear against the exact mapping */
        nn[0] = sdr ? (int)g->lut_ny : n;
        nn[1] = nn[2] = sdr ? (int)g->lut_n : n;
        double *lut = malloc(sizeof(double) * 3 * nn[0] * nn[1] * nn[2]);
        for (int z = 0; z < nn[2]; z++)
            for (int y = 0; y < nn[1]; y++)
                for (int x = 0; x < nn[0]; x++) {
                    const double u[3] = {x / (nn[0] - 1.0), y / (nn[1] - 1.0), z / (nn[2] - 1.0)};
                    double c[3];
                    lut_point(u, c);
                    dvvk_map_rgb(g, tables, c, lut + 3 * NODE(x, y, z));
                }
        /* cells whose interpolation misses the exact value by more than
         * THRESH codes at the centre or a face centre */
        double thresh = getenv("THRESH") ? atof(getenv("THRESH")) : sdr ? 0.35 : 0.5;
        /* LLDV: the cube's top faces hold the samples above it (its decode
         * clamps at 0 only): marked whatever they hold */
        const int top_faces = (g->flags & DVVK_MAP_LLDV) != 0;
        const size_t cells = CELL(0, 0, nn[2] - 1);
        unsigned char *cellf = calloc(cells, 1);
        long flagged_nodes = 0;
        /* the bake's points: the cell's centre and its faces' centres; with
         * DVVK_MAP_SDR its edges' centres too (map_bake.comp) */
        static const double pts[19][3] = {{.5, .5, .5}, {0, .5, .5}, {1, .5, .5}, {.5, 0, .5}, {.5, 1, .5}, {.5, .5, 0},
                                          {.5, .5, 1}, {.5, 0, 0}, {.5, 1, 0}, {.5, 0, 1}, {.5, 1, 1}, {0, .5, 0},
                                          {1, .5, 0}, {0, .5, 1}, {1, .5, 1}, {0, 0, .5}, {1, 0, .5}, {0, 1, .5},
                                          {1, 1, .5}};
        const int npts = getenv("POINTS") ? atoi(getenv("POINTS")) : sdr || expert ? 19 : 7;
        for (int z = 0; z < nn[2] - 1; z++)
            for (int y = 0; y < nn[1] - 1; y++)
                for (int x = 0; x < nn[0] - 1; x++) {
                    /* SDR: the cells of the box's faces hold the samples
                     * outside it too: marked whatever they hold */
                    double err = (sdr && ((x == nn[0] - 2 && g->lut_box[0] < 4095.0f) || !y || y == nn[1] - 2 || !z ||
                                          z == nn[2] - 2)) ||
                                         (top_faces && (x == nn[0] - 2 || y == nn[1] - 2 || z == nn[2] - 2))
                                     ? 2 * thresh + 1
                                     : 0;
                    for (int q = 0; q < npts && err <= thresh; q++) {
                        const double u[3] = {(x + pts[q][0]) / (nn[0] - 1), (y + pts[q][1]) / (nn[1] - 1),
                                             (z + pts[q][2]) / (nn[2] - 1)};
                        double nl[3], ex[3], li[3] = {0};
                        lut_point(u, nl);
                        dvvk_map_rgb(g, tables, nl, ex);
                        for (int corner = 0; corner < 8; corner++) {
                            int dx = corner & 1, dy = (corner >> 1) & 1, dz = corner >> 2;
                            double wgt = (dx ? pts[q][0] : 1 - pts[q][0]) * (dy ? pts[q][1] : 1 - pts[q][1]) * (dz ? pts[q][2] : 1 - pts[q][2]);
                            const double *v = lut + 3 * NODE(x + dx, y + dy, z + dz);
                            for (int k = 0; k < 3; k++)
                                li[k] += wgt * v[k];
                        }
                        double a[3], b[3];
                        out_codes(ex, a);
                        out_codes(li, b);
                        for (int k = 0; k < 3; k++)
                            err = fmax(err, fabs(a[k] - b[k]));
                    }
                    if (err > thresh) {
                        cellf[CELL(x, y, z)] = 1;
                        flagged_nodes++;
                    }
                }
        /* SDR: the pack takes a sample as marked where the lookup's alpha is
         * 0, i.e. every node of its cell belongs to a marked cell: the
         * marked cells, and the unmarked ones they enclose (2 here) */
        if (sdr) {
            unsigned char *nodef = calloc((size_t)nn[0] * nn[1] * nn[2], 1);
            for (int z = 0; z < nn[2] - 1; z++)
                for (int y = 0; y < nn[1] - 1; y++)
                    for (int x = 0; x < nn[0] - 1; x++)
                        for (int c = 0; c < 8 && cellf[CELL(x, y, z)]; c++)
                            nodef[NODE(x + (c & 1), y + ((c >> 1) & 1), z + (c >> 2))] = 1;
            for (int z = 0; z < nn[2] - 1; z++)
                for (int y = 0; y < nn[1] - 1; y++)
                    for (int x = 0; x < nn[0] - 1; x++) {
                        int all = !cellf[CELL(x, y, z)];
                        for (int c = 0; c < 8 && all; c++)
                            all = nodef[NODE(x + (c & 1), y + ((c >> 1) & 1), z + (c >> 2))];
                        if (all)
                            cellf[CELL(x, y, z)] = 2;
                    }
            free(nodef);
        }
        long exact_samples = 0;
        double worst[3] = {0}, sum[3] = {0};
        long over1[3] = {0};
        srand(1);
        for (int s = 0; s < samples; s++) {
            /* plausible signals: luma anywhere, chroma near neutral mostly */
            double c[3] = {rand() % 4096, 2048 + (rand() % 1600 - 800) * ((s & 3) ? 0.3 : 1.0),
                           2048 + (rand() % 1600 - 800) * ((s & 3) ? 0.3 : 1.0)};
            double exact[3], lerp[3] = {0}, a[3], b[3], nl[3];
            dvvk_map_nonlinear(g, c, nl);
            dvvk_map_rgb(g, tables, nl, exact);
            double f[3];
            int i0[3];
            lut_place(c, nl, i0, f);
            int any_flag = cellf[CELL(i0[0], i0[1], i0[2])];
            for (int corner = 0; corner < 8; corner++) {
                int dx = corner & 1, dy = (corner >> 1) & 1, dz = corner >> 2;
                double wgt = (dx ? f[0] : 1 - f[0]) * (dy ? f[1] : 1 - f[1]) * (dz ? f[2] : 1 - f[2]);
                const double *v = lut + 3 * NODE(i0[0] + dx, i0[1] + dy, i0[2] + dz);
                for (int k = 0; k < 3; k++)
                    lerp[k] += wgt * v[k];
            }
            out_codes(exact, a);
            out_codes(lerp, b);
            if (any_flag && !getenv("NOFLAG")) {
                exact_samples++;
                memcpy(b, a, sizeof(b));
            }
            for (int k = 0; k < 3; k++) {
                double d = fabs(a[k] - b[k]);
                if (d > worst[k] && getenv("WORST"))
                    printf("    worst %d: codes %.0f %.0f %.0f nl %.4f %.4f %.4f exact %.1f %.1f %.1f lut %.1f %.1f %.1f\n", k,
                           c[0], c[1], c[2], nl[0], nl[1], nl[2], a[0], a[1], a[2], b[0], b[1], b[2]);
                worst[k] = fmax(worst[k], d);
                sum[k] += d;
                over1[k] += d > 1.0;
            }
        }
        const char *names[3] = {sdr ? "R" : "Y", sdr ? "G" : "Cb", sdr ? "B" : "Cr"};
        printf("  LUT %dx%dx%d trilinear vs exact, %s codes: %s max %.2f mean %.3f >1: %ld; %s max %.2f mean %.3f "
               ">1: %ld; %s max %.2f mean %.3f >1: %ld (of %d)\n",
               nn[0], nn[1], nn[2], sdr ? "output" : "12-bit", names[0], worst[0], sum[0] / samples, over1[0], names[1], worst[1],
               sum[1] / samples, over1[1], names[2], worst[2], sum[2] / samples, over1[2], samples);
        printf("  flagged cells %.2f%%, samples computed exactly %.2f%%\n", 100.0 * flagged_nodes / (double)cells,
               100.0 * exact_samples / samples);
        if (frame) {
            /* a DV tunnel dump (dvvk-bench --dump, output dv): its 12-bit
             * 4:2:2 codes, each pixel with its pair's chroma */
            size_t fsize;
            unsigned char *fb = load(frame, &fsize);
            if (!fb || fsize < (size_t)W * 4 * H)
                return fprintf(stderr, "%s: can't read a %dx%d dump\n", frame, W, H), 1;
            size_t stride = fsize / H;
            long px = 0, exact_px = 0, exact_pairs = 0, over[4] = {0};
            double lut_worst = 0, noflag_worst = 0;
            long cell_hist[8] = {0};
            for (int y = 8; y < H; y++)   /* packet rows left out (more of them in a narrower canvas) */
                for (int x = 0; x < W; x += 2) {
                    const unsigned char *p = fb + y * stride + 4 * x;
                    int y0 = (p[1] << 4) | (p[0] & 15), cb = (p[2] << 4) | (p[0] >> 4);
                    int y1 = (p[5] << 4) | (p[4] & 15), cr = (p[6] << 4) | (p[4] >> 4);
                    int ys[2] = {y0, y1};
                    const unsigned char *pn = x + 2 < W ? p + 8 : p;
                    const int interpolate = sdr && !pair_chroma;
                    double cb1 = interpolate ? 0.5 * (cb + ((pn[2] << 4) | (pn[0] >> 4))) : cb;
                    double cr1 = interpolate ? 0.5 * (cr + ((pn[6] << 4) | (pn[4] >> 4))) : cr;
                    int pair_fl = 0;
                    for (int l = 0; l < 2; l++) {
                        double c[3] = {ys[l], l ? cb1 : cb, l ? cr1 : cr}, nl[3], exact[3], lerp[3] = {0}, f[3], a[3], b[3];
                        int i0[3];
                        dvvk_map_nonlinear(g, c, nl);
                        dvvk_map_rgb(g, tables, nl, exact);
                        lut_place(c, nl, i0, f);
                        int fl = cellf[CELL(i0[0], i0[1], i0[2])] != 0;
                        for (int corner = 0; corner < 8; corner++) {
                            int dx = corner & 1, dy = (corner >> 1) & 1, dz = corner >> 2;
                            double wgt = (dx ? f[0] : 1 - f[0]) * (dy ? f[1] : 1 - f[1]) * (dz ? f[2] : 1 - f[2]);
                            const double *v = lut + 3 * NODE(i0[0] + dx, i0[1] + dy, i0[2] + dz);
                            for (int k = 0; k < 3; k++)
                                lerp[k] += wgt * v[k];
                        }
                        out_codes(exact, a);
                        out_codes(lerp, b);
                        double e = fmax(fabs(a[0] - b[0]), fmax(fabs(a[1] - b[1]), fabs(a[2] - b[2])));
                        lut_worst = fmax(lut_worst, e);
                        if (!fl)
                            noflag_worst = fmax(noflag_worst, e);
                        over[0] += e > 0.25;
                        over[1] += e > 0.5;
                        over[2] += e > 1;
                        over[3] += e > 2;
                        px++;
                        exact_px += fl;
                        pair_fl |= fl;
                        int band = (int)fmin(7, nl[0] * 8);
                        if (fl)
                            cell_hist[band]++;
                    }
                    exact_pairs += pair_fl;
                }
            printf("  frame %s: %ld px, in flagged cells %.2f%% (pairs with one: %.2f%%); LUT-only error worst %.2f, >0.25 %.3f%% >0.5 %.3f%% >1 "
                   "%.3f%% >2 %.3f%%; worst outside flagged cells %.2f\n",
                   frame, px, 100.0 * exact_px / px, 200.0 * exact_pairs / px, lut_worst, 100.0 * over[0] / px, 100.0 * over[1] / px,
                   100.0 * over[2] / px, 100.0 * over[3] / px, noflag_worst);
            printf("  flagged by R' band (eighths): %ld %ld %ld %ld %ld %ld %ld %ld\n", cell_hist[0], cell_hist[1],
                   cell_hist[2], cell_hist[3], cell_hist[4], cell_hist[5], cell_hist[6], cell_hist[7]);
            if (outpath) {
                /* the frame mapped exactly on the CPU, in the engine's output bytes */
                unsigned char *o = malloc(fsize);
                memcpy(o, fb, fsize);
                size_t lsize = 0;
                unsigned char *layer = overlay ? load(overlay, &lsize) : NULL;
                if (overlay && (!layer || lsize < (size_t)W * H * 4))
                    return fprintf(stderr, "%s: can't read a %dx%d BGRA overlay\n", overlay, W, H), 1;
                if (expert) {
                    int area[4];
                    active_area(md, active, area);
                    printf("  active area %d,%d..%d,%d\n", area[0], area[1], area[2], area[3]);
                    expert_frame(fb, o, stride, layer, area);
                }
                for (int y = 0; y < H && !expert; y++)
                    for (int x = 0; x < W; x += 2) {
                        unsigned char *p = o + y * stride + 4 * x;
                        const unsigned char *q = fb + y * stride + 4 * x;
                        int y0 = (q[1] << 4) | (q[0] & 15), cb = (q[2] << 4) | (q[0] >> 4);
                        int y1 = (q[5] << 4) | (q[4] & 15), cr = (q[6] << 4) | (q[4] >> 4);
                        const unsigned char *qn = x + 2 < W ? q + 8 : q;
                        const int interpolate = sdr && !pair_chroma;
                        double cb1 = interpolate ? 0.5 * (cb + ((qn[2] << 4) | (qn[0] >> 4))) : cb;
                        double cr1 = interpolate ? 0.5 * (cr + ((qn[6] << 4) | (qn[4] >> 4))) : cr;
                        double c0[3] = {y0, cb, cr}, c1[3] = {y1, cb1, cr1}, a[3], b[3], ca[3], cbb[3];
                        dvvk_map_sample(g, tables, c0, a);
                        dvvk_map_sample(g, tables, c1, b);
                        if (sdr) {
                            /* XRGB8888: B, G, R, 0xff. The stream's black is
                             * its exact code; the layer (premultiplied, its
                             * colour at most its alpha, as the pack reads it)
                             * goes over the unrounded codes. */
                            for (int l = 0; l < 2; l++) {
                                const double *v = l ? b : a;
                                const int yy = l ? y1 : y0;
                                const int is_black = (uint32_t)yy == g->black_in[0] &&
                                                     (l ? cb1 : cb) == (double)g->black_in[1] &&
                                                     (l ? cr1 : cr) == (double)g->black_in[2];
                                const unsigned char *lp = layer ? layer + ((size_t)y * W + x + l) * 4 : NULL;
                                /* the layer's colour (DVVK_MAP_BT2020: as the BT.2020 display's) */
                                double col[3] = {0, 0, 0};
                                for (int k = 0; lp && lp[3] && k < 3; k++)
                                    col[k] = (lp[2 - k] < lp[3] ? lp[2 - k] : lp[3]) / 255.0;
                                if (lp && lp[3] && (g->flags & DVVK_MAP_BT2020)) {
                                    const double al = lp[3] / 255.0;
                                    for (int k = 0; k < 3; k++)
                                        col[k] /= al;
                                    dvvk_map_layer_bt2020(g, col);
                                    for (int k = 0; k < 3; k++)
                                        col[k] *= al;
                                }
                                for (int k = 0; k < 3; k++) {
                                    double c = is_black ? (double)g->black_out[k] : g->out_code[0] * v[k] + g->out_code[1];
                                    if (lp && lp[3]) {
                                        double al = lp[3] / 255.0;
                                        c = (g->out_code[0] * col[k] + g->out_code[1] * al) + (1.0 - al) * c;
                                    }
                                    /* back to dvvk_map_sdr_code's R'G'B' */
                                    p[4 * l + 2 - k] = (unsigned char)dvvk_map_sdr_code(
                                        g, tables, (c - g->out_code[1]) / g->out_code[0], (uint32_t)(x + l), (uint32_t)y);
                                }
                            }
                            p[3] = p[7] = 0xff;
                            continue;
                        }
                        ca[0] = 256.0 + 3504.0 * a[0];
                        ca[1] = 2048.0 + 3584.0 * a[1];
                        ca[2] = 2048.0 + 3584.0 * a[2];
                        cbb[0] = 256.0 + 3504.0 * b[0];
                        int Y0 = (int)floor(ca[0] + .5), Cb = (int)floor(ca[1] + .5), Cr = (int)floor(ca[2] + .5),
                            Y1 = (int)floor(cbb[0] + .5);
                        int v[2][2] = {{Y0, Cb}, {Y1, Cr}};
                        for (int l = 0; l < 2; l++) {
                            int yy = v[l][0], cc = v[l][1];
                            p[4 * l] = (unsigned char)(((cc & 15) << 4) | (yy & 15));
                            p[4 * l + 1] = (unsigned char)(yy >> 4);
                            p[4 * l + 2] = (unsigned char)(cc >> 4);
                        }
                    }
                FILE *f = fopen(outpath, "wb");
                fwrite(o, 1, fsize, f);
                fclose(f);
                free(o);
                free(layer);
            }
            free(fb);
        }
        if (lean && outpath && (sdr || mode.mode == DVVK_OUTPUT_HDR10)) {
            size_t psize, lsize = 0;
            unsigned char *planes = load(lean, &psize);
            const size_t want = (size_t)picture[0] * picture[1] * 3 / 2 * (picture[2] > 8 ? 2 : 1);
            if (!planes || picture[0] <= 0 || picture[1] <= 0 || dest[2] <= 0 || dest[3] <= 0 || psize < want)
                return fprintf(stderr, "%s: can't read a %dx%d %d-bit picture's planes (--picture, --dest)\n", lean,
                               picture[0], picture[1], picture[2]), 1;
            unsigned char *layer = overlay ? load(overlay, &lsize) : NULL;
            if (overlay && (!layer || lsize < (size_t)W * H * 4))
                return fprintf(stderr, "%s: can't read a %dx%d BGRA overlay\n", overlay, W, H), 1;
            const int area[4] = {active[0] < 0 ? 0 : active[0], active[1] < 0 ? 0 : active[1],
                                 active[2] < 0 ? W : active[2], active[3] < 0 ? H : active[3]};
            unsigned char *o = malloc((size_t)W * H * 4);
            if (sdr)
                lean_frame(g, tables, planes, picture, dest, area, top_left, layer, o, W, H);
            else
                lean_frame_hdr10(planes, picture, dest, area, top_left, stream_black, layer, gui_white, o, W, H);
            free(layer);
            FILE *f = fopen(outpath, "wb");
            if (!f || fwrite(o, 1, (size_t)W * H * 4, f) != (size_t)W * H * 4)
                return fprintf(stderr, "%s: can't write\n", outpath), 1;
            fclose(f);
            printf("  lean: %s, %dx%d %d-bit at %d,%d %dx%d, chroma %s%s\n", lean, picture[0], picture[1], picture[2],
                   dest[0], dest[1], dest[2], dest[3], top_left ? "top left" : "left", overlay ? ", the layer over it" : "");
            free(o);
            free(planes);
        }
        free(cellf);
        free(lut);
        free(md);
    }
    free(words);
    return failed;
}
