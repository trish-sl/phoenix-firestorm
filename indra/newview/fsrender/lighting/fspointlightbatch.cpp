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
#include "llviewerprecompiledheaders.h"

#include "fsrender/lighting/fspointlightbatch.h"
        // One upload for every light this frame, padded to whole 16 KB chunks so each
        // bound range backs the shader's full uniform block. A uniform block the CPU fills each frame.
        const U32 chunks = (count + FS_LIGHTS_PER_DRAW - 1) / FS_LIGHTS_PER_DRAW;
        mData.resize((size_t)chunks * FS_LIGHTS_PER_DRAW * FS_VEC4_PER_LIGHT, LLVector4(0.f, 0.f, 0.f, 0.f));

        if (mBoxVB.notNull() &&
            mUBO.allocate((size_t)chunks * FS_CHUNK_BYTES, FSGPU::BUFFER_UNIFORM | FSGPU::BUFFER_UPLOAD, mData.data(),
                          GL_STREAM_DRAW))
                glBindBufferRange(GL_UNIFORM_BUFFER, FS_UBO_BINDING, mUBO.name(), (GLintptr)chunk * FS_CHUNK_BYTES, FS_CHUNK_BYTES);
    mUBO.release();
