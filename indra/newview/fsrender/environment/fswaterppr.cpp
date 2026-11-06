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

#include "fsrender/environment/fswaterppr.h"
#include "fsrender/core/fsgpu.h"
#include "fsrender/core/fsshaderutil.h" // render-architecture: shared compute program build
    FSGPUTexture sKey;
    FSGPUTexture sSource;
        if (!program)
        sKey.release();
        sSource.release();
    // usage: both are loaded, stored and cleared (glClearTexSubImage); the source is also sampled by the water
    bool make_image(FSGPUTexture& image, U32 width, U32 height, U32 usage)
        FSGPUTextureDesc desc;
        desc.mWidth = width;
        desc.mHeight = height;
        desc.mFormat = GL_R32UI;
        desc.mUsage = usage;
        desc.mMinFilter = desc.mMagFilter = GL_NEAREST;
        return image.allocate(desc);
        if (sKey.isAllocated() && sSource.isAllocated() && width <= sAllocWidth && height <= sAllocHeight)
        const U32 alloc_width = (sKey.isAllocated() && sSmallFrames < FS_PPR_SHRINK_FRAMES) ? llmax(width, sAllocWidth) : width;
        const U32 alloc_height = (sKey.isAllocated() && sSmallFrames < FS_PPR_SHRINK_FRAMES) ? llmax(height, sAllocHeight) : height;
        const U32 image_usage = FSGPU::TEXTURE_STORAGE | FSGPU::TEXTURE_COPY_DST;
        if (!make_image(sKey, alloc_width, alloc_height, image_usage) ||
            !make_image(sSource, alloc_width, alloc_height, image_usage | FSGPU::TEXTURE_SAMPLED))
            if (sKey.isAllocated() || sSource.isAllocated())
        FSComputePass pass(sProgram);
        pass.texture(FS_PPR_UNIT_DEPTH, depth_tex);
        // Point sampling with compare mode off, whatever the depth texture's own state: on AMD a texelFetch through
        pass.image(0, sKey.name(), GL_READ_WRITE, GL_R32UI);
        pass.image(1, sSource.name(), GL_READ_WRITE, GL_R32UI);
            glClearTexSubImage(sKey.name(), 0, 0, 0, 0, (GLsizei)width, (GLsizei)height, 1, GL_RED_INTEGER, GL_UNSIGNED_INT, &none);
            glClearTexSubImage(sSource.name(), 0, 0, 0, 0, (GLsizei)width, (GLsizei)height, 1, GL_RED_INTEGER, GL_UNSIGNED_INT, &none);
                FSGPU::barrier(FSGPU::IMAGE_WRITE, FSGPU::IMAGE_READ | FSGPU::IMAGE_WRITE);
            pass.dispatch(groups_x, groups_y, 1);
        // the SSR samples the source; the next frame's passes store into both again
        pass.end(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ | FSGPU::IMAGE_WRITE);
        glBindSampler(FS_PPR_UNIT_DEPTH, 0);
        bind_untracked(FS_PPR_UNIT_SOURCE, sSource.name());
        if ((sKey.isAllocated() || sSource.isAllocated()) && !enabled())
        {
            release_images();
