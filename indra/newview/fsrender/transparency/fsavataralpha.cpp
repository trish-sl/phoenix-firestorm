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

#include "fsrender/transparency/fsavataralpha.h"
#include "fsrender/transparency/fsparticlerender.h"
#include <unordered_set>
    // the groups recorded this frame: the alpha pool draws a group in several colour passes (the hybrid OIT's core,
    // splat, accumulation and residual, in either pool), each would add it again and count its draws again
    // The in-world alpha stats are gathered on one frame in SCENE_SAMPLE_FRAMES only: they read every alpha group of
    // the frame (its draws, its screen area, its object), about 0.2 ms a frame, for a line logged every few seconds
    constexpr U32 SCENE_SAMPLE_FRAMES = 8;
    bool sSceneSample = false;                  // this frame gathers them
    U32 sSceneFrames = 0;                       // the frames that did, over the interval
        sSceneSeen.clear();
            // the group's box: for a region cell, the whole cell, however small what it draws
            groups += llformat("\n    %s at <%.0f, %.0f, %.0f>: box over %.1f%% of the screen, %u draws, %uk triangles, %.0f m, %s",
        const F64 per_scene_frame = sSceneFrames ? 1.0 / (F64)sSceneFrames : 0.0;
        LL_INFOS("FSAvatarAlpha") << "In-world alpha (not avatars or particles) per frame over " << sSceneFrames << " sampled frames: "
                                  << llformat("%.1f draws (%.1f cheap); ", (F64)sSceneDraws * per_scene_frame, (F64)sSceneCheapDraws * per_scene_frame)
void FSAvatarAlpha::noteDraw(const LLVOAvatar* avatar, S32 flags, U32 draws)
    sDraws += draws;
    sCheapDraws += flags ? draws : 0;
        sSceneFrames += sSceneSample ? 1 : 0;
    sSceneSample = LLFrameTimer::getFrameCount() % SCENE_SAMPLE_FRAMES == 0;
        sSceneFrames = 0;
