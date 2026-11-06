/**
 * @file postDeferredTonemap.glsl
 *
 * $LicenseInfo:firstyear=2024&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2024, Linden Research, Inc.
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
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

uniform sampler2D diffuseRect;

in vec2 vary_fragcoord;

#ifdef GAMMA_CORRECT
uniform float gamma;
#endif

vec3 linear_to_srgb(vec3 cl);
vec3 toneMap(vec3 color);

vec3 clampHDRRange(vec3 color);

#ifdef GAMMA_CORRECT
vec3 legacyGamma(vec3 color)
{
    vec3 c = 1. - clamp(color, vec3(0.), vec3(1.));
    c = 1. - pow(c, vec3(gamma)); // s/b inverted already CPU-side

    return c;
}
#endif

void main()
{
    //this is the one of the rare spots where diffuseRect contains linear color values (not sRGB)
    vec4 diff = texture(diffuseRect, vary_fragcoord);
    bool fs_display_encoded = false; // <FS:Trish/> diff.rgb already sRGB encoded (the grading below)
    // <FS:Trish> A pixel that overflowed half float (additive light, glow) holds Inf: the tone curves gave NaN
    // for it and the clamp made it black, a dark speck in the brightest spot. As the brightest value instead,
    // and NaN as black
    diff.rgb = mix(min(diff.rgb, vec3(65504.0)), vec3(0.0), fsIsNaN(diff.rgb));
    // </FS:Trish>

#ifndef NO_POST
    }
    // </FS:Trish>

    if (bloom_strength > 0.0)
    {
        // The chain sums every level, so divide by their count for the average blur. It holds
        // only what passed the threshold, so it adds light around bright areas.
        vec3 bloom = texture(bloomMap, vary_fragcoord).rgb / max(bloom_levels, 1.0);
        diff.rgb += bloom * bloom_strength;
    if (grade_enabled != 0)
    {
        diff.rgb = max(grade_white_balance * diff.rgb, vec3(0.0));
    }

    diff.rgb = toneMap(diff.rgb);
        // <FS:Trish> The gamma corrected programs encode to sRGB just below: stay encoded instead of
        // decoding and encoding again (six pow per pixel)
#ifdef GAMMA_CORRECT
        diff.rgb = gradeDisplay(linear_to_srgb(diff.rgb));
        fs_display_encoded = true;
#else
#endif
        // </FS:Trish>
#else
    diff.rgb = clamp(diff.rgb, vec3(0.0), vec3(1.0));
#endif

#ifdef GAMMA_CORRECT
    // <FS:Trish> Unless the grading left it encoded
    //diff.rgb = linear_to_srgb(diff.rgb);
    if (!fs_display_encoded)
    {
        diff.rgb = linear_to_srgb(diff.rgb);
    }
    // </FS:Trish>

#ifdef LEGACY_GAMMA
    diff.rgb = legacyGamma(diff.rgb);
#endif

#endif

    diff.rgb = clamp(diff.rgb, vec3(0.0), vec3(1.0)); // We should always be 0-1 past this point

    //debugExposure(diff.rgb);
    frag_color = diff;
}

