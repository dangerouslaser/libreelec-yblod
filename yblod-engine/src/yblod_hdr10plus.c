/* YBLOD 0.4.0: HDR10+ for the Vulkan engine, on CroqueMr's CB1 HDR10+ code
 * (cb1_dv_hdr10plus.c, cb1_hdr10plus*.c, cb1_hdr10plus_dovi.c, ported
 * unchanged at the commit their headers name).
 *
 * - yb_hdr10plus_packet: Dolby Vision -> HDR10+. The engine's statistics
 *   record (shaders/pack.comp STATS) to CB1's cb1_hdr10plus_statistics, its
 *   scene (cb1_hdr10plus_analysis_stage_scene / _commit_scene, as CB1's
 *   player drives them), then cb1_dv_hdr10plus_metadata_for_version and
 *   cb1_hdr10plus_vsif: the 31-byte HDR10+ InfoFrame
 *   (include/dv_engine_vk.h dvvk_hdr10plus_metadata).
 * - yb_hdr10plus_to_dovi: HDR10+ -> Dolby Vision. cb1_hdr10plus_dovi_describe
 *   as an AVDOVIMetadata the engine plays as Profile 8.1 (an identity
 *   composer, L1 and L6; include/dv_engine_vk.h dvvk_hdr10plus_to_dovi).
 * - yb_hdr10_to_dovi: the same metadata for a video without dynamic
 *   metadata (HDR10, HLG), without L1 (dvvk_hdr10_to_dovi; YBLOD's own).
 * - yb_sdr_to_dovi: an ordinary SDR video's (dvvk_sdr_to_dovi; YBLOD's own).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include "yblod_hdr10plus.h"
#include "cb1_dv_hdr10plus.h"
#include "cb1_hdr10plus_dovi.h"
#include "dvbridge_metadata_bounds.h"
#include <libavutil/dovi_meta.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

static double pq_eotf_nits(double q)
{
    double x = pow(fmin(fmax(q, 0.0), 1.0), 32.0 / 2523);
    return 10000 * pow(fmax(0, x - 3424.0 / 4096) / (2413.0 / 128 - 2392.0 / 128 * x), 16384.0 / 2610);
}

static unsigned pq_code(double nits)
{
    double x = pow(fmin(fmax(nits / 10000, 0.0), 1.0), 2610.0 / 16384);
    long c = lround(4095 * pow((3424.0 / 4096 + 2413.0 / 128 * x) / (1 + 2392.0 / 128 * x), 2523.0 / 32));
    return c < 0 ? 0 : c > 4095 ? 4095 : (unsigned)c;
}

int yb_hdr10plus_statistics(const uint32_t words[YB_HDR10PLUS_STATS_WORDS], struct cb1_hdr10plus_statistics *out)
{
    struct cb1_hdr10plus_statistics s = {0};
    for (unsigned i = 0; i < 256; i++) {
        s.histogram[i] = words[i];
        s.count += words[i];
    }
    if (!s.count || s.count != words[261])
        return -1;
    double peak = 0;
    for (unsigned c = 0; c < 3; c++) {
        float q;
        memcpy(&q, &words[256 + c], sizeof(q));
        if (!isfinite(q) || q < 0 || q > 1)
            return -1;
        s.maxscl[c] = pq_eotf_nits(q);
        peak = fmax(peak, s.maxscl[c]);
    }
    uint64_t sum = (uint64_t)words[260] << 32 | words[259];
    /* per-pixel light rounded to 1/64 nit on the GPU: never above the peak */
    s.average_maxrgb = fmin((double)sum / 64.0 / (double)s.count, peak);
    /* luminance as CB1's cb1_hdr10plus_analysis_poll makes it (percentile_bin) */
    const uint32_t *yhist = words + 262;
    uint64_t seen = 0, need = (s.count * 9999 + 9999) / 10000;
    unsigned bin = 256;
    for (unsigned i = 0; i < 256; i++) {
        seen += yhist[i];
        if (bin == 256 && seen >= need)
            bin = i;
    }
    if (seen != s.count || words[518] > s.count)
        return -1;
    s.y99_nits = 16 * bin;
    s.y100_percent = 100.0 * words[518] / s.count;
    s.luminance_valid = true;
    *out = s;
    return 0;
}

