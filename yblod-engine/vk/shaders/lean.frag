#version 460
// The lean pass (DVVK_FRAME_LEAN): a video to a display of its own kind in
// one fragment pass into the output image, a fragment a canvas pixel. The
// decoded planes are sampled by the hardware's bilinear filter: luma at the
// pixel's centre, 4:2:0 chroma at the same point with its siting (left, or
// top-left). An SDR video's codes then take the same map as the compute
// pack's SDR video (MAP_SDR 3: the matrix, the display's codes, the dither
// ranks, the stream's black exact). An HDR10 video's (hdr10 1) are carried
// as they are in the tunnel's 4:2:2 word: a pixel's own luma and its pair's
// chroma sample, taken at the even pixel (Cb there, Cr on the odd one). The
// shell's layer (gui bit 0) goes over the picture as the pack blends it:
// HDR10's in 12-bit codes (blend_luma, blend_chroma's 1-2-1 about the even
// pixel), SDR's as premultiplied sRGB over the display's codes, before the
// dither. Once the engine has scanned the layer (gui bit 2), it is read only
// in the 32x32 tiles cb1_tiles.comp found occupied. dvvk-map-test --lean is
// the CPU's model of it.
layout(binding = 0) uniform sampler2D luma;
layout(binding = 1) uniform sampler2D chroma;
#define MAP_PARAMS_BINDING 2
#include "dv_map.glsl"
layout(binding = 3, std430) readonly buffer Ranks { uint ranks[]; };   // dvvk_map_tables' dither pattern
layout(binding = 4) uniform sampler2D shell;   // the shell's layer, the canvas's size
layout(binding = 5, std430) readonly buffer Coeff { float coeff[]; };   // HDR10: the plan's gui_coeff
#include "overlay_colour.glsl"
layout(binding = 6, std430) readonly buffer Tiles { uint occupied; uint pad[3]; uint tiles[]; };   // cb1_tiles.comp's
layout(push_constant) uniform Push {
    ivec4 placement;   // the picture's rectangle in the canvas: x, y, w, h
    ivec4 area;        // the film's area in the canvas: x0, y0, x1, y1
    vec2 scale;        // the picture's pixels a canvas pixel
    float code_scale;  // a sampled value to its 12-bit code
    uint top_left;     // chroma sited top left (else left)
    uvec4 black;       // HDR10: the stream's black codes (Y, Cb, Cr)
    uint hdr10;
    uint gui;          // bit 0: the shell's layer; 1: its rows bottom first; 2: tiles maps it
};
layout(location = 0) out vec4 frag;

// The layer's pixel (x clamped to the canvas) as overlay_prepare reads it:
// premultiplied 8-bit sRGB.
uvec4 layer_rgba(int x, int y)
{
    ivec2 size = textureSize(shell, 0);
    vec4 v = texelFetch(shell, ivec2(clamp(x, 0, size.x - 1), (gui & 2u) != 0u ? size.y - 1 - y : y), 0);
    uvec4 b = uvec4(round(clamp(v, 0.0, 1.0) * 255.0));
    return uvec4(min(b.rgb, uvec3(b.a)), b.a);
}

// Whether the layer's 32x32 tile at (x, y), in output rows, has no alpha.
bool tile_empty(int x, int y)
{
    return (gui & 4u) != 0u && tiles[(y >> 5) * ((textureSize(shell, 0).x + 31) >> 5) + (x >> 5)] == 0u;
}

// HDR10: the layer's pixel in the output's 12-bit codes, its coverage in w
// (zero where transparent).
vec4 layer_codes(int x, int y)
{
    vec4 c;
    return overlay_source_colour(layer_rgba(x, y), c) ? c : vec4(0.0);
}

uint blend_luma(uint yy, vec4 g)
{
    precise float v = fma(float(yy), 1.0 - g.w, g.x * g.w) + 0.5;
    return uint(floor(v));
}

