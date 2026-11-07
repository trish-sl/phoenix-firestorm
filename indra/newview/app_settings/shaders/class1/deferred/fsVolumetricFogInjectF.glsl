    // FSRenderPhysicalLights: the windowed inverse square of fsPhysicalDistanceAttenuation
    // (deferredUtil.glsl, which this shader does not link; keep the two in step), so these
    // lights fall off as they do on the surfaces they light
#ifdef FS_PHYSICAL_LIGHTS
    float legacy_half = 0.5 / ((1.0 + falloff) * (1.0 + falloff));
    float x2 = dist * dist;
    float window = clamp(1.0 - x2 * x2, 0.0, 1.0);
    window *= window;
    return legacy_half * (window / 0.87890625) * 0.25 / max(x2, 0.01);
#else
#endif
#ifdef FS_PHYSICAL_LIGHTS
    float legacy_half = 0.5 / ((1.0 + falloff) * (1.0 + falloff));
#ifdef FS_PHYSICAL_LIGHTS
                    // The inverse square changes fast near the light: one tap at the middle would miss the peak
                    // of a froxel close to it, so those take the four taps as well
                    smooth_here = smooth_here && r0 > 3.0 * froxel_size;
#endif
                    // A projector's cone edge cuts a slice sharply: at four depths per froxel it stepped from tap to tap
                    // as the camera moved and the slices slid along it (shimmer, with nothing temporal to hide it), so projectors
                    // take eight, the four and one an eighth of the slice before each
                    int taps = smooth_here ? 1 : (ld.w >= -1.0 ? 8 : 4);
                            p = tap_ray[k & 3] * mix(d_near, d_far, tap_offset[k & 3].z - ((k & 4) != 0 ? 0.125 : 0.0));
                    local_light += sum / float(taps);
#ifdef FS_PHYSICAL_LIGHTS
            // The inverse square changes fast near the light: one tap at the middle would miss the peak
            // of a froxel close to it, so those take the four taps as well
            smooth_here = smooth_here && r0 > 3.0 * froxel_size;
#endif
