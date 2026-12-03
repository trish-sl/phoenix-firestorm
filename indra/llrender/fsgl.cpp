/**
 * @file fsgl.cpp
 * @brief Firestorm's LLGLManager members and GL entry point pointers. Moved from llgl.cpp (2026-12-11), code unchanged.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
#include "linden_common.h"

#include "fsgl.h"

#include "llgl.h"

// Copied from llgl.cpp, where it is defined for the .cpp only (LLGLManager::fsInitExtensions)
#if LL_SDL_WINDOW
#  include "llwindowsdl.h"
#  include "SDL3/SDL.h"
#  define LL_GET_PROC_ADDRESS(func) SDL_GL_GetProcAddress(func)
#elif LL_WINDOWS

// Parallel shader compile
#if LL_GL_FUNC_POINTER
PFNGLMAXSHADERCOMPILERTHREADSKHRPROC fs_glMaxShaderCompilerThreads = nullptr;
    }
#endif
}

// Called by LLGLManager::initExtensions() before it sets mInited and loads the versioned entry points.
void LLGLManager::fsInitExtensions()
{
    // OpenGL DSA (fe85b9f7a70)

    // Parallel shader compile (FSPerfParallelShaderCompile). Loaded outside the

    // Representative fragment test for occlusion queries (FSPerfRepresentativeFragmentTest):

    // Single pass sun shadow cascades (FSPerfShadowSinglePass): the vertex shader picks the


    // Reverse-Z depth (FSRenderReverseZ): glClipControl is core in OpenGL 4.5 (loaded with
}

// Called by LLGLManager::initExtensions() once the OpenGL 4.5 entry points are loaded.
void LLGLManager::fsCheckDSAEntryPoints()
{
#if LL_GL_FUNC_POINTER
    // OpenGL DSA (fe85b9f7a70): needs every entry point it calls; off on AMD/Windows
#endif
}
