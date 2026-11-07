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

#include "fsrender/geometry/fsskinpalettebuffer.h"
#include "fsrender/core/fsgpu.h"
    FSGPUBuffer sBuffer;
    constexpr U32 BUFFER_USAGE = FSGPU::BUFFER_UNIFORM | FSGPU::BUFFER_STORAGE | FSGPU::BUFFER_UPLOAD | FSGPU::BUFFER_COPY_DST;
    // Gives the buffer new storage of sCapacity bytes; ranges already drawn with keep the old one. False only when
    // there was no buffer and none could be made.
    bool orphan()
        if (!sBuffer.allocate(sCapacity, BUFFER_USAGE, nullptr, GL_STREAM_DRAW))
        {
            return false;
        }
        return true;
        if (sBuffer.isAllocated())
        if (!orphan())
            sCapacity = 0;
    sBuffer.upload(offset, bytes, sScratch.data());
        glBindBufferRange(GL_UNIFORM_BUFFER, LLGLSLShader::UB_FS_SKIN_PALETTE, sBuffer.name(), offset, sBlockBytes);
    return sBuffer.name();
            return sBuffer.isAllocated();
    sBuffer.release();
