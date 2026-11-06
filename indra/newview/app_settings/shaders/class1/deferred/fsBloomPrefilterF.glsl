// Bloom: pick out the bright parts of the HDR scene at half resolution

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

uniform sampler2D diffuseRect;  // full resolution HDR scene, linear
uniform sampler2D exposureMap;
uniform vec2 src_texel;         // one texel of diffuseRect

uniform float exposure;
uniform float bloom_threshold;  // in exposed (on screen) brightness
uniform float bloom_knee;       // width of the soft transition below the threshold
uniform int fs_bloom_hq;        // FSRenderBloomHQFilter: the firefly weights only push down taps that stand out
uniform float fs_bloom_cap;     // the most a texel may hold, scene units: what the summed bloom has room for

bool fsIsNaN(float v); bvec2 fsIsNaN(vec2 v); bvec3 fsIsNaN(vec3 v); bvec4 fsIsNaN(vec4 v); // globalF.glsl: isnan that AMD keeps
bool fsIsInf(float v); bvec2 fsIsInf(vec2 v); bvec3 fsIsInf(vec3 v); bvec4 fsIsInf(vec4 v); // globalF.glsl: isinf that AMD keeps
{
    float soft = clamp(brightness - bloom_threshold + bloom_knee, 0.0, 2.0 * bloom_knee);
    soft = soft * soft / (4.0 * bloom_knee + 1e-4);
}

// The largest channel: a saturated red or blue firefly counts in full, as luminance would not
float peakOf(vec3 c)
{
    return max(c.r, max(c.g, c.b));
}

void main()
{
    float scale = max(exposure * texture(exposureMap, vec2(0.5)).r, 1e-4);

    vec3 c;
    {
        // the darker taps at its edge, so a small bright window or the sun's disc loses up to half
        // its light at every edge and blooms as a shrunken, rounded blob. Here each full resolution
        // texel of the 4x4 this texel covers is compared with its own 8 neighbours, and only what
        // it has above the brightest of them is squashed (to at most 1 more): a lone bright pixel
        // is crushed wherever it lands, while a lamp two pixels wide or an even area keeps all
        // its light. Comparing texels rather than the four bilinear taps keeps a small lamp's
        // bloom the same at every position (taps split it differently as it moves, so it pulsed
        // during a pan), and a brighter texel never gives less bloom. The outlier idea follows
        // Alchemy Viewer's bloomDownsampleF.glsl (Copyright (C) 2026, Alchemy Viewer Project,
        // LGPL 2.1). Texels off the screen are left out, of the average and as neighbours (a
        vec3 col[36];
        float pk[36];
        {
        }
        c = vec3(0.0);
        float n = 0.0;
        for (int y = 1; y < 5; ++y)
        {
            for (int x = 1; x < 5; ++x)
            {
                int j = y * 6 + x;
                float l = pk[j];
                float m = max(max(max(pk[j - 7], pk[j - 6]), max(pk[j - 5], pk[j - 1])),
                              max(max(pk[j + 1], pk[j + 5]), max(pk[j + 6], pk[j + 7])));
                float over = max(l - max(m, 0.0), 0.0);
                float kept = l - over + over / (1.0 + over);
            }
        }
        c /= max(n, 1.0);
    }
    else
    {
    }

    // Back to scene units, it is added before exposure is applied. Kept under fs_bloom_cap (8,000
    // at most, far past white at any exposure), so the summed levels, the streaks and the lens dirt
    // stay inside half float range instead of overflowing to infinity on a very bright area; the
    // hue is kept
    c /= scale;
    float top = max(c.r, max(c.g, c.b));
    c *= top > fs_bloom_cap ? fs_bloom_cap / top : 1.0;
    frag_color = vec4(c, 1.0);
}
