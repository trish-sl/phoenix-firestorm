// Each shadowed projector has an RGB10_A2 colour map sharing its shadow depth buffer, drawn during
float fsSpotNormalOffset(mat4 m, vec3 pos); // shadowUtil.glsl

    // the projector shadow's own offset (shadowUtil.glsl): at most 1.5 of its texels, so the tint stays on the
    // shadow instead of up to 4 cm beside it
    pos += norm * fsSpotNormalOffset(fs_spot_colored_matrix, pos);
