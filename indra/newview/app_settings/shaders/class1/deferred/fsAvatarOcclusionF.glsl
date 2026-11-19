// Weather: capsules on the skeletons of the nearest avatars, which the lying snow keeps off
// (fsSnowCoverF.glsl).

// Linked as an extra fragment object into the snow pass program when FS_AVATAR_OCCLUSION is
// defined. fsavatarocclusion.cpp fills the block each frame in eye space: per avatar FS_CAP_PER_AVATAR
// capsules (start + radius, end) and a bounding sphere around them, so a pixel away from every avatar
// costs one distance test per avatar.

#define FS_CAP_AVATARS 16
#define FS_CAP_PER_AVATAR 14

layout(std140) uniform FSAvatarCapsules
{
    vec4 fs_cap_a[FS_CAP_AVATARS * FS_CAP_PER_AVATAR];  // xyz: start, w: radius (0: no capsule)
    vec4 fs_cap_b[FS_CAP_AVATARS * FS_CAP_PER_AVATAR];  // xyz: end
    vec4 fs_cap_bounds[FS_CAP_AVATARS];                 // xyz: centre, w: radius of influence
};

uniform vec4 fs_cap_params; // x: avatars in the block, yzw unused
{
    int avatars = int(fs_cap_params.x);
    for (int av = 0; av < FS_CAP_AVATARS; ++av)
    {
        if (av >= avatars)
        {
            break;
        }
        vec4 bounds = fs_cap_bounds[av];
        vec3 d = pos - bounds.xyz;
        if (dot(d, d) > bounds.w * bounds.w)
        {
            continue;
        }
        for (int c = 0; c < FS_CAP_PER_AVATAR; ++c)
        {
            int i = av * FS_CAP_PER_AVATAR + c;
            vec4 a = fs_cap_a[i];
            if (a.w <= 0.0)
            {
                continue;
            }
            float t = clamp(dot(pos - a.xyz, ab) / max(dot(ab, ab), 1e-6), 0.0, 1.0);
