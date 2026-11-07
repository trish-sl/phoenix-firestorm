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

#include "fsrender/shadows/fsscreenspaceshadows.h"
#include "fsrender/core/fsgpu.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/core/fsshaderutil.h" // render-architecture: shared compute program build
    FSGPUTexture sImage;
    FSGPUTexture sDist;
        return FSShaderUtil::readShaderFile("deferred", file, "FSRenderScreenSpaceShadows");
        GLuint program = FSShaderUtil::buildComputeProgram(source, "FSRenderScreenSpaceShadows", std::string(body_file) + " (" + defines + ")", "the fragment march is used");
        if (!program)
    void release_texture(FSGPUTexture& tex, U32& width, U32& height)
        tex.release();
    // usage: written by the compute passes, sampled by the fragment passes, plus extra_usage
    bool ensure_texture(FSGPUTexture& tex, U32& cur_width, U32& cur_height, GLenum format, U32 width, U32 height, U32 extra_usage = 0)
        if (tex.isAllocated() && cur_width == width && cur_height == height)
        FSGPUTextureDesc desc;
        desc.mWidth = width;
        desc.mHeight = height;
        desc.mFormat = format;
        desc.mUsage = FSGPU::TEXTURE_STORAGE | FSGPU::TEXTURE_SAMPLED | extra_usage;
        desc.mMinFilter = GL_NEAREST;
        desc.mMagFilter = GL_NEAREST;
        desc.mWrap = GL_CLAMP_TO_EDGE;
        if (!tex.allocate(desc))
        if (sImage.isAllocated() && sWidth == width && sHeight == height)
        if (!ensure_texture(sImage, sWidth, sHeight, GL_R8, width, height, FSGPU::TEXTURE_COPY_DST))
            glClearTexImage(sImage.name(), 0, GL_RED, GL_UNSIGNED_BYTE, &lit);
        if (!half && sDist.isAllocated())
            FSComputePass pass(sDown.mProgram);
            pass.texture(FS_SSS_UNIT_DEPTH, gbuffer.getDepth());
            pass.image(0, sDist.name(), GL_WRITE_ONLY, GL_R32F);
            pass.dispatch2D(grid_w, grid_h, FS_SSS_DOWN_GROUP, FS_SSS_DOWN_GROUP);
            pass.end(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ);
        FSComputePass pass(trace.mProgram);
        // the trace reads the nearest distances in place of the depth buffer at half resolution
        pass.texture(FS_SSS_UNIT_DEPTH, half ? sDist.name() : gbuffer.getDepth());
        pass.image(0, sImage.name(), GL_WRITE_ONLY, GL_R8);
            pass.dispatch(cols, rows, 1);
        // the filter samples it; the next frame's trace stores into it again
        pass.end(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ | FSGPU::IMAGE_WRITE);
            if (sImage.isAllocated() || sDist.isAllocated())
            sTemporal.release();    // and the history's
        GLuint visibility = sImage.name();
        else if (temporal_weight <= 0.f)
        {
            sTemporal.release();
        }
                    gGL.getTexUnit(dist_channel)->bindManual(LLTexUnit::TT_TEXTURE, sDist.name());
            fsDrawScreenTriangle(screen_triangle);
