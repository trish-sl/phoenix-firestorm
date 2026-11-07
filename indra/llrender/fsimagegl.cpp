/**
 * @file fsimagegl.cpp
 * @brief Firestorm additions to LLImageGL: locked (bindless) textures and their moves, prepared texture
 * thread uploads, retirement of locked names from the delete queue, the decoder's alpha info, asynchronous
 * readbacks and GPU texture compression. Split from llimagegl.cpp (2026-12-11), code moved unchanged. The
 * members are declared in llimagegl.h.
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, The Phoenix Firestorm Project, Inc.
 *
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
#include "linden_common.h"

#include "fsimagegl.h"

#include "llimagegl.h"
#include "fsglretire.h"
#include "fsglstream.h"
#include "fstextureupload.h"

#include "llerror.h"
#include "llgl.h"
#include "llimage.h"
#include "llmath.h"
#include "llrender.h"
#include "llthread.h"

#include <atomic>
#include <memory>
#include <unordered_map>
#include <vector>

extern LL_COMMON_API bool on_main_thread();

//which power of 2 is i?
//assumes i is a power of 2 > 0
U32 wpo2(U32 i);

using namespace LLImageGLMemory;

LLImageGL::fs_new_texture_t LLImageGL::sFSNewTexture = nullptr; // FSRenderTextureCompress


bool LLImageGL::fsCanMoveNow() const
{
    if (!mTexName || !gGLManager.mHasDSA || !FSGLStream::isRecording() || !fsIsTextureLocked(mTexName))
    {
        return true; // no move, or generateTextures takes a name from a pool that doesn't wait
    }
    return FSGLStream::reserveTextures(mTarget, 1);
}

// generateTextures() makes its texture with glCreateTextures under DSA, which the stream serves from a
// The CPU side of createGLTexture(raw) -> createGLTexture(data) -> setImage() as the texture thread runs it,
// for the common case: an uncompressed 8-bit RGB(A) 2D texture with generated mips or none
bool LLImageGL::fsPrepareUpload(S32 discard_level, const LLImageRaw* imageraw, S32 category, FSPreparedUpload& out)
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;
    fsDropPreparedUpload(out);
    if (gGLManager.mIsDisabled || !FSTextureUpload::canStage() || !imageraw || imageraw->isBufferInvalid() ||
        mTarget != GL_TEXTURE_2D || (sCompressTextures && mAllowCompression))
    {
        return false;
    }
    const S32 components = imageraw->getComponents();
    if (components != 3 && components != 4)
    {
        return false;
    }
    if (mHasExplicitFormat &&
        (mFormatType != GL_UNSIGNED_BYTE || mFormatSwapBytes ||
         !((mFormatPrimary == GL_RGBA && components == 4) || (mFormatPrimary == GL_RGB && components == 3))))
    {
        return false;
    }

    if (discard_level < 0)
    {
        if (mCurrentDiscardLevel < 0)
        {
            return false;
        }
        discard_level = mCurrentDiscardLevel;
    }
    discard_level = llmin(discard_level, MAX_DISCARD_LEVEL);
    const S32 raw_w = imageraw->getWidth();
    const S32 raw_h = imageraw->getHeight();
    if (!setSize(raw_w << discard_level, raw_h << discard_level, components, discard_level))
    {
        return false;
    }
    if (!mHasExplicitFormat)
    {
        mFormatInternal = components == 4 ? GL_RGBA8 : GL_RGB8;
        mFormatPrimary = components == 4 ? GL_RGBA : GL_RGB;
        mFormatType = GL_UNSIGNED_BYTE;
        calcAlphaChannelOffsetAndStride();
    }
    setCategory(category);

    discard_level = llclamp(discard_level, 0, (S32)mMaxDiscardLevel);
    discard_level = llmin(discard_level, MAX_DISCARD_LEVEL);
    const S32 w = getWidth(discard_level);
    const S32 h = getHeight(discard_level);
    const U8* data = imageraw->getData();
    if (w != raw_w || h != raw_h ||
        !FSTextureUpload::stage(data, w, h, mFormatPrimary, mFormatType, out.mStaged))
    {
        return false;
    }

    // setImage's CPU work, with the decoder's analysis when it matches
    mUploadAlphaInfo = imageraw->getAlphaInfo();
    analyzeAlpha(data, w, h);
    fsBuildPickMask(w, h, data, out); // the main thread may be picking with the current mask: swapped at the commit
    mUploadAlphaInfo = nullptr;

    out.mDiscard = discard_level;
    return true;
}

// The GL side of the same, recorded on the main thread into a new texture name
bool LLImageGL::fsCommitPreparedUpload(FSPreparedUpload& prepared)
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;
    if (!prepared.mStaged.mSeq)
    {
        return false;
    }
    if (gGLManager.mIsDisabled || prepared.mDiscard < 0 || !FSTextureUpload::isStaged(prepared.mStaged))
    {
        fsDropPreparedUpload(prepared);
        return false;
    }
    const S32 discard_level = prepared.mDiscard;
    const S32 w = prepared.mStaged.mWidth;
    const S32 h = prepared.mStaged.mHeight;

    // createGLTexture(data), off the main thread case: a new name
    const GLuint old_texname = mTexName;
    GLuint new_texname = 0;
    LLImageGL::generateTextures(1, &new_texname, mTarget);
    if (!new_texname)
    {
        fsDropPreparedUpload(prepared);
        return false;
    }
    gGL.getTexUnit(0)->bind(this, false, false, new_texname);
    glTexParameteri(LLTexUnit::getInternalType(mBindTarget), GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(LLTexUnit::getInternalType(mBindTarget), GL_TEXTURE_MAX_LEVEL, mMaxDiscardLevel - discard_level);
    if (mUseMipMaps)
    {
        mAutoGenMips = true;
    }
    mCurrentDiscardLevel = discard_level;

    // setImage(data, false, new_texname)
    if (mUseMipMaps)
    {
        gGL.getTexUnit(0)->unbind(mBindTarget);
        mHasMipMaps = true;
        mTexOptionsDirty = true;
        setFilteringOption(LLTexUnit::TFO_ANISOTROPIC);
    }
    else
    {
        mHasMipMaps = false;
    }
    gGL.getTexUnit(0)->bind(this, false, false, new_texname);
    if (!FSTextureUpload::texImage2DStaged(prepared.mStaged, mTarget, 0, mFormatInternal))
    {
        // The new texture has no pixels: drop it and keep the current one. The caller then
        // creates the texture the usual way.
        gGL.getTexUnit(0)->unbind(mBindTarget);
        LLImageGL::deleteTextures(1, &new_texname);
        return false;
    }
    alloc_tex_image(w, h, mFormatInternal, 1);
    if (mUseMipMaps)
    {
        mMipLevels = wpo2(llmax(w, h));
        glGenerateMipmap(mTarget);
        alloc_tex_mips();
    }
    else
    {
        mMipLevels = 0;
    }
    mGLTextureCreated = true;

    // the rest of createGLTexture(data)
    gGL.getTexUnit(0)->setHasMipMaps(mHasMipMaps);
    gGL.getTexUnit(0)->setTextureAddressMode(mAddressMode);
    gGL.getTexUnit(0)->setTextureFilteringOption(mFilterOption);
    gGL.getTexUnit(0)->unbind(mBindTarget);

    if (old_texname != 0 && old_texname != new_texname)
    {
        LLImageGL::deleteTextures(1, &old_texname);
    }
    mTexName = new_texname;
    mFSNoBindlessUntil = 0.f; // a fresh texture can have a handle again

    // the pick mask that goes with the new pixels
    if (prepared.mPick == FSPreparedUpload::PICK_FREE)
    {
        freePickMask();
    }
    else if (prepared.mPick == FSPreparedUpload::PICK_SET)
    {
        freePickMask();
        mPickMask = new U8[prepared.mPickMask.size()];
        memcpy(mPickMask, prepared.mPickMask.data(), prepared.mPickMask.size());
        mPickMaskWidth = prepared.mPickMaskWidth;
        mPickMaskHeight = prepared.mPickMaskHeight;
    }
    prepared.mPick = FSPreparedUpload::PICK_KEEP;
    prepared.mPickMask.clear();

    mTextureMemory = (S64Bytes)getMipBytes(mCurrentDiscardLevel);
    mLastBindTime = sLastFrameTime;
    prepared.mDiscard = -1;
    return true;
}

// static
void LLImageGL::fsDropPreparedUpload(FSPreparedUpload& prepared)
{
    FSTextureUpload::release(prepared.mStaged);
    prepared.mDiscard = -1;
    prepared.mPick = FSPreparedUpload::PICK_KEEP;
    prepared.mPickMask.clear();
}

// What updatePickMask would make, without touching this image's mask (createPickMask's size and layout)
void LLImageGL::fsBuildPickMask(S32 width, S32 height, const U8* data_in, FSPreparedUpload& out) const
{
    out.mPick = FSPreparedUpload::PICK_KEEP;
    out.mPickMask.clear();
    if (!mNeedsAlphaAndPickMask)
    {
        return;
    }
    if (mFormatType != GL_UNSIGNED_BYTE || (mFormatPrimary != GL_RGBA && mFormatPrimary != GL_SRGB_ALPHA))
    {
        out.mPick = FSPreparedUpload::PICK_FREE;
        return;
    }
    const U32 pick_width = width / 2 + 1;
    const U32 pick_height = height / 2 + 1;
    const U32 size = (pick_width * pick_height + 7) / 8;
    out.mPick = FSPreparedUpload::PICK_SET;
    out.mPickMaskWidth = (U16)(pick_width - 1);
    out.mPickMaskHeight = (U16)(pick_height - 1);

    // built by the decoder with the same layout
    if (const LLImageBase::AlphaInfo* info = getUploadAlphaInfo(data_in, width, height))
    {
        if (info->mComponents == 4 && info->mPickMask.size() == LLImageBase::pickMaskBytes(width, height))
        {
            out.mPickMask.assign(info->mPickMask.data(), info->mPickMask.data() + size);
            return;
        }
    }

    out.mPickMask.assign(size, 0);
    U32 pick_bit = 0;
    for (S32 y = 0; y < height; y += 2)
    {
        for (S32 x = 0; x < width; x += 2)
        {
            if (data_in[(y * width + x) * 4 + 3] > 32)
            {
                out.mPickMask[pick_bit / 8] |= 1 << (pick_bit % 8);
            }
            ++pick_bit;
        }
    }
}

const LLImageBase::AlphaInfo* LLImageGL::getUploadAlphaInfo(const void* data_in, S32 w, S32 h) const
{
    const LLImageBase::AlphaInfo* info = mUploadAlphaInfo;
    if (info && info->mData == data_in && info->mWidth == w && info->mHeight == h &&
        mFormatType == GL_UNSIGNED_BYTE &&
        mAlphaStride == info->mComponents && mAlphaOffset == info->mComponents - 1)
    {
        return info;
    }
    return nullptr;
}

// llimagegl.cpp, LLImageGL::updateClass(): the names leaving the delete queue this frame
void fsRetireFreedTextures(std::vector<U32>& free_list)
{
    // Their handles are retired (FSGLRetire: released once the GPU has finished the frames that may sample
    // them), and so are the locked textures themselves, after their handles: deleting one now freed memory
    // frames still in flight read through a handle (a GPU page fault).
    if (LLImageGL::sFSTextureUnlock)
    {
        for (U32 name : free_list)
        {
            LLImageGL::fsUnlockTexture(name);
        }
    }
    if (sFSAnyLocked.load(std::memory_order_relaxed))
    {
        std::vector<U32>& names = free_list;
        size_t kept = 0;
        {
            LLMutexLock lock(&sFSLockedMutex);
            for (size_t i = 0; i < names.size(); ++i)
            {
                if (sFSLocked.erase(names[i]))
                {
                    FSGLRetire::retireTexture(names[i]);
                }
                else
                {
                    names[kept++] = names[i];
                }
            }
            sFSAnyLocked.store(!sFSLocked.empty(), std::memory_order_relaxed);
        }
        names.resize(kept); // may be none now: deleting none below does nothing
    }
}

// llimagegl.cpp, LLImageGL::deleteTextures(): names just queued for deletion
void fsForgetTextureOwners(S32 numTextures, const U32* textures)
{
    if (sFSAnyLocked.load(std::memory_order_relaxed))
    {
        LLMutexLock lock(&sFSLockedMutex);
        for (S32 i = 0; i < numTextures; ++i)
        {
            auto it = sFSLocked.find(textures[i]);
            if (it != sFSLocked.end())
            {
                it->second.mOwner = nullptr;
            }
        }
    }
}

// Asynchronous readbacks, see fsReadBackRawAsync(). The render thread is Windows only.
#if LL_WINDOWS
struct FSImageReadback
{
    enum { PENDING = 0, DONE = 1, FAILED = -1 };

    // the request: set on the main thread before it is recorded, read only afterwards
    GLuint mTexName = 0;
    S32 mDiscard = 0;           // the LLImageGL discard level asked for
    S32 mLevel = 0;             // its GL level
    S32 mWidth = 0;
    S32 mHeight = 0;
    S32 mComponents = 0;
    GLenum mFormat = 0;
    GLenum mType = 0;
    size_t mBytes = 0;          // what readBackRaw would read: width * height * components
    size_t mBufBytes = 0;       // the pack buffer: rows padded to 8 bytes, whatever GL_PACK_ALIGNMENT is
    U32 mFrame = 0;             // LLImageGL::sFrameCount when asked

    // render thread
    GLuint mPBO = 0;
    GLsync mFence = 0;
    const U8* mMapped = nullptr;    // the pack buffer, mapped for as long as it lives (OpenGL 4.4), else null
    bool mFlushed = false;

    // written by the render thread before mState leaves PENDING (release), read by the main thread after
    std::vector<U8> mData;
    std::atomic<S32> mState{ PENDING };
};

namespace
{
    // a result not taken within this many frames may no longer match the texture: it is asked for again
    constexpr U32 FS_READBACK_MAX_AGE = 30;

    std::vector<std::shared_ptr<FSImageReadback>> sFSReadbacksInFlight;   // render thread (main after stop)

    // bytes per pixel glGetTexImage writes, 0 for anything the asynchronous path doesn't handle
    S32 fs_readback_pixel_bytes(GLenum format, GLenum type)
    {
        S32 comps = 0;
        switch (format)
        {
        case GL_RED: case GL_ALPHA: case GL_LUMINANCE: comps = 1; break;
        case GL_RG: case GL_LUMINANCE_ALPHA: comps = 2; break;
        case GL_RGB: case GL_BGR: comps = 3; break;
        case GL_RGBA: case GL_BGRA: comps = 4; break;
        default: return 0;
        }
        switch (type)
        {
        case GL_UNSIGNED_BYTE: return comps;
        case GL_UNSIGNED_INT_8_8_8_8: case GL_UNSIGNED_INT_8_8_8_8_REV: return comps == 4 ? 4 : 0;
        default: return 0;
        }
    }

    void fs_readback_release(FSImageReadback& rb)
    {
        if (rb.mFence)
        {
            glDeleteSync(rb.mFence);
            rb.mFence = 0;
        }
        if (rb.mPBO)
        {
            glDeleteBuffers(1, &rb.mPBO);   // unmaps it
            rb.mPBO = 0;
            rb.mMapped = nullptr;
        }
    }

    // Render thread, in stream order: copy the level into a new pack buffer and fence it. Only GL state
    // this changes is put back, so the main thread's trackers stay right.
    void fs_readback_start(U64 value)
    {
        std::unique_ptr<std::shared_ptr<FSImageReadback>> holder(reinterpret_cast<std::shared_ptr<FSImageReadback>*>(value));
        std::shared_ptr<FSImageReadback> rb = std::move(*holder);

        GLint prev_texture = 0;
        GLint prev_pack = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev_texture);
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &prev_pack);
        glBindTexture(GL_TEXTURE_2D, rb->mTexName);

        // as readBackRaw: no such level, or smaller than the texture says
        GLint glwidth = 0;
        GLint glheight = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, rb->mLevel, GL_TEXTURE_WIDTH, &glwidth);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, rb->mLevel, GL_TEXTURE_HEIGHT, &glheight);
        bool ok = glwidth != 0;
        // the level must fit the buffer: a larger one makes GL fail the copy, which would otherwise be
        // handed over as finished with whatever the new buffer held
        if (ok && (rb->mWidth < glwidth || rb->mHeight < glheight))
        {
            LL_WARNS() << "texture size is smaller than it should be." << LL_ENDL;
            LL_WARNS() << "width: " << rb->mWidth << " glwidth: " << glwidth << " height: " << rb->mHeight
                       << " glheight: " << glheight << " discard_level: " << rb->mDiscard << LL_ENDL;
            ok = false;
        }
        if (ok)
        {
            for (U32 i = 0; i < 8 && glGetError() != GL_NO_ERROR; ++i)
            {   // errors of earlier calls aren't the copy's
            }
            glGenBuffers(1, &rb->mPBO);
            glBindBuffer(GL_PIXEL_PACK_BUFFER, rb->mPBO);
            // Mapped before the copy, so the pixels are read from memory once the fence has passed: on AMD
            // glGetBufferSubData can wait on the driver's own busy threads although the GPU has long finished
            if (gGLManager.mGLVersion > 4.39f && glBufferStorage && glMapBufferRange)
            {
                const GLbitfield flags = GL_MAP_READ_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
                glBufferStorage(GL_PIXEL_PACK_BUFFER, (GLsizeiptr)rb->mBufBytes, nullptr, flags);
                rb->mMapped = (const U8*)glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr)rb->mBufBytes, flags);
            }
            else
            {
                glBufferData(GL_PIXEL_PACK_BUFFER, (GLsizeiptr)rb->mBufBytes, nullptr, GL_STREAM_READ);
            }
            glGetTexImage(GL_TEXTURE_2D, rb->mLevel, rb->mFormat, rb->mType, nullptr);
            const bool copied = glGetError() == GL_NO_ERROR;
            glBindBuffer(GL_PIXEL_PACK_BUFFER, (GLuint)prev_pack);
            rb->mFence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
            ok = copied && rb->mPBO != 0 && rb->mFence != 0;
        }
        glBindTexture(GL_TEXTURE_2D, (GLuint)prev_texture);

        if (!ok)
        {
            fs_readback_release(*rb);
            rb->mState.store(FSImageReadback::FAILED, std::memory_order_release);
            return;
        }
        sFSReadbacksInFlight.push_back(std::move(rb));
    }

    // Render thread (FSGLStream's poll hook): take the copies the GPU has finished. True while some aren't.
    bool fs_readback_poll(bool finish)
    {
        for (size_t i = 0; i < sFSReadbacksInFlight.size();)
        {
            FSImageReadback& rb = *sFSReadbacksInFlight[i];
            const GLenum wait = glClientWaitSync(rb.mFence, rb.mFlushed ? 0 : GL_SYNC_FLUSH_COMMANDS_BIT,
                                                 finish ? 1000000000ull : 0);
            rb.mFlushed = true;
            if (wait == GL_TIMEOUT_EXPIRED && !finish)
            {
                ++i;
                continue;
            }
            const bool ok = wait == GL_ALREADY_SIGNALED || wait == GL_CONDITION_SATISFIED;
            if (ok && rb.mMapped)
            {
                rb.mData.assign(rb.mMapped, rb.mMapped + rb.mBytes);
            }
            else if (ok)
            {
                GLint prev_pack = 0;
                glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &prev_pack);
                glBindBuffer(GL_PIXEL_PACK_BUFFER, rb.mPBO);
                rb.mData.resize(rb.mBytes);
                glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr)rb.mBytes, rb.mData.data());
                glBindBuffer(GL_PIXEL_PACK_BUFFER, (GLuint)prev_pack);
            }
            fs_readback_release(rb);
            rb.mState.store(ok ? FSImageReadback::DONE : FSImageReadback::FAILED, std::memory_order_release);
            sFSReadbacksInFlight.erase(sFSReadbacksInFlight.begin() + i);
        }
        return !sFSReadbacksInFlight.empty();
    }
}
#endif // LL_WINDOWS

LLImageGL::EFSReadback LLImageGL::fsReadBackRawAsync(S32 discard_level, LLImageRaw* imageraw)
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;
#if LL_WINDOWS
    if (!FSGLStream::isRecording())
    {   // without the render thread there is no queue to wait for
        mFSReadback.reset();
        return readBackRaw(discard_level, imageraw, false) ? FS_READBACK_DONE : FS_READBACK_FAILED;
    }

    if (discard_level < 0)
    {
        discard_level = mCurrentDiscardLevel;
    }
    if (mTexName == 0 || discard_level < mCurrentDiscardLevel || discard_level > mMaxDiscardLevel)
    {
        mFSReadback.reset();
        return FS_READBACK_FAILED;
    }
    const S32 width = getWidth(discard_level);
    const S32 height = getHeight(discard_level);
    const S32 ncomponents = getComponents();
    if (ncomponents == 0)
    {
        mFSReadback.reset();
        return FS_READBACK_FAILED;
    }
    if (mTarget != GL_TEXTURE_2D || mBindTarget != LLTexUnit::TT_TEXTURE ||
        width <= 0 || width > 2048 || height <= 0 || height > 2048 || ncomponents > 4 ||
        fs_readback_pixel_bytes(mFormatPrimary, mFormatType) != ncomponents)
    {   // anything unusual keeps the synchronous path, with its checks and messages
        mFSReadback.reset();
        return readBackRaw(discard_level, imageraw, false) ? FS_READBACK_DONE : FS_READBACK_FAILED;
    }

    if (mFSReadback)
    {
        std::shared_ptr<FSImageReadback> rb = mFSReadback;
        const bool same = rb->mTexName == mTexName && rb->mDiscard == discard_level && rb->mWidth == width &&
                          rb->mHeight == height && rb->mComponents == ncomponents && rb->mFormat == mFormatPrimary &&
                          rb->mType == mFormatType;
        const S32 state = rb->mState.load(std::memory_order_acquire);
        if (same && state == FSImageReadback::PENDING)
        {
            return FS_READBACK_PENDING;
        }
        mFSReadback.reset();    // the render thread lets go of it once it is no longer pending
        if (same && sFrameCount - rb->mFrame <= FS_READBACK_MAX_AGE)
        {
            if (state != FSImageReadback::DONE || rb->mData.size() != rb->mBytes)
            {
                // the same request would fail again: don't keep asking while the texture stays as it is
                mFSReadbackFailedName = mTexName;
                mFSReadbackFailedDiscard = discard_level;
                return FS_READBACK_FAILED;
            }
            LLImageDataLock lock(imageraw);
            if (!imageraw->allocateDataSize(width, height, ncomponents))
            {   // as readBackRaw
                constexpr F32 MAX_IMAGE_SIZE = 2048 * 2048;
                F32 size = (F32)width * (F32)height * (F32)ncomponents;
                if (size > 0 && size <= MAX_IMAGE_SIZE)
                {
                    LLError::LLUserWarningMsg::showOutOfMemory();
                    LL_ERRS() << "Memory allocation failed for reading back texture. Data size: " << size << LL_ENDL;
                }
                else
                {
                    LL_WARNS() << "Memory allocation failed for reading back texture." << LL_ENDL;
                    LL_WARNS() << "width: " << width << "height: " << height << "components: " << ncomponents << LL_ENDL;
                }
                return FS_READBACK_FAILED;
            }
            memcpy(imageraw->getData(), rb->mData.data(), rb->mBytes);
            fsRestoreNormalZ(imageraw);
            return FS_READBACK_DONE;
        }
        // for another level or too old: ask again
    }

    if (mFSReadbackFailedName == mTexName && mFSReadbackFailedDiscard == discard_level)
    {
        return FS_READBACK_FAILED;
    }

    std::shared_ptr<FSImageReadback> rb = std::make_shared<FSImageReadback>();
    rb->mTexName = mTexName;
    rb->mDiscard = discard_level;
    rb->mLevel = discard_level - mCurrentDiscardLevel;
    rb->mWidth = width;
    rb->mHeight = height;
    rb->mComponents = ncomponents;
    rb->mFormat = mFormatPrimary;
    rb->mType = mFormatType;
    rb->mBytes = (size_t)width * (size_t)height * (size_t)ncomponents;
    rb->mBufBytes = (((size_t)width * (size_t)ncomponents + 7) & ~(size_t)7) * (size_t)height;
    rb->mFrame = sFrameCount;
    FSGLStream::setRenderPoll(&fs_readback_poll);
    FSGLStream::recordCall(&fs_readback_start, (U64)(uintptr_t)new std::shared_ptr<FSImageReadback>(rb));
    mFSReadback = std::move(rb);
    return FS_READBACK_PENDING;
#else
    return readBackRaw(discard_level, imageraw, false) ? FS_READBACK_DONE : FS_READBACK_FAILED;
#endif
}

// FSRenderTextureCompress
