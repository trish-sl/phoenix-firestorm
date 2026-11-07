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

#include "fsrender/gpudriven/fsgpudrivenshadowalpha.h"
#include "fsrender/gpudriven/fsgddarena.h"
#include "fsrender/gpudriven/fsgddcommon.h"
#include "fsrender/gpudriven/fsgpudrivenlegacy.h"
#include "fsrender/gpudriven/fsgpudrivenpbr.h"
#include "fsrender/shadows/fsshadowsinglepass.h"
#include "llgl.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llspatialpartition.h"
#include "llvertexbuffer.h"
#include "llviewercontrol.h"

    const LLStaticHashedString sClip("fs_shadow_clip");
    const LLStaticHashedString sCascade("fs_shadow_cascade");
    const LLStaticHashedString sWidth("fs_shadow_width");
    {
        shader.mName = name;
        shader.mShaderFiles.clear();
        shader.clearPermutations();
// After a shader load (fsGDDPrepareInputs): every built program's inputs found now, not at its first draw
void fsGDDShadowAlphaPrepareInputs()
{
    for (U32 which = 0; which < 2; ++which)
    {
        if (program(which).isComplete() && !sInputsReady[which])
        {
            bind_program(which);
        }
    }
}

void fsGDDShadowAlphaCollectSP(U32 kind, std::vector<LLPipeline::FSShadowSPEntry>& list, F32 fixed_cutoff)
        if (!collect(kind, list[i].mParams, list[i].mMask, fixed_cutoff))
            default:                        return single_pass ? (gFSShadowSPGLTFAlphaMaskProgram.isComplete() ? &gFSShadowSPGLTFAlphaMaskProgram : nullptr) :
                                                   &gDeferredShadowGLTFAlphaMaskProgram;

        const S32 sun_up = LLEnvironment::instance().getIsSunUp() ? 1 : 0;
                    shader->uniform1i(LLShaderMgr::SUN_UP_FACTOR, sun_up);
        gGLLastMatrix = NULL;
        gGLLastMatrix = NULL;
