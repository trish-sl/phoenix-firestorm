 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
float getDepth(vec2 pos_screen);
bool isFarDepth(float d);
vec3 fsPositionWithDepthPersp(vec2 pos_screen, float depth); // deferredUtil.glsl: the camera's perspective inverse, seven terms
#define FS_CREASE_ANGLE_BIAS 0.15 // radians
    float raw_cos = dot(delta, v) / dist;
    float sample_cos = mix(low_cos, raw_cos, weight);
    // the depth buffer has no back faces, so a thin rail would otherwise count as a wall. Only
    // one that lies below it in the depth buffer too: a surface standing in front but out of
    // range (an avatar before the wall) would wear the crease away around its outline.
        // horizons barely above the tangent plane are the edges between a rounded mesh's triangles
        // (see FS_GTAO_ANGLE_BIAS in fsGTAOF.glsl), not a crease
        h0 = max(h0 - FS_CREASE_ANGLE_BIAS, n_ang - FS_CREASE_HALF_PI);
        h1 = min(h1 + FS_CREASE_ANGLE_BIAS, n_ang + FS_CREASE_HALF_PI);
