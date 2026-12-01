/**
 * @file fsLensFlarePrepareF.glsl
 * @brief High quality lens flare (FSRenderLensFlareHQ): the lights' flare parameters, once per frame
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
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

// Every pixel of the lens effects pass took the same light records, the same exposure and worked
// out the same positions and strengths from them. This pass does that once, into an 8 x 2 float
// target the lens effects pass reads in place of the selected lights (fsLensFlareSelectF):
//   row 0: xy the light's place in screen heights around the frame centre, z its eased strength
//          after exposure, w 1 for a light, 0 for an empty slot
//   row 1: the light's colour, as the select pass kept it
// The expressions are those fsLensEffectsF.glsl used per pixel, so the values match it exactly.

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

uniform sampler2D bloomMap;     // the lights kept, 8 x 2: row 0 uv, strength; row 1 colour
uniform sampler2D exposureMap;
uniform float exposure;         // RenderExposure, as the tone mapper clamps it
uniform vec2 screen_res;        // the lens effects pass's target

void main()
{
    ivec2 texel = ivec2(gl_FragCoord.xy);
    if (texel.y != 0)
    {
        frag_color = texelFetch(bloomMap, ivec2(texel.x, 1), 0);
        return;
    }

    vec4 light = texelFetch(bloomMap, ivec2(texel.x, 0), 0);
    if (light.z <= 0.0)
    {
        frag_color = vec4(0.0);
        return;
    }

    float aspect = screen_res.x / max(screen_res.y, 1.0);
    // The exposure map is 1 x 1, so the explicit level reads what the lens pass's texture() did
    float scale = max(exposure * textureLod(exposureMap, vec2(0.5), 0.0).r, 1e-4);
    // Strength after exposure, eased so a huge neon sign is not a hundred times a lamp
    float e = light.z * scale;
    float a = e / (e + 2000.0);
    frag_color = vec4((light.xy - 0.5) * vec2(aspect, 1.0), a, 1.0);
}
