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

//
// GTAO from this walk (FS_IND_AO, FSRenderGTAOFromSSGI): the same depth samples also carry GTAO's
// own horizon search (fsGTAOF.glsl), with its radius, falloff, thickness, angle bias, strength and
// exponent, so the separate half-resolution GTAO pass (fsGTAOHalfF.glsl) is not drawn. Output 2
// takes that pass's layout for the sun program's upsample (fsGTAOUpsampleF.glsl): r visibility,
// g positive view depth (negative for sky), ba octahedral view-space geometric normal. The walk
// then reaches the larger of the two radii on screen, and takes at least GTAO's slice count
// (FS_IND_SLICES set from FSRenderGTAOSlices). Without FSR the C++ side holds the frame
// offset at 0, so the AO (and the walk) keep a fixed noise pattern for the upsample and the light
// map blur to clean up, as the separate pass did, rather than changing every frame.
//
// Output 2 (FS_IND_AO): r GTAO visibility, g view depth (negative for sky), ba geometric normal
#ifdef FS_IND_AO
out vec4 frag_data[3];
#else
#endif
#ifdef FS_IND_AO
// As the half-resolution GTAO pass takes them (fsGTAOF.glsl)
uniform float ssao_max_radius;   // RenderSSAOMaxScale: ceiling on GTAO's search radius in pixels
uniform float ssao_factor;       // RenderSSAOFactor: AO strength
uniform float fs_gtao_radius;    // FSRenderGTAORadius: search radius in metres
uniform float fs_gtao_intensity; // FSRenderGTAOIntensity: exponent on the visibility

// fsGTAOF.glsl's constants: keep them in step
#define FS_IND_AO_THICKNESS  0.1
#define FS_IND_AO_FALLOFF    0.615
#define FS_IND_AO_ANGLE_BIAS 0.15
#endif

#ifdef FS_IND_AO
// One depth sample folded into GTAO's running horizon cosine of a slice side, as fsGTAOHorizon
// (fsGTAOF.glsl) does it for a sample on screen and not sky
float fsIndAOHorizon(float raw_cos, float dist, float low_cos, float falloff_mul, float falloff_add, float horizon_cos)
{
    float weight = clamp(dist * falloff_mul + falloff_add, 0.0, 1.0);
    float sample_cos = mix(low_cos, raw_cos, weight);
    if (sample_cos > horizon_cos)
    {
        return sample_cos;
    }
    return raw_cos > horizon_cos ? horizon_cos : max(mix(horizon_cos, sample_cos, FS_IND_AO_THICKNESS), low_cos);
}

vec2 fsIndAOSignNotZero(vec2 v)
{
    return vec2(v.x >= 0.0 ? 1.0 : -1.0, v.y >= 0.0 ? 1.0 : -1.0);
}

// fsGTAOHalfF.glsl's encoding, which the upsample decodes
vec2 fsIndAOOctEncode(vec3 n)
{
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    return n.z >= 0.0 ? n.xy : (1.0 - abs(n.yx)) * fsIndAOSignNotZero(n.xy);
}
#endif

#ifdef FS_IND_AO
        frag_data[2] = vec4(1.0, -1.0, 0.0, 0.0); // sky: the upsample skips this texel
#endif
    vec3 geo_n = normalize(getGeoNorm(tc));
    vec3 n = fsIndDepthNormal(tc, pos, geo_n);
    bool gi_on = radius_px >= 2.0;
