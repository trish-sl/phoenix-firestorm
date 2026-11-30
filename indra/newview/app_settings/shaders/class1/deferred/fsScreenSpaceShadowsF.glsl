/**
 * @file fsScreenSpaceShadowsF.glsl
 * @brief FSRenderScreenSpaceShadows: the screen-space sun shadow multiplied into the light map's sun channel
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, The Phoenix Firestorm Project, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * The Phoenix Firestorm Project, Inc., 1831 Oakwood Drive, Fairmont, Minnesota 56031-3225 USA
 * http://www.firestormviewer.org
 * $/LicenseInfo$
 */

/*[EXTRA_CODE_HERE]*/

// Drawn over the light map with a multiplying blend (destination times source): the output is (visibility, 1, 1, 1),
// so only the red channel, the sun (or moon) shadow, changes; the ambient occlusion and the two projector shadows
// keep their values.
//
// Without FS_SSS_MARCH it reads the visibility the compute pass wrote (fsScreenSpaceShadowsC.glsl, OpenGL 4.3).
// With it, for drivers without compute shaders, each pixel marches its own ray here, at one pixel per step for up
// to FS_SSS_MARCH_STEPS steps, reading the depth directly (the same test, without the shared reads).

out vec4 frag_color;

#ifdef FS_SSS_MARCH

#define FS_SSS_MARCH_STEPS 32

uniform ivec2 fs_sss_size;
uniform vec4 fs_sss_params;
float fsSSSDistanceAt(ivec2 p);                                          // fsScreenSpaceShadowsUtil.glsl
bool fsSSSRay(ivec2 px, float dist, out vec4 clip_start, out vec4 clip_end);
float fsSSSOcclusion(float ray, float scene, float along);

float fsSSSMarch(ivec2 px)
{
    vec4 c0;
    vec4 c1;
    if (!fsSSSRay(px, fsSSSDistanceAt(px), c0, c1))
    {
        return 1.0;
    }
    vec2 s0 = (c0.xy / c0.w * 0.5 + 0.5) * vec2(fs_sss_size);
    vec2 s1 = (c1.xy / c1.w * 0.5 + 0.5) * vec2(fs_sss_size);
    vec2 d = s1 - s0;
    float span = max(abs(d.x), abs(d.y));   // the ray's length on screen, in steps of one pixel along its major axis
    if (span < 1.0)
    {
        return 1.0;
    }
    vec2 step_px = d / span;
    float inv0 = 1.0 / c0.w;
    float inv1 = 1.0 / c1.w;
    int steps = int(min(span, float(FS_SSS_MARCH_STEPS)));
    float shadow = 0.0;
    for (int k = 1; k <= FS_SSS_MARCH_STEPS; ++k)
    {
        if (k > steps)
        {
            break;
        }
        float f = float(k) / span;
        float ray = 1.0 / mix(inv0, inv1, f);
        float scene = fsSSSDistanceAt(ivec2(floor(s0 + step_px * float(k))));
        float along = max(f, float(k) / float(FS_SSS_MARCH_STEPS));
        shadow = max(shadow, fsSSSOcclusion(ray, scene, along));
        if (shadow >= 0.999)
        {
            break;
        }
    }
    return 1.0 - shadow * clamp(fs_sss_params.z, 0.0, 1.0);
}

#else

uniform sampler2D diffuseRect;      // the compute pass's visibility (R8)

#endif

void main()
{
    ivec2 px = ivec2(gl_FragCoord.xy);
#ifdef FS_SSS_MARCH
    float visibility = fsSSSMarch(px);
#else
    float visibility = texelFetch(diffuseRect, px, 0).r;
#endif
    frag_color = vec4(visibility, 1.0, 1.0, 1.0);
}
