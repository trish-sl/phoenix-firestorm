/**
 * @file fsscreenspaceshadows.cpp
 * @brief FSRenderScreenSpaceShadows: screen-space contact shadows for the sun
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

// See fsscreenspaceshadows.h, and fsScreenSpaceShadowsC.glsl for how the compute pass walks the screen.
//
// The light's point on the screen is the projection of its direction, (x, y) / w of proj * (dir, 0). With w > 0
// the light is in front of the camera and the rays run toward that point; with w < 0 it is behind, the point is
// the projection of the opposite direction, and the rays run away from it. Near w = 0 the light is side on and the
// point is far off screen, the rays nearly parallel: it is pulled in to FS_SSS_MAX_REACH pixels from the screen's
// centre (keeping its direction), close enough for float precision in the shader and too far to bend a 64 pixel
// ray by a measurable amount.
//

#include "llviewerprecompiledheaders.h"

#include "fsrender/shadows/fsscreenspaceshadows.h"
#include "fsrender/core/fsgpu.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/core/fsshaderutil.h" // render-architecture: shared compute program build
#include "fsrender/core/fsframedata.h"      // FSRenderTemporalFilter, the jitter
#include "fsrender/core/fstemporalfilter.h"
#include "fstaajitter.h"
#include "pipeline.h"

#include "fsglstream.h"
#include "fsreversez.h"

#include "lldir.h"
#include "llfile.h"
#include "llgl.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llshadermgr.h"
#include "llvertexbuffer.h"
#include "llviewercontrol.h"
#include "llviewershadermgr.h"

#include <glm/gtc/type_ptr.hpp>

#include <cmath>
#include <sstream>

extern bool gCubeSnapshot;

namespace
{
    constexpr GLuint FS_SSS_UNIT_DEPTH = 47;    // during the dispatches only
    constexpr S32 FS_SSS_WAVE = 64;             // pixels per work group (fsScreenSpaceShadowsC.glsl)
    constexpr F64 FS_SSS_MAX_REACH = 524288.0;  // the light's point is kept this close to the screen's centre (pixels)

    FSGPUTexture sImage;
    FSTemporalFilter sTemporal("Screen space shadows");    // FSRenderTemporalFilter: the visibility's history
    U32 sWidth = 0;
    U32 sHeight = 0;
    FSGPUTexture sDist;

    LLGLSLShader sApplyProgram;
    LLGLSLShader sMarchProgram;
    bool sApplyTried = false;
    bool sMarchTried = false;

    const LLStaticHashedString sSize("fs_sss_size");
    const LLStaticHashedString sProj("fs_sss_proj");
    const LLStaticHashedString sInvProj("fs_sss_inv_proj");
    const LLStaticHashedString sLightDir("fs_sss_light_dir");
    const LLStaticHashedString sParams("fs_sss_params");
    const LLStaticHashedString sPixelAngle("fs_sss_pixel_angle");

    bool compute_supported()
    {
        return gGLManager.mGLVersion >= 4.3f && glDispatchCompute && glMemoryBarrier && glBindImageTexture && glTexStorage2D;
    }

    std::string read_shader(const std::string& file)
    {
        return FSShaderUtil::readShaderFile("deferred", file, "FSRenderScreenSpaceShadows");
    }

    {
        {
        }
        if (!compute_supported())
        {
            return false;
        }
        const std::string util = read_shader("fsScreenSpaceShadowsUtil.glsl");
        if (util.empty() || body.empty())
        {
            return false;
        }
        FSGLStream::DirectScope direct;

        std::string source = "#version 430 core\n";
        if (LLGLSLShader::sGlobalDefines.count("REVERSE_Z"))
        {
            source += "#define REVERSE_Z 1\n";
        }
        source += util;
        source += "\n";
        source += body;
        GLuint program = FSShaderUtil::buildComputeProgram(source, "FSRenderScreenSpaceShadows", std::string(body_file) + " (" + defines + ")", "the fragment march is used");
        if (!program)
        {
            return false;
        }
        return true;
    }

    // Built on first use: the setting doesn't rebuild the shaders
    {
        if (tried)
        {
            return shader.isComplete();
        }
        tried = true;
        shader.mShaderFiles.clear();
        shader.clearPermutations();
        shader.mShaderFiles.push_back(std::make_pair("deferred/postDeferredNoTCV.glsl", GL_VERTEX_SHADER));
        shader.mShaderFiles.push_back(std::make_pair("deferred/fsScreenSpaceShadowsF.glsl", GL_FRAGMENT_SHADER));
        {
            shader.mShaderFiles.push_back(std::make_pair("deferred/fsScreenSpaceShadowsUtil.glsl", GL_FRAGMENT_SHADER));
        }
        shader.mShaderLevel = LLViewerShaderMgr::instance()->getShaderLevel(LLViewerShaderMgr::SHADER_DEFERRED);
        if (!shader.createShader())
        {
            LL_WARNS("ShaderLoading") << shader.mName << " failed to build, screen-space shadows stay off" << LL_ENDL;
            shader.unload();
            return false;
        }
        return true;
    }

    void release_texture(FSGPUTexture& tex, U32& width, U32& height)
    {
        tex.release();
    }

    {
    // usage: written by the compute passes, sampled by the fragment passes, plus extra_usage
    bool ensure_texture(FSGPUTexture& tex, U32& cur_width, U32& cur_height, GLenum format, U32 width, U32 height, U32 extra_usage = 0)
        if (tex.isAllocated() && cur_width == width && cur_height == height)
        {
            return true;
        }
        FSGPUTextureDesc desc;
        desc.mWidth = width;
        desc.mHeight = height;
        desc.mFormat = format;
        desc.mUsage = FSGPU::TEXTURE_STORAGE | FSGPU::TEXTURE_SAMPLED | extra_usage;
        desc.mMinFilter = GL_NEAREST;
        desc.mMagFilter = GL_NEAREST;
        desc.mWrap = GL_CLAMP_TO_EDGE;
        if (!tex.allocate(desc))
        {
            return false;
        }
    bool ensure_image(U32 width, U32 height)
    {
        if (sImage.isAllocated() && sWidth == width && sHeight == height)
        if (!ensure_texture(sImage, sWidth, sHeight, GL_R8, width, height, FSGPU::TEXTURE_COPY_DST))
        if (glClearTexImage)
        {
            const GLubyte lit = 255;
            glClearTexImage(sImage.name(), 0, GL_RED, GL_UNSIGNED_BYTE, &lit);
        return true;
    }

    // One sector of the screen around the light's point: the pixels whose offset from it is largest along the
    struct Sector
    {
        S32 mAxis = 0;
        S32 mDir = 1;
        F32 mFirstM = 0.f;  // the major offset of the first pixel on screen
        F32 mCount = 0.f;   // pixels along the major axis
    };

    {
        const F64 l_major = axis == 0 ? lx : ly;
        const F64 l_minor = axis == 0 ? ly : lx;
        const F64 size_major = axis == 0 ? (F64)width : (F64)height;
        const F64 size_minor = axis == 0 ? (F64)height : (F64)width;

        // the pixel centres on screen along the major axis, as offsets from the light's point in direction dir
        const F64 m_lo = dir > 0 ? 0.5 - l_major : l_major - size_major + 0.5;
        const F64 m_hi = dir > 0 ? size_major - 0.5 - l_major : l_major - 0.5;
        if (m_hi < 0.0)
        {
        }
        const F64 frac = dir > 0 ? 0.5 - l_major : l_major - 0.5;
        const F64 m_first = frac - floor(frac);
        const F64 u0 = llmax(ceil(llmax(m_lo, 0.0) - m_first), 0.0);
        const F64 u1 = floor(m_hi - m_first);
        if (u1 < u0)
        {
        }
        const F64 count = u1 - u0 + 1.0;
        const F64 first_m = m_first + u0;

        const F64 n_lo = -l_minor;
        const F64 n_hi = size_minor - l_minor;
        {
            const F64 lead = first_m + (F64)b * FS_SSS_WAVE;
            const F64 tail = lead + (FS_SSS_WAVE - 1);
            const F64 m_near = llmax(lead, 0.5);
            const F64 q_lo = llmax(n_lo < 0.0 ? n_lo / m_near : n_lo / tail, -1.0);
            const F64 q_hi = llmin(n_hi > 0.0 ? n_hi / m_near : n_hi / tail, 1.0);
            if (q_lo > q_hi)
            {
            }
        }
        {
        }
        out.mAxis = axis;
        out.mDir = dir;
        out.mFirstM = (F32)first_m;
        out.mCount = (F32)count;
        out.mBands = bands;
    }

    {
        {
            return false;
        }
        {
                                       << LL_ENDL;
            return false;
        }
        if (!half && sDist.isAllocated())

        const glm::vec4 clip = proj * glm::vec4(light_dir, 0.f);
        F64 w = clip.w;
        const bool toward = w > 0.0;
        if (fabs(w) < 1e-6)
        {
            w = toward ? 1e-6 : -1e-6;
        }
        {
            const F64 dx = lx - cx;
            const F64 dy = ly - cy;
            const F64 reach = sqrt(dx * dx + dy * dy);
            if (reach > FS_SSS_MAX_REACH)
            {
                lx = cx + dx * (FS_SSS_MAX_REACH / reach);
                ly = cy + dy * (FS_SSS_MAX_REACH / reach);
            }
        }

        Sector sectors[4];
        S32 sector_count = 0;
        for (S32 axis = 0; axis < 2; ++axis)
        {
            for (S32 dir = -1; dir <= 1; dir += 2)
            {
                {
                    ++sector_count;
                }
            }
        }

            FSComputePass pass(sDown.mProgram);
            pass.texture(FS_SSS_UNIT_DEPTH, gbuffer.getDepth());
            pass.image(0, sDist.name(), GL_WRITE_ONLY, GL_R32F);
            pass.dispatch2D(grid_w, grid_h, FS_SSS_DOWN_GROUP, FS_SSS_DOWN_GROUP);
            pass.end(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ);
        FSComputePass pass(trace.mProgram);
        // the trace reads the nearest distances in place of the depth buffer at half resolution
        pass.texture(FS_SSS_UNIT_DEPTH, half ? sDist.name() : gbuffer.getDepth());
        pass.image(0, sImage.name(), GL_WRITE_ONLY, GL_R8);
        for (S32 i = 0; i < sector_count; ++i)
        {
            const Sector& sector = sectors[i];
            pass.dispatch(cols, rows, 1);
        }
        // the filter samples it; the next frame's trace stores into it again
        pass.end(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ | FSGPU::IMAGE_WRITE);
        return true;
    }
}

namespace FSScreenSpaceShadows
{
    void render(LLRenderTarget& light_map, LLRenderTarget& gbuffer, LLVertexBuffer* screen_triangle,
                const LLVector3& light_dir)
    {
        static LLCachedControl<bool> enabled(gSavedSettings, "FSRenderScreenSpaceShadows", false);
        static LLCachedControl<F32> length(gSavedSettings, "FSRenderScreenSpaceShadowsLength", 0.5f);
        static LLCachedControl<F32> thickness(gSavedSettings, "FSRenderScreenSpaceShadowsThickness", 0.25f);
        static LLCachedControl<F32> strength(gSavedSettings, "FSRenderScreenSpaceShadowsStrength", 1.f);
        static LLCachedControl<F32> bias(gSavedSettings, "FSRenderScreenSpaceShadowsBias", 1.f);

        if (!enabled)
        {
            if (sImage.isAllocated() || sDist.isAllocated())
            {
            }
            sTemporal.release();    // and the history's
            return;
        }
        if (gCubeSnapshot || !screen_triangle || !gbuffer.getDepth() || length <= 0.f || strength <= 0.f)
        {
            return;
        }
        const U32 width = light_map.getWidth();
        const U32 height = light_map.getHeight();
        if (!width || !height || gbuffer.getWidth() != width || gbuffer.getHeight() != height)
        {
            return;
        }
        const F32 dir_len = light_dir.length();
        if (!(dir_len > 0.f))
        {
            return;
        }

        LL_PROFILE_ZONE_NAMED_CATEGORY_PIPELINE("renderDeferredLighting - screen space shadows");
        LL_PROFILE_GPU_ZONE("screen space shadows");
        gGL.flush();

        // The projection the depth buffer was drawn with, jitter included (FSR): with the plain one the march
        // stepped through a depth that sat a different fraction of a pixel away every frame, so at grazing angles a
        // ray hit on one frame and missed on the next, and the shadow flickered.
        //const glm::mat4 proj = get_current_projection();
        const FSFrameData& fs_frame = FSFrameData::get();
        const glm::mat4 proj = FSTAAJitter::active()
            ? glm::mat4(FSFrameData::jittered(glm::dmat4(get_current_projection()), fs_frame.mJitterX, fs_frame.mJitterY))
            : get_current_projection();
        // the projection that decodes the depth buffer (FSRenderReverseZ: reversed); x, y and w are the same
        const glm::mat4 depth_proj = FSReverseZ::depthProjection(proj);
        const glm::mat4 inv_depth_proj = glm::inverse(depth_proj);
        const glm::vec3 dir(light_dir.mV[VX] / dir_len, light_dir.mV[VY] / dir_len, light_dir.mV[VZ] / dir_len);
        const F32 params[4] = { llclamp((F32)length, 0.01f, 10.f), llclamp((F32)thickness, 0.01f, 10.f),
                                llclamp((F32)strength, 0.f, 1.f), llclamp((F32)bias, 0.f, 8.f) };

        {
            return;
        }
        // FSRenderTemporalFilter: the computed visibility blended with its reprojected history
        GLuint visibility = sImage.name();
        static LLCachedControl<F32> temporal_weight(gSavedSettings, "FSRenderTemporalFilterContactShadows", 0.8f);
        if (computed && temporal_weight > 0.f &&
            sTemporal.apply(gPipeline, sImage.name(), sWidth, sHeight, GL_R8, temporal_weight, 0.5f,
                            upsample ? FSTemporalFilter::MODE_NEAREST_OF_BLOCK : 0u))
        {
            visibility = sTemporal.texture();
        }
        else if (temporal_weight <= 0.f)
        {
            sTemporal.release();
        }

        LLGLDepthTest depth(GL_FALSE, GL_FALSE);
        LLGLDisable cull(GL_CULL_FACE);
        LLGLEnable blend(GL_BLEND);
        gGL.blendFunc(LLRender::BF_DEST_COLOR, LLRender::BF_ZERO);   // the light map times (visibility, 1, 1, 1)

        shader.bind();
        if (computed)
        {
            if (channel > -1)
            {
                gGL.getTexUnit(channel)->bindManual(LLTexUnit::TT_TEXTURE, visibility);
            }
                    gGL.getTexUnit(dist_channel)->bindManual(LLTexUnit::TT_TEXTURE, sDist.name());
        }
        else
        {
            shader.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &gbuffer, true, LLTexUnit::TFO_POINT);
            shader.uniform2i(sSize, (GLint)width, (GLint)height);
            shader.uniformMatrix4fv(sProj, 1, GL_FALSE, glm::value_ptr(depth_proj));
            shader.uniformMatrix4fv(sInvProj, 1, GL_FALSE, glm::value_ptr(inv_depth_proj));
            shader.uniform3f(sLightDir, dir.x, dir.y, dir.z);
            shader.uniform4f(sParams, params[0], params[1], params[2], params[3]);
            shader.uniform1f(sPixelAngle, pixel_angle);
        }
        {
            fsDrawScreenTriangle(screen_triangle);
        }
        shader.unbind();
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
    }

    void loadShaders()
    {
        sApplyProgram.unload();
        sMarchProgram.unload();
        sApplyTried = false;
        sMarchTried = false;
    }

    void release()
    {
        sTemporal.release();
        loadShaders();
    }
}
