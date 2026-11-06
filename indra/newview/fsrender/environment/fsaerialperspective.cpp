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

#include "fsrender/environment/fsaerialperspective.h"
#include "fsrender/core/fsgpu.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/core/fsframedata.h" // render-architecture: FSFrameData::isScenePass
#include "fsrender/core/fsrenderlifecycle.h"
    FSGPUTexture sVolume;
        sVolume.release();
        if (sVolume.isAllocated() && columns == sColumns && rows == sRows && slices == sSlices && sTarget.isComplete())
        // stored by the bake, sampled where the lookup is read
        FSGPUTextureDesc desc;
        desc.mTarget = GL_TEXTURE_3D;
        desc.mWidth = columns;
        desc.mHeight = rows;
        desc.mDepth = slices;
        desc.mFormat = GL_RGBA16F;
        desc.mUsage = FSGPU::TEXTURE_STORAGE | FSGPU::TEXTURE_SAMPLED;
        if (!sVolume.allocate(desc))
        if (!FSFrameData::isScenePass())
            if (sVolume.isAllocated())
        glBindImageTexture(FS_AP_IMAGE_OUT, sVolume.name(), 0, GL_TRUE, 0, GL_WRITE_ONLY, GL_RGBA16F);
            fsDrawScreenTriangle(gPipeline.mScreenTriangleVB);
        FSGPU::barrier(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ);
        bind_untracked(FS_AP_UNIT_VOLUME, GL_TEXTURE_3D, sVolume.name());
        const bool active = sVolume.isAllocated() && sBuiltFrame == LLFrameTimer::getFrameCount() && FSFrameData::isScenePass();
        if (sVolume.isAllocated())
