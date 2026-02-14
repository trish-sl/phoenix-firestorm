/**
 * @file fsviewertexturelist.cpp
 * @brief Firestorm additions to LLViewerTextureList: the fetch lanes ahead of the priority sweep (ready
 * requests, newly visible, visible first, the urgent scan and the fetch priority refresh), the settled-texture
 * test of FSPerfTextureUpdateSlice, the upload queue's order and log, the downscale queue's filter,
 * the upload encode settings for worker threads and the texture memory breakdown. Split from
 * llviewertexturelist.cpp. The members are declared in
 * fsviewertexturelistmembers.h, inside the class.
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
#include "llviewerprecompiledheaders.h"

#include "fsrender/textures/fsviewertexturelist.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "llviewertexturelist.h"

#include "llappviewer.h"
#include "lldrawable.h"
#include "llface.h"
#include "llimagegl.h"
#include "lltexturefetch.h"
#include "llvertexbuffer.h"
#include "llviewertexture.h"
#include "llviewertextureanim.h"
#include "llvovolume.h"
#include "fstextureupload.h"
#include "fsrender/textures/fstexturerelease.h"
#include "fsrender/textures/fsparalleltexture.h"

extern U32 gFrameCount;

bool LLViewerTextureList::sTrackFetching = true;

// FSPerfProfileLogInterval: the parts of FS Render Update Images
LLTrace::BlockTimerStatHandle FTM_FS_TEX_FETCH_LANES("FS Texture Fetch Lanes");
LLTrace::BlockTimerStatHandle FTM_FS_TEX_SWEEP("FS Texture Priority Sweep");
LLTrace::BlockTimerStatHandle FTM_FS_TEX_CREATE("FS Texture Create");
LLTrace::BlockTimerStatHandle FTM_FS_TEX_CALLBACKS("FS Texture Callbacks");
bool fs_texture_settled(LLViewerFetchedTexture* imagep)

// Set of textures with an active fetch request, for the fetch priority refresh lane

// From shutdown(): nothing left waiting with a reference held, and textures can outlive the
// list from here on
void LLViewerTextureList::fsShutdownLists()
{
    LLViewerFetchedTexture::fsRunDeferredCommits(true); // Nothing left waiting with a reference held
    LLViewerFetchedTexture::fsClearReadbacks(); // likewise
}

// From updateImages()
void LLViewerTextureList::fsLogPipelineDiagnostics(F32 max_time)
{
    // TextureFetchPipelineDiagnostics: the texture list's queues and budget, logged every 5 s
    static LLCachedControl<bool> diagnostics_enabled(gSavedSettings, "TextureFetchPipelineDiagnostics", false);
    static LLFrameTimer diagnostics_timer;
    if (diagnostics_enabled && diagnostics_timer.getElapsedTimeF32() >= 5.f)
    {
        diagnostics_timer.reset();
        LL_INFOS("Texture") << "Texture list: textures=" << mUUIDMap.size()
                            << " create_queue=" << mCreateTextureList.size()
                            << " downscale_queue=" << mDownScaleQueue.size()
                            << " ready_backlog=" << mReadyRequestBacklog.size()
                            << " budget_ms=" << max_time * 1000.f
                            << " discard_bias=" << LLViewerTexture::sDesiredDiscardBias
                            // What the bias is reacting to
                            << " vram_used_mb=" << LLViewerTexture::sVRAMUsedMegabytes
                            << " vram_target_mb=" << LLViewerTexture::sVRAMTargetMegabytes
                            << " gpu_free_mb=" << LLViewerTexture::sVRAMLiveFreeMegabytes
                            << " sys_mem_low=" << LLViewerTexture::sSystemMemoryLow
                            << LL_ENDL;
    }
}

// From updateImageDecodePriority()
void fs_take_precomputed_faces(const FSTexturePriorityFaces* fs_pre, F32& max_vsize, bool& on_screen, U32& face_count)
{
    // FSPerfParallelTexturePriority: face pass already done on workers
    if (fs_pre)
    {
        max_vsize = fs_pre->mMaxVSize;
        on_screen = fs_pre->mOnScreen;
        face_count = fs_pre->mFaceCount;
    }
}

// From updateImageDecodePriority()
void LLViewerTextureList::fsNoteVisibleFirst(LLViewerFetchedTexture* imagep, bool on_screen)
{
    // FSTextureVisibleFirstMax: a texture seen on screen joins the visible-first list, which
    // updateImagesFetchTextures re-evaluates every frame ahead of the round-robin; it leaves the list
    // when a visit there finds it off screen
    imagep->mFSOnScreen = on_screen;
    {
        static LLCachedControl<U32> visible_first_max(gSavedSettings, "FSTextureVisibleFirstMax", 256);
        constexpr size_t VISIBLE_FIRST_LIST_CAP = 8192;
        if (on_screen && !imagep->mFSInVisibleFirstList && visible_first_max > 0 &&
            mFSVisibleFirstList.size() < VISIBLE_FIRST_LIST_CAP)
        {
            imagep->mFSInVisibleFirstList = true;
            mFSVisibleFirstList.emplace_back(imagep);
        }
    }
}

// From updateImageDecodePriority()
void fs_report_serial_faces(FSTexturePriorityFaces* fs_out, F32 max_vsize, bool on_screen, U32 face_count, bool fs_only_occluded)
{
    // FSPerfParallelTexturePriorityVerify: report the serial face pass
    if (fs_out)
    {
        fs_out->mMaxVSize = max_vsize;
        fs_out->mOnScreen = on_screen;
        fs_out->mFaceCount = face_count;
        fs_out->mOnlyOccluded = fs_only_occluded; // FSTextureOccludedDiscard
    }
}

// The upload log (FSPerfTextureUploadPBO, TextureFetchPipelineDiagnostics)
// Bytes a texture's GL upload moves: the decoded level, plus a third for its mip chain.
S64 fs_estimate_upload_bytes(LLViewerFetchedTexture* imagep)
{
    const LLImageRaw* raw = imagep->getRawImage();
    if (!raw)
    {
        return 0;
    }
    S64 bytes = (S64)raw->getWidth() * (S64)raw->getHeight() * (S64)raw->getComponents();
    if (imagep->getUseMipMaps())
    {
        bytes += bytes / 3;
    }
    return bytes;
}

namespace
{
    // Puts the textures the user is most likely looking at first: boosted ones (own avatar,
    // HUD, UI, selection), then by on-screen size. Stable, so equal ones keep arrival order.
    // A texture that has waited AGE_PROMOTE_FRAMES counts as boosted, so small or off-screen
    // ones can't stay at the back for good while new ones keep arriving (holding their decoded
    // images in memory all that time).
    void fs_sort_create_queue(LLViewerTextureList::image_queue_t& queue)
    {
        constexpr U32 AGE_PROMOTE_FRAMES = 60;
        static std::unordered_map<const LLViewerFetchedTexture*, U32> s_queued_since;
        if (queue.size() < 2)
        {
            s_queued_since.clear();
            return;
        }
        struct Entry
        {
            bool mBoost;
            F32 mSize;
        }
        s_queued_since.swap(still_queued);
            {
                return a.mSize > b.mSize;
        for (auto& item : items)
        {
            queue.push(item.mImage);
        }
        items.clear();
    }

    // Per-frame upload bytes and time, logged every 60 seconds while any upload happened.
    void fs_record_upload_frame(S64 bytes, F32 seconds, size_t queue_left)
        max_queue_left = llmax(max_queue_left, queue_left);

        if (log_timer.getElapsedTimeF32() < 60.f) // was 5: a large share of the log
        max_queue_left = 0;
    }
}

// FSTextureNewlyVisibleFirst: called by the main camera's state sort for a drawable it did not
// see last frame. A texture that comes into view was only asked for more detail once the round-robin
// sweep reached it (a lap takes 10 to 20 frames) and its faces' pixel area was due again (every 10
// frames), so at a high memory bias, turning the camera showed blurred surfaces for a while.
void LLViewerTextureList::fsNoteNewlyVisible(LLDrawable* drawablep)
{
    static LLCachedControl<bool> enabled(gSavedSettings, "FSTextureNewlyVisibleFirst", true);
    if (!enabled || !drawablep || !sTrackFetching)
    {
        return;
    }
    constexpr size_t FRESH_CAP = 4096;
    for (S32 fi = 0; fi < drawablep->getNumFaces(); ++fi)
    {
        LLFace* facep = drawablep->getFace(fi);
        if (!facep)
        {
            continue;
        }
        facep->mLastTextureUpdate = 0; // its pixel area is worked out again at the texture's next update
        for (U32 ch = 0; ch < LLRender::NUM_TEXTURE_CHANNELS; ++ch)
        {
            LLViewerTexture* texp = facep->getTexture(ch);
            LLViewerFetchedTexture* imagep = texp ? LLViewerTextureManager::staticCastToFetchedTexture(texp) : nullptr;
            if (imagep && !imagep->mFSFreshQueued && imagep->isInImageList() && imagep->getDiscardLevel() != 0 &&
                mFSFreshVisible.size() < FRESH_CAP)
            {
                imagep->mFSFreshQueued = true;
                mFSFreshVisible.emplace_back(imagep);
            }
        }
    }
}

// From updateImagesCreateTextures(): the create list's length when the loop left it, for the next frame's sort
static size_t s_fs_create_left = 0;

// From updateImagesCreateTextures(), ahead of the creation loop
void LLViewerTextureList::fsPrepareCreateTextures(bool& fs_track_uploads)
{
    // FSPerfTextureUploadPBO
    static U32 s_fs_create_sorted = 0;
}

// From updateImagesCreateTextures(), after the creation loop
void LLViewerTextureList::fsFinishCreateTextures(bool fs_track_uploads, S64 fs_upload_bytes, LLTimer& create_timer)
{
    s_fs_create_left = mCreateTextureList.size();

    // FSPerfTextureUploadPBO, TextureFetchPipelineDiagnostics
    if (fs_track_uploads)
    {
        fs_record_upload_frame(fs_upload_bytes, create_timer.getElapsedTimeF32(), mCreateTextureList.size());
    }

    // Entries whose texture no longer needs shrinking (its wanted level came back, or it was
    // queued one level too fine while memory was tight and the pressure has passed) are released
    // without the GPU work. The rest stay queued whatever the pressure: a texture a whole level or
    // more too fine is shrunk so memory tracks the scene (fsShouldDownscale).
    // FSTextureReleaseFaceless: textures queued because they are on no face stay queued.
    if (!mDownScaleQueue.empty())
    {
        image_queue_t keep;
        while (!mDownScaleQueue.empty())
        {
            LLViewerFetchedTexture* image = mDownScaleQueue.front();
            const bool faceless = image->mFSFacelessRelease && FSTextureRelease::active() &&
                                  !image->fsNameTagNeedsFullResolution();
            if (faceless || LLViewerTexture::fsShouldDownscale(image->getDiscardLevel(), image->getDesiredDiscardLevel(), image->getGLTexture()))
            {
                keep.push(image);
            }
            else
            {
                image->mDownScalePending = false;
                image->mFSFacelessRelease = false;
            }
            mDownScaleQueue.pop();
        }
        mDownScaleQueue.swap(keep);
    }
}

// From updateImagesCreateTextures(): how many downscales this frame
void LLViewerTextureList::fsDownscaleCounts(S32& min_count, S32& fs_left)
{
    // FSTextureDownscalesPerFrame: with memory tight, as before (at least this many past
    // the time limit, more with a long create list); with room, at most this many a frame within
    // the time limit, as these are textures shrinking because the scene moved on, not an emergency
    static LLCachedControl<U32> fs_downscales_per_frame(gSavedSettings, "FSTextureDownscalesPerFrame", 8);
    const bool fs_tight = LLViewerTexture::fsUnderDownscalePressure();
    const S32 fs_per_frame = (S32)llclamp((U32)fs_downscales_per_frame, 1U, 1024U);
    min_count = fs_tight ? (S32)mCreateTextureList.size() / 20 + llmax(5, fs_per_frame) : 0;
    fs_left = fs_tight ? S32_MAX : fs_per_frame;
}

// From updateImagesCreateTextures()
bool fs_downscale_must_wait(LLImageGL* img)
{
    // When none is ready, making one waits for the render thread to work through everything
    // queued (a hitch of tens of milliseconds or more), so the rest wait a frame for the ones
    // just requested instead.
    if (img && img->getHasGLTexture() && !img->fsCanMoveNow())
    {
        return true;
    }
    return false;
}

// From updateImagesCreateTextures(): FSTextureReleaseFaceless, the downscale of one queued texture
void fs_scale_down_queued(LLViewerFetchedTexture* image, LLImageGL* img)
{
    if (img && img->getHasGLTexture() && !image->needsCreateTexture() && !(image->mFSFacelessRelease && image->getTotalNumFaces() > 0))
    {
        const S64 before = img->mTextureMemory.value();
        if (img->scaleDown(image->getDesiredDiscardLevel()) && image->mFSFacelessRelease)
        {
            FSTextureRelease::noteReleased(before - img->mTextureMemory.value());
        }
    }
    image->mFSFacelessRelease = false;
}

// From updateImagesFetchTextures(): the ready-request lane. The lanes ahead of the sweep share
// its budget, so its timer starts before them.
void LLViewerTextureList::fsServiceReadyRequests(LLTimer& timer, F32 max_time)
{
        std::vector<LLUUID> ready;
        LLAppViewer::getTextureFetch()->takeReadyRequests(ready);
        std::vector<LLUUID> recheck;
        recheck.swap(mReadyRequestRecheck);
        if (!mReadyRequestBacklog.empty())
        {
            ready.insert(ready.begin(), mReadyRequestBacklog.begin(), mReadyRequestBacklog.end());
            mReadyRequestBacklog.clear();
        }

        auto service = [this](const LLUUID& id, bool first_look) -> void
        {
            for (S32 type = TEX_LIST_STANDARD; type <= TEX_LIST_SCALE; ++type)
            {
                LLPointer<LLViewerFetchedTexture> imagep = findImage(id, (ETexListType)type);
                if (imagep.notNull() && imagep->isFetching() && imagep->isInImageList())
                {
                    imagep->updateFetch();
                    if (first_look && imagep->isFetching())
                    {
                        // Look once more next frame in case the result was not published yet.
                        mReadyRequestRecheck.push_back(id);
                    }
                }
            }
        };

        const F32 ready_budget = max_time * 0.25f;
        size_t i = 0;
        for (; i < recheck.size() && timer.getElapsedTimeF32() < ready_budget; ++i)
        {
            service(recheck[i], false);
        }
        for (size_t j = 0; j < ready.size(); ++j)
        {
            if (timer.getElapsedTimeF32() >= ready_budget)
            {
                mReadyRequestBacklog.assign(ready.begin() + j, ready.end());
                break;
            }
            service(ready[j], true);
        }
    }
}

// From updateImagesFetchTextures(): the newly visible, visible-first, urgent and fetch priority refresh
// lanes. Returns when the camera last moved, for FSPerfTextureUpdateSlice.
F32 LLViewerTextureList::fsUpdateUrgentLanes(LLTimer& timer, F32 max_time)
{
    // Both extra lanes below only matter while something can change: the camera moved

    // Urgent lane for visible textures
        // because it is cheaper.
        if (imagep->getGLTexture() == nullptr || imagep->isMissingAsset() || imagep->getDiscardLevel() == 0)
        {
            ++urgent_iter;
            continue;
        }

        bool visible = imagep->isJustBound();
        U32 checked_faces = 0;
        for (U32 ch = 0; !visible && ch < LLRender::NUM_TEXTURE_CHANNELS; ++ch)
        {
            for (S32 fi = 0; !visible && fi < imagep->getNumFaces(ch) && checked_faces < 8; ++fi)
            {
                ++checked_faces;
                LLFace* face = (*imagep->getFaceList(ch))[fi];
                visible = face && face->getDrawable() && face->getDrawable()->isVisible();
            }
        }
        if (visible && imagep->getGLTexture())
        {
            updateImageDecodePriority(imagep);
            if (imagep->isInImageList())
            {
                imagep->updateFetch();
                urgent_updates.insert(imagep.get());
            }
        }
        // Updating can erase map entries. Reacquire the iterator by key.
        urgent_iter = mUUIDMap.upper_bound(mLastUrgentUpdateKey);
    }
    } // FSPerfProfileLogInterval

    // Fetch priority refresh lane
            updateImageDecodePriority(imagep);
        }
    }
    return last_cam_move_time;
}

// From updateImagesFetchTextures()
void LLViewerTextureList::fsLimitSweepCount(U32& update_count, const S32 MIN_UPDATE_COUNT)
{
    // FSPerfTextureSweepSeconds: 5% a frame goes round every texture in 20 frames, a third of a
}

// From updateImagesFetchTextures(): one texture of the sweep
void LLViewerTextureList::fsUpdateSweptPriority(const LLPointer<LLViewerFetchedTexture>& imagep, const FSTexturePriorityFaces* fs_pre)
{
    // FSPerfParallelTexturePriority
    if (fs_pre && FSParallelTexture::verifying())
    {
        FSTexturePriorityFaces fs_serial;
        fs_serial.mFaceCount = U32_MAX; // stays so when the face pass is skipped (boosted meanwhile)
        updateImageDecodePriority(imagep, true, nullptr, &fs_serial);
        FSParallelTexture::verify(imagep.get(), *fs_pre, fs_serial);
    }
    else
    {
        updateImageDecodePriority(imagep, true, fs_pre);
    }
}

// The upload encode settings, readable from any thread (see fsInitUploadEncodeSettings)
std::atomic<bool> sFSUploadLossless{ false };       // LosslessJ2CUpload
std::atomic<bool> sFSUploadAdvanced{ false };       // Jpeg2000AdvancedCompression
std::atomic<S32>  sFSUploadBlockSize{ 64 };         // Jpeg2000BlocksSize
std::atomic<S32>  sFSUploadPrecinctSize{ 256 };     // Jpeg2000PrecinctsSize

namespace
{

// FSTextureBias: what the tracked video memory is made of. With the bias at its cap and
