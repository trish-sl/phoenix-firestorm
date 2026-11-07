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
#include "fsrender/environment/fsvolumetricfog.h"
#include "fsrender/core/fsgpu.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/core/fsframedata.h" // render-architecture: FSFrameData::isScenePass
#include "fsrender/environment/fsfoginterior.h"
#include "fsrender/lighting/fsprobeblend.h" // FSProbeBlend::shCoeffs, for the column setup's sky ambient
    FSGPUTexture sVolume;
    LLUUID sFroxelSubmittedFrom;    // gFSVolumetricFogInjectProgram's hash when it was submitted with the shader load
    FSGPUTexture sFar;              // R32F 2D, columns x rows: the farthest opaque view depth under each column
    FSGPUTexture sSurface;
        if (sSurface.isAllocated())
        sSurface.release();
        sFar.release();
        sColumns.release();
        sVolume.release();
        {
            sDefineKnown = LLGLSLShader::sGlobalDefines.count("FS_VOLUMETRIC_FOG") ? 1 : 0;
        }
        return sDefineKnown != 0;
    }

    const char* const STAGE_NAMES[STAGE_COUNT] = { "the depth reduction", "the column setup", "the integration" };

    // The whole source of a stage's program, empty when the file can't be read
    std::string stage_source(U32 stage)
    {
            return body;
        return head + "#define " + STAGE_DEFINES[stage] + " 1\n" + body;
    void setup_froxel_program()
    {
    }

        sFroxelSubmittedFrom.setNull();

        // With the fog on, the split passes' programs compile with this load's rather than in the first world frame
        LLShaderMgr* mgr = LLShaderMgr::instance();
        if (!mgr->fsIsBatching() || !glDispatchCompute || !walk.isComplete() || walk.mShaderFiles.empty())
        {
            return;
        }
        for (U32 i = 0; i < STAGE_COUNT; ++i)
        {
            const std::string source = stage_source(i);
            if (!source.empty())
            {
                FSShaderUtil::submitComputeProgram(source, "FSRenderVolumetricFog", STAGE_NAMES[i]);
            }
        }
        setup_froxel_program();
        mgr->fsCreateOptional(&sFroxelProgram); // whether it built is checked on first use (ensure_froxel_program)
        sFroxelSubmittedFrom = walk.mShaderHash;
            const std::string source = stage_source(i);
            const GLuint id = source.empty() ? 0 :
                FSShaderUtil::buildComputeProgram(source, "FSRenderVolumetricFog", STAGE_NAMES[i],
                                                  "the single pass column walk is used");
    // sFroxelProgram, from the shader load (forget_programs) or built here
        bool ok = sFroxelSubmittedFrom == walk.mShaderHash;
        if (ok)
        {
            ok = sFroxelProgram.isComplete(); // the shader load finished it
        }
        else
        {
            setup_froxel_program();
            ok = sFroxelProgram.createShader();
        }
        sFroxelSubmittedFrom.setNull();
        ok = ok && sFroxelProgram.mShaderLevel == walk.mShaderLevel;
        // building binds the program and unbinds it (LLGLSLShader::unbind clears the bound shader's bookkeeping):
        // the program and the bookkeeping go back to what was bound
        glUseProgram(bound);
        if (sFar.isAllocated() && sColumns.isAllocated() && sAtlas.isComplete())
        // the farthest depth: stored and loaded by the column programs only
        FSGPUTextureDesc far_desc;
        far_desc.mWidth = sWidth;
        far_desc.mHeight = sHeight;
        far_desc.mFormat = GL_R32F;
        far_desc.mUsage = FSGPU::TEXTURE_STORAGE;
        far_desc.mMinFilter = far_desc.mMagFilter = GL_NEAREST;
        // the column data: stored by the column setup, sampled by the inject, loaded by the integration
        FSGPUTextureDesc columns_desc;
        columns_desc.mTarget = GL_TEXTURE_3D;
        columns_desc.mWidth = sWidth;
        columns_desc.mHeight = sHeight;
        columns_desc.mFormat = GL_RGBA32F;
        columns_desc.mUsage = FSGPU::TEXTURE_STORAGE | FSGPU::TEXTURE_SAMPLED;
        columns_desc.mMinFilter = columns_desc.mMagFilter = GL_NEAREST;
        if (!sFar.allocate(far_desc) || !sColumns.allocate(columns_desc))
        if (sSurface.isAllocated())
        // stored by the inject, filled by the integration, sampled by the forward alpha
        FSGPUTextureDesc desc;
        desc.mTarget = GL_TEXTURE_3D;
        desc.mWidth = sWidth;
        desc.mHeight = sHeight;
        desc.mDepth = sSlices;
        desc.mFormat = GL_RGBA16F;
        desc.mUsage = FSGPU::TEXTURE_STORAGE | FSGPU::TEXTURE_SAMPLED;
        return sSurface.allocate(desc);
        if (sVolume.isAllocated() && width == sWidth && height == sHeight && slices == sSlices && sTarget.isComplete())
        // stored by the inject or the integration, sampled by the fog
        FSGPUTextureDesc desc;
        desc.mTarget = GL_TEXTURE_3D;
        desc.mWidth = width;
        desc.mHeight = height;
        desc.mDepth = slices;
        desc.mFormat = GL_RGBA16F;
        desc.mUsage = FSGPU::TEXTURE_STORAGE | FSGPU::TEXTURE_SAMPLED;
        if (!sVolume.allocate(desc))
        if (!FSFrameData::isScenePass())
            if (sVolume.isAllocated())
        if (!alpha_froxel && sSurface.isAllocated())
                {
                    FSComputePass pass(reduce.mProgram);
                    pass.texture(FS_VFOG_UNIT_COMPUTE, depth_texture);
                    glUniform4i(reduce.mSize, (GLint)width, (GLint)height, (GLint)gbuffer.getWidth(), (GLint)gbuffer.getHeight());
                    glUniform4f(reduce.mDecode, inv_depth_proj[2][2], inv_depth_proj[3][2], inv_depth_proj[2][3], inv_depth_proj[3][3]);
                    pass.image(0, sFar.name(), GL_WRITE_ONLY, GL_R32F);
                    pass.dispatch(width, height, 1);     // a work group per column
                    pass.end(FSGPU::IMAGE_WRITE, FSGPU::IMAGE_READ);
                }
                FSComputePass pass(columns.mProgram);
                const F32 env_mat[] = { m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10] };
                glUniformMatrix3fv(columns.mEnvMat, 1, GL_TRUE, env_mat);
                if (sh_ok)
                {
                    pass.texture(FS_VFOG_UNIT_COMPUTE, sh.getTexture());
                }
                pass.image(0, sFar.name(), GL_READ_ONLY, GL_R32F);
                pass.image(1, sColumns.name(), GL_WRITE_ONLY, GL_RGBA32F, 0, true);
                pass.dispatch2D(width, height, 8, 8);
                // the inject samples the columns, the integration loads them
                pass.end(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ | FSGPU::IMAGE_READ);
                bind_untracked(FS_VFOG_UNIT_COLUMNS, GL_TEXTURE_3D, sColumns.name());
                    glBindImageTexture(FS_VFOG_IMAGE_SURFACE, sSurface.name(), 0, GL_TRUE, 0, GL_WRITE_ONLY, GL_RGBA16F);
                    FSGPU::barrier(FSGPU::IMAGE_WRITE, FSGPU::IMAGE_READ | FSGPU::IMAGE_WRITE);
                FSComputePass pass(integrate.mProgram);
                pass.texture(FS_VFOG_UNIT_COMPUTE, sAtlas.getTexture());
                pass.image(0, sVolume.name(), GL_WRITE_ONLY, GL_RGBA16F, 0, true);
                pass.image(1, sColumns.name(), GL_READ_ONLY, GL_RGBA32F, 0, true);
                    pass.image(2, sSurface.name(), GL_READ_WRITE, GL_RGBA16F, 0, true);
                pass.dispatch2D(width, height, 8, 8);
                pass.end(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ);
            bind_untracked(FS_VFOG_UNIT_VOLUME, GL_TEXTURE_3D, sVolume.name());
                bind_untracked(FS_VFOG_UNIT_SURFACE, GL_TEXTURE_3D, sSurface.name());
        glBindImageTexture(FS_VFOG_IMAGE_OUT, sVolume.name(), 0, GL_TRUE, 0, GL_WRITE_ONLY, GL_RGBA16F);
            fsDrawScreenTriangle(gPipeline.mScreenTriangleVB);
        FSGPU::barrier(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ);
        bind_untracked(FS_VFOG_UNIT_VOLUME, GL_TEXTURE_3D, sVolume.name());
        const bool active = sVolume.isAllocated() && sBuiltFrame == frame && FSFrameData::isScenePass();
        const bool surface = sSurface.isAllocated() && sSurfaceFrame == frame && !LLPipeline::sRenderingHUDs;
        if (sVolume.isAllocated())
