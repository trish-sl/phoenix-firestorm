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

#include "fsrender/transparency/fsvboit.h"
#include "fsrender/core/fsgpu.h"
#include "fsrender/core/fsshaderutil.h" // render-architecture: shared compute program build
#include "fsrender/environment/fsvolumetricfog.h"
#include "fsrender/gpudriven/fsgddcommon.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llglslshader.h"
#include "llviewercontrol.h"
#include "llviewershadermgr.h"
    FSGPUTexture sExtinction;
    FSGPUTexture sOverflow;
    FSGPUTexture sTransmittance;
    GLuint sWarp = 0;           // 1D: made by hand, FSGPUTexture has no 1D textures
        return FSShaderUtil::readShaderFile("deferred", file, "FSRenderAlphaVBOIT");
        GLuint program = FSShaderUtil::buildComputeProgram(source, "FSRenderAlphaVBOIT", "the integration");
        if (!program)
        sExtinction.release();
        sOverflow.release();
        sTransmittance.release();
    // One image of the grid: read and written by the splat and the integration, plus extra_usage
    bool make_grid_texture(FSGPUTexture& tex, GLenum target, U32 width, U32 height, U32 depth, GLenum format, GLenum filter,
                           U32 extra_usage = 0)
    {
        FSGPUTextureDesc desc;
        desc.mTarget = target;
        desc.mWidth = width;
        desc.mHeight = height;
        desc.mDepth = depth;
        desc.mFormat = format;
        desc.mUsage = FSGPU::TEXTURE_STORAGE | extra_usage;
        desc.mMinFilter = filter;
        desc.mMagFilter = filter;
        desc.mWrap = GL_CLAMP_TO_EDGE;
        return tex.allocate(desc);
    }

        FSComputePass pass(sProgram);
        pass.image(0, sExtinction.name(), GL_READ_WRITE, GL_R32UI, 0, true);
        pass.image(1, sOverflow.name(), GL_READ_WRITE, GL_R32UI);
        pass.image(2, sTransmittance.name(), GL_WRITE_ONLY, GL_R16F, 0, true);
        pass.dispatch2D(sWidth, sHeight, 8, 8);
        // the alpha samples the transmittance; the next splat adds into the cleared images
        pass.end(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ | FSGPU::IMAGE_WRITE);
        if (sExtinction.isAllocated() && width == sWidth && height == sHeight && slices == sSlices && warp_entries <= sWarpCapacity &&
        {
        }

        // the grid's images (the transmittance is also sampled by the alpha passes), and the depth warp
        sWarp = make_texture();
        if (!make_grid_texture(sExtinction, GL_TEXTURE_3D, width, height, slices / 2, GL_R32UI, GL_NEAREST) ||
            !make_grid_texture(sTransmittance, GL_TEXTURE_3D, width, height, slices, GL_R16F, GL_LINEAR, FSGPU::TEXTURE_SAMPLED) ||
        {
            release_textures();
            return false;
        }

        // the warp set up on a unit LLRender doesn't track, its own active unit put back after
        const F32 split = llmax((F32)split_setting, 0.f);
        LLVector4a cam;
        cam.load3(origin.mV);
        for (LLCullResult::sg_iterator i = begin; i != end; ++i)
        {
            LLSpatialGroup* group = *i;
            {
                continue;
            }
            LLSpatialBridge* bridge = group->getSpatialPartition()->asBridge();
            const LLVector4a* ext = bridge ? bridge->getSpatialExtents() : group->getExtents();
            if (split > 0.f)
            {
                LLVector4a closest;
                closest.setMax(ext[0], cam);
                closest.setMin(closest, ext[1]);
                LLVector4a delta;
            if (sExtinction.isAllocated())
            FSVolumetricFog::noteSurfaceWanted(); // hidden alpha takes the cheap tier, which reads the froxel grid
        }
        sGPUDriven = fsGDDEnabled();
        glBindImageTexture(FS_VBOIT_IMAGE_EXTINCTION, sExtinction.name(), 0, GL_TRUE, 0, GL_READ_WRITE, GL_R32UI);
        glBindImageTexture(FS_VBOIT_IMAGE_OVERFLOW, sOverflow.name(), 0, GL_FALSE, 0, GL_READ_WRITE, GL_R32UI);
        FSGPU::barrier(FSGPU::IMAGE_WRITE, FSGPU::IMAGE_READ | FSGPU::IMAGE_WRITE);
        dispatch_integration(false);
        bind_untracked(FS_VBOIT_UNIT_TRANSMITTANCE, GL_TEXTURE_3D, sTransmittance.name());
    void deferUniforms(LLGLSLShader& shader)
        shader.fsDeferUniform4f(fs_vboit_depth, sLogNear, sVirtualPerLog, (F32)sVirtual, (F32)sSlices);
        shader.fsDeferUniform4f(fs_vboit_sample, sInvScreenX, sInvScreenY, sBias, sCheapBelow);
    }

        // Submitted with the load's other programs and checked by finishSplatPrograms. Optional, so a failure leaves
        // plain WBOIT instead of failing the whole deferred load
            LLShaderMgr::instance()->fsCreateOptional(&sSplatPrograms[i]);
        }
        return true;
    }

    bool finishSplatPrograms()
    {
        bool success = sSplatCount != 0;
            if (!LLShaderMgr::instance()->fsFinishOptional(&sSplatPrograms[i]))
        if (sExtinction.isAllocated() || sSplatTarget.isComplete())
