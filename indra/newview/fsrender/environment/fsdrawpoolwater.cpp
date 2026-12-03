/**
 * @file fsdrawpoolwater.cpp
 * @brief LLDrawPoolWater's Firestorm code (shoreline foam and its opaque depth, sun glints, wave scroll,
 * the water's screen-space reflection), kept out of lldrawpoolwater.cpp.
#include "llviewerprecompiledheaders.h"

#include "fsrender/environment/fsdrawpoolwater.h"

#include "lldrawpoolwater.h"

#include "llagent.h"
#include "fsrender/environment/fswaterripples.h" // FSRenderWaterRipples
#include "fsrender/environment/fsshoreswells.h" // FSRenderShoreSwells

extern bool gCubeSnapshot;

// Shoreline foam: uniforms for fsWaterFoamF.glsl, linked into the water shaders only
void fs_set_wave_scroll(LLGLSLShader& shader, const LLSettingsWater::ptr_t& pwater)
    if (sFSTagDepthHazeFrame == LLFrameTimer::getFrameCount() && snapshot.isComplete() &&
        snapshot.getWidth() == src.getWidth() && snapshot.getHeight() == src.getHeight())
    {
        if (sFSFoamDepth && sFSFoamDepth->isComplete())
        {
            sFSFoamDepth->release();
        }
        sFSFoamDepthShared = true;
S32 fs_bind_water_foam(LLGLSLShader* shader, LLRenderTarget& water_dis)
    LLViewerCamera* camera = LLViewerCamera::getInstance();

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
}

// GCP: the water's screen-space reflection, traced into the SSR buffer before the
