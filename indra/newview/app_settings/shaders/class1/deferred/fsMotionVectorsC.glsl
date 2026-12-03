/**
 * @file fsMotionVectorsC.glsl
 * @brief FSRenderMotionVectors: the motion of each pixel's surface since the last frame, from the camera.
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

// Built with "#version 430 core" and REVERSE_Z when reverse-Z is on (fsmotionvectors.cpp).
//
// Output, per pixel: previous UV - current UV, in 0..1 texture units, GL texture space (+y up), unjittered:
// the convention FSR 3.1 takes (fsr3gl), and what TAA-like reprojection wants. The surface is found from this
// frame's depth with the projection it was drawn with (jitter and depth convention included), then projected
// twice: with this frame's unjittered projection (where it is, without the jitter) and with last frame's
// unjittered camera (where it was). Everything here moves only with the camera; moving objects and avatars
// are drawn over this later (their own motion). The sky is a direction: only the camera's rotation moves it.

layout(local_size_x = 8, local_size_y = 8) in;

layout(binding = 0, rg16f) uniform writeonly image2D fs_mv_out;
uniform sampler2D depthMap;

uniform ivec2 fs_mv_size;
uniform mat4 fs_mv_inv_depth_proj;      // inverse of the projection the depth was written with
uniform mat4 fs_mv_proj;                // this frame's projection, unjittered (only x, y and w are used)
uniform mat4 fs_mv_eye_to_prev_clip;    // this frame's eye space -> last frame's clip space, unjittered
uniform int fs_mv_valid;                // 0: no previous camera, all zero

void main()
{
    ivec2 p = ivec2(gl_GlobalInvocationID.xy);
    if (p.x >= fs_mv_size.x || p.y >= fs_mv_size.y)
    {
        return;
    }
    if (fs_mv_valid == 0)
    {
        imageStore(fs_mv_out, p, vec4(0.0));
        return;
    }

    float depth = texelFetch(depthMap, p, 0).r;
    vec2 ndc_xy = (vec2(p) + 0.5) / vec2(fs_mv_size) * 2.0 - 1.0;
#ifdef REVERSE_Z
    bool sky = depth <= 0.0;
    float ndc_z = depth;
#else
    bool sky = depth >= 1.0;
    float ndc_z = depth * 2.0 - 1.0;
#endif

    vec4 eye;
    if (sky)
    {
        // any point on the pixel's line of sight, as a direction
        vec4 q = fs_mv_inv_depth_proj * vec4(ndc_xy, 0.5, 1.0);
        eye = vec4(q.xyz / q.w, 0.0);
    }
    else
    {
        vec4 q = fs_mv_inv_depth_proj * vec4(ndc_xy, ndc_z, 1.0);
        eye = vec4(q.xyz / q.w, 1.0);
    }

    vec4 cur = fs_mv_proj * eye;
    vec4 prev = fs_mv_eye_to_prev_clip * eye;
    vec2 motion = vec2(0.0);
    if (cur.w > 1e-6 && prev.w > 1e-6)  // behind last frame's camera: no motion that means anything
    {
        motion = (prev.xy / prev.w - cur.xy / cur.w) * 0.5;
    }
    imageStore(fs_mv_out, p, vec4(motion, 0.0, 0.0));
}