int yb_hdr10plus_packet(struct cb1_hdr10plus_analysis *scene, uint64_t stream, uint64_t picture,
                        const void *picture_metadata, size_t picture_bytes, const void *metadata, size_t bytes,
                        const uint32_t words[YB_HDR10PLUS_STATS_WORDS], uint32_t flags, int overlay,
                        dvvk_hdr10plus_metadata *out)
{
    if (!scene || !picture_metadata || !dvbridge_metadata_bounds(picture_metadata, picture_bytes) || !metadata ||
        !words || !out)
        return -1;
    struct cb1_hdr10plus_statistics s;
    dvvk_hdr10plus_metadata r = {0};
    if (yb_hdr10plus_statistics(words, &s))
        return DVVK_HDR10PLUS_FALLBACK;   /* no film pixel measured */
    unsigned version = flags & DVVK_HDR10PLUS_V1 ? 1 : 0;
    /* CB1 measures luminance for version 1 only (its analysis_submit) */
    s.luminance_valid = version == 1;
    /* CB1's scene refresh: the picture's RPU says so, or HDR10+ starts (a
     * picture whose predecessor wasn't measured: the scene resets anyway) */
    cb1_hdr10plus_analysis_identify(scene, (struct dvbridge_identity){stream, picture, 1});
    cb1_hdr10plus_analysis_stage_scene(scene, &s, av_dovi_get_color(picture_metadata)->scene_refresh_flag != 0);
    AVDynamicHDRPlus m;
    struct cb1_dv_hdr10plus_report report;
    if (!cb1_dv_hdr10plus_metadata_for_version(&m, &report, metadata, bytes, &s, version))
        return DVVK_HDR10PLUS_FALLBACK;
    r.application_version = (uint8_t)version;
    r.coverage = report.coverage;
    r.reason = report.reason;
    memcpy(r.effective_l1, report.effective_l1, sizeof(r.effective_l1));
    r.l3_used = report.l3_used;
    r.maximum_curve_pq_error = report.maximum_curve_pq_error;
    r.maximum_color_pq_error = report.maximum_color_pq_error;
    r.average_maxrgb = s.average_maxrgb;
    memcpy(r.maxscl, s.maxscl, sizeof(r.maxscl));
    r.pixels = s.count;
    int status = cb1_hdr10plus_vsif(r.vsif, &m, overlay != 0, (flags & DVVK_HDR10PLUS_NO_DELAY) != 0) ==
                         CB1_HDR10PLUS_OK
                     ? 0
                     : DVVK_HDR10PLUS_FALLBACK;
    if (!status)
        cb1_hdr10plus_analysis_commit_scene(scene);
    *out = r;
    return status;
}

/* av_dovi_metadata_alloc's layout (libavutil/dovi_meta.c), with the
 * extension blocks this writes: L1 and L6, L6 alone, and L9 after them when
 * the mastering display's primaries are known. */
typedef struct {
    AVDOVIMetadata metadata;
    AVDOVIRpuDataHeader header;
    AVDOVIDataMapping mapping;
    AVDOVIColorMetadata color;
    AVDOVIDmData ext[3];
} dovi_buffer;
_Static_assert(sizeof(dovi_buffer) <= DVVK_HDR10PLUS_DOVI_BYTES, "DVVK_HDR10PLUS_DOVI_BYTES");

/* L9's source_primary_index (dovi_tool's presets) of DVVK_PRIMARIES_*, -1: none */
static int l9_index(const dvvk_hdr10_static *hdr10, int unknown)
{
    switch (hdr10 ? hdr10->primaries : DVVK_PRIMARIES_UNKNOWN) {
    case DVVK_PRIMARIES_P3D65: return 0;
    case DVVK_PRIMARIES_BT709: return 1;
    case DVVK_PRIMARIES_BT2020: return 2;
    default: return unknown;
    }
}

