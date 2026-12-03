/**
 * @file fsmotionvectors.h
 * @brief FSRenderMotionVectors: per pixel motion since the last frame, for FSR and other temporal passes.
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

#ifndef FS_MOTIONVECTORS_H
#define FS_MOTIONVECTORS_H

class LLRenderTarget;

// The main view's motion vectors, made at the AfterGBuffer frame point (FSFrameHooks) once the G-buffer's
// depth is complete, at the render resolution:
//   RG16F, previous UV - current UV, 0..1 texture units, GL texture space (+y up), unjittered
// (FSR 3.1's convention, see fsr3gl). Zero where there is no previous camera or after an origin shift or a
// camera cut (FSFrameData). Step 1 is the camera's motion for every pixel (fsMotionVectorsC.glsl); moving
// objects and avatars draw their own motion over it next.
// FSRenderMotionVectorsDebug shows them as colours over the final image (fsMotionVectorsDebugC.glsl).
// Off (FSRenderMotionVectors, the default), nothing runs and nothing is allocated.
namespace FSMotionVectors
{
    // This frame's motion vectors, or null when they weren't made this frame
    LLRenderTarget* current();
}

#endif // FS_MOTIONVECTORS_H
