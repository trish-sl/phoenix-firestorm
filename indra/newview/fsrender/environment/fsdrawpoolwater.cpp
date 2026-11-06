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
