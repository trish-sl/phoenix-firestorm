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

#include "fsrender/environment/fswaterobstacles.h"
#include "fsrender/core/fsgpu.h"
    FSGPUBuffer sCountPBO;                   // main thread makes it; deleted with the stream's order kept
        if (!sCountPBO.isAllocated() || sCountPBORes != res)
            // a pixel pack target the CPU reads back
            if (!sCountPBO.allocate((size_t)bytes, FSGPU::BUFFER_COPY_DST | FSGPU::BUFFER_READBACK, nullptr, GL_STREAM_READ))
                return false;
        glBindBuffer(GL_PIXEL_PACK_BUFFER, sCountPBO.name());
        if (sCountPBO.isAllocated())
            sCountPBO.release();
