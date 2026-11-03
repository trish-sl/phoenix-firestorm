/**
 * @file fsviewertexturemembers.h
 * @brief The fork's LLViewerTexture member declarations, a fragment of the class body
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

// Not a normal header. llviewertexture.h includes it exactly once, inside class LLViewerTexture, as the
// last thing before the class's closing brace, so the fork's members (defined in fsrender/textures/**)
// stay out of the Linden file. It has no include guard on purpose (no #ifndef, no #pragma once): it
// must not be included anywhere else, and the class it belongs to is defined only once.
//
// Each group keeps the access it had in llviewertexture.h, under an explicit label. Since the include
// is the last thing in the class, these labels can't change the access of any Linden declaration.
// Groups are in their original order, comments as they were.

public:

protected:
    // Scene demand with a 2 s peak hold (LLViewerFetchedTexture::updateSceneTextureStats)
    // Explicit demand (UI, projectors, etc.) is separate from measured faces.
    mutable F32 mAdditionalVirtualSize = 0.f;
    mutable F32 mAdditionalStatsTime = 0.f;
    F32 mSceneVirtualSize = 0.f;
    F32 mSceneStatsTime = 0.f;
    bool mHadSceneFaces = false;

public:
    // A texture a whole level or more finer than wanted is shrunk at once, as the Second
    // screen and reloading them when they return.
    static bool fsUnderDownscalePressure();
    static bool fsMayDownscale(const LLImageGL* gl);
    // Memory is short now (soft zone, over target, low system memory or backgrounded), as
    // opposed to the bias only being held up after it was
    static bool sFSVRAMTight;
    // The other inputs of that calculation, kept for the pipeline diagnostics log
    static F32 sVRAMUsedMegabytes;
    static F32 sVRAMTargetMegabytes;
    static bool sSystemMemoryLow;
    static S32 sVRAMLiveFreeMegabytes; // free on the GPU as the driver reports it, -1 when unused

private:
    // render-architecture: steps of updateClass, init, addTextureStats, resetTextureStats and addFace,
    // moved out of llviewertexture.cpp (fsrender/textures/fsviewertexture.cpp; fsNoteTextureRole in fstexturecompress.cpp)
    static void fsUpdateLiveVRAM(F32& used, F32& target, bool max_vram_budget_enabled); // FSTextureUseLiveVRAM: used and target from the GPU's own figures
    static void fsReleaseOffscreenOnPagingStart(); // FSTextureVRAMPagingFloorMB
    static void fsSettleFloor(F32 fs_bias_in, bool recent_teleport, bool is_low, F32 over_pct);
    static void fsUpdateTexturePressure(F32 over_pct); // FSObjectRetentionFollowsTextureBudget
    static void fsClampDiscardBias(F32& max_bias); // FSTextureMaxDiscardBias; max_bias is the cap
    static void fsApplyBiasStep(F32& s_bias_state, F32 max_bias, bool fs_hold_bias, bool was_backgrounded, bool fs_bias_held);
    static void fsLogViewSwitches();
    static void fsUpdateTextureInflow(); // FSPerfTextureUploadFullRoomMB
    void fsInitSceneStats();
    void fsAddExplicitTextureStats(F32 virtual_size) const;
    void fsResetSceneStats();
    void fsNoteTextureRole(U32 ch); // FSRenderTextureCompress
