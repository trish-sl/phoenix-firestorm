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

bool fsIsInf(float v); bvec2 fsIsInf(vec2 v); bvec3 fsIsInf(vec3 v); bvec4 fsIsInf(vec4 v); // globalF.glsl: isinf that AMD keeps
// </FS:Trish>

vec3 linear_to_srgb(vec3 cl);
vec3 srgb_to_linear(vec3 cs);
vec3 toneMap(vec3 color);

vec3 clampHDRRange(vec3 color);

#ifdef GAMMA_CORRECT
vec3 fsDeband(vec3 c); // fsDebandF.glsl
#endif

#ifndef NO_POST
// Bloom, the summed levels of the bloom chain, added before exposure
uniform sampler2D bloomMap;
uniform float bloom_strength;   // 0 = off
uniform float bloom_levels;

// Colour grading
uniform int grade_enabled;
uniform mat3 grade_white_balance;   // linear, applied to the scene before exposure
uniform float grade_lift;
uniform float grade_gamma;
uniform float grade_gain;
uniform float grade_contrast;
uniform float grade_saturation;
uniform float grade_vibrance;
uniform vec3 grade_shadow_tint;
uniform vec3 grade_highlight_tint;
uniform float grade_split_balance;
uniform sampler2D altDiffuseMap;    // lookup table, size*size wide and size high
uniform float grade_lut_size;       // 0 = none
uniform float grade_lut_strength;

float gradeLuma(vec3 c)
{
    return dot(c, vec3(0.2126, 0.7152, 0.0722));
}

// The lookup table stores one size x size slice per blue step, side by side: red across a slice,
// green up it. Two bilinear reads in the neighbouring blue slices, blended.
vec3 applyLut(vec3 c)
{
    float n = grade_lut_size;
    c = clamp(c, 0.0, 1.0);
    float blue = c.b * (n - 1.0);
    float b0 = floor(blue);
    float b1 = min(b0 + 1.0, n - 1.0);
    vec2 uv = vec2((c.r * (n - 1.0) + 0.5) / (n * n), (c.g * (n - 1.0) + 0.5) / n);
    vec3 s0 = texture(altDiffuseMap, uv + vec2(b0 / n, 0.0)).rgb;
    vec3 s1 = texture(altDiffuseMap, uv + vec2(b1 / n, 0.0)).rgb;
    return mix(s0, s1, blue - b0);
}

// Display referred grading on gamma encoded colour, where the controls behave the way they do
// in photo editors
vec3 gradeDisplay(vec3 s)
{
    // Lift raises the blacks without moving white, gain scales toward white, gamma bends the
    // midtones in between
    s = s * grade_gain + grade_lift * (1.0 - s);
    s = pow(max(s, vec3(0.0)), vec3(1.0 / max(grade_gamma, 0.01)));

    s = (s - 0.5) * grade_contrast + 0.5;

    float luma = gradeLuma(s);
    s = mix(vec3(luma), s, grade_saturation);

    // Vibrance saturates muted colours more than ones that are already strong
    float chroma = max(s.r, max(s.g, s.b)) - min(s.r, min(s.g, s.b));
    s = mix(vec3(luma), s, 1.0 + grade_vibrance * (1.0 - clamp(chroma, 0.0, 1.0)));

    // Split toning: shadows and highlights each take their own tint, white leaves them alone
    float highlight = smoothstep(0.0, 1.0, clamp(luma + grade_split_balance, 0.0, 1.0));
    s *= mix(grade_shadow_tint, grade_highlight_tint, highlight);

    s = clamp(s, 0.0, 1.0);

    if (grade_lut_size > 1.0)
    {
        s = mix(s, applyLut(s), grade_lut_strength);
    }
    return s;
}
#endif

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

    if (grade_enabled != 0)
    {
        // <FS:Trish> The gamma corrected programs encode to sRGB just below: stay encoded instead of
        // decoding and encoding again (six pow per pixel)
#ifdef GAMMA_CORRECT
        diff.rgb = gradeDisplay(linear_to_srgb(diff.rgb));
        fs_display_encoded = true;
#else
        diff.rgb = srgb_to_linear(gradeDisplay(linear_to_srgb(diff.rgb)));
#endif
        // </FS:Trish>
    }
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

#ifdef GAMMA_CORRECT
    diff.rgb = fsDeband(diff.rgb); // before the write to the 8 bit post buffer
#endif

    //debugExposure(diff.rgb);
    frag_color = diff;
}

