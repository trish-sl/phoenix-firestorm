 * The block is a constant (16, as fsshadowdepthfit.cpp's BLOCK), so the loops have fixed bounds and
 * the texel reads of a block can all be in flight at once; reads past the edge of the level are
 * clamped onto its last row or column, which only repeats texels of the same view (the result is
 * the extremes over the whole view, so a texel counted twice changes nothing). With GLSL 4.00 the
 * depth buffer is read four texels at a time (textureGather): a quarter of the reads.
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public

#define FS_FIT_BLOCK 16
// sky depth reads as "nothing here": out of range for the min and the max
#ifdef REVERSE_Z
#define FS_FIT_SKY(d) ((d) <= 0.0)
#else
#define FS_FIT_SKY(d) ((d) >= 1.0)
#endif

    ivec2 base = ivec2(gl_FragCoord.xy) * FS_FIT_BLOCK;
    ivec2 last = fs_fit_src_size - ivec2(1);
#if __VERSION__ >= 400
    // each gather reads the 2x2 texels around the corner it is given (wrap and filter don't matter: the
    // corner is clamped to inside the level, so the four are texels of it)
    vec2 inv_size = 1.0 / vec2(fs_fit_src_size);
    for (int y = 0; y < FS_FIT_BLOCK; y += 2)
        for (int x = 0; x < FS_FIT_BLOCK; x += 2)
            ivec2 p = min(base + ivec2(x, y), max(last - ivec2(1), ivec2(0)));
            vec4 d = textureGather(depthMap, (vec2(p) + vec2(1.0)) * inv_size, 0);
            for (int i = 0; i < 4; ++i)
            {
                if (!FS_FIT_SKY(d[i]))
                {
                    lo = min(lo, d[i]);
                    hi = max(hi, d[i]);
                }
            }
        }
    }
    for (int y = 0; y < FS_FIT_BLOCK; ++y)
    {
        for (int x = 0; x < FS_FIT_BLOCK; ++x)
        {
            float d = texelFetch(depthMap, min(base + ivec2(x, y), last), 0).r;
            if (!FS_FIT_SKY(d))
#endif
    ivec2 base = ivec2(gl_FragCoord.xy) * FS_FIT_BLOCK;
    ivec2 last = fs_fit_src_size - ivec2(1);
    for (int y = 0; y < FS_FIT_BLOCK; ++y)
        for (int x = 0; x < FS_FIT_BLOCK; ++x)
            vec2 s = texelFetch(diffuseRect, min(base + ivec2(x, y), last), 0).rg;
