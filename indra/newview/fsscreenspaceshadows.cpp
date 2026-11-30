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
// The compute pass reads the depth through texture unit 47, outside what LLRender tracks, and only for the length
// of its dispatches, as fswaterppr.cpp does for its own pass (the two never overlap); the image is written through
// image unit 0, also bound for the dispatches only. The fragment pass binds the image through the program's own
// texture channel.

#include "llviewerprecompiledheaders.h"

#include "fsscreenspaceshadows.h"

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

    // the compute pass
    bool sComputeTried = false;
    GLuint sComputeProgram = 0;
    GLint sLocDepth = -1;
    GLint sLocSize = -1;
    GLint sLocProj = -1;
    GLint sLocInvProj = -1;
    GLint sLocLightDir = -1;
    GLint sLocParams = -1;
    GLint sLocPixelAngle = -1;
    GLint sLocLight = -1;
    GLint sLocAxis = -1;
    GLint sLocBand0 = -1;

    // the image it writes
    GLuint sImage = 0;
    U32 sWidth = 0;
    U32 sHeight = 0;

    // the fragment passes: the multiply over the light map, and the march without compute shaders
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
        const std::string& delim = gDirUtilp->getDirDelimiter();
        const std::string path = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "shaders",
                                                                "class1" + delim + "deferred" + delim + file);
        llifstream in(path.c_str());
        if (!in.is_open())
        {
            LL_WARNS("ShaderLoading") << "FSRenderScreenSpaceShadows: can't open " << path << LL_ENDL;
            return std::string();
        }
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    // Once per shader load (loadShaders starts over)
    bool ensure_compute()
    {
        if (sComputeTried)
        {
            return sComputeProgram != 0;
        }
        sComputeTried = true;
        if (!compute_supported())
        {
            return false;
        }
        const std::string util = read_shader("fsScreenSpaceShadowsUtil.glsl");
        const std::string body = read_shader("fsScreenSpaceShadowsC.glsl");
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
        const GLchar* text = source.c_str();
        GLuint shader = glCreateShader(GL_COMPUTE_SHADER);
        if (!shader)
        {
            return false;
        }
        glShaderSource(shader, 1, &text, nullptr);
        glCompileShader(shader);
        GLint ok = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (ok != GL_TRUE)
        {
            GLchar log[2048] = {};
            glGetShaderInfoLog(shader, sizeof(log) - 1, nullptr, log);
            LL_WARNS("ShaderLoading") << "FSRenderScreenSpaceShadows: the compute pass failed to compile, the fragment march is used: "
                                      << log << LL_ENDL;
            glDeleteShader(shader);
            return false;
        }
        GLuint program = glCreateProgram();
        glAttachShader(program, shader);
        glLinkProgram(program);
        glDeleteShader(shader);
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (ok != GL_TRUE)
        {
            GLchar log[2048] = {};
            glGetProgramInfoLog(program, sizeof(log) - 1, nullptr, log);
            LL_WARNS("ShaderLoading") << "FSRenderScreenSpaceShadows: the compute pass failed to link, the fragment march is used: "
                                      << log << LL_ENDL;
            glDeleteProgram(program);
            return false;
        }
        sComputeProgram = program;
        sLocDepth = glGetUniformLocation(program, "depthMap");
        sLocSize = glGetUniformLocation(program, "fs_sss_size");
        sLocProj = glGetUniformLocation(program, "fs_sss_proj");
        sLocInvProj = glGetUniformLocation(program, "fs_sss_inv_proj");
        sLocLightDir = glGetUniformLocation(program, "fs_sss_light_dir");
        sLocParams = glGetUniformLocation(program, "fs_sss_params");
        sLocPixelAngle = glGetUniformLocation(program, "fs_sss_pixel_angle");
        sLocLight = glGetUniformLocation(program, "fs_sss_light");
        sLocAxis = glGetUniformLocation(program, "fs_sss_axis");
        sLocBand0 = glGetUniformLocation(program, "fs_sss_band0");
        return true;
    }

    // Built on first use: the setting doesn't rebuild the shaders
    bool ensure_fragment(LLGLSLShader& shader, bool& tried, bool march)
    {
        if (tried)
        {
            return shader.isComplete();
        }
        tried = true;
        shader.mName = march ? "FS Screen Space Shadows March" : "FS Screen Space Shadows Apply";
        shader.mShaderFiles.clear();
        shader.clearPermutations();
        shader.mShaderFiles.push_back(std::make_pair("deferred/postDeferredNoTCV.glsl", GL_VERTEX_SHADER));
        shader.mShaderFiles.push_back(std::make_pair("deferred/fsScreenSpaceShadowsF.glsl", GL_FRAGMENT_SHADER));
        if (march)
        {
            shader.addPermutation("FS_SSS_MARCH", "1");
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

    void release_image()
    {
        if (sImage)
        {
            glDeleteTextures(1, &sImage);
        }
        sImage = 0;
        sWidth = sHeight = 0;
    }

    bool ensure_image(U32 width, U32 height)
    {
        if (sImage && sWidth == width && sHeight == height)
        {
            return true;
        }
        release_image();
        glGenTextures(1, &sImage);
        if (!sImage)
        {
            return false;
        }
        glActiveTexture(GL_TEXTURE0 + FS_SSS_UNIT_DEPTH);
        glBindTexture(GL_TEXTURE_2D, sImage);
        glTexStorage2D(GL_TEXTURE_2D, 1, GL_R8, (GLsizei)width, (GLsizei)height);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0 + gGL.getCurrentTexUnitIndex());
        sWidth = width;
        sHeight = height;
        return true;
    }

    // One sector of the screen around the light's point: the pixels whose offset from it is largest along the
    // major axis (0 x, 1 y) in direction dir. See fsScreenSpaceShadowsC.glsl; the line count is worked out as the
    // shader does, per band, and the largest taken (groups past a band's lines return at once).
    struct Sector
    {
        S32 mAxis = 0;
        S32 mDir = 1;
        F32 mFirstM = 0.f;  // the major offset of the first pixel on screen
        F32 mCount = 0.f;   // pixels along the major axis
        U32 mLines = 0;     // the dispatch's x
        U32 mBands = 0;     // and y
    };

    bool make_sector(S32 axis, S32 dir, F64 lx, F64 ly, U32 width, U32 height, Sector& out)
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
            return false;
        }
        const F64 frac = dir > 0 ? 0.5 - l_major : l_major - 0.5;
        const F64 m_first = frac - floor(frac);
        const F64 u0 = llmax(ceil(llmax(m_lo, 0.0) - m_first), 0.0);
        const F64 u1 = floor(m_hi - m_first);
        if (u1 < u0)
        {
            return false;
        }
        const F64 count = u1 - u0 + 1.0;
        const F64 first_m = m_first + u0;
        const U32 bands = (U32)ceil(count / FS_SSS_WAVE);

        const F64 n_lo = -l_minor;
        const F64 n_hi = size_minor - l_minor;
        F64 lines = 0.0;
        for (U32 b = 0; b < bands; ++b)
        {
            const F64 lead = first_m + (F64)b * FS_SSS_WAVE;
            const F64 tail = lead + (FS_SSS_WAVE - 1);
            const F64 m_near = llmax(lead, 0.5);
            const F64 q_lo = llmax(n_lo < 0.0 ? n_lo / m_near : n_lo / tail, -1.0);
            const F64 q_hi = llmin(n_hi > 0.0 ? n_hi / m_near : n_hi / tail, 1.0);
            if (q_lo > q_hi)
            {
                continue;
            }
            const F64 scale = llmax(tail, 1.0);
            lines = llmax(lines, ceil(q_hi * scale) - floor(q_lo * scale) + 1.0);
        }
        if (lines <= 0.0)
        {
            return false;
        }
        out.mAxis = axis;
        out.mDir = dir;
        out.mFirstM = (F32)first_m;
        out.mCount = (F32)count;
        out.mLines = (U32)lines + 1;    // one spare for the shader's float rounding
        out.mBands = bands;
        return true;
    }

    // The compute pass into sImage. False leaves the fragment march to do it.
    bool run_compute(LLRenderTarget& gbuffer, U32 width, U32 height, const glm::mat4& proj, const glm::mat4& depth_proj,
                     const glm::mat4& inv_depth_proj, const glm::vec3& light_dir, const F32 params[4], F32 pixel_angle)
    {
        if (!ensure_compute())
        {
            return false;
        }
        if (!ensure_image(width, height))
        {
            LL_WARNS_ONCE("Rendering") << "FSRenderScreenSpaceShadows: could not allocate its image; the fragment march is used"
                                       << LL_ENDL;
            return false;
        }

        // The light's point on the screen, in pixels
        const glm::vec4 clip = proj * glm::vec4(light_dir, 0.f);
        F64 w = clip.w;
        const bool toward = w > 0.0;
        if (fabs(w) < 1e-6)
        {
            w = toward ? 1e-6 : -1e-6;
        }
        F64 lx = ((F64)clip.x / w * 0.5 + 0.5) * width;
        F64 ly = ((F64)clip.y / w * 0.5 + 0.5) * height;
        {
            const F64 cx = 0.5 * width;
            const F64 cy = 0.5 * height;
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
                if (make_sector(axis, dir, lx, ly, width, height, sectors[sector_count]))
                {
                    ++sector_count;
                }
            }
        }

        glUseProgram(sComputeProgram);
        glActiveTexture(GL_TEXTURE0 + FS_SSS_UNIT_DEPTH);
        glBindTexture(GL_TEXTURE_2D, gbuffer.getDepth());
        glActiveTexture(GL_TEXTURE0 + gGL.getCurrentTexUnitIndex());
        glUniform1i(sLocDepth, (GLint)FS_SSS_UNIT_DEPTH);
        glUniform2i(sLocSize, (GLint)width, (GLint)height);
        glUniformMatrix4fv(sLocProj, 1, GL_FALSE, glm::value_ptr(depth_proj));
        glUniformMatrix4fv(sLocInvProj, 1, GL_FALSE, glm::value_ptr(inv_depth_proj));
        glUniform3f(sLocLightDir, light_dir.x, light_dir.y, light_dir.z);
        glUniform4fv(sLocParams, 1, params);
        glUniform1f(sLocPixelAngle, pixel_angle);
        glUniform3f(sLocLight, (GLfloat)lx, (GLfloat)ly, toward ? 1.f : -1.f);

        // Every pixel is written by the dispatches; the clear (OpenGL 4.4, where the driver has it) only keeps a
        // pixel a rounding slip might miss from showing an older frame
        if (glClearTexImage)
        {
            const GLubyte lit = 255;
            glClearTexImage(sImage, 0, GL_RED, GL_UNSIGNED_BYTE, &lit);
        }
        glBindImageTexture(0, sImage, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_R8);
        for (S32 i = 0; i < sector_count; ++i)
        {
            const Sector& sector = sectors[i];
            glUniform2i(sLocAxis, sector.mAxis, sector.mDir);
            glUniform2f(sLocBand0, sector.mFirstM, sector.mCount);
            glDispatchCompute(sector.mLines, sector.mBands, 1);
        }
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);

        glBindImageTexture(0, 0, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_R8);
        glActiveTexture(GL_TEXTURE0 + FS_SSS_UNIT_DEPTH);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0 + gGL.getCurrentTexUnitIndex());
        glUseProgram(LLGLSLShader::sCurBoundShader);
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
            if (sImage)
            {
                release_image();    // switched off: give the memory back
            }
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

        const glm::mat4 proj = get_current_projection();
        // the projection that decodes the depth buffer (FSRenderReverseZ: reversed); x, y and w are the same
        const glm::mat4 depth_proj = FSReverseZ::depthProjection(proj);
        const glm::mat4 inv_depth_proj = glm::inverse(depth_proj);
        const glm::vec3 dir(light_dir.mV[VX] / dir_len, light_dir.mV[VY] / dir_len, light_dir.mV[VZ] / dir_len);
        const F32 params[4] = { llclamp((F32)length, 0.01f, 10.f), llclamp((F32)thickness, 0.01f, 10.f),
                                llclamp((F32)strength, 0.f, 1.f), llclamp((F32)bias, 0.f, 8.f) };
        // a pixel's size one metre away, from the vertical field of view
        const F32 pixel_angle = 2.f / (llmax(fabsf(proj[1][1]), 1e-4f) * (F32)height);

        // The compute pass only while its apply program builds; the fragment march otherwise
        bool computed = compute_supported() && ensure_fragment(sApplyProgram, sApplyTried, false) &&
                        run_compute(gbuffer, width, height, proj, depth_proj, inv_depth_proj, dir, params, pixel_angle);
        if (!computed && !ensure_fragment(sMarchProgram, sMarchTried, true))
        {
            return;
        }
        LLGLSLShader& shader = computed ? sApplyProgram : sMarchProgram;

        LLGLDepthTest depth(GL_FALSE, GL_FALSE);
        LLGLDisable cull(GL_CULL_FACE);
        LLGLEnable blend(GL_BLEND);
        gGL.blendFunc(LLRender::BF_DEST_COLOR, LLRender::BF_ZERO);   // the light map times (visibility, 1, 1, 1)

        shader.bind();
        S32 channel = -1;
        if (computed)
        {
            channel = shader.enableTexture(LLShaderMgr::DEFERRED_DIFFUSE);
            if (channel > -1)
            {
                gGL.getTexUnit(channel)->bindManual(LLTexUnit::TT_TEXTURE, sImage);
            }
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
        if (!computed || channel > -1)
        {
            screen_triangle->setBuffer();
            screen_triangle->drawArrays(LLRender::TRIANGLES, 0, 3);
        }
        shader.disableTexture(computed ? LLShaderMgr::DEFERRED_DIFFUSE : LLShaderMgr::DEFERRED_DEPTH);
        shader.unbind();
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
    }

    void loadShaders()
    {
        sApplyProgram.unload();
        sMarchProgram.unload();
        sApplyTried = false;
        sMarchTried = false;
        if (sComputeProgram)
        {
            glDeleteProgram(sComputeProgram);
        }
        sComputeProgram = 0;
        sComputeTried = false;
    }

    void release()
    {
        release_image();
        loadShaders();
    }
}
