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
    // The sun light program's hash when a set was submitted with the shader load (submitPrograms), null once the set
    // was checked on its first use or dropped: the plain set, the clustered lights' set
    LLUUID sSubmittedFrom[2];
    FSGPUBuffer sCommands;
    GLuint sLists = 0;          // raw: also a buffer texture's store, which FSGPUBuffer has no use for
    FSGPUBuffer sReadback;
        return FSShaderUtil::readShaderFile("deferred", file, "FSPerfTiledSoftenLight");
    // Render thread (or main thread, not recording), in stream order after the sample's copy: a fence behind it.
    // The sample is read once the fence has passed, so the read never waits for the GPU (or, on AMD, for the
    // driver's threads) to catch up.
    GLsync sSampleFence = nullptr; // render thread only
    void sample_fence(U64)
    {
        if (sSampleFence)
        {
            glDeleteSync(sSampleFence);
        }
        sSampleFence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    }

    // Render thread: a pending sample dropped with its buffer
    void sample_drop(U64)
    {
        if (sSampleFence)
        {
            glDeleteSync(sSampleFence);
            sSampleFence = nullptr;
        }
    }

    // Render thread (or main thread, not recording), asked once a frame while a sample is pending: reads it through
    // a mapping when its fence has passed, otherwise does nothing and is asked again.
        if (sSampleFence)
            const GLenum state = glClientWaitSync(sSampleFence, 0, 0);
            if (state == GL_TIMEOUT_EXPIRED)
            {
                return;
            }
            glDeleteSync(sSampleFence);
            sSampleFence = nullptr;
            if (state == GL_WAIT_FAILED)
            {
                name = 0; // logged without the sample's counts
            }
        }
        if (name && glMapNamedBufferRange && glUnmapNamedBuffer)
        {
            const void* mapped = glMapNamedBufferRange((GLuint)name, 0, sizeof(sSampleValues), GL_MAP_READ_BIT);
            if (mapped)
            {
                memcpy(sSampleValues, mapped, sizeof(sSampleValues));
                glUnmapNamedBuffer((GLuint)name);
            }
        sSubmittedFrom[1].setNull();
        sSubmittedFrom[0].setNull();
        // a set the shader load built from the same sun light program only needs checking
        const bool submit_set[2] = { plain && sSubmittedFrom[0] != gDeferredSoftenProgram.mShaderHash,
                                     clustered && sSubmittedFrom[1] != gDeferredSoftenProgram.mShaderHash };
        if (plain)
        {
            sSubmittedFrom[0].setNull();
        }
        if (clustered)
        {
            sSubmittedFrom[1].setNull();
        }
                if (!submit_set[set])
        if (submit_set[0] || submit_set[1])
        {
            LLShaderMgr::instance()->fsRunBatched(submit);
        }
        glBindBuffer(GL_DRAW_INDIRECT_BUFFER, sCommands.name());
        GLuint program = FSShaderUtil::buildComputeProgram(source, "FSPerfTiledSoftenLight", "the classify pass");
        if (!program)
        sCommands.release();
        if (sLists)
            glDeleteBuffers(1, &sLists);
        if (sSamplePending)
        {
            FSGLStream::recordCall(&sample_drop, 0);
        }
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
        if (sSamplePending && sFrame - sSampleFrame >= FS_TILE_STAT_DELAY &&
            !sSampleReady.load(std::memory_order_acquire))
            FSGLStream::recordCall(&read_sample, (U64)sReadback.name()); // again each frame until its fence passes
            if (sCommands.isAllocated() || sProgramsReady || sSubmittedFrom[0].notNull())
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
        if (!sSamplePending && sStatTimer.getElapsedTimeF32() >= 10.f && gGLManager.mHasDSA && glMapNamedBufferRange &&
            glCopyBufferSubData)
            sReadback.copyFrom(sCommands, 0, 0, sizeof(DrawCommand) * FS_LIST_COUNT);
            FSGLStream::recordCall(&sample_fence, 0);
        if (!sActive || !sQuad || !sCommands.isAllocated() || screen.getWidth() != sWidth || screen.getHeight() != sHeight)
    void submitPrograms()
        LLShaderMgr* mgr = LLShaderMgr::instance();
        if (!setting || !supported() || !mgr->fsIsBatching() || !soften.isComplete() || soften.mShaderFiles.empty())
        {
            return;
        }
        const bool with_clustered = FSClusteredLights::mergeWanted(soften);
        for (U32 set = 0; set < (with_clustered ? 2u : 1u); ++set)
        {
            for (U32 c = 0; c < CLASS_COUNT; ++c)
            {
                LLGLSLShader& program = set ? sClusteredPrograms[c] : sPrograms[c];
                if (setup_program(program, c, set == 1))
                {
                    mgr->fsCreateOptional(&program); // whether it built is checked on first use (build_sets)
                }
            }
            sSubmittedFrom[set] = soften.mShaderHash;
        }
    }

