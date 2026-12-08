/**
 * @file fsFSRReactiveC.glsl
 * @brief FSRenderFSRReactive: FSR 3.1's reactive mask, where blended alpha changed the scene this frame.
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

// Built with "#version 430 core" (fsfsr.cpp). As the FidelityFX SDK's automatic reactive mask: the largest channel
// difference between the scene without blended alpha (FSTAA's copy) and with it, after a simple tone curve, scaled
// and kept below 0.9 (1 would drop the history outright). Particles, water, glass and blended hair then lean on this
// frame instead of a history their motion vectors don't describe.

layout(local_size_x = 8, local_size_y = 8) in;

layout(binding = 0, r8) uniform writeonly image2D fs_rx_out;
layout(binding = 1, r16f) uniform writeonly image2D fs_rx_contrib_out;  // this frame's alpha contribution, for the next
uniform sampler2D fs_rx_pre;    // the HDR scene before blended alpha
uniform sampler2D fs_rx_post;   // and after it
uniform sampler2D fs_rx_prev;   // last frame's alpha contribution (fs_rx_contrib_out then)
uniform ivec2 fs_rx_size;
uniform float fs_rx_scale;
uniform float fs_rx_still;      // 1: the camera didn't move since last frame and fs_rx_prev is valid
uniform sampler2D fs_rx_motion; // the motion vectors (RG16F, UV), when fs_rx_use_motion
uniform float fs_rx_use_motion;
uniform sampler2D fs_rx_hair;   // FSMotionVectors::riggedAlphaMask, when fs_rx_use_hair
uniform float fs_rx_use_hair;

vec3 tonemap(vec3 c)
{
    c = max(c, vec3(0.0));
    return c / (1.0 + max(max(c.r, c.g), c.b));
}

void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (p.x >= fs_rx_size.x || p.y >= fs_rx_size.y)
    {
        return;
    }
    vec3 a = tonemap(texelFetch(fs_rx_pre, p, 0).rgb);
    vec3 b = tonemap(texelFetch(fs_rx_post, p, 0).rgb);
    vec3 d = abs(a - b);
    float contrib = max(max(d.r, d.g), d.b);
    if (isnan(contrib))
    {
        contrib = 0.0;
    }
    imageStore(fs_rx_contrib_out, p, vec4(contrib));
    // <FS:Trish> Where the camera is still, only as far as the contribution changed since last frame: a pane of glass
    // or still water that stays put is part of the picture FSR can accumulate, and marking it let the raw jittered
    // scene behind it through every frame. Particles, moving alpha and animated water still change it.
    float r = contrib;
    if (fs_rx_still > 0.5)
    {
        // A change counts only past what the jitter alone moves it by: alpha over alpha (leaves, hair cards, a pane in
        // front of foliage) has fine detail each jitter position samples differently, so its contribution changes a
        // little every frame. That is bounded by its range over the 3x3 neighbourhood (each neighbour is a sample a
        // pixel away; the jitter moves samples by less), so only a change beyond that range is a real one.
        float lo = contrib;
        float hi = contrib;
        for (int i = 0; i < 9; ++i)
        {
            ivec2 q = clamp(p + ivec2(i % 3, i / 3) - 1, ivec2(0), fs_rx_size - 1);
            vec3 qa = tonemap(texelFetch(fs_rx_pre, q, 0).rgb);
            vec3 qb = tonemap(texelFetch(fs_rx_post, q, 0).rgb);
            vec3 qd = abs(qa - qb);
            float qc = max(max(qd.r, qd.g), qd.b);
            if (!isnan(qc))
            {
                lo = min(lo, qc);
                hi = max(hi, qc);
            }
        }
        float prev = texelFetch(fs_rx_prev, p, 0).r;
        float beyond = max(max(lo - prev, prev - hi), 0.0);
        r = min(contrib, beyond * 4.0);
        // Something moving by itself here or a pixel away (an avatar turning, its blended hair): fully reactive as
        // before. Blended draws write their motion only where at least half opaque, so the soft tips around them carry
        // what is behind (nothing moving) and FSR's history trailed them: the hair jumped as the avatar turned.
        if (fs_rx_use_motion > 0.5)
        {
            float moving = 0.0;
            for (int i = 0; i < 9; ++i)
            {
                ivec2 q = clamp(p + ivec2(i % 3, i / 3) - 1, ivec2(0), fs_rx_size - 1);
                vec2 mv = texelFetch(fs_rx_motion, q, 0).rg * vec2(fs_rx_size);
                moving = max(moving, length(mv));
            }
            if (moving > 0.25)
            {
                r = contrib;
            }
        }
    }
    r *= fs_rx_scale;
    // Rigged alpha (hair) that wrote its own motion, matching its depth: its history is described, so FSR keeps it
    // instead of showing the raw jittered frame (the hair shook as the avatar turned and the camera swung with it).
    // Only where the hair covers the pixel nearly whole (the mask is its layers' total coverage): a soft edge is part
    // background, which moves otherwise, and reprojected with the hair's motion it ghosted and jumped around the
    // outline of hair and blended skirts. Those pixels keep their reactivity, fading to the cap from half to 90% covered.
    if (fs_rx_use_hair > 0.5)
    {
        float cover = texelFetch(fs_rx_hair, p, 0).r;
        r = min(r, mix(1.0, 0.15, smoothstep(0.5, 0.9, cover)));
    }
    imageStore(fs_rx_out, p, vec4(clamp(r, 0.0, 0.9)));
}
