#version 460
// The lean pass (DVVK_FRAME_LEAN): an SDR video to an SDR display in one
// fragment pass into the output image, a fragment a canvas pixel. The
// decoded planes are sampled by the hardware's bilinear filter: luma at the
// pixel's centre, 4:2:0 chroma at the same point with its siting (left, or
// top-left). The codes then take the same map as the compute pack's SDR
// video (MAP_SDR 3: the matrix, the display's codes, the dither ranks, the
// stream's black exact). dvvk-map-test --lean is the CPU's model of it.
layout(binding = 0) uniform sampler2D luma;
layout(binding = 1) uniform sampler2D chroma;
#define MAP_PARAMS_BINDING 2
#include "dv_map.glsl"
layout(binding = 3, std430) readonly buffer Ranks { uint ranks[]; };   // dvvk_map_tables' dither pattern
layout(push_constant) uniform Push {
    ivec4 placement;   // the picture's rectangle in the canvas: x, y, w, h
    ivec4 area;        // the film's area in the canvas: x0, y0, x1, y1
    vec2 scale;        // the picture's pixels a canvas pixel
    float code_scale;  // a sampled value to its 12-bit code
    uint top_left;     // chroma sited top left (else left)
};
layout(location = 0) out vec4 frag;

void main()
{
    ivec2 px = ivec2(gl_FragCoord.xy);
    vec3 c = vec3(mp.black_out.xyz);
    if (all(greaterThanEqual(px, max(placement.xy, area.xy))) &&
        all(lessThan(px, min(placement.xy + placement.zw, area.zw)))) {
        vec2 size = vec2(textureSize(luma, 0));
        vec2 p = (vec2(px - placement.xy) + 0.5) * scale;
        // chroma sample i is centred on luma 2i + 0.5 across, 2i + 1 down
        // (2i + 0.5 top-left sited)
        vec2 q = vec2(p.x * 0.5 + 0.25, p.y * 0.5 + (top_left != 0u ? 0.25 : 0.0));
        vec3 codes = vec3(textureLod(luma, p / size, 0.0).r, textureLod(chroma, 2.0 * q / size, 0.0).rg) * code_scale;
        if (any(greaterThanEqual(abs(codes - vec3(mp.black_in.xyz)), vec3(0.25))))
            c = mp.out_code.x * map_nonlinear(codes) + mp.out_code.y;
    }
    uvec2 at = uvec2(px) & 63u;
    float bias = (mp.flags & 16u) != 0u ? float(ranks[at.y * 64u + at.x]) * (1.0 / 4096.0) : 0.5;
    frag = vec4(floor(c + bias) * (1.0 / 255.0), 1.0);
}
