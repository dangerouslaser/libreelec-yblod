/* dvvk_set_view's pictures against what they are made of: tunnel dumps
 * (dvvk-bench --dump, the default output) of one picture.
 *
 *   dvvk-view-compare crop SOURCE VIEW --source X,Y,W,H --crop X,Y,W,H --dest X,Y,W,H
 *     SOURCE the picture unscaled at --source, VIEW the crop (--view) placed
 *     at --dest. Each VIEW luma code against pack.comp's bilinear sample of
 *     SOURCE's luma at the crop's position (1/16 pixel steps, the integer
 *     positions and float weights as the shader takes them, its lerps fused
 *     or not). The source's letterbox bars (rows and columns of one value at
 *     its edges, which the unscaled pack writes black but the resized one
 *     reconstructs) are left out: a pixel tapping them is counted, not
 *     compared. Chroma isn't compared (SOURCE's is the sited pack's 4:2:2).
 *   dvvk-view-compare adjust PLAIN ADJUSTED --area X,Y,W,H --contrast C [--lift L]
 *     the same picture without a view and with --contrast C (and a
 *     brightness: its luma lift L in codes; without --lift it is measured
 *     and printed). Inside --area each sample becomes
 *     floor(black + C * (code - black + lift) + 1/2), clamped to 12 bits,
 *     black the bars' code (the chroma's: its neutral, lift 0), the film
 *     --area without its letterbox bars; outside the film nothing changes.
 *   --canvas W,H (default 3840,2160) the dumps' size; --max-diff N (default 1)
 *
 * Build: cc -O2 -std=gnu11 -ffp-contract=off -o dvvk-view-compare dvvk-view-compare.c -lm
 * SPDX-License-Identifier: GPL-3.0-or-later */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned cw = 3840, ch = 2160;

static uint32_t *load(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    uint32_t *p = malloc((size_t)cw * ch * 4);
    size_t n = p ? fread(p, 4, (size_t)cw * ch, f) : 0;
    fclose(f);
    if (n != (size_t)cw * ch) {
        free(p);
        return NULL;
    }
    return p;
}
/* pack.comp finish(): the 12-bit luma and chroma codes of a word */
static unsigned luma(uint32_t w) { return ((w >> 8) & 255u) << 4 | (w & 15u); }
static unsigned chroma(uint32_t w) { return ((w >> 16) & 255u) << 4 | ((w >> 4) & 15u); }

static int rect(const char *s, int r[4]) { return sscanf(s, "%d,%d,%d,%d", &r[0], &r[1], &r[2], &r[3]) == 4; }

/* The film in rectangle r of dump p without its letterbox bars (edge rows
 * and columns of r's first code): x0, y0, x1, y1. */
static void film(const uint32_t *p, const int r[4], int out[4])
{
    const unsigned black = luma(p[(size_t)r[1] * cw + r[0]]);
    int top = 0, bottom = r[3], left = 0, right = r[2];
#define AT(x, y) luma(p[(size_t)(r[1] + (y)) * cw + r[0] + (x)])
    for (int done = 0; top < r[3] && !done; top += !done)
        for (int x = 0; x < r[2] && !done; x++)
            done = AT(x, top) != black;
    for (int done = 0; bottom > top && !done; bottom -= !done)
        for (int x = 0; x < r[2] && !done; x++)
            done = AT(x, bottom - 1) != black;
    for (int done = 0; left < r[2] && !done; left += !done)
        for (int y = top; y < bottom && !done; y++)
            done = AT(left, y) != black;
    for (int done = 0; right > left && !done; right -= !done)
        for (int y = top; y < bottom && !done; y++)
            done = AT(right - 1, y) != black;
#undef AT
    out[0] = left, out[1] = top, out[2] = right, out[3] = bottom;
}

/* view.rs crop_steps */
static void steps(const float c[4], int sw, int sh, int out[4])
{
    const int whole[2] = {sw * 16, sh * 16};
    for (int a = 0; a < 2; a++) {
        float at = fminf(fmaxf(roundf(c[a] * 16.0f), 0.0f), (float)(whole[a] - 16));
        float size = fminf(fmaxf(roundf(c[a + 2] * 16.0f), 16.0f), (float)whole[a] - at);
        out[a] = (int)at;
        out[a + 2] = (int)size;
    }
}

