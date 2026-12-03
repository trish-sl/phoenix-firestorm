/**
 * @file fsLightCausticsResolveF.glsl
 * @brief FSRenderLightCaustics: the splatted reflected sunlight, filtered into a colour target.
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

/*[EXTRA_CODE_HERE]*/

// The splat (fsLightCausticsSplatF.glsl) leaves single texels where few rays landed; a 5x5 tent over the three fixed
// point images, weighted by depth so it doesn't spread across edges, gives the irradiance the sun light pass adds.

out vec4 frag_color;

in vec2 vary_fragcoord;

uniform usampler2D fs_lc_r;
uniform usampler2D fs_lc_g;
uniform usampler2D fs_lc_b;
uniform vec2 fs_lc_size;
uniform float fs_lc_inv_scale;

float getDepth(vec2 pos_screen);
vec4 getPositionWithDepth(vec2 pos_screen, float depth);

void main()
{
    vec2 tc = vary_fragcoord.xy;
    ivec2 c = ivec2(tc * fs_lc_size);
    float z0 = getPositionWithDepth(tc, getDepth(tc)).z;
    vec3 sum = vec3(0.0);
    float wsum = 0.0;
    ivec2 last = ivec2(fs_lc_size) - 1;
    for (int y = -2; y <= 2; ++y)
    {
        for (int x = -2; x <= 2; ++x)
        {
            ivec2 p = clamp(c + ivec2(x, y), ivec2(0), last);
            vec2 ptc = (vec2(p) + 0.5) / fs_lc_size;
            float z = getPositionWithDepth(ptc, getDepth(ptc)).z;
            float w = float(3 - abs(x)) * float(3 - abs(y));
            w *= clamp(1.0 - abs(z - z0) / (0.05 + 0.02 * abs(z0)), 0.0, 1.0);
            vec3 e = vec3(float(texelFetch(fs_lc_r, p, 0).r), float(texelFetch(fs_lc_g, p, 0).r), float(texelFetch(fs_lc_b, p, 0).r));
            sum += e * w;
            wsum += float(3 - abs(x)) * float(3 - abs(y));
        }
    }
    // normalized by the full kernel: the energy of a texel is spread, not multiplied
    frag_color = vec4(sum * fs_lc_inv_scale / max(wsum, 1.0), 1.0);
}
