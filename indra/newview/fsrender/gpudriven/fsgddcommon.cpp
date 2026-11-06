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

#include "llviewerprecompiledheaders.h"

#include "fsrender/gpudriven/fsgddcommon.h"
namespace
{
    // An own buffer's uses: uploaded from the CPU, read as target is, and copied from
    U32 own_usage(GLenum target)
    {
        U32 usage = FSGPU::BUFFER_UPLOAD | FSGPU::BUFFER_COPY_DST | FSGPU::BUFFER_COPY_SRC;
        switch (target)
        {
            case GL_SHADER_STORAGE_BUFFER:
                usage |= FSGPU::BUFFER_STORAGE;
                break;
            case GL_DRAW_INDIRECT_BUFFER:
                usage |= FSGPU::BUFFER_INDIRECT;
                break;
            case GL_ARRAY_BUFFER:
                usage |= FSGPU::BUFFER_VERTEX;
                break;
            case GL_ELEMENT_ARRAY_BUFFER:
                usage |= FSGPU::BUFFER_INDEX;
                break;
            case GL_UNIFORM_BUFFER:
                usage |= FSGPU::BUFFER_UNIFORM;
                break;
            default:
                break;
        }
        return usage;
    }
}

        mOwn.allocate(size, own_usage(target), bytes ? data : nullptr, usage);
        mOwn.allocate(size, own_usage(target), nullptr, usage);
            mOwn.upload(0, bytes, data);
    glBindBuffer(target, mOwn.name());
    mName = mOwn.name();
    if (mName != mOwn.name() && !ring_slice_current(mRingFrame, mRingGeneration))
        else if (mName == mOwn.name())
            mOwn.upload(mOffset + offset, bytes, data);
        }
        else
        {   // a ring slice (sub data)
    if (mName == mOwn.name())
        glBindBufferBase(target, index, mOwn.name());
    mOwn.release();