uint blend_chroma(uint c, bool odd, vec4 l, vec4 m, vec4 r)
{
    precise float coverage = (l.w + 2.0 * m.w + r.w) * 0.25;
    if (!(coverage > 0.0))
        return c;
    float lc = odd ? l.z : l.y, mc = odd ? m.z : m.y, rc = odd ? r.z : r.y;
    precise float contribution = fma(rc, r.w, fma(lc, l.w, (2.0 * mc) * m.w));
    precise float v = fma(float(c), 1.0 - coverage, contribution * 0.25) + 0.5;
    return uint(floor(v));
}

void main()
{
    ivec2 px = ivec2(gl_FragCoord.xy);
    bool shown = all(greaterThanEqual(px, max(placement.xy, area.xy))) &&
                 all(lessThan(px, min(placement.xy + placement.zw, area.zw)));
    vec2 size = vec2(textureSize(luma, 0));
    vec2 p = (vec2(px - placement.xy) + 0.5) * scale;
    if (hdr10 != 0u) {
        bool odd = (px.x & 1) != 0;
        int even = px.x & ~1;
        uvec2 v = uvec2(black.x, odd ? black.z : black.y);
        if (shown) {
            // chroma sample i is centred on luma 2i + 0.5 across, 2i + 1 down
            // (2i + 0.5 top-left sited)
            float pe = (float(even - placement.x) + 0.5) * scale.x;
            vec2 q = vec2(pe * 0.5 + 0.25, p.y * 0.5 + (top_left != 0u ? 0.25 : 0.0));
            vec2 c = textureLod(chroma, 2.0 * q / size, 0.0).rg;
            v = uvec2(floor(vec2(textureLod(luma, p / size, 0.0).r, odd ? c.g : c.r) * code_scale + 0.5));
        }
        // a pair's left neighbour is in the tile before at the tile's start
        if ((gui & 1u) != 0u && !(tile_empty(even, px.y) && ((even & 31) != 0 || even == 0 || tile_empty(even - 1, px.y)))) {
            vec4 l = layer_codes(even - 1, px.y), m = layer_codes(even, px.y), r = layer_codes(even + 1, px.y);
            vec4 g = odd ? r : m;
            if (g.w > 0.0)
                v.x = blend_luma(v.x, g);
            v.y = blend_chroma(v.y, odd, l, m, r);
        }
        // the tunnel's word: R = C >> 4, G = Y >> 4, B = C's and Y's low bits
        frag = vec4(v.y >> 4, v.x >> 4, (v.y & 15u) << 4 | (v.x & 15u), 255u) * (1.0 / 255.0);
        return;
    }
    vec3 c = vec3(mp.black_out.xyz);
    if (shown) {
        vec2 q = vec2(p.x * 0.5 + 0.25, p.y * 0.5 + (top_left != 0u ? 0.25 : 0.0));
        vec3 codes = vec3(textureLod(luma, p / size, 0.0).r, textureLod(chroma, 2.0 * q / size, 0.0).rg) * code_scale;
        if (any(greaterThanEqual(abs(codes - vec3(mp.black_in.xyz)), vec3(0.25))))
            c = mp.out_code.x * map_nonlinear(codes) + mp.out_code.y;
    }
    if ((gui & 1u) != 0u && !tile_empty(px.x, px.y)) {
        // premultiplied sRGB over the display's codes
        vec4 g = vec4(layer_rgba(px.x, px.y)) * (1.0 / 255.0);
        if (g.a > 0.0)
            c = (mp.out_code.x * g.rgb + mp.out_code.y * g.a) + (1.0 - g.a) * c;
    }
    uvec2 at = uvec2(px) & 63u;
    float bias = (mp.flags & 16u) != 0u ? float(ranks[at.y * 64u + at.x]) * (1.0 / 4096.0) : 0.5;
    frag = vec4(floor(c + bias) * (1.0 / 255.0), 1.0);
}
