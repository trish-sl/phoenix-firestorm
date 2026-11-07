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
#ifdef FS_PHYSICAL_LIGHTS
            // The inverse square changes fast near the light: one tap at the middle would miss the peak
            // of a froxel close to it, so those take the four taps as well
            smooth_here = smooth_here && r0 > 3.0 * froxel_size;
#endif