static int crop(const uint32_t *src, const uint32_t *view, const int s[4], const float c[4], const int d[4],
                int max_diff)
{
    const int sw = s[2], sh = s[3], dw = d[2], dh = d[3];
    int q[4];
    steps(c, sw, sh, q);
    int f[4];
    film(src, s, f);
    const int left = f[0], top = f[1], right = f[2], bottom = f[3];
    long compared = 0, exact = 0, skipped = 0, worst = 0;
    const int64_t qw = (int64_t)dw * 16, qh = (int64_t)dh * 16, dx = 2 * qw, dy = 2 * qh;
    for (int ly = 0; ly < dh; ly++) {
        int64_t py = 2 * (int64_t)dh * q[1] + (int64_t)(2 * ly + 1) * q[3] - qh;
        py = py < 0 ? 0 : py > (sh - 1) * dy ? (sh - 1) * dy : py;
        int y0 = (int)(py / dy), y1 = y0 + 1 < sh ? y0 + 1 : sh - 1;
        float fy = (float)(py % dy) / (float)dy;
        for (int lx = 0; lx < dw; lx++) {
            int64_t px = 2 * (int64_t)dw * q[0] + (int64_t)(2 * lx + 1) * q[2] - qw;
            px = px < 0 ? 0 : px > (sw - 1) * dx ? (sw - 1) * dx : px;
            int x0 = (int)(px / dx), x1 = x0 + 1 < sw ? x0 + 1 : sw - 1;
            unsigned got = luma(view[(size_t)(d[1] + ly) * cw + d[0] + lx]);
            if (x0 < left || x1 >= right || y0 < top || y1 >= bottom) {
                skipped++;
                continue;
            }
            float fx = (float)(px % dx) / (float)dx;
            float s00 = (float)luma(src[(size_t)(s[1] + y0) * cw + s[0] + x0]);
            float s01 = (float)luma(src[(size_t)(s[1] + y0) * cw + s[0] + x1]);
            float s10 = (float)luma(src[(size_t)(s[1] + y1) * cw + s[0] + x0]);
            float s11 = (float)luma(src[(size_t)(s[1] + y1) * cw + s[0] + x1]);
            float a = s00 * (1.0f - fx) + s01 * fx, b = s10 * (1.0f - fx) + s11 * fx;
            unsigned separate = (unsigned)floorf(a * (1.0f - fy) + b * fy + 0.5f);
            float af = fmaf(s00, 1.0f - fx, s01 * fx), bf = fmaf(s10, 1.0f - fx, s11 * fx);
            unsigned fused = (unsigned)floorf(fmaf(af, 1.0f - fy, bf * fy) + 0.5f);
            long diff = labs((long)got - (long)separate) < labs((long)got - (long)fused)
                            ? labs((long)got - (long)separate)
                            : labs((long)got - (long)fused);
            compared++;
            exact += diff == 0;
            worst = diff > worst ? diff : worst;
        }
    }
    printf("crop: %ld pixels compared, %ld exact (%.4f%%), max %ld code(s); %ld tapping the bars left out\n",
           compared, exact, compared ? 100.0 * exact / compared : 0.0, worst, skipped);
    return !compared || worst > max_diff;
}