/* The metadata of an HDR10 picture: a Profile 8.1 RPU with an identity
 * composer, L1 when the picture has one (l1: min, max, avg), L6 and L9
 * (primaries: its index, -1 none). */
static int write_dovi(const dvvk_hdr10_static *hdr10, const uint16_t *l1, int primaries, int scene_refresh,
                      void *out, size_t capacity, size_t *out_size, unsigned *source_pq)
{
    const unsigned blocks = (l1 ? 2 : 1) + (primaries >= 0);
    /* the size of this struct with that many blocks */
    const size_t align = _Alignof(dovi_buffer);
    *out_size = (offsetof(dovi_buffer, ext) + blocks * sizeof(AVDOVIDmData) + align - 1) / align * align;
    if (capacity < *out_size)
        return -3;
    /* the mastering display (unknown: 0.005 .. 1000 cd/m2) */
    double master_max = 1000, master_min = 0.005;
    uint16_t l6_max = 0, l6_min = 0, cll = 0, fall = 0;
    if (hdr10) {
        if (isfinite(hdr10->max_luminance) && hdr10->max_luminance >= 1 && hdr10->max_luminance <= 10000) {
            master_max = hdr10->max_luminance;
            l6_max = (uint16_t)lround(master_max);
        }
        if (isfinite(hdr10->min_luminance) && hdr10->min_luminance > 0 && hdr10->min_luminance < master_max &&
            hdr10->min_luminance <= 6.5535) {
            master_min = hdr10->min_luminance;
            l6_min = (uint16_t)lround(master_min * 10000);
        }
        cll = hdr10->max_cll;
        fall = hdr10->max_fall;
    }
    unsigned min_pq = pq_code(master_min), max_pq = pq_code(master_max);
    if (min_pq >= max_pq)
        min_pq = 0;

    dovi_buffer *b = out;
    memset(b, 0, *out_size);
    b->metadata.header_offset = offsetof(dovi_buffer, header);
    b->metadata.mapping_offset = offsetof(dovi_buffer, mapping);
    b->metadata.color_offset = offsetof(dovi_buffer, color);
    b->metadata.ext_block_offset = offsetof(dovi_buffer, ext);
    b->metadata.ext_block_size = sizeof(AVDOVIDmData);
    b->metadata.num_ext_blocks = (int)blocks;

    /* Profile 8.1's RPU header: BL 10-bit limited range, VDR 12-bit, no EL */
    AVDOVIRpuDataHeader *h = &b->header;
    h->rpu_type = 2;
    h->rpu_format = 18;
    h->vdr_rpu_profile = 1;
    h->coef_log2_denom = 23;
    h->vdr_rpu_normalized_idc = 1;
    h->bl_bit_depth = 10;
    h->el_bit_depth = 10;
    h->vdr_bit_depth = 12;
    h->disable_residual_flag = 1;

    /* the identity composer: each component y = x over 0..1023 */
    AVDOVIDataMapping *map = &b->mapping;
    for (unsigned c = 0; c < 3; c++) {
        AVDOVIReshapingCurve *curve = &map->curves[c];
        curve->num_pivots = 2;
        curve->pivots[0] = 0;
        curve->pivots[1] = 1023;
        curve->mapping_idc[0] = AV_DOVI_MAPPING_POLYNOMIAL;
        curve->poly_order[0] = 1;
        curve->poly_coef[0][0] = 0;
        curve->poly_coef[0][1] = (int64_t)1 << 23;
    }
    map->nlq_method_idc = AV_DOVI_NLQ_NONE;
    map->num_x_partitions = map->num_y_partitions = 1;

    /* Profile 8.1's colour: BT.2020 limited-range Y'CbCr -> PQ R'G'B',
     * BT.2020 -> LMS (dovi_tool's defaults, CB1's dvbridge_output_*) */
    static const int ycc[9] = {9574, 0, 13802, 9574, -1540, -5348, 9574, 17610, 0};
    static const int lms[9] = {7222, 8771, 390, 2654, 12430, 1300, 0, 422, 15962};
    AVDOVIColorMetadata *col = &b->color;
    col->dm_metadata_id = 0;
    col->scene_refresh_flag = scene_refresh != 0;
    for (unsigned i = 0; i < 9; i++) {
        col->ycc_to_rgb_matrix[i] = (AVRational){ycc[i], 8192};
        col->rgb_to_lms_matrix[i] = (AVRational){lms[i], 16384};
    }
    col->ycc_to_rgb_offset[0] = (AVRational){16777216, 1 << 28};
    col->ycc_to_rgb_offset[1] = col->ycc_to_rgb_offset[2] = (AVRational){134217728, 1 << 28};
    col->signal_eotf = 65535;
    col->signal_bit_depth = 12;
    col->signal_color_space = 0;
    col->signal_chroma_format = 0;
    col->signal_full_range_flag = 1;
    col->source_min_pq = (uint16_t)min_pq;
    col->source_max_pq = (uint16_t)max_pq;
    col->source_diagonal = 42;

    AVDOVIDmData *e = b->ext;
    if (l1) {
        e->level = 1;
        e->l1.min_pq = l1[0];
        e->l1.max_pq = l1[1];
        e->l1.avg_pq = l1[2];
        e++;
    }
    e->level = 6;
    e->l6.max_luminance = l6_max;
    e->l6.min_luminance = l6_min;
    e->l6.max_cll = cll;
    e->l6.max_fall = fall;
    e++;
    if (primaries >= 0) {
        /* with the block's RPU payload (ffmpeg-9900), as a parsed one has it:
         * the metadata path refuses an L9 without */
        e->level = 9;
        e->l9.source_primary_index = (uint8_t)primaries;
        e->dvbridge_raw_magic = 0x41424456;
        e->dvbridge_original_length = 1;
        e->dvbridge_original_bytes[0] = (uint8_t)primaries;
    }
    if (source_pq) {
        source_pq[0] = min_pq;
        source_pq[1] = max_pq;
    }
    return 0;
}

