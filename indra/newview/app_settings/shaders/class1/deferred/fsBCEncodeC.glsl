/**
 * @file fsBCEncodeC.glsl
 * @brief FSRenderTextureCompress: one mip level of a texture encoded as BC1 or BC3 blocks, one thread a block.
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, The Phoenix Firestorm Project, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * The Phoenix Firestorm Project, Inc., 1831 Oakwood Drive, Fairmont, Minnesota 56031-3225 USA
 * http://www.firestormviewer.org
 * $/LicenseInfo$
 */

// fstexturecompress.cpp builds this twice: FS_BC_ALPHA 0 writes BC1 blocks (an RG32UI texel each), 1 writes BC3
// (RGBA32UI: the BC4 alpha block, then the colour block). The result is copied block for texel into the BC
// texture (glCopyImageSubData).
// Colour: the bounding box of the block's 16 colours, its diagonal chosen by the sign of the covariance with
// green (as stb_dxt and van Waveren's real-time DXT), inset by a 16th, the ends quantized to 565, each texel the
// nearest of the four palette colours. Alpha: the block's minimum and maximum, the eight value mode.

layout(local_size_x = 8, local_size_y = 8) in;

uniform sampler2D fs_bc_src;
uniform int fs_bc_level;            // the level of fs_bc_src read
uniform ivec2 fs_bc_size;           // its size in texels
uniform int fs_bc_srgb;
uniform ivec2 fs_bc_offset;         // where this level's blocks go in fs_bc_dst (a mip atlas)             // 1: fs_bc_src is sRGB, so texelFetch linearized it: back to the stored values

#if FS_BC_ALPHA || FS_BC_RG
layout(rgba32ui) writeonly uniform uimage2D fs_bc_dst;
#else
layout(rg32ui) writeonly uniform uimage2D fs_bc_dst;
#endif

vec3 to_srgb(vec3 c)
{
    c = clamp(c, 0.0, 1.0);
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}

// One BC4 block (eight value mode, its ends the block's minimum and maximum): the 64 bits as two words
uvec2 bc4_block(float v[16])
{
    float lo = 1.0;
    float hi = 0.0;
    for (int i = 0; i < 16; ++i)
    {
        lo = min(lo, v[i]);
        hi = max(hi, v[i]);
    }
    uint a0 = uint(round(hi * 255.0));
    uint a1 = uint(round(lo * 255.0));
    uint idx_lo = 0u;   // index bits 0..31 of the 48
    uint idx_hi = 0u;   // 32..47
    if (a0 > a1)
    {
        float f0 = float(a0) / 255.0;
        float f1 = float(a1) / 255.0;
        for (int i = 0; i < 16; ++i)
        {
            int t = int(round(clamp((v[i] - f1) / (f0 - f1), 0.0, 1.0) * 7.0));
            uint idx = t == 7 ? 0u : (t == 0 ? 1u : uint(8 - t));
            int bit = 3 * i;
            if (bit < 32)
            {
                idx_lo |= idx << bit;
                if (bit > 29)
                {
                    idx_hi |= idx >> (32 - bit);
                }
            }
            else
            {
                idx_hi |= idx << (bit - 32);
            }
        }
    }
    return uvec2(a0 | (a1 << 8) | (idx_lo << 16), (idx_lo >> 16) | (idx_hi << 16));
}

uint pack565(vec3 c)
{
    uvec3 q = uvec3(round(clamp(c, 0.0, 1.0) * vec3(31.0, 63.0, 31.0)));
    return (q.r << 11) | (q.g << 5) | q.b;
}

vec3 unpack565(uint v)
{
    return vec3(float((v >> 11) & 31u) / 31.0, float((v >> 5) & 63u) / 63.0, float(v & 31u) / 31.0);
}

