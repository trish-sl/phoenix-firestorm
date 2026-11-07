 * @file class3/deferred/screenSpaceReflTraceF.glsl
in vec2 vary_fragcoord;

// <FS:Trish> FSRenderReverseZ, and the PBR roughness packed into two channels
// </FS:Trish>
float tapScreenSpaceReflection(int totalSamples, vec2 tc, vec3 viewPos, vec3 n, inout vec4 collectedColor, sampler2D source, float glossiness);

    vec2 tc = vary_fragcoord.xy;

    // skip sky pixels
    // <FS:Trish> FSRenderReverseZ
    //if (depth >= 1.0)
    // </FS:Trish>
        frag_color = vec4(0.0);
    vec3 pos = getPositionWithDepth(tc, depth).xyz;
    float glossiness;
    // <FS:Trish> Our G-buffer keeps the PBR roughness in green and alpha (packORM)
    //if (GET_GBUFFER_FLAG(gb.gbufferFlag, GBUFFER_FLAG_HAS_PBR))
    //    glossiness = 1.0 - gb.specular.a;   // RT1.a = perceptualRoughness
    //else
    //    glossiness = gb.specular.a;          // Legacy: a = glossiness
    if (GET_GBUFFER_FLAG(gb.gbufferFlag, GBUFFER_FLAG_HAS_PBR))
        glossiness = 1.0 - unpackRoughness(gb.specular.ga);
    else if (gb.envIntensity > 0.0)
        glossiness = 1.0;   // GCP: Blinn-Phong env reflections ignore roughness (sharp, like the probes and mirrors)
        glossiness = gb.specular.a;
    // </FS:Trish>
    vec4 ssrColor = vec4(0.0);
    tapScreenSpaceReflection(1, tc, pos, gb.normal, ssrColor, sceneMap, glossiness);
    frag_color = ssrColor;
