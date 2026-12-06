// fsr3-opengl - FidelityFX SDK CPU helpers (SPD setup, RCAS constants).
// The functions are compiled straight from the pinned SDK headers.
#include "ffx_cpu_helpers.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#define FFX_CPU
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4100 4189 4244 4505)
#endif
#include <FidelityFX/gpu/ffx_core.h>
#include <FidelityFX/gpu/fsr1/ffx_fsr1.h>
#include <FidelityFX/gpu/spd/ffx_spd.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace fsr3gl { namespace detail {

void spdSetup(uint32_t dispatchThreadGroupCountXY[2], uint32_t workGroupOffset[2],
              uint32_t numWorkGroupsAndMips[2], const uint32_t rectInfo[4], int32_t mips)
{
    FfxUInt32x4 rect = { rectInfo[0], rectInfo[1], rectInfo[2], rectInfo[3] };
    ffxSpdSetup(dispatchThreadGroupCountXY, workGroupOffset, numWorkGroupsAndMips, rect, mips);
}

void rcasCon(uint32_t con[4], float sharpnessStops)
{
    FsrRcasCon(con, sharpnessStops);
}

} }
