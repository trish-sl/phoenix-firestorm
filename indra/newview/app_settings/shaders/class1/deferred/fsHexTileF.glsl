
// Hashes without sin(): stable for the large coordinates far out in a region
float fsATHash12(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

vec3 fsATHash32(vec2 p)
{
    vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yxz + 33.33);
    return fract((p3.xxy + p3.yzz) * p3.zyx);
}

const float FS_AT_HEX_SHARPNESS = 7.0;  // exponent on the barycentric weights
// A cell whose barycentric weight is under this share of the largest gets none and isn't fetched: sharpened, and with
// the steering all in its favour, it would add at most 0.4^7 / 0.4, 0.4% of the blend. About a third of the fetches
const float FS_AT_HEX_CUT = 0.4;
    // The triangle grid whose vertices are the hex cell centres (Mikkelsen's TriangleGrid)
    vec2 skewed = vec2(st.x - 0.57735027 * st.y, 1.15470054 * st.y);
    vec2 base_id = floor(skewed);
    vec3 temp = vec3(fract(skewed), 0.0);
    temp.z = 1.0 - temp.x - temp.y;
    float s = step(0.0, -temp.z);
    float s2 = 2.0 * s - 1.0;
    vec2 vtx[3];
    vtx[0] = base_id + vec2(s, s);
    vtx[1] = base_id + vec2(s, 1.0 - s);
    vtx[2] = base_id + vec2(1.0 - s, s);

    float cut = FS_AT_HEX_CUT * max(bary.x, max(bary.y, bary.z));
    bary *= vec3(greaterThanEqual(bary, vec3(cut)));
// Fetch tex in the cells fsHexCells worked out; ddx, ddy as for fsHexFetch. bary: its weights; a cell with none is
// not fetched and reads 0
                     vec3 bary, out vec4 c0, out vec4 c1, out vec4 c2)
    c0 = vec4(0.0);
    c1 = vec4(0.0);
    c2 = vec4(0.0);
    if (bary.x > 0.0) c0 = textureGrad(tex, uv0, rot0 * ddx, rot0 * ddy);
    if (bary.y > 0.0) c1 = textureGrad(tex, uv1, rot1 * ddx, rot1 * ddy);
    if (bary.z > 0.0) c2 = textureGrad(tex, uv2, rot2 * ddx, rot2 * ddy);
    fsHexFetchCells(tex, ddx, ddy, uv0, uv1, uv2, rot0, rot1, rot2, bary, c0, c1, c2);
