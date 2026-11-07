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

#include "llviewerprecompiledheaders.h"

#include "fsrender/lighting/fsspotlightbatch.h"
#include <cmath>
    // The light volume. The shader lights nothing outside the light's sphere (centre pos, radius s)
    // or on the apex side of the projector's near plane (proj_tc.z < 0 before the divide). It does
    // light the rest of that sphere: also outside the projection's sides (the legacy branch's
    // reflection of the projector) and past far_clip (never tested). So the box bounds the part of
    // the sphere beyond the near plane, in the light's frame, where the projector looks down -Z.
    // The near plane lies scale.z / 2 past the sphere's centre, so that is under half the sphere.
    const glm::mat4 agent_to_light = glm::affineInverse(light_to_agent);
    const glm::vec4 centre_l = agent_to_light * glm::vec4(pos.mV[VX], pos.mV[VY], pos.mV[VZ], 1.f);
    const F32 centre_fwd = -centre_l.z; // the sphere's centre, as a distance down -Z
    // Where trans * light_proj gives z = 0 (z_clip = -w): near_clip for a -1..1 depth range, taken from the
    // matrix so a 0..1 range would be covered too. Without a usable value, the whole sphere.
    F32 cut = centre_fwd - s;
    const F32 proj_den = light_proj[2][2] - 1.f;
    if (proj_den != 0.f)
    {
        const F32 m_cut = light_proj[3][2] / proj_den;
        if (std::isfinite(m_cut))
        {
            cut = llmax(m_cut, centre_fwd - s);
        }
    }
    // Room for float error in the shader's projection and sphere test
    const F32 pad = 0.01f + 0.001f * s;
    const F32 z_near = cut - pad;
    const F32 z_far = centre_fwd + s + pad;
    if (cut >= centre_fwd + s)
    {
        return; // the sphere lies wholly behind the near plane: the stock pass discards every pixel
    }
    // Widest across at the near plane when that lies past the centre (a cap), else the full radius
    const F32 past = cut - centre_fwd;
    const F32 half_xy = (past > 0.f ? sqrtf(llmax(s * s - past * past, 0.f)) : s) + pad;
    const F32 half_z = 0.5f * (z_far - z_near);
    const glm::vec3 box_l(centre_l.x, centre_l.y, -0.5f * (z_near + z_far));

    const glm::vec3 box_centre = glm::vec3(light_to_agent * glm::vec4(box_l, 1.f));
    const glm::vec3 box_x = glm::normalize(glm::vec3(light_to_agent[0])) * half_xy;
    const glm::vec3 box_y = glm::normalize(glm::vec3(light_to_agent[1])) * half_xy;
    const glm::vec3 box_z = glm::normalize(glm::vec3(light_to_agent[2])) * half_z;

    // Inside: the camera within this box grown by the stock rule's 0.2 m (its faces then can't be
    // clipped by the camera's near plane when drawn from outside). The caller's flag is for the stock
    // box, which this box is not inside of when it is turned (its corners reach past the stock cube).
    const glm::vec4 cam_l = agent_to_light * mInvView[3];
    constexpr F32 inside_margin = 0.2f;
    const bool box_inside = fabsf(cam_l.x - box_l.x) <= half_xy + inside_margin &&
                            fabsf(cam_l.y - box_l.y) <= half_xy + inside_margin &&
                            fabsf(cam_l.z - box_l.z) <= half_z + inside_margin;

// beyond the light's radius or on the apex side of its near plane, and what is left of the sphere
// lies in the box (add()). The box is convex, which is all the argument needs. With the camera up to 0.2 m
        // Draw order: outside lights first, then inside, each sorted by texture. Lights add,
        // so the order changes nothing on screen.
        // Reused, and sorted with the index as the last key: stable_sort's order without its
        // temporary buffer, and no new vector every frame
        std::vector<U32>& order = mOrder;
        order.resize(count);
        std::iota(order.begin(), order.end(), 0);
        std::sort(order.begin(), order.end(), [this](U32 a, U32 b)
            const Light& la = mLights[a];
            const Light& lb = mLights[b];
            if (la.mInside != lb.mInside)
                return !la.mInside;
            }
            if (la.mTexture.get() != lb.mTexture.get())
                return la.mTexture.get() < lb.mTexture.get();
            return a < b;
        });

        // One upload, plus a block's worth of padding so the last draw's 16 KB range is backed.
        mData.assign((size_t)count * FS_VEC4_PER_LIGHT + FS_BLOCK_VEC4, LLVector4(0.f, 0.f, 0.f, 0.f));
        for (U32 k = 0; k < count; ++k)
        {
            const U32 src = mLights[order[k]].mFirst;
            std::copy(mStaging.begin() + src, mStaging.begin() + src + FS_VEC4_PER_LIGHT,
                      mData.begin() + (size_t)k * FS_VEC4_PER_LIGHT);
        }
        // a uniform block the CPU fills each frame
        if (mBoxVB.notNull() &&
            mUBO.allocate(mData.size() * sizeof(LLVector4), FSGPU::BUFFER_UNIFORM | FSGPU::BUFFER_UPLOAD, mData.data(),
                          GL_STREAM_DRAW))
                        glBindBufferRange(GL_UNIFORM_BUFFER, FS_UBO_BINDING, mUBO.name(), (GLintptr)range_offset, FS_BLOCK_BYTES);
    mUBO.release();
