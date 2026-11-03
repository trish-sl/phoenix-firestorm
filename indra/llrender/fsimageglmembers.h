/**
 * @file fsimageglmembers.h
 * @brief The fork's LLImageGL members, kept out of llimagegl.h. That header includes this file once, as the last
 * thing in the LLImageGL class body, just before its closing brace. No include guard: it is only ever
 * included there, inside the class, so it must not be included anywhere else.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, The Phoenix Firestorm Project, Inc.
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

// Included inside class LLImageGL (llimagegl.h), once, at the end of the class body: no include guard.

public:


    // Whether a change in place could go ahead now without waiting for the render thread: false when this
    // texture is locked and no fresh texture is ready for it to move to (one is requested; try a frame later)
    bool fsCanMoveNow() const;
    // Whether fsCommitPreparedUpload() could make its new texture now without waiting for the render
    // FSRenderThread: texture creation without the texture thread's GL context. On the texture thread,
    // fsPrepareUpload() does the CPU side of createGLTexture() (size, format, alpha analysis, pick mask) and
    // stages the pixels in the upload ring; false when this texture can't go that way (the caller then does
    // the usual createGLTexture()). On the main thread, fsCommitPreparedUpload() records the GL side, which
    // the render thread runs: the only context that touches the driver. False when nothing usable was
    // prepared (the caller then does the usual createGLTexture() there).
    // What was prepared lives in the caller's FSPreparedUpload, one per texture thread job, never in the image:
    // a later job for the same texture can run on the texture thread while the main thread commits an earlier
    // one, and with a shared copy it overwrote the staged pixels' offset and size mid-commit (the texture then
    // got bytes from somewhere else in the ring: pieces of other textures).
    struct FSPreparedUpload
    {
        FSTextureUpload::Staged mStaged;        // the pixels waiting in the upload ring
        S32 mDiscard = -1;                      // and the discard level they are for
        // The pick mask for them, made on the texture thread and put in place on the main thread at the
        // commit: the main thread may be picking with the current one meanwhile
        enum EPick : U8 { PICK_KEEP, PICK_FREE, PICK_SET };
        EPick mPick = PICK_KEEP;
        std::vector<U8> mPickMask;
        U16 mPickMaskWidth = 0;
        U16 mPickMaskHeight = 0;
        FSPreparedUpload() = default;
        FSPreparedUpload(const FSPreparedUpload&) = delete;
        FSPreparedUpload& operator=(const FSPreparedUpload&) = delete;
        ~FSPreparedUpload()                     { FSTextureUpload::release(mStaged); } // never committed: free its ring space
    };
    bool fsPrepareUpload(S32 discard_level, const LLImageRaw* imageraw, S32 category, FSPreparedUpload& out);
    bool fsCommitPreparedUpload(FSPreparedUpload& prepared);
    static void fsDropPreparedUpload(FSPreparedUpload& prepared);
    void fsBuildPickMask(S32 width, S32 height, const U8* data_in, FSPreparedUpload& out) const; // as updatePickMask, into out

    // readBackRaw (uncompressed) without the main thread waiting for the render thread: with

private:
    // Alpha analysis/pick mask precomputed by the decoder for the image being uploaded,
    // only set for the duration of createGLTexture(LLImageRaw*)
    const LLImageBase::AlphaInfo* mUploadAlphaInfo = nullptr;
    const LLImageBase::AlphaInfo* getUploadAlphaInfo(const void* data_in, S32 w, S32 h) const;

    // fsReadBackRawAsync: the request in flight or not taken yet, and the last one that failed
