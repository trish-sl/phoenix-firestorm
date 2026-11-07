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
#include "fsrender/gpudriven/fsgpudrivendraws.h"
#include "fsrender/gpudriven/fsgddarena.h"
#include "fsrender/gpudriven/fsgddcommon.h"
#include "fsrender/gpudriven/fsgpudrivenlegacy.h"
#include "fsrender/gpudriven/fsgpudrivenmaterials.h"
#include "fsrender/gpudriven/fsgpudrivenalpha.h"
#include "fsrender/gpudriven/fsgpudrivenpbr.h"
#include "fsrender/gpudriven/fsgpudrivenshadowalpha.h"
#include "fsrender/shadows/fsshadowsinglepass.h"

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
