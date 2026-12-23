/**
 * @file fsnearbylights.cpp
 * @brief What the lighting passes ask of every light near the camera, gathered once a frame
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, Trish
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

#include "fsrender/core/pipeline_internal.h"
#include "fsrender/lighting/fsnearbylights.h"

#include "lldrawable.h"
#include "llframetimer.h"
#include "llvovolume.h"

namespace
{
    std::vector<FSNearbyLight> sLights;
    U32 sFrame = 0;
    bool sValid = false;
}

std::vector<FSNearbyLight>& fsNearbyLightsStore(bool& gather)
{
    const U32 frame = LLFrameTimer::getFrameCount();
    gather = !sValid || sFrame != frame;
    if (gather)
    {
        sLights.clear();
        sFrame = frame;
        sValid = true;
    }
    return sLights;
}

void fsNearbyLightsAdd(LLDrawable* drawable)
{
    LLVOVolume* volume = drawable ? drawable->getVOVolume() : nullptr;
    if (volume)
    {
        sLights.push_back({ drawable, volume, drawable->getPositionAgent(), volume->getLightRadius() * 1.5f,
                            volume->getLightLinearColor(), volume->isLightSpotlight(), volume->isAttachment() });
    }
}

void fsNearbyLightsChanged()
{
    sValid = false;
}
