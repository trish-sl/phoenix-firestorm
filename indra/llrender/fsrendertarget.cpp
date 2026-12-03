/**
 * @file fsrendertarget.cpp
 * @brief Firestorm additions to LLRenderTarget, see fsrendertarget.h.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
#include "linden_common.h"

#include "fsrendertarget.h"

#include "llrendertarget.h"
#include "llrender.h"
#include "llgl.h"
#include "llimagegl.h" // LLImageGL::setManualImage (depth storage)
#include "fsglstream.h"

#include <atomic>
#include <chrono>

void check_framebuffer_status(); // llrendertarget.cpp

// FSRenderThread: glGetError makes the main thread wait for the render thread to work
bool fs_alloc_failed(bool depth, const std::shared_ptr<std::atomic<bool>>& flag)

// GCP: screen-space reflections

// GCP: screen-space reflections

// copyContents and copyContentsToFramebuffer (fe85b9f7a70)

// swapFBORefs for targets with a depth texture: the depth is attached to the framebuffer, so it moves

// LLRenderTarget::resize(): the depth texture again at the new size
void LLRenderTarget::fsResizeDepth(U32 internal_type, S32 pix_diff)
{
    // FSRenderReverseZ: the format it was made with
    const U32 depth_format = mFSDepthFormat ? mFSDepthFormat : (U32)GL_DEPTH_COMPONENT24;
    const U32 depth_type = depth_format == GL_DEPTH_COMPONENT32F ? GL_FLOAT : GL_UNSIGNED_INT;

    // GCP: a depth mip chain for the screen-space reflections' Hi-Z pyramid
        // Recalculate mip levels for new resolution
        mMipLevels = 1 + (U32)floor(log10((float)llmax(mResX, mResY)) / log10(2.0));

            glTexImage2D(internal_type, level, depth_format, w, h, 0,
        sBytesAllocated += (S32)(pix_diff * 4 * 1.33f);
    }
    else
    {
        LLImageGL::setManualImage(internal_type, 0, depth_format, mResX, mResY, GL_DEPTH_COMPONENT, depth_type, NULL, false);
        sBytesAllocated += pix_diff * 4;
    }
}

// LLRenderTarget::allocateDepth(): the depth texture's storage, after the name is made and bound
void LLRenderTarget::fsAllocateDepthStorage(U32 internal_type)
{
    // FSRenderReverseZ: float depth under reverse-Z (where its precision is spread evenly
}

// LLRenderTarget::release(): the depth texture's bytes, as allocateDepth() and resize() counted them
void LLRenderTarget::fsReleaseDepthBytes()
{
    // GCP: a depth mip chain was counted at 1.33x (allocateDepth, resize)
        sBytesAllocated -= (U32)(mResX * mResY * 4 * 1.33f);
    }
    else
    {
        sBytesAllocated -= mResX * mResY * 4;
    }
}
