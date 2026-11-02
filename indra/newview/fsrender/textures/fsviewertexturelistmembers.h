/**
 * @file fsviewertexturelistmembers.h
 * @brief The fork's LLViewerTextureList member declarations, a fragment of the class body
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
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * The Phoenix Firestorm Project, Inc., 1831 Oakwood Drive, Fairmont, Minnesota 56031-3225 USA
 * http://www.firestormviewer.org
 * $/LicenseInfo$
 */

// Not a normal header. llviewertexturelist.h includes it exactly once, inside class LLViewerTextureList,
// as the last thing before the class's closing brace, so the fork's members (defined in
// fsrender/textures/fsviewertexturelist.cpp) stay out of the Linden file. It has no include guard on
// purpose (no #ifndef, no #pragma once): it must not be included anywhere else, and the class it
// belongs to is defined only once.
//
// Each group keeps the access it had in llviewertexturelist.h, under an explicit label. Since the
// include is the last thing in the class, these labels can't change the access of any Linden
// declaration. Groups are in their original order, comments as they were.

public:
    // convertToUploadFile runs on worker threads (parallel material map encodes, the mesh

public:
    // FSTextureNewlyVisibleFirst: the textures of a drawable the main camera has just started to

public:
    // Textures waiting for the main thread: uploads and ready fetch results carried over
    size_t getMainThreadBacklog() const { return mCreateTextureList.size() + mReadyRequestBacklog.size(); }

private:
    // Hashed index of mUUIDMap for findImage: every geometry rebuild looks up the textures
    LLTextureKey mLastUrgentUpdateKey;
    // FSTextureVisibleFirstMax: textures last seen on screen, re-evaluated every frame ahead of
    // and the urgent-lane set is reused instead of allocated every frame
    //LLTextureKey mLastFetchRefreshKey; // round-robin position of the fetch priority refresh
    std::set<LLViewerFetchedTexture*> mFetchingTextures;
    LLViewerFetchedTexture* mLastFetchRefreshTex = nullptr; // round-robin position of the fetch priority refresh (compared, never dereferenced)
    std::unordered_set<LLViewerFetchedTexture*> mUrgentUpdates;
    static bool sTrackFetching; // false after shutdown(), when textures may outlive the list
public:
    void onTextureFetchingChanged(LLViewerFetchedTexture* imagep, bool fetching);
private:
    // Ready-request lane (updateImagesFetchTextures)
    // Ready requests left over from the last frame: carried for time, or seen before the fetcher
    // had published the result (the notification can land just ahead of it).
    std::vector<LLUUID> mReadyRequestBacklog;
    std::vector<LLUUID> mReadyRequestRecheck;

private:
    // Parts of the Linden functions, in fsviewertexturelist.cpp
    void fsShutdownLists(); // shutdown()
    void fsLogPipelineDiagnostics(F32 max_time); // updateImages(): TextureFetchPipelineDiagnostics
    void fsNoteVisibleFirst(LLViewerFetchedTexture* imagep, bool on_screen); // updateImageDecodePriority(): FSTextureVisibleFirstMax
    // updateImagesCreateTextures(): FSPerfTextureUploadPBO and the upload log around the creation loop,
    // the downscale queue's filter and FSTextureDownscalesPerFrame
    void fsPrepareCreateTextures(bool& fs_track_uploads);
    void fsFinishCreateTextures(bool fs_track_uploads, S64 fs_upload_bytes, LLTimer& create_timer);
    void fsDownscaleCounts(S32& min_count, S32& fs_left);
    // updateImagesFetchTextures(): the lanes ahead of the sweep, FSPerfTextureSweepSeconds and
    // FSPerfParallelTexturePriority
    void fsServiceReadyRequests(LLTimer& timer, F32 max_time);
    F32 fsUpdateUrgentLanes(LLTimer& timer, F32 max_time);
    void fsLimitSweepCount(U32& update_count, const S32 MIN_UPDATE_COUNT);
    void fsUpdateSweptPriority(const LLPointer<LLViewerFetchedTexture>& imagep, const FSTexturePriorityFaces* fs_pre);
