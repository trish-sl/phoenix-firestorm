/**
 * @file fsdrawpoolwater.cpp
 * @brief LLDrawPoolWater's Firestorm code (shoreline foam and its opaque depth, sun glints, wave scroll,
 * the water's screen-space reflection), kept out of lldrawpoolwater.cpp.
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

#include "llviewerprecompiledheaders.h"

#include "fsrender/environment/fsdrawpoolwater.h"

#include "lldrawpoolwater.h"

#include "llagent.h"
#include "fsrender/environment/fswaterripples.h" // FSRenderWaterRipples
#include "fsrender/environment/fsshoreswells.h" // FSRenderShoreSwells

extern bool gCubeSnapshot;

// Shoreline foam: uniforms for fsWaterFoamF.glsl, linked into the water shaders only
// when it is enabled
//
// The foam finds the shoreline from the depth behind the water surface. The water's own depth
// (and the G-buffer's) already holds the alpha drawn below the water line, which writes depth for
// every fragment it draws, even nearly invisible ones, so an invisible or see-through prim at the
// edge made a foam outline. fsCaptureFoamDepth copies the opaque scene's depth (alpha masked
// surfaces included where they are solid) before any alpha, and the foam reads that instead.
// The water's screen-space reflections march against it too, so alpha layers in the water don't
// stop their rays.
static LLRenderTarget* sFSFoamDepth = nullptr; // never destroyed at exit: released with the GL buffers
static bool sFSFoamDepthValid = false;         // captured for the view being rendered
static bool sFSFoamDepthShared = false;        // the pre-alpha depth snapshot is that capture (pipeline_gbuffer.cpp)
extern U32 sFSTagDepthHazeFrame;               // the frame fs_take_tag_depth took it in, this pass only

static bool fs_water_foam_enabled()
{
    static LLCachedControl<bool> enabled(gSavedSettings, "FSRenderWaterFoam", false);
    return enabled && LLPipeline::sRenderTransparentWater;
}

static bool fs_water_opaque_depth_wanted()
{
}

// The opaque depth of this view when it was captured (main view), otherwise the water's own
// copy (probes, mirrors: as before). Same size as the screen either way.
static LLRenderTarget* fs_water_opaque_depth(LLRenderTarget& water_dis)
{
    if (sFSFoamDepthValid && sFSFoamDepthShared)
    {
        return &gPipeline.mFSTagDepth;
    }
    return (sFSFoamDepthValid && sFSFoamDepth) ? sFSFoamDepth : &water_dis;
}

// The waves' scroll for waterV.glsl: direction times time, in double precision and
void fs_set_wave_scroll(LLGLSLShader& shader, const LLSettingsWater::ptr_t& pwater)
// static
void LLDrawPoolWater::fsCaptureFoamDepth(LLRenderTarget& src)
{
    sFSFoamDepthValid = false;
    sFSFoamDepthShared = false;
    if (sFSTagDepthHazeFrame == LLFrameTimer::getFrameCount() && snapshot.isComplete() &&
        snapshot.getWidth() == src.getWidth() && snapshot.getHeight() == src.getHeight())
    {
        if (sFSFoamDepth && sFSFoamDepth->isComplete())
        {
            sFSFoamDepth->release();
        }
        sFSFoamDepthShared = true;
        sFSFoamDepthValid = true;
        return;
    }
    LL_PROFILE_GPU_ZONE("fs foam depth copy");
    const U32 width = src.getWidth();
    const U32 height = src.getHeight();
    if (!sFSFoamDepth)
    {
        sFSFoamDepth = new LLRenderTarget();
    }
    if (!sFSFoamDepth->isComplete() || sFSFoamDepth->getWidth() != width || sFSFoamDepth->getHeight() != height)
    {
        sFSFoamDepth->release();
        {
            sFSFoamDepth->release();
            return;
        }
    }
    sFSFoamDepth->copyContents(src, 0, 0, width, height, 0, 0, width, height, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    sFSFoamDepthValid = true;
}

// static
void LLDrawPoolWater::fsReleaseFoamDepth()
{
    sFSFoamDepthValid = false;
    if (sFSFoamDepth)
    {
        sFSFoamDepth->release();
    }
}

// Agent space is re-based at every region crossing, which shifted the foam and glint
// patterns (hashed from agent space positions) all at once. The global position of the agent space
// origin, wrapped at 4096 m, is added to agent space xy so they keep to the world; they jump only
// where the wrap falls, every 16 regions.
static void fs_bind_water_world_xy(LLGLSLShader* shader)
{
    static LLStaticHashedString s_world_xy("fs_water_world_xy");
    const LLVector3d origin = gAgent.getPosGlobalFromAgent(LLVector3::zero);
    auto wrap = [](F64 v) { const F64 w = fmod(v, 4096.0); return (F32)(w < 0.0 ? w + 4096.0 : w); };
    shader->uniform2f(s_world_xy, wrap(origin.mdV[VX]), wrap(origin.mdV[VY]));
}

// Returns the texture unit fs_foam_depth was bound on, or -1
S32 fs_bind_water_foam(LLGLSLShader* shader, LLRenderTarget& water_dis)
{
    static LLCachedControl<F32> width(gSavedSettings, "FSRenderWaterFoamWidth", 0.6f);
    static LLCachedControl<F32> strength(gSavedSettings, "FSRenderWaterFoamStrength", 0.8f);
    static LLCachedControl<bool> detail_setting(gSavedSettings, "FSRenderWaterFoamDetail", true);
    static LLStaticHashedString s_params("fs_foam_params");
    static LLStaticHashedString s_foam_depth("fs_foam_depth");

    // fsWaterFoamF.glsl is also linked for the shore swells' breaking foam, which takes the phase
    // and the detail setting from here with the shoreline foam off too
    if (shader->getUniformLocation(s_params) < 0)
    {
        return -1;
    }
    fs_bind_water_world_xy(shader);
    const F32 detail = detail_setting ? 1.f : 0.f;

    // Wrapped so the phase keeps its precision; the pattern jumps once an hour
    const F32 phase = (F32)fmod(LLFrameTimer::getElapsedSeconds(), 3600.0);
    if (!fs_water_foam_enabled())
    {
        shader->uniform4f(s_params, 0.f, llclamp((F32)width, 0.05f, 5.f), phase, detail); // no shoreline foam
        return -1;
    }
    shader->uniform4f(s_params, llclamp((F32)strength, 0.f, 1.f), llclamp((F32)width, 0.05f, 5.f), phase, detail);

    LLRenderTarget* depth = fs_water_opaque_depth(water_dis);
    const S32 unit = shader->mActiveTextureChannels;
    if (shader->getUniformLocation(s_foam_depth) < 0 || unit >= llmin(gGLManager.mNumTextureImageUnits, (S32)LL_NUM_TEXTURE_LAYERS))
    {
        shader->uniform4f(s_params, 0.f, llclamp((F32)width, 0.05f, 5.f), phase, detail);
        return -1;
    }
    shader->uniform1i(s_foam_depth, unit);
    gGL.getTexUnit(unit)->bind(depth, true);
    return unit;
}
    LLViewerCamera* camera = LLViewerCamera::getInstance();

    // Wrapped so the phase keeps its precision; the pattern jumps once an hour
    const F32 phase = (F32)fmod(LLFrameTimer::getElapsedSeconds(), 3600.0);

// Called from LLDrawPoolWater::renderPostDeferred before the water shader is bound
void fs_update_water_simulations()
{
    // Interactive ripples: one simulation step a frame for the main view, before the
    }
}

// Called from LLDrawPoolWater::renderPostDeferred once the foam, ripple and swell units are bound
void fs_bind_water_view_extras(LLGLSLShader* shader)
{
    sFSFoamDepthValid = false; // one view per capture
    fs_bind_water_glints(shader);
}

// Called from LLDrawPoolWater::renderPostDeferred after the water planes are drawn
void fs_unbind_water_units(S32 fs_foam_unit, S32 fs_ripple_unit, S32 fs_swell_unit)
{
    // Shoreline foam's depth, on a unit unbindDeferredShader doesn't know about
    if (fs_foam_unit >= 0)
    {
        gGL.getTexUnit(fs_foam_unit)->unbind(LLTexUnit::TT_TEXTURE);
    }
    // Interactive ripples' map, likewise
}

// GCP: the water's screen-space reflection, traced into the SSR buffer before the

    LLGLDisable cullface(GL_CULL_FACE);
