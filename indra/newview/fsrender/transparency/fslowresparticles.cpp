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

#include "fsrender/transparency/fslowresparticles.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/transparency/fssoftparticles.h"
            {
                continue;
            }
            LLSpatialBridge* bridge = group->getSpatialPartition()->asBridge();
            const LLVector4a* ext = bridge ? bridge->getSpatialExtents() : group->getExtents();
            if (above_water ? !(ext[1].getF32ptr()[2] < water_height) : !(ext[0].getF32ptr()[2] > water_height))
            {
                return true;
            }
        }
        fsDrawScreenTriangle(gPipeline.mScreenTriangleVB);
    // Checked once per set of attachments, not every frame: with the render thread on, the check waited for it
    // to replay everything queued so far, mid-frame. The attachments are the screen's colour and the edge
    // target's depth at this size; a reallocation of either gives new texture names.
    static U32 s_checked_colour = 0;
    static U32 s_checked_depth = 0;
    static U32 s_checked_width = 0;
    static U32 s_checked_height = 0;
    const bool checked = s_checked_colour == screen.getTexture(0) && s_checked_depth == sEdge.getDepth() &&
                         s_checked_width == sEdge.getWidth() && s_checked_height == sEdge.getHeight();
    if (!checked && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
    {
        s_checked_colour = screen.getTexture(0);
        s_checked_depth = sEdge.getDepth();
        s_checked_width = sEdge.getWidth();
        s_checked_height = sEdge.getHeight();
    }
    else if (!checked)
