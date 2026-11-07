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

#include "fsrender/gpudriven/fsgpudrivendraws.h"
#include "fsrender/gpudriven/fsgddarena.h"
#include "fsrender/gpudriven/fsgddcommon.h"
#include "fsrender/gpudriven/fsgpudrivenlegacy.h"
#include "fsrender/gpudriven/fsgpudrivenmaterials.h"
#include "fsrender/gpudriven/fsgpudrivenalpha.h"
#include "fsrender/gpudriven/fsgpudrivenpbr.h"
#include "fsrender/gpudriven/fsgpudrivenshadowalpha.h"
#include "fsrender/shadows/fsshadowsinglepass.h"
#include "llgl.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llspatialpartition.h"
#include "llvertexbuffer.h"
#include "llviewercontrol.h"

    const LLStaticHashedString sClip("fs_shadow_clip");
    const LLStaticHashedString sCascade("fs_shadow_cascade");
    {
        shader.mName = name;
        shader.mShaderFiles.clear();
        shader.clearPermutations();
        shader.mShaderLevel = shader_level;

// After every shader load, outside the parallel compile batch (LLViewerShaderMgr::setShaders): find every built
// GPU-driven program's storage blocks and draw record attribute now, while the load holds the GL context. Done at a
// first draw, each lookup would wait for the render thread mid-frame (hitches as new programs come into use).
void fsGDDPrepareInputs()
{
    fsGDDPBRPrepareInputs();
    fsGDDLegacyPrepareInputs();
    fsGDDMaterialsPrepareInputs();
    fsGDDAlphaPrepareInputs();
    fsGDDShadowAlphaPrepareInputs();
    for (U32 which = 0; which < 2; ++which)
        if (program.isComplete() && !sInputsReady[which])
        {
            bind_program(which);
        }
    }
    LLGLSLShader::unbind();
}
