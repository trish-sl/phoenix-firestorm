/**
 * @file fsglslshader.cpp
 * @brief Firestorm's LLGLSLShader members and helpers: parallel shader compile, uniform array and matrix caches. Moved from llglslshader.cpp (2026-12-11), code unchanged.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
#include "linden_common.h"

#include "fsglslshader.h"

#include "llglslshader.h"
#include "llshadermgr.h"
#include "llrender.h"

bool LLGLSLShader::sFSLazyTextureEnable = false;
bool LLGLSLShader::sFSHeightFog = false;

// LLShaderMgr::loadShaderFile generates diffuseLookup (and its samplers) into every
S32 fsIndexedChannelsFor(GLenum type, S32 channels, bool& lookup_done)
{
    if (type != GL_FRAGMENT_SHADER || channels <= 0 || lookup_done)
    {
        return type == GL_FRAGMENT_SHADER ? 0 : channels;
    }
    lookup_done = true;
    return channels;
}

// Fork blocks with fixed binding points outside the enum above, set once per link
// (and per load from the binary cache, which also comes through here). Looking the index up at
// every bind instead cost a main-to-render-thread sync each time.
// Called from LLGLSLShader::mapUniforms.
void fsBindUniformBlocks(GLuint program_object)
{
    };
    for (const auto& fs_ubo : fs_ubos)
    {
        GLuint fs_index = glGetUniformBlockIndex(program_object, fs_ubo.first);
        if (fs_index != GL_INVALID_INDEX)
        {
            glUniformBlockBinding(program_object, fs_index, fs_ubo.second);
        }
    }
}

// Parallel shader compile (FSPerfParallelShaderCompile, LLShaderMgr::fsRunBatched)
    for (const auto& file : mShaderFiles)
    {

// For the uniform*v calls of count 2 and more: true when the

// True when the program already holds this single matrix at location (the call can be skipped);

// createShader(): inside a batch, true with the program submitted (result: fsSubmitShader()'s).
bool LLGLSLShader::fsSubmitIfBatching(bool& result)
{
    // Parallel shader compile: inside a batch, submit and finish later
        result = fsSubmitShader();
        return true;
    }
    return false;
}

// bind(): true when a batched program can't be used yet (it failed, and is loaded again the classic way).
bool LLGLSLShader::fsSkipPendingBind()
{
    // Parallel shader compile: finish a batched program before its first use. If it
    {
        return true;
    }
    return false;
}
