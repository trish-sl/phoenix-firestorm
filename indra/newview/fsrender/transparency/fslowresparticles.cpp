#include "llviewerprecompiledheaders.h"

#include "fsrender/transparency/fslowresparticles.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/transparency/fssoftparticles.h"
            LLSpatialBridge* bridge = group->getSpatialPartition()->asBridge();
            const LLVector4a* ext = bridge ? bridge->getSpatialExtents() : group->getExtents();
        fsDrawScreenTriangle(gPipeline.mScreenTriangleVB);
