/**
 * @file fsScreenSpaceShadowsC.glsl
 * @brief FSRenderScreenSpaceShadows: the sun's screen-space shadow, marched along the light's screen-space lines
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

// fsscreenspaceshadows.cpp puts "#version 430 core", REVERSE_Z (as the global defines have it) and
// fsScreenSpaceShadowsUtil.glsl in front of this.
//
// The technique is Graham Aldridge's screen-space shadows for Days Gone (Bend Studio, "Inside Bend: Screen Space
// Shadows", https://www.bendstudio.com/blog/inside-bend-screen-space-shadows/). This is an implementation written
// from that description; no code is taken from Bend's sample.
//
// Every ray toward a directional light, projected onto the screen, runs through one point: the light's own
// projection (or, for a light behind the camera, away from the projection of the opposite direction). So pixels
// lying on one of those screen lines share their shadow rays' samples: a pixel's ray continues through the pixels
// beyond it on the same line. One work group takes 64 consecutive pixels of one line, reads the depth along the
// line once into shared memory (the 64 pixels plus the 64 the furthest of them reaches), and every pixel then
// tests its 64 samples from there: 128 depth reads per 64 pixels instead of 4096.
//
// The screen is cut into four sectors around the light's point, one per direction of the major axis (+x, -x,
// +y, -y), each a dispatch. In a sector, a pixel's major offset m from the light's point is a whole number plus
// the sector's fraction (pixel centres), and a line is a slope q: minor offset = q m, |q| <= 1. Lines step one
//
// No temporal filtering: every frame stands alone, and the light map blur that follows softens its edges.

layout(local_size_x = 64) in;

#define FS_SSS_WAVE 64
#define FS_SSS_SAMPLES 64
#define FS_SSS_LINE 128     // FS_SSS_WAVE + FS_SSS_SAMPLES

layout(binding = 0, r8) uniform writeonly image2D fs_sss_out;

uniform vec3 fs_sss_light;      // xy: the light's point on the screen (pixels); z: +1 rays run toward it, -1 away
uniform ivec2 fs_sss_axis;      // the sector's major axis (0 x, 1 y) and its direction (+1, -1)
uniform vec2 fs_sss_band0;      // the major offset of the sector's first pixel on screen, and the sector's pixel count along m

float fsSSSDistanceAt(ivec2 p);                                          // fsScreenSpaceShadowsUtil.glsl
vec3 fsSSSDistancesOnLine(vec2 p, int major);
bool fsSSSRayFrom(ivec2 px, float px_dist, vec2 frag, float dist, out vec4 clip_start, out vec4 clip_end);

shared vec3 fs_sss_line[FS_SSS_LINE];     // the two distances beside the line, and how much the second counts

                              : vec2(fs_sss_light.x + q * m, fs_sss_light.y + float(fs_sss_axis.y) * m);
}

// The pixel at major offset m on the line of slope q
ivec2 fsSSSPixel(float m, float q)
{
    return ivec2(floor(fsSSSPoint(m, q)));
}

// The major offset of a screen position (pixels)
float fsSSSMajor(vec2 s)
{
    return fs_sss_axis.x == 0 ? float(fs_sss_axis.y) * (s.x - fs_sss_light.x) : float(fs_sss_axis.y) * (s.y - fs_sss_light.y);
}

void main()
{
    int t = int(gl_LocalInvocationID.x);
    bool toward = fs_sss_light.z > 0.0;

    // This band, and this group's line in it
    float lead_m = fs_sss_band0.x + float(band_u);
    float tail_m = lead_m + float(FS_SSS_WAVE - 1);
    float l_minor = fs_sss_axis.x == 0 ? fs_sss_light.y : fs_sss_light.x;
    float size_minor = float(fs_sss_axis.x == 0 ? fs_sss_size.y : fs_sss_size.x);
    float n_lo = -l_minor;                  // the screen's minor edges, as offsets from the light's point
    float n_hi = size_minor - l_minor;
    float m_near = max(lead_m, 0.5);
    float q_lo = max(n_lo < 0.0 ? n_lo / m_near : n_lo / tail_m, -1.0);
    float q_hi = min(n_hi > 0.0 ? n_hi / m_near : n_hi / tail_m, 1.0);
    // Lines a whole pixel apart at the band's far end left a texel there unwritten now and then (the float rounding of
    float q = j / ray_scale;

    // The depth along the line, read on the line itself (fsSSSDistancesOnLine): toward the light, the 64 samples
    // before the band's first pixel come first; away from it, they follow its last
    float base_m = toward ? lead_m - float(FS_SSS_SAMPLES) : lead_m;
    if (group_live)
    {
        for (int i = t; i < FS_SSS_LINE; i += FS_SSS_WAVE)
        {
            float m = base_m + float(i);
            // past the light's point the line has left the light (toward it only)
            fs_sss_line[i] = m >= 0.0 ? fsSSSDistancesOnLine(fsSSSPoint(m, q), fs_sss_axis.x) : vec3(FS_SSS_NONE, FS_SSS_NONE, 0.0);
        }
    }
    memoryBarrierShared();
    barrier();
    if (!group_live)
    {
        return;
    }

    // This invocation's pixel
    if (float(band_u + t) >= fs_sss_band0.y)
    {
        return;
    }
    int pix_i = toward ? FS_SSS_SAMPLES + t : t;
    float m_px = base_m + float(pix_i);
    ivec2 px = fsSSSPixel(m_px, q);
    if (any(lessThan(px, ivec2(0))) || any(greaterThanEqual(px, fs_sss_size)))
    {
        return;     // a line runs past the screen's minor edge
    }

    // that much and a surface seen at an angle shadowed itself
    float visibility = 1.0;
    vec4 c0;
    vec4 c1;
    vec3 own = fs_sss_line[pix_i];
    if (fsSSSRayFrom(px, fsSSSDistanceAt(px), fsSSSPoint(m_px, q), own.z < 0.5 ? own.x : own.y, c0, c1))
    {
        float m0 = fsSSSMajor(s0);
        float dm = fsSSSMajor(s1) - m0;
        int step_i = toward ? -1 : 1;
        // A ray shorter than a pixel on screen (the light nearly straight ahead or behind) has nothing to test
        {
            float shadow = 0.0;
            {
                vec3 scene = fs_sss_line[pix_i + step_i * k];
                vec2 delta = ray - scene.xy;    // positive: the scene is in front of the ray
                vec2 front = clamp((delta * inv_ray * inv_bias - 0.5) * (1.0 / 3.0), 0.0, 1.0);
                if (max(front.x, front.y) > 0.0)
                {
                    vec2 back = clamp(2.0 - 2.0 * delta / thickness, 0.0, 1.0);
                    vec2 hidden = front * back;
                    shadow = max(shadow, mix(hidden.x, hidden.y, scene.z) * fade);
                }
            }
            visibility = 1.0 - shadow * clamp(fs_sss_params.z, 0.0, 1.0);
        }
    }
    imageStore(fs_sss_out, px, vec4(visibility));
}
