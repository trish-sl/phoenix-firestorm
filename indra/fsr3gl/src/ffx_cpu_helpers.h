// fsr3-opengl - thin wrappers around the FidelityFX SDK's CPU-side helper functions
// (compiled from the unmodified SDK headers with FFX_CPU defined).
#pragma once

#include <cstdint>

namespace fsr3gl { namespace detail {

// ffxSpdSetup: SPD dispatch size, work group offset, number of work groups and mips for a rect.
void spdSetup(uint32_t dispatchThreadGroupCountXY[2], uint32_t workGroupOffset[2],
              uint32_t numWorkGroupsAndMips[2], const uint32_t rectInfo[4], int32_t mips = -1);

// FsrRcasCon: RCAS constants for a sharpness in stops (0 = max).
void rcasCon(uint32_t con[4], float sharpnessStops);

} }
