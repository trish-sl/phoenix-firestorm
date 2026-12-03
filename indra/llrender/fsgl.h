/**
 * @file fsgl.h
 * @brief Firestorm's LLGLManager helpers, see fsgl.cpp.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
#ifndef FS_GL_H
#define FS_GL_H

#include "llglheaders.h"
#include "fsglstream.h" // FSRenderThread (clear_glerror, LLGLManager::fsSetMaxShaderCompilerThreads)
#include "fsreversez.h" // FSRenderReverseZ (LLGLDepthTest)

// Parallel shader compile entry point, loaded by LLGLManager::initExtensions()
#if LL_GL_FUNC_POINTER
extern PFNGLMAXSHADERCOMPILERTHREADSKHRPROC fs_glMaxShaderCompilerThreads;
#endif

#endif // FS_GL_H
