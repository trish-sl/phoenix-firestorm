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

#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include <vector>

extern bool gCubeSnapshot;

namespace
{
    constexpr F32 AVATAR_RANGE_M = 30.f; // at least; the trail range at high weather quality reaches further
    const LLVector3 camera = LLViewerCamera::getInstance()->getOrigin();
        LLPointer<LLVertexBuffer> quad = new LLVertexBuffer(LLVertexBuffer::MAP_VERTEX);
    const LLVector3 camera = LLViewerCamera::getInstance()->getOrigin();
        const F64 now = LLFrameTimer::getElapsedSeconds();
        {
    ++mDrawSerial;
    LLGLDepthTest depth(GL_FALSE, GL_FALSE);
    LLGLDisable cull(GL_CULL_FACE);
