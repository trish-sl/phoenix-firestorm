/**
 * @file class1\deferred\fsBatchedSpotLightV.glsl
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, Trish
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

// Batched deferred spotlights without a shadow: one instance per light, drawn as an oriented box
// around the part of its sphere in front of the projector's near plane

// The vertex half of gFSBatchedSpotLightProgram (FSPerfBatchedSpotLights); the fragment half is
// fsBatchedSpotLightF.glsl. fsspotlightbatch.cpp uploads every queued light once per frame and
// binds 16 KB of it at a time to the FSSpotLights block; light i of a draw starts at vec4
// fs_spot_base + i * FS_SPOT_VEC4_PER_LIGHT. The vertex buffer is an unindexed [-1,1] cube, six
// faces of six vertices: -X, +X, -Y, +Y, -Z, +Z, mapped onto the light's box (vec4s 10-13).
//
// Camera outside the box (fs_spot_inside 0): only the faces toward the camera are drawn, as the
// stock path's get_box_fan_indices; the others are collapsed outside the clip volume, which is
// independent of winding and of the face culling state. The camera is at least 0.2 m outside,
// so at least one face survives.
// Camera inside the box (fs_spot_inside 1): every face is drawn, depth tested GEQUAL against the
// scene with depth clamping on (see FSSpotLightBatch::flush).

// Outside the projector's cone the light only reaches shiny legacy pixels. With fs_spot_cones on, those are lit by the
// FS_SPOT_SHINY build of fsBatchedSpotLightF.glsl, and the volume drawn here is a tapered one around the cone.

uniform mat4 modelview_projection_matrix;
uniform mat4 modelview_matrix;

uniform vec3 fs_camera_origin; // agent space, like the light centres
uniform int fs_spot_base;      // first vec4 of this draw's lights in the bound range
uniform int fs_spot_inside;    // 1: the camera is inside these lights' boxes
uniform int fs_spot_cones;

#define FS_SPOT_VEC4_PER_LIGHT 14
#define FS_SPOT_BLOCK_VEC4 1024

layout(std140) uniform FSSpotLights
{
    // per light, see fsspotlightbatch.h:
    // [0] centre (agent space) and volume half size, [1] linear colour and falloff,
    // [2..5] screen to light projection, [6] proj_p, proj_near, [7] proj_n, proj_range,
    // [8] proj_origin, proj_ambiance, [9] proj_focus, proj_lod, proj_ambient_lod,
    // [10] box centre (agent space), [11..13] box axes times half extents (agent space),
    // [10..13].w the cone volume's half width in units of the box's: x near, x far, y near, y far
    vec4 fs_spot_data[FS_SPOT_BLOCK_VEC4];
};

in vec3 position;

out vec4 vary_fragcoord;
flat out vec3 trans_center;
flat out int fs_spot_index;

void main()
{
    int k = fs_spot_base + gl_InstanceID * FS_SPOT_VEC4_PER_LIGHT;
    vec4 center_size = fs_spot_data[k];

    vec3 center = center_size.xyz;

    // as pointLightV.glsl, the stock spotlight box path's vertex shader
    trans_center = (modelview_matrix * vec4(center, 1.0)).xyz;
    fs_spot_index = k;

    vec3 box_center = fs_spot_data[k + 10].xyz;
    vec3 box_x = fs_spot_data[k + 11].xyz;
    vec3 box_y = fs_spot_data[k + 12].xyz;
    vec3 box_z = fs_spot_data[k + 13].xyz;

    // Half widths across x and y, in units of the box's, at the volume's middle and their change toward position.z = 1
    // (the near side, as the projector looks down its -Z)
    vec2 mid = vec2(1.0);
    vec2 slope = vec2(0.0);
    if (fs_spot_cones != 0)
    {
        vec2 w_near = vec2(fs_spot_data[k + 10].w, fs_spot_data[k + 12].w);
        vec2 w_far = vec2(fs_spot_data[k + 11].w, fs_spot_data[k + 13].w);
        mid = 0.5 * (w_near + w_far);
        slope = 0.5 * (w_near - w_far);
    }

    if (fs_spot_inside == 0)
    {
        // Camera in front of this face's plane: the camera in the box's own units, its faces at 1
        vec3 rel = fs_camera_origin - box_center;
        vec3 cam = vec3(dot(rel, box_x) / dot(box_x, box_x), dot(rel, box_y) / dot(box_y, box_y), dot(rel, box_z) / dot(box_z, box_z));
        int face = gl_VertexID / 6;
        int axis = face / 2;
        float along = (face & 1) == 1 ? cam[axis] : -cam[axis];
        if (along <= (axis == 2 ? 1.0 : mid[axis] + slope[axis] * cam.z))
        {
            // All six vertices of the face land on the same point beyond the far plane:
            // zero area and clipped, nothing is rasterised.
            vary_fragcoord = vec4(0.0, 0.0, 2.0, 1.0);
            gl_Position = vary_fragcoord;
            return;
        }
    }

    vec2 across = position.xy * (mid + slope * position.z);
    vec3 p = box_center + across.x * box_x + across.y * box_y + position.z * box_z;
    vec4 pos = modelview_projection_matrix * vec4(p, 1.0);
    vary_fragcoord = pos;
    gl_Position = pos;
}
