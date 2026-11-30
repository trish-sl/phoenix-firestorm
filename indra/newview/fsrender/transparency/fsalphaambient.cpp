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

#include "fsrender/core/pipeline_internal.h"

#include "llframetimer.h"
#include "llgl.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llrendertarget.h"

    // Binds name on a unit LLRender doesn't track, leaving its own active unit as it was
    void bind_untracked(GLuint unit, GLenum target, GLuint name)
    {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(target, name);
        glActiveTexture(GL_TEXTURE0 + gGL.getCurrentTexUnitIndex());
    }

        desc.mFormat = GL_RGBA16F;
        desc.mUsage = FSGPU::TEXTURE_STORAGE | FSGPU::TEXTURE_SAMPLED;
        if (!sVolume.allocate(desc))
        {
        sProj[0] = proj[0][0];
        sProj[1] = proj[1][1];
        sProj[2] = proj[2][0];
        sProj[3] = proj[2][1];
        static LLCachedControl<bool> sh_adaptive(gSavedSettings, "FSRenderProbeSHAdaptiveDering", false);