static int adjust(const uint32_t *plain, const uint32_t *adj, const int area[4], float contrast, int have_lift,
                  float lift, int max_diff)
{
    /* the bars' codes: the area's first pixel; the film: the area without them */
    const float by = (float)luma(plain[(size_t)area[1] * cw + area[0]]);
    const float bc = (float)chroma(plain[(size_t)area[1] * cw + area[0]]);
    int f[4];
    film(plain, area, f);
    const int fx0 = area[0] + f[0], fy0 = area[1] + f[1], fx1 = area[0] + f[2], fy1 = area[1] + f[3];
    if (!have_lift) {
        /* the lift: the mean over the film of (adjusted - black) / contrast - (plain - black) */
        double sum = 0;
        long n = 0;
        for (int y = fy0; y < fy1; y += 7)
            for (int x = fx0; x < fx1; x += 7) {
                uint32_t a = plain[(size_t)y * cw + x], b = adj[(size_t)y * cw + x];
                if (luma(b) > 0 && luma(b) < 4095 && luma(a) != (unsigned)by) {
                    sum += ((double)luma(b) - by) / contrast - ((double)luma(a) - by);
                    n++;
                }
            }
        lift = n ? (float)(sum / n) : 0.0f;
        printf("adjust: measured luma lift %.3f codes\n", lift);
    }
    long compared = 0, exact = 0, worst = 0, outside = 0;
    for (unsigned y = 0; y < ch; y++)
        for (unsigned x = 0; x < cw; x++) {
            uint32_t a = plain[(size_t)y * cw + x], b = adj[(size_t)y * cw + x];
            /* outside the film (the bars, the letterbox) nothing changes */
            if ((int)x < fx0 || (int)x >= fx1 || (int)y < fy0 || (int)y >= fy1) {
                outside += a != b;
                continue;
            }
            float ey = floorf(by + contrast * ((float)luma(a) - by + lift) + 0.5f);
            float ec = floorf(bc + contrast * ((float)chroma(a) - bc) + 0.5f);
            ey = fminf(fmaxf(ey, 0.0f), 4095.0f);
            ec = fminf(fmaxf(ec, 0.0f), 4095.0f);
            long dy = labs((long)luma(b) - (long)ey);
            /* the packets' rows carry a bit in the chroma's lowest */
            long dc = labs((long)(chroma(b) | (y < 8)) - (long)((unsigned)ec | (y < 8)));
            long diff = dy > dc ? dy : dc;
            compared++;
            exact += diff == 0;
            worst = diff > worst ? diff : worst;
        }
    printf("adjust: %ld pixels compared, %ld exact (%.4f%%), max %ld code(s); %ld changed outside the film\n",
           compared, exact, compared ? 100.0 * exact / compared : 0.0, worst, outside);
    return !compared || worst > max_diff || outside;
}

int main(int argc, char **argv)
{
    if (argc < 4 || (strcmp(argv[1], "crop") && strcmp(argv[1], "adjust")))
        return fprintf(stderr, "usage: dvvk-view-compare crop|adjust A B [options] (see the source)\n"), 2;
    int s[4] = {0}, d[4] = {0}, area[4] = {0}, have_lift = 0, max_diff = 1;
    float c[4] = {0}, contrast = 1.0f, lift = 0.0f;
    for (int i = 4; i < argc; i++) {
        int ok = i + 1 < argc;
        if (ok && !strcmp(argv[i], "--canvas"))
            ok = sscanf(argv[++i], "%u,%u", &cw, &ch) == 2;
        else if (ok && !strcmp(argv[i], "--source"))
            ok = rect(argv[++i], s);
        else if (ok && !strcmp(argv[i], "--dest"))
            ok = rect(argv[++i], d);
        else if (ok && !strcmp(argv[i], "--area"))
            ok = rect(argv[++i], area);
        else if (ok && !strcmp(argv[i], "--crop"))
            ok = sscanf(argv[++i], "%f,%f,%f,%f", &c[0], &c[1], &c[2], &c[3]) == 4;
        else if (ok && !strcmp(argv[i], "--contrast"))
            contrast = (float)atof(argv[++i]);
        else if (ok && !strcmp(argv[i], "--lift"))
            lift = (float)atof(argv[++i]), have_lift = 1;
        else if (ok && !strcmp(argv[i], "--max-diff"))
            max_diff = atoi(argv[++i]);
        else
            ok = 0;
        if (!ok)
            return fprintf(stderr, "dvvk-view-compare: bad option %s\n", argv[i]), 2;
    }
    uint32_t *a = load(argv[2]), *b = load(argv[3]);
    if (!a || !b)
        return fprintf(stderr, "dvvk-view-compare: %s or %s isn't a %ux%u dump\n", argv[2], argv[3], cw, ch), 2;
    if (!strcmp(argv[1], "crop"))
        return crop(a, b, s, c, d, max_diff);
    return adjust(a, b, area, contrast, have_lift, lift, max_diff);
}