/* FFmpeg makes this side data only from a T.35 payload it has checked to be
 * ST 2094-40's (country 0xB5, provider 0x003C, oriented code 1, application
 * identifier 4: libavcodec/itut35.c, libavformat/matroskadec.c), but stock
 * FFmpeg leaves itu_t_t35_country_code 0. CB1's FFmpeg copies the 0xB5 in
 * (CB1 ffmpeg-9900-06-hdr10plus-country.patch), which CB1's code requires;
 * a 0 is that same checked header. */
static const AVDynamicHDRPlus *t35_header(const AVDynamicHDRPlus *m, AVDynamicHDRPlus *copy)
{
    if (!m || m->itu_t_t35_country_code)
        return m;
    *copy = *m;
    copy->itu_t_t35_country_code = 0xb5;
    return copy;
}

/* m with its distribution's highest percentile as each MaxSCL; 0 without one. */
static int percentile_peak(const AVDynamicHDRPlus *m, AVDynamicHDRPlus *copy)
{
    const AVHDRPlusColorTransformParams *w = &m->params[0];
    const unsigned n = w->num_distribution_maxrgb_percentiles;
    if (n < 1 || n > 15 || w->distribution_maxrgb[n - 1].percentile.num <= 0 ||
        w->distribution_maxrgb[n - 1].percentile.den <= 0)
        return 0;
    *copy = *m;
    for (unsigned c = 0; c < 3; c++)
        copy->params[0].maxscl[c] = w->distribution_maxrgb[n - 1].percentile;
    return 1;
}

