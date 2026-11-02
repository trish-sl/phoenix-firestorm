/**
 * @file fsfetchedtexturemembers.h
 * @brief The fork's LLViewerFetchedTexture member declarations, a fragment of the class body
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

// Not a normal header. llviewertexture.h includes it exactly once, inside class LLViewerFetchedTexture, as the
// last thing before the class's closing brace, so the fork's members (defined in fsrender/textures/**)
// stay out of the Linden file. It has no include guard on purpose (no #ifndef, no #pragma once): it
// must not be included anywhere else, and the class it belongs to is defined only once.
//
// Each group keeps the access it had in llviewertexture.h, under an explicit label. Since the include
// is the last thing in the class, these labels can't change the access of any Linden declaration.
// Groups are in their original order, comments as they were.

public:
    bool fsCreateNotNeeded(); // as LLViewerTextureList::updateImagesCreateTextures skips loads
    void updateSceneTextureStats(F32 virtual_size);
    // A visible nametag portrait needs the original texture, even

private:
    F64 mFSNameTagFullResolutionUntil = 0.0; // short lease renewed by visible nametags

protected:
    // The desired discard last sent with a request, so a lower demand reaches the worker
    S32 mLastRequestedDesiredDiscard = -1;
    F64 mMapTileRetryTime = 0.0;    // Frame time before which no new request is made
    F32 mMapTileRetryDelay = 0.f;   // Current back-off in seconds, 0 after a successful fetch
    F32 mFSSentPriority = -1.f;         // the priority the fetcher has for the request, -1 when unknown

private:
    // render-architecture: steps of loadFromFastCache, scheduleCreateTexture, processTextureStats,
    // processFetchResults, updateFetch and readbackRawImage, moved out of llviewertexture.cpp
    // (fsrender/textures/fsviewertexture.cpp)
    bool fsLoadFromFastCacheOnDiskThread(); // FSPerfDiskThread: true when the read went to the disk thread
    void fsNoteThreadUpload(const std::shared_ptr<LL::WorkQueue>& mainq); // FSPerfTextureThreadUploadRate and the upload counters
    bool fsProcessNameTagTextureStats(); // true when a nametag portrait settled it
    void fsOnTransientFetchFailure();
    void fsUpdateRequestPriority(F32 decode_priority);
    void fsApplyDiscardLevelOverride(S32& desired_discard); // TextureDiscardLevel
    void fsQueueReadback();
