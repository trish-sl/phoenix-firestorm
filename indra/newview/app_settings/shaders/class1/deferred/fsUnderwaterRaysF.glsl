vec4 cascade_step[4];   // shadow_matrix[i] * vec4(view_dir, 0.0)

// Lit (1) or shadowed (0) at view_dir * t, dist in front of the camera, as in fsSunRaysF
    for (int c = 0; c < 4; ++c)
    {
        cascade_step[c] = shadow_matrix[c] * vec4(view_dir, 0.0);
    }
    // The agent space position along the ray is linear in t too
    vec2 xy_origin = fs_caustic_inv_view[3].xy;
