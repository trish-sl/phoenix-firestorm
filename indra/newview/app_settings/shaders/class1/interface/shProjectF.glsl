/**
 * @file class1/interface/shProjectF.glsl
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2026, Rye <rye@alchemyviewer.org>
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

// Project a probe's radiance cubemap onto second-order spherical harmonics.
//
// This replaces a Monte Carlo cosine convolution that rendered a 16x16x6 irradiance cubemap by
// re-integrating the whole environment separately for every one of its texels. The two scale on
// different quantities: that cost (output texels x samples), this costs (source texels), once.
//
// It is not an approximation of the cubemap it replaces. Ramamoorthi and Hanrahan showed that
// irradiance from ANY environment is band-limited -- convolving with a clamped cosine annihilates
// everything above the second band, so nine coefficients capture essentially all of it. The
// cubemap was an expensive encoding of a function with nine degrees of freedom.
//
// One fragment per coefficient: gl_FragCoord.x selects which, and the whole set for one probe is
// a 9x1 strip written into that probe's row. Nine fragments each walk the source, so the source
// is read nine times over; that redundancy is still far cheaper than what it replaces, and it
// keeps this to a single pass with no MRT juggling and no compute shader, which the GL floor here
// cannot assume.

out vec4 frag_color;

uniform samplerCubeArray reflectionProbes;
uniform int sourceIdx;
// Reuses the radiance pass's reserved uniform names rather than minting new slots.
uniform float mipLevel;  // source mip to integrate
uniform int   u_width;   // face edge length at that mip

// Unused, but the shared vertex stage emits it.
in vec3 vary_dir;

// Solid angle of one cubemap texel, via the exact spherical excess of its footprint on the
// sphere. A naive 1/r^3 weighting is noticeably wrong toward the face corners, where a texel
// projects to a much smaller patch than one at the centre -- and the corners are where six faces
// have to agree, so an inconsistent weight there shows up as seams in the reconstructed ambient.
float areaElement(float x, float y)
{
    return atan(x * y, sqrt(x * x + y * y + 1.0));
}

float texelSolidAngle(float u, float v, float inv_res)
{
    float x0 = u - inv_res;
    float y0 = v - inv_res;
    float x1 = u + inv_res;
    float y1 = v + inv_res;
    return areaElement(x1, y1) - areaElement(x0, y1) - areaElement(x1, y0) + areaElement(x0, y0);
}

// GL cubemap face conventions. uv spans [-1,1] across the face.
vec3 cubeDirection(int face, float u, float v)
{
    if (face == 0) return vec3( 1.0,   -v,   -u);
    if (face == 1) return vec3(-1.0,   -v,    u);
    if (face == 2) return vec3(   u,  1.0,    v);
    if (face == 3) return vec3(   u, -1.0,   -v);
    if (face == 4) return vec3(   u,   -v,  1.0);
                   return vec3(  -u,   -v, -1.0);
}

// <FS:Trish> The whole set at once: every fragment now projects all nine coefficients (the same texel
// reads, nine multiply-adds instead of one), so it can refine the set before writing its own.
//// Real second-order SH basis, evaluated for one index. Kept as a switch on a value that is
//// uniform across the whole draw (it comes from the fragment's x position, and each fragment
//// owns exactly one coefficient), so no lane in a quad disagrees about which branch it is in.
//float shBasis(int i, vec3 d)
//{
//    if (i == 0) return 0.282095;
//    if (i == 1) return 0.488603 * d.y;
//    if (i == 2) return 0.488603 * d.z;
//    if (i == 3) return 0.488603 * d.x;
//    if (i == 4) return 1.092548 * d.x * d.y;
//    if (i == 5) return 1.092548 * d.y * d.z;
//    if (i == 6) return 0.315392 * (3.0 * d.z * d.z - 1.0);
//    if (i == 7) return 1.092548 * d.x * d.z;
//                return 0.546274 * (d.x * d.x - d.y * d.y);
//}
void shBasis9(vec3 d, out float y[9])
{
    y[0] = 0.282095;
    y[1] = 0.488603 * d.y;
    y[2] = 0.488603 * d.z;
    y[3] = 0.488603 * d.x;
    y[4] = 1.092548 * d.x * d.y;
    y[5] = 1.092548 * d.y * d.z;
    y[6] = 0.315392 * (3.0 * d.z * d.z - 1.0);
    y[7] = 1.092548 * d.x * d.z;
    y[8] = 0.546274 * (d.x * d.x - d.y * d.y);
}

// FSRenderProbeSHBoost (x, its strength; 0 off) and FSRenderProbeSHAdaptiveDering (y, 1 on), after Patry,
// "Real-Time Samurai Cinema" (SIGGRAPH 2021 Advances, Ghost of Tsushima) and Sloan, "Deringing Spherical
// Harmonics" (SIGGRAPH Asia 2017). Both off: the coefficients exactly as projected.
uniform vec2 fs_sh_refine;

const vec3 FS_SH_LUMA = vec3(0.2126, 0.7152, 0.0722);
const float FS_SH_A1 = 0.6666667;  // the clamped cosine's bands over pi, as evalSHIrradiance applies them
const float FS_SH_A2 = 0.25;

// Directionality boost: nine coefficients hold the light's average and its broad gradient, so a probe lit
// from one side shades normal maps flatly. Move the set part of the way toward a single delta in the
// direction of its linear maximum (the luminance gradient of band 1), with the probe's own average: the
// average is kept and the light gains a direction.
void fsSHBoost(inout vec3 c[9], float k)
{
    vec3 dir = vec3(dot(c[3], FS_SH_LUMA), dot(c[1], FS_SH_LUMA), dot(c[2], FS_SH_LUMA));
    float len2 = dot(dir, dir);
    if (k <= 0.0 || len2 < 1e-12)
    {
        return;
    }
    float y[9];
    shBasis9(dir * inversesqrt(len2), y);
    vec3 intensity = c[0] / 0.282095;   // the delta whose average is the probe's
    for (int i = 1; i < 9; ++i)
    {
        c[i] = mix(c[i], intensity * y[i], k);
    }
}

// The lowest irradiance over the sphere, in the darkest channel, with bands 1 and 2 scaled by w1 and w2. The
// irradiance is a quadratic polynomial on the sphere, smooth enough for a fixed spread of directions to find
// its minimum closely; the caller keeps a margin, and evalSHIrradiance still clamps at zero.
const int FS_SH_DIRS = 128;
float fsSHMinIrradiance(vec3 c[9], float w1, float w2)
{
    float lowest = 1e30;
    for (int i = 0; i < FS_SH_DIRS; ++i)
    {
        float z = 1.0 - (2.0 * float(i) + 1.0) / float(FS_SH_DIRS);    // a Fibonacci spiral
        float r = sqrt(max(1.0 - z * z, 0.0));
        float phi = float(i) * 2.39996323;
        vec3 d = vec3(r * cos(phi), r * sin(phi), z);
        float y[9];
        shBasis9(d, y);
        vec3 b1 = c[1] * y[1] + c[2] * y[2] + c[3] * y[3];
        vec3 b2 = c[4] * y[4] + c[5] * y[5] + c[6] * y[6] + c[7] * y[7] + c[8] * y[8];
        vec3 e = c[0] * y[0] + (FS_SH_A1 * w1) * b1 + (FS_SH_A2 * w2) * b2;
        lowest = min(lowest, min(e.r, min(e.g, e.b)));
    }
    return lowest;
}

// Adaptive deringing (Sloan 2017): the least windowing that keeps this probe's irradiance non-negative, from
// his table of sinc^4 windows (the last one makes even a single delta non-negative after the cosine), found
// by stepping the table, then bisecting between its two entries around the answer. One window for all three
// channels, so the colour does not shift. A probe that does not ring keeps its full detail; the fixed window
// of FSRenderProbeSHDering windowed every probe as hard as the worst case.
const float FS_SH_W1[7] = float[7](1.0, 0.9941, 0.9872, 0.9634, 0.9602, 0.9184, 0.8915);
const float FS_SH_W2[7] = float[7](1.0, 0.9766, 0.9493, 0.9355, 0.9207, 0.8710, 0.8030);
void fsSHDering(inout vec3 c[9])
{
    vec3 avg = c[0] * 0.282095;
    float margin = 0.002 * max(avg.r, max(avg.g, avg.b));
    if (fsSHMinIrradiance(c, 1.0, 1.0) >= margin)
    {
        return;
    }
    int k = 1;
    while (k < 6 && fsSHMinIrradiance(c, FS_SH_W1[k], FS_SH_W2[k]) < margin)
    {
        ++k;
    }
    float lo = 0.0;     // at entry k - 1: rings
    float hi = 1.0;     // at entry k: does not (or the last entry, the most there is)
    for (int step = 0; step < 4; ++step)
    {
        float t = 0.5 * (lo + hi);
        float w1 = mix(FS_SH_W1[k - 1], FS_SH_W1[k], t);
        float w2 = mix(FS_SH_W2[k - 1], FS_SH_W2[k], t);
        if (fsSHMinIrradiance(c, w1, w2) >= margin)
        {
            hi = t;
        }
        else
        {
            lo = t;
        }
    }
    float w1 = mix(FS_SH_W1[k - 1], FS_SH_W1[k], hi);
    float w2 = mix(FS_SH_W2[k - 1], FS_SH_W2[k], hi);
    for (int i = 1; i < 4; ++i)
    {
        c[i] *= w1;
    }
    for (int i = 4; i < 9; ++i)
    {
        c[i] *= w2;
    }
}
// </FS:Trish>

void main()
{
    int coef = int(gl_FragCoord.x);

    float res     = float(u_width);
    float inv_res = 1.0 / res;

    // <FS:Trish> all nine sums (see shBasis9)
    //vec3 sum = vec3(0.0);
    vec3 sum[9];
    for (int i = 0; i < 9; ++i)
    {
        sum[i] = vec3(0.0);
    }
    // </FS:Trish>

    for (int face = 0; face < 6; ++face)
    {
        for (int y = 0; y < u_width; ++y)
        {
            // Texel centre in [-1,1].
            float v = (2.0 * (float(y) + 0.5) * inv_res) - 1.0;

            for (int x = 0; x < u_width; ++x)
            {
                float u = (2.0 * (float(x) + 0.5) * inv_res) - 1.0;

                vec3 dir = cubeDirection(face, u, v);
                float sa = texelSolidAngle(u, v, inv_res);

                vec3 radiance = textureLod(reflectionProbes, vec4(dir, float(sourceIdx)), mipLevel).rgb;

                // <FS:Trish> all nine
                //sum += radiance * shBasis(coef, normalize(dir)) * sa;
                float basis[9];
                shBasis9(normalize(dir), basis);
                vec3 weighted = radiance * sa;
                for (int i = 0; i < 9; ++i)
                {
                    sum[i] += weighted * basis[i];
                }
                // </FS:Trish>
            }
        }
    }

    // <FS:Trish> FSRenderProbeSHBoost, then FSRenderProbeSHAdaptiveDering (the boost sharpens, so it rings more)
    fsSHBoost(sum, clamp(fs_sh_refine.x, 0.0, 1.0));
    if (fs_sh_refine.y > 0.5)
    {
        fsSHDering(sum);
    }
    // </FS:Trish>

    // Signed: bands 1 and 2 are negative over half the sphere by construction, which is why this
    // target cannot be one of the unsigned float formats the radiance chain uses.
    //frag_color = vec4(sum, 1.0);
    frag_color = vec4(sum[coef], 1.0); // <FS:Trish/> this fragment's coefficient
}
