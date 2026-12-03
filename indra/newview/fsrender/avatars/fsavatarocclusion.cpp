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

#include "fsrender/avatars/fsavatarocclusion.h"
#include "fsrender/core/fsgpu.h"
    FSGPUBuffer sUBO;
    if (!sUBO.isAllocated())
        if (!sUBO.allocate(BLOCK_VEC4 * sizeof(LLVector4), FSGPU::BUFFER_UNIFORM | FSGPU::BUFFER_UPLOAD | FSGPU::BUFFER_COPY_DST,
                           sBlock.data(), GL_STREAM_DRAW))
        sUBO.upload(0, caps * sizeof(LLVector4), sBlock.data());
        sUBO.upload(TOTAL_CAPSULES * sizeof(LLVector4), caps * sizeof(LLVector4), sBlock.data() + TOTAL_CAPSULES);
        sUBO.upload(TOTAL_CAPSULES * 2 * sizeof(LLVector4), count * sizeof(LLVector4), sBlock.data() + TOTAL_CAPSULES * 2);
    glBindBufferBase(GL_UNIFORM_BUFFER, UBO_BINDING, sUBO.name());
    sUBO.release();
