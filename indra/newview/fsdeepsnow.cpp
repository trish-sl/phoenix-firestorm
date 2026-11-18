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

#include "llframetimer.h"
#include "llglslshader.h"
#include "llglstates.h"
#include "llrender.h"
#include "llvertexbuffer.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerregion.h"
                    && FSSnowTrails::instance().target() != nullptr;

    // FSPerfDeepSnowNodeRate: the nodes are baked again at most this many times a second while nothing they are placed
    // by changed: the grid's square, the maps' squares, the carving (with the camera it is centred on), a roof map or
    // trail map draw. Between bakes only
    // the snow memory moves (snow building up or melting, a few millimetres a second), which the nodes then show up
    // to one bake late; the layer's per pixel end and the carved prints read the memory and the trails live.
    // 0: baked every frame, as before.
    static LLCachedControl<F32> node_rate(gSavedSettings, "FSPerfDeepSnowNodeRate", 10.f);
    NodeKey key;
    key.mGeom[0] = mCentre.mV[VX];
    key.mGeom[1] = mCentre.mV[VY];
    key.mGeom[3] = mOuter;
    for (S32 i = 0; i < 4; ++i)
    {
        key.mGeom[4 + i] = mMaps.mV[i];
        key.mGeom[8 + i] = mFar.mV[i];
    }
    key.mGeom[12] = gAgent.getRegion()->getWaterHeight();
    if (carve)
    {
        const LLVector3 cam = LLViewerCamera::getInstance()->getOrigin();
        key.mGeom[13] = cam.mV[VX];
        key.mGeom[14] = cam.mV[VY];
        key.mGeom[15] = FSSnowTrails::range();
    }
    key.mSerial[0] = shelter.drawSerial();
    key.mSerial[1] = FSSnowTrails::instance().drawSerial();
    key.mSerial[2] = (U32)cells;
    key.mSerial[3] = carve ? 1 : 0;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (node_rate > 0.f && mNodesFrame != 0 && mNodesFrame + 1 == gFrameCount && carve == mCarve
        && now - mNodesBaked < 1.0 / (F64)node_rate && std::memcmp(&key, &mNodesKey, sizeof(NodeKey)) == 0)
    {
        mNodesFrame = gFrameCount; // last bake's nodes stand for this frame
        fsweathersnap::note(fsweathersnap::DEEP_SNOW, "nodes kept from the last bake, layer not drawn yet", false);
        return;
    }
    mNodesKey = key;
    mNodesBaked = now;
    mCarve = carve;

    LLGLDepthTest depth(GL_FALSE, GL_FALSE);
    LLGLDisable blend(GL_BLEND);
