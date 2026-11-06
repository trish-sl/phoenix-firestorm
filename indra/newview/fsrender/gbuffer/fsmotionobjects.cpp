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

#include "fsrender/core/fsgpu.h"
        FSGPUBuffer mBuffer;    // the positions (vec4) of mStart..mEnd as the last motion pass saw them
            f.second.mBuffer.release();
    FSGPUBuffer sPaletteBuffer;
        sPaletteBuffer.allocate(half * 2 * sizeof(F32), FSGPU::BUFFER_UNIFORM | FSGPU::BUFFER_UPLOAD, nullptr, GL_STREAM_DRAW);
        const size_t cur_floats = llmin(cur.size(), half);
        const size_t prev_floats = llmin(prev.size(), half);
        if (cur_floats)
        {
            sPaletteBuffer.upload(0, cur_floats * sizeof(F32), cur.data());
        }
        if (prev_floats)
        {
            sPaletteBuffer.upload(half * sizeof(F32), prev_floats * sizeof(F32), prev.data());
        }
        glBindBufferBase(GL_UNIFORM_BUFFER, PALETTE_BINDING, sPaletteBuffer.name());
        sPaletteBuffer.release();
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, FLEXI_BINDING, st.mBuffer.name());
                // read by the motion shader's storage block, written by the copy below
                st.mBuffer.release();
                st.mBuffer.allocate((size_t)c.mBytes, FSGPU::BUFFER_STORAGE | FSGPU::BUFFER_COPY_DST, nullptr, GL_DYNAMIC_COPY);
            st.mBuffer.copyFrom(c.mSrcBuffer, c.mSrcOffset, 0, (size_t)c.mBytes);
                    it->second.mBuffer.release();
    FSFrameHooks::Registration sMake(FSFramePoint::AfterGBuffer, 10, "FS Motion Vectors Objects", FTM_FS_MOTION_OBJECTS, &make, &make_active,
                                     { FSFrameHooks::reads(FSFrameResource::DEPTH, FSGPU::SAMPLED_READ),
                                       FSFrameHooks::writes(FSFrameResource::MOTION, FSGPU::ATTACHMENT) });
