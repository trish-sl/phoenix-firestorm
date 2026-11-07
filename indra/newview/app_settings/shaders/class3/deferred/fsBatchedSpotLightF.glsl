#ifdef FS_PHYSICAL_LIGHTS
void fsPbrPunctualSphere(vec3 diffuseColor, vec3 specularColor, float perceptualRoughness, float metallic,
                    vec3 n, vec3 v, vec3 lv, float light_radius, out float nl, out vec3 diff, out vec3 spec);
#endif

#ifdef FS_PHYSICAL_LIGHTS
                // A sphere light's highlight (FSRenderPhysicalLights), see fsPbrPunctualSphere in deferredUtil.glsl
                fsPbrPunctualSphere(diffuseColor, specularColor, perceptualRoughness, metallic, n.xyz, v, fs_proj_origin - pos.xyz, fs_size, nl, diffPunc, specPunc);
#else
#endif
