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

#include "fsrender/gpudriven/fsgpudrivenpbr.h"
#include "fsrender/gpudriven/fsgddarena.h"
#include "fsrender/gpudriven/fsgddcommon.h"
#include "fsrender/gpudriven/fsgpudrivenmaterials.h"
#include "fsrender/geometry/fsskinpalettebuffer.h"
#include "llvertexbuffer.h"
#include "llviewercontrol.h"
// After a shader load (fsGDDPrepareInputs): find every built program's inputs now, while the load holds the GL
// context. At the first draw they cost a wait for the render thread each, mid-frame, as programs came into use.
void fsGDDPBRPrepareInputs()
{
    for (U32 which = 0; which < FS_GDD_PBR_PROGRAMS; ++which)
    {
        if (program(which).isComplete() && !sInputsReady[which])
        {
            bind_program(which);
        }
    }
}

