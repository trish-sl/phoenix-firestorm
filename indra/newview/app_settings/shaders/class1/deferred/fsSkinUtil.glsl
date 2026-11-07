uniform float sss_tone_match;       // 0: every avatar surface, 1: skin coloured albedo only
uniform float fs_skin_bakes_only;   // 1: only faces showing an avatar bake are marked (FSRenderSkinBakesOnly)

vec3 linear_to_srgb(vec3 cl);
vec3 srgb_to_linear(vec3 cs);
#define FS_SKIN_MIN_ALBEDO 0.02     // linear; darker albedo is floored before dividing by it

// 0: not avatar, 1: legacy avatar surface, 2: PBR avatar surface
int fsSkinSurface(float flag)
{
    if (abs(flag - (GBUFFER_FLAG_HAS_ATMOS + FS_SKIN_FLAG_BIAS)) < 0.02)
    {
        return 1;
    }
    if (abs(flag - (GBUFFER_FLAG_HAS_PBR + FS_SKIN_FLAG_BIAS)) < 0.02)
    {
        return 2;
    }
    return 0;
}

{
    float mx = max(c.r, max(c.g, c.b));
    float mn = min(c.r, min(c.g, c.b));
    float d = mx - mn;
    float s = d / max(mx, 1e-4);

    if (d < 1e-4)
    {
        h = 180.0;
    }
    else if (mx == c.r)
    {
        h = 60.0 * (c.g - c.b) / d;
    }
    else if (mx == c.g)
    {
        h = 60.0 * ((c.b - c.r) / d + 2.0);
    }
    else
    {
        h = 60.0 * ((c.r - c.g) / d + 4.0);
        h = h > 180.0 ? h - 360.0 : h;
    }
}

// How much an albedo looks like skin, across the range of human tones: red leading, hue between
// red and yellow-orange, moderate saturation, not black. Smooth edges so the mask has no seams.
float fsSkinTone(vec3 c)
{
    vec3 srgb;
    float w = 1.0;
    if (surface == 2)
    {
        albedo = base.rgb;
        srgb = linear_to_srgb(base.rgb);
    }
    else
    {
        albedo = srgb_to_linear(base.rgb);
        srgb = base.rgb;
        w = 1.0 - clamp(base.a, 0.0, 1.0); // legacy alpha is the fullbright share
    }
    albedo = max(albedo, vec3(FS_SKIN_MIN_ALBEDO));
    // With only bake faces marked, the material is the body mesh's own, the same for the skin and for
    // clothing baked into it, so it tells nothing apart there; it only stepped the weight (and the
    // scattering) at the edge between two body faces of different gloss. The tone test still applies.
    material = fs_skin_bakes_only > 0.5 ? 1.0 : fsSkinMaterial(surface, spec, env);

// Transmittance of the skin profile through s mm (Jimenez et al. 2010): the same six Gaussians,
// so red carries through far more skin than green and blue
vec3 fsSkinTransmittance(float s)
{
    float d = -s * s;
    return vec3(0.233, 0.455, 0.649) * exp(d / 0.0064) +
           vec3(0.100, 0.336, 0.344) * exp(d / 0.0484) +
           vec3(0.118, 0.198, 0.000) * exp(d / 0.187) +
           vec3(0.113, 0.007, 0.007) * exp(d / 0.567) +
           vec3(0.358, 0.004, 0.000) * exp(d / 1.99) +
           vec3(0.078, 0.000, 0.000) * exp(d / 7.41);
}

uniform float sss_radius;           // profile scale, 1 = measured human skin
