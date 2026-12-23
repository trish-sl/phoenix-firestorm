/**
 * @file fsnearbylights.h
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

#ifndef FS_NEARBYLIGHTS_H
#define FS_NEARBYLIGHTS_H

#include "v3color.h"
#include "v3math.h"

#include <vector>

class LLDrawable;
class LLVOVolume;

struct FSNearbyLight
{
    LLDrawable* mDrawable;
    LLVOVolume* mVolume;        // never null
    LLVector3 mCenter;          // agent space
    F32 mReach;                 // the light's radius as the passes draw it, 1.5 times its own
    LLColor3 mColor;            // linear, without the passes' scale
    bool mSpot;
    bool mAttachment;
};

// LLPipeline::mNearbyLights in its order, without the drawables that aren't volumes. Several passes of a frame go
// through all of them, each from the set to the drawable to the object to its light parameters, all over the heap; this
// does it once. Good until the frame ends or fsNearbyLightsChanged. calcNearbyLights, which runs after the lighting, picks the
// lights for the next frame: a light it adds or drops counts from then on for all of these passes.
// lights: mNearbyLights, which only the pipeline's own code can reach
std::vector<FSNearbyLight>& fsNearbyLightsStore(bool& gather);
void fsNearbyLightsAdd(LLDrawable* drawable);
template <typename LIGHTS>
const std::vector<FSNearbyLight>& fsNearbyLights(const LIGHTS& lights)
{
    bool gather = false;
    const std::vector<FSNearbyLight>& store = fsNearbyLightsStore(gather);
    if (gather)
    {
        for (const auto& light : lights)
        {
            fsNearbyLightsAdd(light.drawable);
        }
    }
    return store;
}
// A light left mNearbyLights and its drawable may be gone
void fsNearbyLightsChanged();

#endif // FS_NEARBYLIGHTS_H
