                     vec3 bary, out vec4 c0, out vec4 c1, out vec4 c2);
        fsHexFetchCells(fs_snow_normal, fs_snow_dx, fs_snow_dy, huv0, huv1, huv2, hr0, hr1, hr2, bary, nh0, nh1, nh2);
            fsHexFetchCells(fs_snow_normal, fs_snow_dx * 2.0, fs_snow_dy * 2.0, huv0, huv1, huv2, hr0, hr1, hr2, bary, c0, c1, c2);
        fsHexFetchCells(fs_snow_color, fs_snow_dx, fs_snow_dy, huv0, huv1, huv2, hr0, hr1, hr2, bary, cr0, cr1, cr2);
    vec3 through = pow(vec3(1.0 - clamp(shade, 0.0, FS_SNOW_SHADE_MAX)), mix(FS_SNOW_THROUGH_EXP, vec3(1.0), fs_snow_sand)); // sand: grey. amd-ok shade ends below 1
    snow_rough = sqrt(min(snow_rough * snow_rough + FS_SNOW_TOKSVIG * toksvig, 1.0)); // the detail the mip averaged away. amd-ok a sum of positives
