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
