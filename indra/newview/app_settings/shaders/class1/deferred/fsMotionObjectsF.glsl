/**
 * @file fsMotionObjectsF.glsl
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

// Writes motion only where this draw is the surface the G-buffer kept: its eye depth matches the depth
// buffer's within a tolerance (no depth test, no depth attachment). Cut-out pixels of alpha-masked
// surfaces, and anything in front of or behind the draw, keep the camera motion written before.

out vec4 frag_color;
#ifdef FS_MVO_MASK_OUT
// FSMotionVectors::riggedAlphaMask, drawn with the motion: this layer's coverage into the mask target on attachment 1
// when it is attached (blended there only), nowhere otherwise
layout(location = 1) out vec4 fs_mask_out;
#endif

uniform sampler2D depthMap;
uniform vec2 fs_mvo_size;               // the depth's size
uniform mat4 fs_mvo_inv_depth_proj;     // inverse of the projection the depth was written with

in vec4 v_cur;
in vec4 v_prev;
in float v_eye_depth;

void main()
{
    float depth = texelFetch(depthMap, ivec2(gl_FragCoord.xy), 0).r;
#ifdef REVERSE_Z
    float ndc_z = depth;
#else
    float ndc_z = depth * 2.0 - 1.0;
#endif
    // the G-buffer drew this triangle with other programs: allow for their rounding, not for another surface
    {
        discard;
    }
    vec2 motion = vec2(0.0);
    if (v_cur.w > 1e-6 && v_prev.w > 1e-6)
    {
        motion = (v_prev.xy / v_prev.w - v_cur.xy / v_cur.w) * 0.5;
    }
    frag_color = vec4(motion, 0.0, 0.0);
#ifdef FS_MVO_MASK_OUT
    fs_mask_out = vec4(fs_coverage);
#endif
}