void main()
{
    ivec2 block = ivec2(gl_GlobalInvocationID.xy);
    ivec2 blocks = (fs_bc_size + 3) / 4;
    if (block.x >= blocks.x || block.y >= blocks.y)
    {
        return;
    }

    vec4 texels[16];
    vec3 lo = vec3(1.0);
    vec3 hi = vec3(0.0);
    vec3 mean = vec3(0.0);
    float alo = 1.0;
    float ahi = 0.0;
    for (int i = 0; i < 16; ++i)
    {
        ivec2 p = min(block * 4 + ivec2(i & 3, i >> 2), fs_bc_size - 1);
        vec4 t = texelFetch(fs_bc_src, p, fs_bc_level);
        if (fs_bc_srgb != 0)
        {
            t.rgb = to_srgb(t.rgb);
        }
        t = clamp(t, 0.0, 1.0);
        texels[i] = t;
        lo = min(lo, t.rgb);
        hi = max(hi, t.rgb);
        mean += t.rgb;
        alo = min(alo, t.a);
        ahi = max(ahi, t.a);
    }
    mean *= 1.0 / 16.0;

#if FS_BC_RG
    // BC5 for tangent space normal maps: x and y each as its own BC4 block; z is rebuilt where they are sampled
    float rv[16];
    float gv[16];
    for (int i = 0; i < 16; ++i)
    {
        rv[i] = texels[i].r;
        gv[i] = texels[i].g;
    }
    imageStore(fs_bc_dst, block + fs_bc_offset, uvec4(bc4_block(rv), bc4_block(gv)));
    return;
#endif

    // the diagonal of the box the colours lie along: flip red and blue where they run against green
    float cov_rg = 0.0;
    float cov_bg = 0.0;
    for (int i = 0; i < 16; ++i)
    {
        vec3 d = texels[i].rgb - mean;
        cov_rg += d.r * d.g;
        cov_bg += d.b * d.g;
    }
    vec3 e0 = hi;
    vec3 e1 = lo;
    if (cov_rg < 0.0)
    {
        float t = e0.r; e0.r = e1.r; e1.r = t;
    }
    if (cov_bg < 0.0)
    {
        float t = e0.b; e0.b = e1.b; e1.b = t;
    }
    // inset a 16th of the range: the ends are rarely hit exactly and the error halves
    vec3 inset = (e0 - e1) / 16.0;
    e0 = clamp(e0 - inset, 0.0, 1.0);
    e1 = clamp(e1 + inset, 0.0, 1.0);

    uint c0 = pack565(e0);
    uint c1 = pack565(e1);
    if (c0 < c1)
    {
        uint t = c0; c0 = c1; c1 = t;
    }
    uint color_indices = 0u;
    if (c0 != c1)
    {
        vec3 p0 = unpack565(c0);
        vec3 p1 = unpack565(c1);
        vec3 pal[4] = vec3[4](p0, p1, (2.0 * p0 + p1) / 3.0, (p0 + 2.0 * p1) / 3.0);
        for (int i = 0; i < 16; ++i)
        {
            vec3 c = texels[i].rgb;
            float best = 1e9;
            uint idx = 0u;
            for (uint k = 0u; k < 4u; ++k)
            {
                vec3 d = c - pal[k];
                float e = dot(d, d);
                if (e < best)
                {
                    best = e;
                    idx = k;
                }
            }
            color_indices |= idx << (2 * i);
        }
    }
    uvec2 color_block = uvec2(c0 | (c1 << 16), color_indices);

#if FS_BC_ALPHA
    uint a0 = uint(round(ahi * 255.0));
    uint a1 = uint(round(alo * 255.0));
    uint alpha_lo = 0u;     // index bits 0..31 of the 48
    uint alpha_hi = 0u;     // 32..47
    if (a0 > a1)
    {
        float fa0 = float(a0) / 255.0;
        float fa1 = float(a1) / 255.0;
        for (int i = 0; i < 16; ++i)
        {
            // 0..7 from the minimum to the maximum; the eight value mode's order: 0 is a0, 1 is a1, then a0 to a1
            int t = int(round(clamp((texels[i].a - fa1) / (fa0 - fa1), 0.0, 1.0) * 7.0));
            uint idx = t == 7 ? 0u : (t == 0 ? 1u : uint(8 - t));
            int bit = 3 * i;
            if (bit < 32)
            {
                alpha_lo |= idx << bit;
                if (bit > 29)
                {
                    alpha_hi |= idx >> (32 - bit);
                }
            }
            else
            {
                alpha_hi |= idx << (bit - 32);
            }
        }
    }
    uint w0 = a0 | (a1 << 8) | (alpha_lo << 16);
    uint w1 = (alpha_lo >> 16) | (alpha_hi << 16);
    imageStore(fs_bc_dst, block + fs_bc_offset, uvec4(w0, w1, color_block.x, color_block.y));
#else
    imageStore(fs_bc_dst, block + fs_bc_offset, uvec4(color_block, 0u, 0u));
#endif
}
