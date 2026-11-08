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

#include "fsrender/lighting/fsspd.h"
#include "fsrender/core/fsgpu.h"
#include "fsrender/core/fsshaderutil.h" // render-architecture: shared compute program build
#include "llglslshader.h"
#include "llrender.h"
#include "llrendertarget.h"
    bool sProgramsTried = false;
    bool sProgramsReady = false;
    FSGPUBuffer sCounter;
    FSGPUTexture sHiZ;
        return FSShaderUtil::readShaderFile("deferred", file, "FSPerfSinglePassDownsample");
        std::string source = "#version 430 core\n";
        source += defines;
        source += body;
        return FSShaderUtil::buildComputeProgram(source, "FSPerfSinglePassDownsample", name);
        sCounter.release();
        sProgramsReady = false;
    }

    // Once per GL context (releaseGL starts over)
    bool ensure_programs()
    {
        if (sProgramsTried)
        {
            return sProgramsReady;
        }
        sProgramsTried = true;
        if (!sCounter.allocate(sizeof(GLuint), FSGPU::BUFFER_STORAGE, &zero, GL_DYNAMIC_DRAW))
        if (sHiZ.isAllocated())
        sHiZ.release();
        if (sHiZ.isAllocated() && width == sHiZWidth && height == sHiZHeight && levels == sHiZLevels)
        // stored by the downsampler, sampled by it for the next group and by the SSR
        FSGPUTextureDesc desc;
        desc.mWidth = width;
        desc.mHeight = height;
        desc.mLevels = levels;
        desc.mFormat = GL_R32F;
        desc.mUsage = FSGPU::TEXTURE_STORAGE | FSGPU::TEXTURE_SAMPLED;
        desc.mMinFilter = GL_NEAREST_MIPMAP_NEAREST;
        desc.mMagFilter = GL_NEAREST;
        if (!sHiZ.allocate(desc))
        FSComputePass pass(p.mProgram);
        pass.storage(FS_SPD_COUNTER_BINDING, sCounter.name());
            pass.texture(FS_SPD_UNIT_SOURCE, cur_src);
                pass.image(k, dst, GL_READ_WRITE, format, dst_level + (S32)(done + k));
            pass.dispatch(groups_x, groups_y, 1);
            // a further dispatch samples the last level, stores the next ones and counts on the group counter (the
            // last dispatch's barrier is end()'s, below)
            if (done + count < levels)
            {
                FSGPU::barrier(FSGPU::IMAGE_WRITE | FSGPU::STORAGE_WRITE,
                               FSGPU::SAMPLED_READ | FSGPU::IMAGE_WRITE | FSGPU::STORAGE_WRITE);
            }
        // the counter's unbind also unbinds the generic binding
        pass.end(FSGPU::IMAGE_WRITE | FSGPU::STORAGE_WRITE, FSGPU::SAMPLED_READ | FSGPU::IMAGE_WRITE | FSGPU::STORAGE_WRITE);
            if (sHiZ.isAllocated())
        if (!reduce(depth_tex, true, 0, width, height, sHiZ.name(), 0, levels, reverse_z ? OP_MAX : OP_MIN, RULE_ODD_OVERLAP,
        const bool use = sHiZBuilt && sHiZ.isAllocated() && width == sHiZSrcWidth && height == sHiZSrcHeight;
            bind_untracked(FS_SPD_UNIT_HIZ, sHiZ.name());
    {
        const U32 width = rt.getWidth();
        const U32 height = rt.getHeight();