#ifdef FS_IND_AO
    // GTAO's own radius, pixel ceiling and falloff on the radius actually searched (fsCalcGTAO)
    vec2 ao_radius_tc = fs_gtao_radius * 0.5 / (view_depth * vec2(inv_proj[0][0], inv_proj[1][1]));
    float ao_radius_px = ao_radius_tc.y * fs_ind_full_res.y;
    float ao_clamp = min(max(ssao_max_radius, 1.0) / max(ao_radius_px, 1e-4), 1.0);
    ao_radius_tc *= ao_clamp;
    ao_radius_px *= ao_clamp;
    bool ao_on = ssao_factor > 0.0 && ao_radius_px >= 1.0;
    float ao_radius = fs_gtao_radius * ao_clamp;
    float ao_falloff_range = FS_IND_AO_FALLOFF * ao_radius;
    float ao_falloff_mul = -1.0 / ao_falloff_range;
    float ao_falloff_add = (ao_radius - ao_falloff_range) / ao_falloff_range + 1.0;
    // One walk serves both: it reaches the farther of the two on screen (both scale the same
    // vector). Samples past the indirect light's radius are left out of it below, and those past
    // GTAO's fade out of the AO through the falloff.
    if (ao_on && (!gi_on || ao_radius_px > radius_px))
    {
        radius_tc = ao_radius_tc;
        radius_px = ao_radius_px;
    }
    float ao_vis = 0.0;
    float ao_open = 0.0; // what the same slices give with nothing in the way (fsCalcGTAO's open)
#else
    const bool ao_on = false;
#endif

    if (!gi_on && !ao_on)
#ifdef FS_IND_AO
        frag_data[2] = vec4(1.0, view_depth, fsIndAOOctEncode(geo_n));
#endif
#ifdef FS_IND_AO
        // GTAO's horizons, as cosines from the view vector like fsGTAOF.glsl keeps them
        float ao_hc[2];
#endif
            float arc_h = fsIndArc(h, n_ang, cos_n, sin_n);
#endif
#ifdef FS_IND_AO
            // the tangent plane on this side: cos(n_ang + pi/2) = -sin(n_ang) along +omega,
            // cos(n_ang - pi/2) = sin(n_ang) along -omega
            float ao_low = side == 0 ? -sin_n : sin_n;
            float ao_h = ao_low;
#endif
#ifdef FS_IND_AO
                    // This step and every one after it are off screen. GTAO takes each as an
                    // empty sample that eases the horizon down by the thickness share.
#endif
#ifdef FS_IND_AO
                    ao_h = mix(ao_h, ao_low, FS_IND_AO_THICKNESS); // sky: an empty sample, as in GTAO
#endif
#ifdef FS_IND_AO
                if (ao_on)
                {
                    float ao_dist = max(dist, 1e-5);
                    ao_h = fsIndAOHorizon(dot(delta, v) / ao_dist, ao_dist, ao_low, ao_falloff_mul, ao_falloff_add, ao_h);
                }
#endif
                if (!gi_on || dist < 1e-4 || dist > radius)
#ifdef FS_IND_AO
            ao_hc[side] = ao_h;
#endif
        // fsCalcGTAO's end of a slice: horizon angles clamped to the normal's hemisphere, lowered
        // by the angle bias, and the cosine-weighted visible arc
        float ao_h0 = -fsIndAcos(ao_hc[1]);
        float ao_h1 =  fsIndAcos(ao_hc[0]);
        ao_h0 = n_ang + clamp(ao_h0 - n_ang, -FS_IND_HALF_PI, FS_IND_HALF_PI);
        ao_h1 = n_ang + clamp(ao_h1 - n_ang, -FS_IND_HALF_PI, FS_IND_HALF_PI);
        ao_h0 = max(ao_h0 - FS_IND_AO_ANGLE_BIAS, n_ang - FS_IND_HALF_PI);
        ao_h1 = min(ao_h1 + FS_IND_AO_ANGLE_BIAS, n_ang + FS_IND_HALF_PI);
        ao_vis += proj_n_len * (fsIndArc(ao_h0, n_ang, cos_n, sin_n) + fsIndArc(ao_h1, n_ang, cos_n, sin_n));
        ao_open += proj_n_len * (0.5 * (cos_n + cos(n_ang)) + n_ang * sin_n);
#endif

#ifdef FS_IND_AO
    float ao = 1.0;
    if (ao_on)
    {
        // fsCalcGTAO's exponent and strength (pow(0, 0) is undefined)
        ao = pow(clamp(ao_vis / max(ao_open, 1e-4), 0.0, 1.0), max(fs_gtao_intensity, 0.05));
        ao = mix(1.0, ao, clamp(ssao_factor / 0.3, 0.0, 1.0));
    }
    frag_data[2] = vec4(ao, view_depth, fsIndAOOctEncode(geo_n));
#endif
