                    vec3 n,
                    vec3 v,
                    vec3 l,
                    out vec3 spec,
                    vec3 ms_comp);
vec3 fsPbrMultiscatterComp(vec3 specularColor, float perceptualRoughness, vec3 n, vec3 v);
// The surface's position and normal along the agent axes, taken once per pixel (fsPointShadowMapF.glsl)
vec3 fsPointShadowPosAgent(vec3 pos);
vec3 fsPointShadowDirAgent(vec3 v);
vec3 fsPointShadowMapAgent(int slot, vec3 pos_agent, vec3 n_agent, vec3 shading_light);
// The shadow on a lit pixel from light idx: its shadow map where it has one. pos_agent, n_agent:
// the pixel's position and normal along the agent axes
vec3 fsLocalShadow(int idx, vec3 pos_agent, vec3 n_agent, vec3 shading_light)
        return fsPointShadowMapAgent(fs_lls_index[idx], pos_agent, n_agent, shading_light);
    // Along the agent axes once, not once per shadowed light
    vec3 fs_pos_agent = fsPointShadowPosAgent(pos);
    vec3 fs_n_agent = fsPointShadowDirAgent(n);
#endif
        // Multiple-scattering factor (FSRenderMultiscatter), the same for every light of the pixel
        vec3 fs_ms_comp = fsPbrMultiscatterComp(specularColor, perceptualRoughness, n, v);
                pbrPunctual(diffuseColor, specularColor, perceptualRoughness, metallic, n.xyz, v, lv, nl, diff, specPunc, fs_ms_comp);
                intensity *= fsLocalShadow(idx, fs_pos_agent, fs_n_agent, light.xyz);
                    final_color += clampRadiance(col) * fsLocalShadow(idx, fs_pos_agent, fs_n_agent, light.xyz);
