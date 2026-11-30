/**
 * @file irradianceGenV.glsl
 *
 * $LicenseInfo:firstyear=2022&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2011, Linden Research, Inc.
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

uniform mat4 modelview_matrix;

in vec3 position;

out vec3 vary_dir;

void main()
{
    // <FS:Trish> Probe generation uses z=-1 in position as the cube-face sample direction.
    // Reverse-Z uses a 0..1 clip volume, so sending that same z to gl_Position clips the
    // entire fullscreen quad even with depth testing disabled. Its raster depth is irrelevant.
    //gl_Position = vec4(position, 1.0);
    gl_Position = vec4(position.xy, 0.0, 1.0);
    // </FS:Trish>

    vary_dir = vec3(modelview_matrix * vec4(position, 1.0)).xyz;
}

