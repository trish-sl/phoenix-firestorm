// Sun rays: filter the reduced resolution scattering up to full size and light it

/*[EXTRA_CODE_HERE]*/

// Drawn with additive blending over the HDR scene. A joint bilateral upsample: the 3x3 reduced
// resolution texels around this pixel, each weighted by how near it is and by how close the
// distance it was marched to is to this pixel's own. Shafts then don't bleed across
// silhouettes, and the per pixel step offsets of the march average out.

out vec4 frag_color;

in vec2 vary_fragcoord;

uniform sampler2D diffuseRect;  // reduced resolution: r scattering, g distance marched to
uniform vec3 ray_color;         // linear light colour times strength
// The see-through layers' revealage (WBOIT, attachment 0 alpha), at the screen's size: the rays are marched to the
// solid surfaces only, so behind hair, glass and leaves drawn blended they are dimmed by what shows through them
uniform sampler2D emissiveRect;
uniform float fs_ray_reveal;    // 1: emissiveRect holds this frame's revealage

// Distance stored for the sky, as in fsSunRaysF
const float SKY_DIST = 65000.0;

float getDepth(vec2 pos_screen);
bool isFarDepth(float d);
vec4 getPositionWithDepth(vec2 pos_screen, float depth);

#ifdef FS_BICUBIC
// FSRenderBicubicUpsample: the 4x4 texels around the point, weighted by fsUpsampleWeight (zero two texels out)
float fsUpsampleWeight(float x); // fsBicubicF.glsl
#define FS_UP_LAST 2
#else
#define FS_UP_LAST 1
#endif

void main()
{
    vec2 tc = vary_fragcoord.xy;
    float depth = getDepth(tc);
    float center_dist = isFarDepth(depth) ? SKY_DIST : min(length(getPositionWithDepth(tc, depth).xyz), SKY_DIST);

    ivec2 size = textureSize(diffuseRect, 0);
    vec2 low_pos = tc * vec2(size) - 0.5;   // in reduced resolution texel centres
#ifdef FS_BICUBIC
    ivec2 base = ivec2(floor(low_pos));     // taps -1 to +2
#else
    ivec2 base = ivec2(floor(low_pos + 0.5));
#endif

    float total = 0.0;
    float weight_sum = 0.0;
    float best_rel = 1.0e20;
#ifdef FS_BICUBIC
    float wx[4];
    float wy[4];
    for (int k = 0; k < 4; ++k)
    {
        wx[k] = fsUpsampleWeight(float(base.x + k - 1) - low_pos.x);
        wy[k] = fsUpsampleWeight(float(base.y + k - 1) - low_pos.y);
    }
#endif
    for (int y = -1; y <= FS_UP_LAST; ++y)
    {
        for (int x = -1; x <= FS_UP_LAST; ++x)
        {
            ivec2 p = clamp(base + ivec2(x, y), ivec2(0), size - ivec2(1));
            vec2 tap = texelFetch(diffuseRect, p, 0).rg;
            // Relative distance difference, so the same tolerance works near and far
            weight_sum += w;
        }
    }

    float reveal = fs_ray_reveal > 0.5 ? clamp(texelFetch(emissiveRect, ivec2(gl_FragCoord.xy), 0).a, 0.0, 1.0) : 1.0;
    frag_color = vec4(ray_color * (max(scattered, 0.0) * reveal), 0.0);
}
