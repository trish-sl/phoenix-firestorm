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

#include "fsrender/lighting/fstiledsoften.h"
#include "fsrender/core/fsgpu.h"
#include "fsrender/core/fsshaderutil.h" // render-architecture: shared compute program build
#include "fsrender/lighting/fsclusteredlights.h"
    FSGPUBuffer sCommands;
    GLuint sLists = 0;          // raw: also a buffer texture's store, which FSGPUBuffer has no use for
    FSGPUBuffer sReadback;
        return FSShaderUtil::readShaderFile("deferred", file, "FSPerfTiledSoftenLight");
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, sCommands.name());
        GLuint program = FSShaderUtil::buildComputeProgram(source, "FSPerfTiledSoftenLight", "the classify pass");
        if (!program)
        sCommands.release();
        if (sLists)
            glDeleteBuffers(1, &sLists);
        sReadback.release();
        sLists = sListTexture = 0;
        if (sCommands.isAllocated() && sWidth == width && sHeight == height)
        glGenBuffers(1, &sLists);
        if (!sLists || !sListTexture)
        // the commands: reset from the CPU each frame, written by the classifier, drawn from, copied for the sample;
        // the sample: copied into and read back
        if (!sCommands.allocate(sizeof(DrawCommand) * FS_LIST_COUNT,
                                FSGPU::BUFFER_STORAGE | FSGPU::BUFFER_INDIRECT | FSGPU::BUFFER_UPLOAD |
                                    FSGPU::BUFFER_COPY_DST | FSGPU::BUFFER_COPY_SRC,
                                nullptr, GL_DYNAMIC_DRAW) ||
            !sReadback.allocate(sizeof(DrawCommand) * FS_LIST_COUNT, FSGPU::BUFFER_COPY_DST | FSGPU::BUFFER_READBACK,
                                nullptr, GL_STREAM_READ))
        sCommands.upload(0, sizeof(commands), commands);
        FSComputePass pass(sCompute);
        pass.texture(FS_TILE_UNIT, flags);
        pass.storage(FS_TILE_COMMAND_BINDING, sCommands.name());
        pass.storage(FS_TILE_LIST_BINDING, sLists);
        pass.dispatch(sTilesX, sTilesY, 1);
        // the draws read the commands, and the lists through the buffer texture (the storage unbinds also unbind
        // the generic binding)
        pass.end(FSGPU::STORAGE_WRITE,
                 FSGPU::INDIRECT_READ | FSGPU::SAMPLED_READ | FSGPU::STORAGE_READ | FSGPU::BUFFER_TRANSFER);
            sReadback.copyFrom(sCommands, 0, 0, sizeof(DrawCommand) * FS_LIST_COUNT);
        if (!sActive || !sQuad || !sCommands.isAllocated() || screen.getWidth() != sWidth || screen.getHeight() != sHeight)
