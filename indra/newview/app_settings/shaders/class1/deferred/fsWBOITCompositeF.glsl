/**
 * @file fsWBOITCompositeF.glsl
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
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
 * $/LicenseInfo$
 */

// Weighted blended order-independent transparency: composite the accumulated alpha over the scene

/*[EXTRA_CODE_HERE]*/

// McGuire and Bavoil 2013. The alpha shaders built with FS_WBOIT added, per pixel,
//   diffuseRect.rgb  = sum(colour * alpha * weight)
//   diffuseRect.a    = product(1 - alpha), the revealage
//   specularRect.r   = sum(alpha * weight)
// Drawn over the HDR scene with (SRC_ALPHA, ONE_MINUS_SRC_ALPHA) on colour and
// (ZERO, ONE_MINUS_SRC_ALPHA) on alpha, so the scene shows through by the revealage and the
// glow in the screen's alpha is dimmed by it, as the sorted blend does.

out vec4 frag_color;

uniform sampler2D diffuseRect;
uniform sampler2D specularRect;


void main()
{
    ivec2 tc = ivec2(gl_FragCoord.xy);
    vec4 accum = texelFetch(diffuseRect, tc, 0);
    float revealage = accum.a;
    // A NaN alpha from any layer would make the composite's alpha NaN: nothing reliable covers it
    if (fsIsNaN(revealage))
    {
        revealage = 1.0;
    }

    { // nothing transparent covers this pixel
        discard;
    }
    if (revealage >= 0.9999)
    { // nothing transparent covers this pixel
        discard;
    }

    float weight = texelFetch(specularRect, tc, 0).r;
    vec3 sum = mix(accum.rgb, vec3(0.0), fsIsNaN(accum.rgb));
    weight = fsIsNaN(weight) ? 0.0 : min(weight, 65504.0);
    vec3 color = min(sum, vec3(65000.0)) / max(weight, 1e-8);

    frag_color = vec4(clamp(color, vec3(0.0), vec3(65000.0)), clamp(1.0 - revealage, 0.0, 1.0));
}
