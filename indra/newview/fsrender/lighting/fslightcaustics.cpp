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
#include "fsrender/core/fstemporalfilter.h"
#include "fstaajitter.h"
#include "llviewercontrol.h"
#include "llviewershadermgr.h"
    FSTemporalFilter sTemporal("Light caustics");   // FSRenderTemporalFilter: their history
    bool sFiltered = false;                 // this frame's are in sTemporal
        for (FSGPUTexture& img : sImages)
            img.release();
        FSTemporalFilter::unloadProgram();
        sTemporal.release();
        shader.mShaderFiles.clear();
        shader.clearPermutations();
        shader.mShaderLevel = LLViewerShaderMgr::instance()->getShaderLevel(LLViewerShaderMgr::SHADER_DEFERRED);
        if (!shader.createShader())
        {
        if (sWidth == width && sHeight == height && sImages[0].isAllocated() && sTarget.isComplete())
        FSGPUTextureDesc desc;
        desc.mHeight = height;
        desc.mFormat = GL_R32UI;
        desc.mUsage = FSGPU::TEXTURE_STORAGE | FSGPU::TEXTURE_SAMPLED | FSGPU::TEXTURE_COPY_DST;
        desc.mMinFilter = desc.mMagFilter = GL_NEAREST;
        desc.mWrap = GL_REPEAT;     // the GL default these had
        for (FSGPUTexture& img : sImages)
            if (!img.allocate(desc))
        sFiltered = false;
        if (!setting() && sWidth)
        {
            // turned off: its images and history go (the programs stay, the temporal filter's is shared with SSR)
        for (const FSGPUTexture& img : sImages)
            glClearTexImage(img.name(), 0, GL_RED_INTEGER, GL_UNSIGNED_INT, &zero);
            glBindImageTexture(i, sImages[i].name(), 0, GL_FALSE, 0, GL_READ_WRITE, GL_R32UI);
        // the resolve samples the splats; the next frame's splat adds into them again
        FSGPU::barrier(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ | FSGPU::IMAGE_WRITE);
                gGL.getTexUnit(unit + i)->bindManual(LLTexUnit::TT_TEXTURE, sImages[i].name());
        // FSRenderTemporalFilter: the splats change with every frame's step offsets; their history smooths the grain
        static LLCachedControl<F32> weight(gSavedSettings, "FSRenderTemporalFilterCaustics", 0.9f);
        if (sRendered && weight > 0.f)
        {
            // A loose clamp (3): a focused streak lands a few texels from last frame's, so a tight one would drop
            // its history and the streaks would jump
            sFiltered = sTemporal.apply(pipe, sTarget.getTexture(), width, height, GL_RGBA16F, weight, 3.f);
        }
        else if (weight <= 0.f)
        {
            sTemporal.release(); // not filtered: its history goes
        }
            gGL.getTexUnit(unit)->bindManual(LLTexUnit::TT_TEXTURE, sFiltered ? sTemporal.texture() : sTarget.getTexture());