int yb_hdr10plus_to_dovi(const void *hdr10plus, size_t size, const dvvk_hdr10_static *hdr10, const void *previous,
                         void *out, size_t capacity, size_t *out_size, dvvk_hdr10plus_dovi_info *info)
{
    if (!hdr10plus || size < sizeof(AVDynamicHDRPlus) || !out_size || (!out && capacity) ||
        (uintptr_t)out % _Alignof(dovi_buffer))
        return -1;
    AVDynamicHDRPlus source_copy, previous_copy;
    const AVDynamicHDRPlus *source = t35_header(hdr10plus, &source_copy);
    previous = t35_header(previous, &previous_copy);
    /* A single window without MaxSCL (0) has no peak for CB1's L1, which CB1
     * leaves to its image estimate. Many videos carry no MaxSCL in any
     * picture (their distribution alone describes them), and Kodi decides
     * on a title's first picture. The peak is then the distribution's
     * highest percentile (99.98 %), CB1's method otherwise; a picture
     * without that either (black) takes the video's static metadata, as an
     * HDR10 picture does (yb_hdr10_to_dovi). */
    struct cb1_hdr10plus_dovi_result result = {0};
    AVDynamicHDRPlus peak_copy;
    int measured = 1;
    switch (cb1_hdr10plus_dovi_describe(&result, source, NULL)) {
    case CB1_HDR10PLUS_DOVI_OK:
        break;
    case CB1_HDR10PLUS_DOVI_UNSUPPORTED:
        if (source->num_windows != 1)
            return -2;
        if (percentile_peak(source, &peak_copy) &&
            cb1_hdr10plus_dovi_describe(&result, &peak_copy, NULL) == CB1_HDR10PLUS_DOVI_OK) {
            result.source_fields &= ~(unsigned)CB1_HDR10PLUS_DOVI_MAX;
            result.estimated_fields |= CB1_HDR10PLUS_DOVI_MAX;
            break;
        }
        measured = 0;
        result = (struct cb1_hdr10plus_dovi_result){
            .untranslated_curve = source->params[0].tone_mapping_flag != 0,
            .untranslated_saturation = source->params[0].color_saturation_mapping_flag != 0};
        break;
    default:
        return -1;
    }
    const struct cb1_l1l3 *l = &result.metadata;
    const uint16_t l1[3] = {l->l1_min, l->l1_max, l->l1_avg};
    const int refresh = !previous || !cb1_hdr10plus_dovi_same_scene(previous, source);
    unsigned pq[2];
    int status = write_dovi(hdr10, measured ? l1 : NULL, l9_index(hdr10, -1), refresh, out, capacity, out_size, pq);
    if (status)
        return status;
    if (info) {
        *info = (dvvk_hdr10plus_dovi_info){
            .l1_min = l->l1_min, .l1_max = l->l1_max, .l1_avg = l->l1_avg,
            .source_min_pq = (uint16_t)pq[0], .source_max_pq = (uint16_t)pq[1],
            .source_fields = (uint8_t)result.source_fields, .estimated_fields = (uint8_t)result.estimated_fields,
            .untranslated_curve = result.untranslated_curve, .untranslated_saturation = result.untranslated_saturation,
            .scene_refresh = (uint8_t)refresh,
        };
    }
    return 0;
}

int yb_hdr10_to_dovi(const dvvk_hdr10_static *hdr10, void *out, size_t capacity, size_t *out_size)
{
    if (!out_size || (!out && capacity) || (uintptr_t)out % _Alignof(dovi_buffer))
        return -1;
    /* unknown primaries: BT.2020, the container's */
    return write_dovi(hdr10, NULL, l9_index(hdr10, 2), 0, out, capacity, out_size, NULL);
}

