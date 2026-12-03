/**
 * @file fsmotionvectors.h
 * @brief Motion vectors: per pixel motion since the last frame, for FSR and other temporal passes.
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

#include "glm/mat4x4.hpp"

class LLRenderTarget;

// The main view's motion vectors, made at the AfterGBuffer frame point (FSFrameHooks) once the G-buffer's
// depth is complete, at the render resolution:
//   RG16F, previous UV - current UV, 0..1 texture units, GL texture space (+y up), unjittered
// (FSR 3.1's convention, see fsr3gl). Zero where there is no previous camera or after an origin shift or a
// camera cut (FSFrameData). The camera's motion for every pixel first (fsMotionVectorsC.glsl), then moving
// FSRenderMotionVectorsDebug shows them as colours over the final image (fsMotionVectorsDebugC.glsl).
// Made only while something needs them: FSR (FSRenderFSR) or the debug view (FSRenderMotionVectorsDebug); otherwise
// nothing runs and nothing is allocated. The other temporal passes use them when present and the camera's motion when
// not.
namespace FSMotionVectors
{
    // This frame's motion vectors, or null when they weren't made this frame
    LLRenderTarget* current();

    // What this frame's vectors were made with, for the passes that add to them; set when current() isn't null
    struct Matrices
    {
        glm::mat4 mDepthProj{ 1.f };        // the projection the G-buffer was drawn with: depth convention, jitter
        glm::mat4 mInvDepthProj{ 1.f };
        glm::mat4 mProj{ 1.f };             // unjittered
        glm::mat4 mView{ 1.f };
        glm::mat4 mEyeToPrevClip{ 1.f };    // this frame's eye space -> last frame's clip space, unjittered
        bool mValid = false;                // there is a last frame to move from (else all motion is zero)
    };
    const Matrices& matrices();
    // FSRenderMotionVectorsMinPixels squared: avatars smaller on screen than this keep the camera's motion (their own
    // is under a pixel or two; drawing them again for it cost most of the object pass in a crowd)
    F32 minPixelArea();
}

#endif // FS_MOTIONVECTORS_H
