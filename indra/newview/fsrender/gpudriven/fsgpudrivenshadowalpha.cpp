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
#include "fsrender/gpudriven/fsgpudrivenshadowalpha.h"
#include "fsrender/gpudriven/fsgddarena.h"
#include "fsrender/gpudriven/fsgddcommon.h"
#include "fsrender/gpudriven/fsgpudrivenlegacy.h"
#include "fsrender/gpudriven/fsgpudrivenpbr.h"
#include "fsrender/shadows/fsshadowsinglepass.h"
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
        gGLLastMatrix = NULL;
        gGLLastMatrix = NULL;
