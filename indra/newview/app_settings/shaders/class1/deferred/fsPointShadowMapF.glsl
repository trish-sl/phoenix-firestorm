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
// The surface's position along the agent axes, once per pixel. The draw's view is a rotation R
// and a translation t (eye = R agent + t), so R^T (pos - t) is the surface in agent space, and
// light to surface is then its difference from the light's agent space centre (fs_lls_light): a
// light loop spends a subtraction per shadowed light where it spent the light's eye position, a
// subtraction and a rotation, and the normal's rotation once instead of per light.
vec3 fsPointShadowPosAgent(vec3 pos)
{
    return transpose(mat3(modelview_matrix)) * (pos - modelview_matrix[3].xyz);
}

// A direction (the surface normal) along the agent axes, once per pixel
vec3 fsPointShadowDirAgent(vec3 v)
{
    return fsPointShadowToAgent(v);
}

// pos_agent, n_agent: the lit surface's position and normal along the agent axes
// (fsPointShadowPosAgent, fsPointShadowDirAgent).
float fsPointShadowFactor(int slot, vec3 pos_agent, vec3 n_agent)
    vec3 d = pos_agent - light.xyz; // light to surface, along the faces' axes
    vec3 nw = n_agent;
// the surface at pos_agent with normal n_agent (both along the agent axes, fsPointShadowPosAgent
// and fsPointShadowDirAgent, taken once per pixel by a pass with several lights), tinted by the
// slot's colour with FSRenderLocalLightShadowDebug. shading_light: the eye space centre the pass
// lights from.
vec3 fsPointShadowMapAgent(int slot, vec3 pos_agent, vec3 n_agent, vec3 shading_light)
            vec3 light_eye = fsPointShadowLightEye(fs_lls_light[slot].xyz);
        vec3 d = pos_agent - fs_lls_light[slot].xyz;
    float s = fsPointShadowFactor(slot, pos_agent, n_agent);

// The same from the surface's eye space position pos and normal n: one light per pass
    return fsPointShadowMapAgent(slot, fsPointShadowPosAgent(pos), fsPointShadowDirAgent(n), shading_light);
}
