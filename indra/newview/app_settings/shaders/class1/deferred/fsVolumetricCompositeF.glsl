uniform sampler2D emissiveRect; // the see-through layers' revealage, as in fsSunRaysCompositeF
uniform float fs_ray_reveal;    // 1: emissiveRect holds this frame's revealage
// FSRenderBicubicUpsample: the 4x4 texels around the point, weighted by fsUpsampleWeight (zero two texels out)
float fsUpsampleWeight(float x); // fsBicubicF.glsl
        for (int k = 0; k < 4; ++k)
        {
            wx[k] = fsUpsampleWeight(float(base.x + k - 1) - low_pos.x);
            wy[k] = fsUpsampleWeight(float(base.y + k - 1) - low_pos.y);
        }
        float reveal = fs_ray_reveal > 0.5 ? clamp(texelFetch(emissiveRect, ivec2(gl_FragCoord.xy), 0).a, 0.0, 1.0) : 1.0;
        rays = ray_color * (max(scattered, 0.0) * reveal);
        for (int k = 0; k < 4; ++k)
        {
            wx[k] = fsUpsampleWeight(float(base.x + k - 1) - low_pos.x);
            wy[k] = fsUpsampleWeight(float(base.y + k - 1) - low_pos.y);
        }
