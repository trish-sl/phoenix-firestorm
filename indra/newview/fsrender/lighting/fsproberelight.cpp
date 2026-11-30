 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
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

#include "llviewerprecompiledheaders.h"

#include "fsrender/lighting/fsproberelight.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsreversez.h"
    constexpr F32 SAME_REFRESH_MAX_AGE = 5.f;   // a refresh's radiance half reuses its irradiance half up to this age
    constexpr F32 HIT_RATE_WINDOW_MAX = 120.f;  // decided by now however few faces there were
        U32 mRefresh = 0;           // the refresh it was captured in (sRefreshSerial)
        bool mSceneStable = false;  // mSceneKey is good: later refreshes may use it too
    U32 sRefreshSerial = 0;     // counts refreshes: the radiance half finds its own irradiance half by it
    // FSPerfProbeRelightMinHitRate: while keeping probes between refreshes doesn't pay, only one probe's storage is
    // left, for the refresh under way
    U32 sRelitSameRefresh = 0;
        return (U32)llmin(budget / sLayout.mBytesPerProbe, paused() ? (U64)1 : (U64)256);
        static std::vector<GLuint> names;   // kept: this runs every frame the relight is on (main thread)
        names.resize(count + 1);
        // The formats the render target allocated, not glGetTexLevelParameteriv: with the render thread on, each
        // query (and the binding query around them) waited for it to replay everything queued, 300 ms and more
        // with the GPU behind. Unsized formats get the sized format the driver picks for them.
        static std::vector<GLint> formats;
        formats.resize(count + 1);
            GLint fmt = (GLint)(i < count ? gbuffer.getFSInternalFormat(i) : gbuffer.getFSDepthFormat());
            if (fmt == GL_RGBA)
            {
                fmt = GL_RGBA8;
            }
            else if (fmt == GL_RGB)
            {
                fmt = GL_RGB8;
            }
        // FS_RELIGHT_SETUP_UNIT is this file's own unit: left unbound after, no binding to query and put back
        // (a query that waited for the render thread)
        glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
            LLSpatialGroup* group = (LLSpatialGroup*)node->getListener(0);
            if (!group || group->isDead())
            {
                return;
            }
            OctreeTraveler::traverse(node);
        }

        void visit(const OctreeNode*) override {}


        static const U32 partitions[] =
        {
            LLViewerRegion::PARTITION_TERRAIN,
            LLViewerRegion::PARTITION_TREE,
            LLViewerRegion::PARTITION_GRASS,
            LLViewerRegion::PARTITION_VOLUME,
        for (LLViewerRegion* region : LLWorld::getInstance()->getRegionList())
        {
            for (U32 type : partitions)
            {
                LLSpatialPartition* part = region->getSpatialPartition(type);
        // Not glGetFloatv(GL_DEPTH_CLEAR_VALUE): the stream doesn't track it, so the read waited for the render
        // thread to replay everything queued, once per face restored. FSReverseZ is the only code that sets it.
        clear_depth = FSReverseZ::active() ? 0.f : 1.f;
        glActiveTexture(GL_TEXTURE0 + FS_RELIGHT_SETUP_UNIT); // this file's own unit: no binding to query and put back
            fsDrawScreenTriangle(gPipeline.mScreenTriangleVB);
        glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    // Puts the stored face into the G-buffer, ready for the sky and the lighting. same_refresh: stored by the
    // irradiance half of the refresh under way, which says nothing about keeping probes between refreshes.
    bool relight_face(Slot& slot, LLRenderTarget& gbuffer, bool same_refresh)
        // reset_sky failing or a partial copy: back to the cleared G-buffer the full render expects
        if (!copy_face(slot, sFace, gbuffer, false) || !reset_sky(slot, sFace))
        {
        slot.mLastUse = gFrameTimeSeconds;
        if (!same_refresh)
        {
            if (ProbeStats* s = stats_of(sProbe))
            {
                s->mRelit += 1.f;
            }
            ++sWindowRelit;
        }
        else
        {
            ++sRelitSameRefresh;
        }
        ++sRelit;
        return true;
    }

            ++sRefreshSerial;
    const bool radiance = gPipeline.mReflectionMapManager.isRadiancePass();

    // The radiance half of a refresh takes what its irradiance half drew a few frames ago, whatever moved since:
    // the faces of one refresh are never of the same moment anyway, and in a busy place something within reach
    // always moves, so the scene check turned nearly all of these away. Not counted in the hit rate, which is about
    // keeping probes between refreshes. No scene walk is needed.
    if (radiance && stored && stored->mValid && sProbe == sRefreshProbe && stored->mRefresh == sRefreshSerial &&
        stored->mCameraKey == sCameraKey && gFrameTimeSeconds >= stored->mTime &&
        gFrameTimeSeconds - stored->mTime < SAME_REFRESH_MAX_AGE)
    {
        return relight_face(*slot, gbuffer, true);
    }

        // the irradiance half is still stored, for the radiance half of this refresh only
        sSceneStable = false;
        sSceneKeyReady = !radiance;
        // nothing stored for this face yet (a probe's first capture, or storage just started again after a pause):
        // not a miss the hit rate counts, or every window after a pause failed by construction and the pause doubled
    ++sWindowFaces;
    if (!sSceneStable || !stored->mSceneStable)
    return relight_face(*slot, gbuffer, false);
    // a scene still rebuilding, or not looked at (paused): good for this refresh's radiance half only
    const bool radiance = gPipeline.mReflectionMapManager.isRadiancePass();
    if (!sSceneKeyReady || (!sSceneStable && radiance) || !face_usable(gbuffer))
    face.mRefresh = sRefreshSerial;
    face.mSceneStable = sSceneStable;
    // FSPerfProbeRelightMinHitRate: when probes kept between refreshes hardly ever get used, all but one probe's
    // storage is freed for a while (budget_slots); that one still serves the radiance half of every refresh.
    // While paused, and when the clock went back, the window starts over, so the first window after a pause measures
    // storage in use, not the pause
    if (sWindowStart < 0.f || gFrameTimeSeconds < sWindowStart || paused())
    else if (gFrameTimeSeconds - sWindowStart >= (sWindowFaces >= HIT_RATE_MIN_FACES ? HIT_RATE_WINDOW : HIT_RATE_WINDOW_MAX))
        if (min_hit_rate > 0.f && sSlots.size() > 1)
                const U32 mb = (U32)(((sSlots.size() - 1) * sLayout.mBytesPerProbe) / (1024 * 1024));
                LL_INFOS("FSProbes") << "Probe relight: " << sWindowRelit << " of " << sWindowFaces << " faces of kept probes relit in the last "
                                     << (S32)(gFrameTimeSeconds - sWindowStart) << " s (" << (S32)(rate * 100.f) << "%, below "
                                     << (S32)(min_hit_rate * 100.f) << "%), storage cut to one probe (" << mb << " MB freed) for "
                         << sRelitSameRefresh << " by the same refresh), " << sFull << " rendered in full (" << sMissNone
                         << " first half with one probe's storage), " << sStored << " stored, " << sNotAdmitted << " not admitted, " << sEvicted
    sRelit = sRelitSameRefresh = sFull = sMissNone = sMissCamera = sMissScene = sMissUnstable = sMissAge = sMissPaused = 0;
