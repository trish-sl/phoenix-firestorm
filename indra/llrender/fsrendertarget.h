/**
 * @file fsrendertarget.h
 * @brief Firestorm additions to LLRenderTarget (llrendertarget.cpp): the render thread's
 *        allocation checks, depth and colour mip level binding, depth blits and copies.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
#ifndef FS_RENDERTARGET_H
#define FS_RENDERTARGET_H

#include "stdtypes.h"
#include "fsreversez.h" // FSRenderReverseZ, used by llrendertarget.cpp

#include <atomic>
#include <memory>
bool fs_alloc_failed(bool depth, const std::shared_ptr<std::atomic<bool>>& flag);

#endif // FS_RENDERTARGET_H
