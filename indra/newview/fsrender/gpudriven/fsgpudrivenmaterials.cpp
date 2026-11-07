#include "fsrender/gpudriven/fsgpudrivenmaterials.h"
#include "fsrender/gpudriven/fsgddarena.h"
#include "fsrender/gpudriven/fsgddcommon.h"
#include "fsrender/gpudriven/fsgpudrivenlegacy.h"
#include "fsrender/gpudriven/fsgpudrivenpbr.h"
#include "fsrender/geometry/fsskinpalettebuffer.h"
// After a shader load (fsGDDPrepareInputs): every built program's inputs found now, not at its first draw
void fsGDDMaterialsPrepareInputs()
{
        if (sPrograms[index].isComplete() && !sInputsReady[index])
        {
            bind_program(index);
        }
    }
}

        if (params.mTextureMatrix)
        {
            gGL.getTexUnit(0)->activate();
            gGL.matrixMode(LLRender::MM_TEXTURE);
            gGL.loadMatrix((GLfloat*)params.mTextureMatrix->mMatrix);
