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

                    vec3 n,
                    vec3 v,
                    vec3 l,
                    out vec3 spec,
                    vec3 ms_comp);
vec3 fsPbrMultiscatterComp(vec3 specularColor, float perceptualRoughness, vec3 n, vec3 v);
#ifdef FS_PHYSICAL_LIGHTS
void fsPbrPunctualSphere(vec3 diffuseColor, vec3 specularColor, float perceptualRoughness, float metallic,
                    vec3 n, vec3 v, vec3 lv, float light_radius, out float nl, out vec3 diff, out vec3 spec,
                    vec3 ms_comp);
#endif
// The surface's position and normal along the agent axes, taken once per pixel (fsPointShadowMapF.glsl)
vec3 fsPointShadowPosAgent(vec3 pos);
vec3 fsPointShadowDirAgent(vec3 v);
vec3 fsPointShadowMapAgent(int slot, vec3 pos_agent, vec3 n_agent, vec3 shading_light);
// The shadow on a lit pixel from light idx: its shadow map where it has one. pos_agent, n_agent:
// the pixel's position and normal along the agent axes
vec3 fsLocalShadow(int idx, vec3 pos_agent, vec3 n_agent, vec3 shading_light)
        return fsPointShadowMapAgent(fs_lls_index[idx], pos_agent, n_agent, shading_light);
    // a cluster lists each light at most once: a broken list can't loop for long (a GPU timeout)
    count = min(count, textureSize(fs_cl_lights) / 2);
    // Along the agent axes once, not once per shadowed light
    vec3 fs_pos_agent = fsPointShadowPosAgent(pos);
    vec3 fs_n_agent = fsPointShadowDirAgent(n);
#endif
        // Multiple-scattering factor (FSRenderMultiscatter), the same for every light of the pixel
        vec3 fs_ms_comp = fsPbrMultiscatterComp(specularColor, perceptualRoughness, n, v);
#ifdef FS_PHYSICAL_LIGHTS
                // A sphere light's highlight (FSRenderPhysicalLights), see fsPbrPunctualSphere in deferredUtil.glsl
                fsPbrPunctualSphere(diffuseColor, specularColor, perceptualRoughness, metallic, n.xyz, v, light.xyz - pos, lightSize, nl, diff, specPunc, fs_ms_comp);
#else
                pbrPunctual(diffuseColor, specularColor, perceptualRoughness, metallic, n.xyz, v, lv, nl, diff, specPunc, fs_ms_comp);
#endif
                intensity *= fsLocalShadow(idx, fs_pos_agent, fs_n_agent, light.xyz);
                    final_color += clampRadiance(col) * fsLocalShadow(idx, fs_pos_agent, fs_n_agent, light.xyz);
