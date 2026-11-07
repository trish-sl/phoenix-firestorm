/**
 * @file fsrender.h
 * @brief Firestorm's LLRender and LLTexUnit helpers, see fsrender.cpp.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
#ifndef FS_RENDER_H
#define FS_RENDER_H

#include "stdtypes.h"
#include <unordered_map>

#include "fsglstream.h" // FSRenderThread (LLRender::clearErrors)
#include "fsreversez.h" // FSRenderReverseZ (LLRender::syncMatrices)

class LLGLSLShader;

// Filter state of registered render target textures, keyed by GL name.
// Value 0 means unknown; otherwise FILTER_CACHE_VALID | (has mips ? FILTER_CACHE_MIPS : 0) | option.
// thread_local like gGL, since each GL thread has its own LLTexUnit tracking.
constexpr U32 FILTER_CACHE_VALID = 0x100;
constexpr U32 FILTER_CACHE_MIPS = 0x200;
std::unordered_map<U32, U32>& filter_cache_state();

// Material shader uniforms that follow FSR's camera jitter (LLRender::syncMatrices).
void fsSyncJitterUniforms(LLGLSLShader* shader);

#endif // FS_RENDER_H
