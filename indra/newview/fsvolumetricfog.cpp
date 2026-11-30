/**
 * @file fsvolumetricfog.cpp
 * @brief FSRenderVolumetricFog: froxel lighting for the height fog near the camera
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

// See fsvolumetricfog.h for the idea and fsVolumetricFogInjectF.glsl for the lighting.
//
// GPU data: one RGBA16F 3D texture of columns x rows x slices (the fog's colour, the opacity so far), linear,
// written by the inject program as image unit 6 and read by the fog's programs on texture unit 43. Both lie
// outside what LLRender and the shader manager hand out (they keep to the first LL_NUM_TEXTURE_LAYERS units and
// assign only reserved sampler names); the shaders name them with layout bindings, so binding them here is all
// it takes. FSRenderAlphaVBOIT uses image units 4 and 5 and texture units 40 and 41.
//
// One pass, not Wronski's inject and integrate compute passes: the inject is an ordinary fragment program, one
// fragment per froxel column over a grid sized render target, so it reaches the sky's, the fog's, the shadow
// maps' and the probes' uniforms through the viewer's own paths (LLEnvironment, bindDeferredShader) and the fog
// is lit by exactly the code and values of the plain fog. Walking its column front to back anyway, each
// fragment integrates as it goes, which saves the intermediate texture and the second pass.
//
// Shadow filtering: four comparison taps per froxel at fixed points spread over the froxel (its screen footprint
// and its depth), each a hardware 2x2 PCF tap in the cascade that covers it. Wronski's exponential shadow map
// (a downsampled, blurred copy of the cascades) would filter better per tap but needs a copy and a separable
// blur of each cascade every frame, its own targets and a light leaking tuning; the froxels are already
// coarse, the taps cover their volume, and the result is stable from frame to frame without any temporal
// filter, because the offsets do not move.

#include "llviewerprecompiledheaders.h"

#include "fsvolumetricfog.h"

#include "fsfoginterior.h"

#include "lldrawable.h"
#include "lldrawpoolalpha.h"
#include "llenvironment.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewershadermgr.h"
#include "llviewerwindow.h"
#include "llvovolume.h"
#include "pipeline.h"

#include "glm/gtc/type_ptr.hpp"

#include <cmath>
#include <vector>

extern bool gCubeSnapshot;

LLGLSLShader gFSVolumetricFogInjectProgram;

namespace
{
    constexpr GLuint FS_VFOG_IMAGE_OUT = 6;         // fsVolumetricFogInjectF.glsl layout binding
    constexpr GLuint FS_VFOG_UNIT_VOLUME = 43;      // fsHeightFogF.glsl layout binding
    constexpr U32 FS_VFOG_MAX_LIGHTS = 32;          // fsVolumetricFogInjectF.glsl FS_VFOG_MAX_LIGHTS
    constexpr F32 FS_VFOG_NEAR = 0.5f;              // view depth of the first slice boundary (m)
    constexpr F32 FS_VFOG_FADE_START = 0.85f;       // share of the range where the light eases to the plain fog's
    constexpr U64 FS_VFOG_MAX_TEXELS = 16u * 1024u * 1024u; // 128 MB at RGBA16F; coarser columns past it
    constexpr F32 FS_VFOG_LIGHT_FALLOFF = 0.5f;     // the stock deferred lights' fudge (DEFERRED_LIGHT_FALLOFF in pipeline.cpp)

    GLuint sVolume = 0;
    U32 sWidth = 0;
    U32 sHeight = 0;
    U32 sSlices = 0;
    LLRenderTarget sTarget;     // the grid's size, for the fragments; its colour is masked off and never written

    // this frame's grid
    U32 sBuiltFrame = U32_MAX;
    F32 sRange = 128.f;
    F32 sProj[4] = { 1.f, 1.f, 0.f, 0.f };

    std::vector<F32> sLightData;

    bool rendering_main_view()
    {
        return !gCubeSnapshot && !LLPipeline::sShadowRender && !LLPipeline::sReflectionRender
            && !LLPipeline::sImpostorRender && !LLPipeline::sRenderingHUDs;
    }

    void release_textures()
    {
        if (sVolume)
        {
            glDeleteTextures(1, &sVolume);
        }
        sVolume = 0;
        sWidth = sHeight = sSlices = 0;
        sBuiltFrame = U32_MAX;
        sTarget.release();
    }

    // Binds name on a unit LLRender doesn't track, leaving its own active unit as it was
    void bind_untracked(GLuint unit, GLenum target, GLuint name)
    {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(target, name);
        glActiveTexture(GL_TEXTURE0 + gGL.getCurrentTexUnitIndex());
    }

    bool ensure_textures(U32 width, U32 height, U32 slices)
    {
        if (sVolume && width == sWidth && height == sHeight && slices == sSlices && sTarget.isComplete())
        {
            return true;
        }
        release_textures();

        glGenTextures(1, &sVolume);
        if (!sVolume)
        {
            return false;
        }
        // set up on a unit LLRender doesn't track, its own active unit put back after
        glActiveTexture(GL_TEXTURE0 + FS_VFOG_UNIT_VOLUME);
        glBindTexture(GL_TEXTURE_3D, sVolume);
        glTexStorage3D(GL_TEXTURE_3D, 1, GL_RGBA16F, (GLsizei)width, (GLsizei)height, (GLsizei)slices);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_3D, 0);
        glActiveTexture(GL_TEXTURE0 + gGL.getCurrentTexUnitIndex());

        if (!sTarget.allocate(width, height, GL_R8))
        {
            release_textures();
            return false;
        }

        sWidth = width;
        sHeight = height;
        sSlices = slices;
        LL_INFOS("Rendering") << "FSRenderVolumetricFog: " << width << "x" << height << " columns, " << slices << " slices"
                              << LL_ENDL;
        return true;
    }

    // The local lights whose range reaches into the grid, nearest first, as fsVolumetricFogInjectF.glsl takes them
    U32 collect_lights(LLViewerCamera& camera, const glm::mat4& modelview, F32 reach)
    {
        sLightData.clear();

        static std::vector<LLDrawable*> drawables;
        gPipeline.fsGetNearbyLights(drawables);

        const LLVector3 origin = camera.getOrigin();
        U32 count = 0;
        for (LLDrawable* drawable : drawables)
        {
            if (count >= FS_VFOG_MAX_LIGHTS)
            {
                break;
            }
            if (!drawable || drawable->isDead())
            {
                continue;
            }
            LLVOVolume* volume = drawable->getVOVolume();
            if (!volume || (volume->isAttachment() && !LLPipeline::sRenderAttachedLights))
            {
                continue;
            }

            // The stock light volume's half size and colour (LLPipeline::renderDeferredLighting)
            const F32 size = volume->getLightRadius() * 1.5f;
            if (size <= 0.001f)
            {
                continue;
            }
            const LLColor3 color = volume->getLightLinearColor();
            if (color.magVecSquared() < 0.001f)
            {
                continue;
            }

            const LLVector3 pos = drawable->getPositionAgent();
            if ((pos - origin).length() > reach + size)
            {
                continue;
            }
            LLVector4a center;
            center.load3(pos.mV);
            LLVector4a radius;
            radius.splat(size);
            if (camera.AABBInFrustumNoFarClip(center, radius) == 0)
            {
                continue;
            }

            const glm::vec4 view_pos = modelview * glm::vec4(pos.mV[VX], pos.mV[VY], pos.mV[VZ], 1.f);

            // Projectors: their axis and the cosine of the half angle of a round cone about as wide as their
            // frustum (the root mean square of its vertical and horizontal half angles' tangents)
            glm::vec3 axis(0.f);
            F32 cos_half = -2.f;    // a point light
            if (volume->isLightSpotlight())
            {
                const LLVector3& params = volume->getSpotLightParams();
                const LLVector3 scale = volume->getScale();
                const F32 fov = llclamp(params.mV[0], 0.01f, 3.1f);
                const F32 aspect = scale.mV[VY] > 0.001f ? scale.mV[VX] / scale.mV[VY] : 1.f;
                const F32 tan_half = tanf(fov * 0.5f) * sqrtf((1.f + aspect * aspect) * 0.5f);
                cos_half = 1.f / sqrtf(1.f + tan_half * tan_half);

                LLVector3 at(0.f, 0.f, -1.f);
                at *= volume->getRenderRotation();
                const glm::vec4 view_at = modelview * glm::vec4(at.mV[VX], at.mV[VY], at.mV[VZ], 0.f);
                axis = glm::normalize(glm::vec3(view_at));
            }

            sLightData.insert(sLightData.end(), { view_pos.x, view_pos.y, view_pos.z, size,
                                                  color.mV[VRED], color.mV[VGREEN], color.mV[VBLUE],
                                                  volume->getLightFalloff(FS_VFOG_LIGHT_FALLOFF),
                                                  axis.x, axis.y, axis.z, cos_half });
            ++count;
        }
        return count;
    }
}

namespace FSVolumetricFog
{
    bool wanted()
    {
        static LLCachedControl<bool> setting(gSavedSettings, "FSRenderVolumetricFog", false);
        static LLCachedControl<bool> height_fog(gSavedSettings, "FSRenderHeightFog", false);
        return setting && height_fog && gGLManager.mGLVersion >= 4.3f && glBindImageTexture && glMemoryBarrier &&
            glTexStorage3D;
    }

    void render()
    {
        if (!rendering_main_view())
        {
            return;     // this frame's grid, if any, stays for the main view's passes
        }
        sBuiltFrame = U32_MAX;

        if (!LLGLSLShader::sGlobalDefines.count("FS_VOLUMETRIC_FOG") || !wanted())
        {
            if (sVolume)
            {
                release_textures();
            }
            return;
        }
        if (!gFSVolumetricFogInjectProgram.isComplete() || LLPipeline::sUnderWaterRender || !LLGLSLShader::sFSHeightFog)
        {
            return;
        }
        LLRenderTarget* screen = LLRenderTarget::getCurrentBoundTarget();
        if (!screen || !LLEnvironment::instance().getCurrentEnvironmentInstance())
        {
            return;
        }

        // The grid's columns are in the camera's uv space, so its size need not follow the bound screen's: it is
        // sized from the world view's logical size (before dynamic resolution, the resolution multiplier or
        // divisor), and neither dynamic resolution steps nor snapshots reallocate it. The bound screen's size if
        // the window has none.
        U32 view_width = gViewerWindow ? (U32)llmax(gViewerWindow->getWorldViewWidthRaw(), 0) : 0;
        U32 view_height = gViewerWindow ? (U32)llmax(gViewerWindow->getWorldViewHeightRaw(), 0) : 0;
        if (view_width == 0 || view_height == 0)
        {
            view_width = screen->getWidth();
            view_height = screen->getHeight();
        }

        static LLCachedControl<U32> resolution(gSavedSettings, "FSRenderVolumetricFogResolution", 8);
        static LLCachedControl<U32> slices_setting(gSavedSettings, "FSRenderVolumetricFogSlices", 128);
        static LLCachedControl<F32> range_setting(gSavedSettings, "FSRenderVolumetricFogRange", 128.f);
        static LLCachedControl<bool> shadows(gSavedSettings, "FSRenderVolumetricFogShadows", true);
        static LLCachedControl<F32> sky_ambient(gSavedSettings, "FSRenderVolumetricFogSkyAmbient", 1.f);
        static LLCachedControl<bool> local_lights(gSavedSettings, "FSRenderVolumetricFogLocalLights", true);
        static LLCachedControl<F32> local_strength(gSavedSettings, "FSRenderVolumetricFogLocalLightStrength", 1.f);

        const U32 slices = llclamp((U32)slices_setting, 32u, 256u);
        U32 divisor = llclamp((U32)resolution, 4u, 16u);
        U32 width = 0;
        U32 height = 0;
        do
        {
            width = (view_width + divisor - 1) / divisor;
            height = (view_height + divisor - 1) / divisor;
        } while ((U64)width * height * slices > FS_VFOG_MAX_TEXELS && ++divisor <= 64u);
        if (!ensure_textures(width, height, slices))
        {
            LL_WARNS_ONCE("Rendering") << "FSRenderVolumetricFog: could not allocate its grid, the height fog stays plain"
                                       << LL_ENDL;
            return;
        }

        LL_PROFILE_GPU_ZONE("volumetric fog");

        // The main camera's projection, which the grid's columns follow: its scale and off centre terms
        const glm::mat4 proj = get_current_projection();
        const glm::mat4 modelview = get_current_modelview();
        sProj[0] = proj[0][0];
        sProj[1] = proj[1][1];
        sProj[2] = proj[2][0];
        sProj[3] = proj[2][1];
        sRange = llclamp((F32)range_setting, 32.f, 512.f);

        // Distance to the grid's far corner, for the lights that can reach into it
        const F32 corner_x = (1.f + fabsf(sProj[2])) / llmax(fabsf(sProj[0]), 1e-3f);
        const F32 corner_y = (1.f + fabsf(sProj[3])) / llmax(fabsf(sProj[1]), 1e-3f);
        const F32 reach = sRange * sqrtf(1.f + corner_x * corner_x + corner_y * corner_y);

        LLViewerCamera& camera = *LLViewerCamera::getInstance();
        const F32 light_strength = local_lights ? llclamp((F32)local_strength, 0.f, 8.f) : 0.f;
        const U32 light_count = light_strength > 0.f ? collect_lights(camera, modelview, reach) : 0;

        static LLStaticHashedString s_grid("fs_vfog_grid");
        static LLStaticHashedString s_proj("fs_vfog_proj");
        static LLStaticHashedString s_depth("fs_vfog_depth");
        static LLStaticHashedString s_inject("fs_vfog_inject");
        static LLStaticHashedString s_lights("fs_vfog_lights");
        static LLStaticHashedString s_light_count("fs_vfog_light_count");

        LLGLSLShader& shader = gFSVolumetricFogInjectProgram;
        // not on a sampler unit while it is written (the inject program links the fog's sampler too)
        bind_untracked(FS_VFOG_UNIT_VOLUME, GL_TEXTURE_3D, 0);
        glBindImageTexture(FS_VFOG_IMAGE_OUT, sVolume, 0, GL_TRUE, 0, GL_WRITE_ONLY, GL_RGBA16F);
        sTarget.bindTarget();
        {
            LLGLDisable blend(GL_BLEND);
            LLGLDepthTest depth(GL_FALSE, GL_FALSE);
            LLGLDisable cull(GL_CULL_FACE);

            // the shadow maps, their matrices, the probes' SH and the light directions; the sky's and the
            // fog's values come with the program's environment uniforms (it is in the shader list)
            gPipeline.bindDeferredShader(shader);
            LLEnvironment& environment = LLEnvironment::instance();
            shader.uniform1i(LLShaderMgr::SUN_UP_FACTOR, environment.getIsSunUp() ? 1 : 0);
            shader.uniform3fv(LLShaderMgr::LIGHTNORM, 1, environment.getClampedLightNorm().mV);
            shader.uniform4fv(LLShaderMgr::WATER_WATERPLANE, 1, LLDrawPoolAlpha::sWaterPlane.mV);
            FSFogInterior::uploadUniforms(shader); // the sheltered air around the camera, as the haze pass gets it

            shader.uniform4f(s_grid, (F32)width, (F32)height, (F32)slices, 1.f / (F32)slices);
            shader.uniform4f(s_proj, sProj[0], sProj[1], sProj[2], sProj[3]);
            // w: the ratio of a slice boundary's depth to the one before, for the shader's running product
            const F64 log_range = std::log((F64)sRange / (F64)FS_VFOG_NEAR);
            shader.uniform4f(s_depth, FS_VFOG_NEAR, sRange, (F32)log_range, (F32)std::exp(log_range / (F64)slices));
            const bool shadowed = shadows && LLPipeline::RenderShadowDetail > 0;
            const F32 sky = LLPipeline::sReflectionProbesEnabled ? llclamp((F32)sky_ambient, 0.f, 1.f) : 0.f;
            shader.uniform4f(s_inject, shadowed ? 1.f : 0.f, sky, FS_VFOG_FADE_START, light_strength);
            shader.uniform1i(s_light_count, (GLint)light_count);
            if (light_count > 0)
            {
                shader.uniform4fv(s_lights, light_count * 3, sLightData.data());
            }

            // the fragments only store into the image: no colour writes into the grid sized target
            gGL.setColorMask(false, false);
            gPipeline.mScreenTriangleVB->setBuffer();
            gPipeline.mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
            gGL.setColorMask(true, true);
            gPipeline.unbindDeferredShader(shader);
        }
        sTarget.flush();    // back to the screen
        glBindImageTexture(FS_VFOG_IMAGE_OUT, 0, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT);
        bind_untracked(FS_VFOG_UNIT_VOLUME, GL_TEXTURE_3D, sVolume);

        sBuiltFrame = LLFrameTimer::getFrameCount();
    }

    void uploadUniforms(LLGLSLShader& shader)
    {
        if (!LLGLSLShader::sGlobalDefines.count("FS_VOLUMETRIC_FOG"))
        {
            return;
        }
        static LLStaticHashedString s_vfog("fs_vfog");
        const bool active = sVolume && sBuiltFrame == LLFrameTimer::getFrameCount() && rendering_main_view();
        if (!active)
        {
            shader.uniform4f(s_vfog, 0.f, 0.f, 1.f, 1.f);
            return;
        }
        static LLStaticHashedString s_grid("fs_vfog_grid");
        static LLStaticHashedString s_proj("fs_vfog_proj");
        shader.uniform4f(s_vfog, 1.f, sRange, FS_VFOG_NEAR, 1.f / logf(sRange / FS_VFOG_NEAR));
        shader.uniform4f(s_grid, (F32)sWidth, (F32)sHeight, (F32)sSlices, 1.f / (F32)sSlices);
        shader.uniform4f(s_proj, sProj[0], sProj[1], sProj[2], sProj[3]);
    }

    void releaseTargets()
    {
        if (sVolume)
        {
            bind_untracked(FS_VFOG_UNIT_VOLUME, GL_TEXTURE_3D, 0);
        }
        release_textures();
    }

    void releaseGL()
    {
        releaseTargets();
    }
}