int yb_sdr_to_dovi(const dvvk_sdr_video *video, void *out, size_t capacity, size_t *out_size)
{
    if (!video || !out_size || (!out && capacity) || (uintptr_t)out % _Alignof(dovi_buffer) ||
        (video->depth != 8 && video->depth != 10) || video->full_range > 1)
        return -1;
    for (unsigned i = 0; i < 5; i++)
        if (video->reserved[i])
            return -1;
    double kr, kb;
    switch (video->matrix) {
    case DVVK_MATRIX_BT709: kr = 0.2126, kb = 0.0722; break;
    case DVVK_MATRIX_BT601: kr = 0.299, kb = 0.114; break;
    case DVVK_MATRIX_BT2020: kr = 0.2627, kb = 0.0593; break;
    default: return -1;
    }
    const size_t align = _Alignof(dovi_buffer);
    *out_size = (offsetof(dovi_buffer, ext) + align - 1) / align * align;
    if (capacity < *out_size)
        return -3;

    dovi_buffer *b = out;
    memset(b, 0, *out_size);
    b->metadata.header_offset = offsetof(dovi_buffer, header);
    b->metadata.mapping_offset = offsetof(dovi_buffer, mapping);
    b->metadata.color_offset = offsetof(dovi_buffer, color);
    b->metadata.ext_block_offset = offsetof(dovi_buffer, ext);
    b->metadata.ext_block_size = sizeof(AVDOVIDmData);

    /* a single layer at the samples' depth, its codes to 12 bits unchanged */
    AVDOVIRpuDataHeader *h = &b->header;
    h->rpu_type = 2;
    h->rpu_format = 18;
    h->vdr_rpu_profile = 1;
    h->coef_log2_denom = 23;
    h->vdr_rpu_normalized_idc = 1;
    h->bl_bit_depth = (uint8_t)video->depth;
    h->el_bit_depth = (uint8_t)video->depth;
    h->vdr_bit_depth = 12;
    h->disable_residual_flag = 1;
    AVDOVIDataMapping *map = &b->mapping;
    for (unsigned c = 0; c < 3; c++) {
        AVDOVIReshapingCurve *curve = &map->curves[c];
        curve->num_pivots = 2;
        curve->pivots[0] = 0;
        curve->pivots[1] = (uint16_t)((1u << video->depth) - 1);
        curve->mapping_idc[0] = AV_DOVI_MAPPING_POLYNOMIAL;
        curve->poly_order[0] = 1;
        curve->poly_coef[0][1] = (int64_t)1 << 23;
    }
    map->nlq_method_idc = AV_DOVI_NLQ_NONE;
    map->num_x_partitions = map->num_y_partitions = 1;

    /* The signal is the 12-bit code / 4095. Limited range: Y' = (code - 256)
     * / 3504, C' = (code - 2048) / 3584; full: (code - offset) / (4096 - the
     * code of one sample step). An offset is a whole 12-bit code (plan.c);
     * the planner's scaling of it (dv_map.c) moves neutral chroma by half a
     * 12-bit code, a fifteenth of an 8-bit output code at most. */
    const double ys = video->full_range ? 4095.0 / (4096 - (1u << (12 - video->depth))) : 4095.0 / 3504;
    const double cs = video->full_range ? ys : 4095.0 / 3584;
    const double kg = 1 - kr - kb;
    const double m[9] = {
        ys, 0, 2 * (1 - kr) * cs,
        ys, -2 * kb * (1 - kb) / kg * cs, -2 * kr * (1 - kr) / kg * cs,
        ys, 2 * (1 - kb) * cs, 0,
    };
    static const int lms[9] = {7222, 8771, 390, 2654, 12430, 1300, 0, 422, 15962};
    AVDOVIColorMetadata *col = &b->color;
    for (unsigned i = 0; i < 9; i++) {
        col->ycc_to_rgb_matrix[i] = (AVRational){(int)lround(m[i] * 8192), 8192};
        col->rgb_to_lms_matrix[i] = (AVRational){lms[i], 16384};
    }
    col->ycc_to_rgb_offset[0] = (AVRational){video->full_range ? 0 : 16777216, 1 << 28};
    col->ycc_to_rgb_offset[1] = col->ycc_to_rgb_offset[2] = (AVRational){134217728, 1 << 28};
    col->signal_eotf = 65535;
    col->signal_bit_depth = 12;
    col->signal_full_range_flag = 1;
    /* BT.1886's reference display, which the conversion does not read */
    col->source_min_pq = (uint16_t)pq_code(0.1);
    col->source_max_pq = (uint16_t)pq_code(100);
    col->source_diagonal = 42;
    return 0;
}
