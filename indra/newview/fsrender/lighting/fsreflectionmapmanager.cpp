/**
 * @file fsreflectionmapmanager.cpp
 * @brief Firestorm additions to LLReflectionMapManager: probe slot retention and eviction, cull logging,
 * sky invalidation, manual probe eclipses, SH irradiance projection, realtime face spreading, unchanged-probe
 * skipping, irradiance reuse and probe sampling uniforms. Split from llreflectionmapmanager.cpp
 * (2026-12-11), code moved unchanged. The members are declared in llreflectionmapmanager.h.
 *
 * Alchemy Viewer Source Code
 * Copyright © 2026, Rye <rye@alchemyviewer.org>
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

#include "fsrender/lighting/fsreflectionmapmanager.h"

#include <map>
#include <sstream>

#include "llreflectionmapmanager.h"

#include "llappviewer.h"
#include "lltexturefetch.h" // FSPerfProbeSkipUnchanged: the pending texture requests
#include "lldrawable.h"
#include "llenvironment.h"
#include "llformat.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llshadermgr.h"
#include "llviewerobject.h"
#include "llviewerregion.h"
#include "llviewershadermgr.h"
#include "llvovolume.h"
#include "llworld.h"
#include "pipeline.h"
#include "fsrender/environment/fsfoginterior.h" // FSRenderProbeInteriorMask
#include "fsrender/lighting/fsprobeblend.h" // FSRenderProbeRefreshBlend
#include "fsrender/lighting/fsproberelight.h" // FSPerfProbeRelight
#include "fsrender/budget/fslighterwhilemoving.h" // FSRenderMovingProbeHold
#include "fsrender/budget/fsframebudget.h" // FSRenderFrameBudget
#include "llframetimer.h"

// ProbeCull logging state
namespace
{
    std::map<std::string, U32> sCullCounts;
    F32 sLastCullSummary = 0.f;

    const char* probe_type_name(const LLReflectionMap* probe)
    {
        if (probe->mViewerObject)
        {
            return "manual";
        }
        if (probe->mOrphaned)
        {
            return "orphan";
        }
        return probe->mGroup ? "auto" : "terrain";
    }
}

// Importance-weighted update order (FSPerfProbeUpdatePriority), used by update_score in llreflectionmapmanager.cpp
F32 update_importance(LLReflectionMap* p)

// Sky change and the ProbeCull summary, once per update() (called from LLReflectionMapManager::update)
void LLReflectionMapManager::updateInvalidationAndCullLog()
{
    // Sky change (see invalidate())
    if (mInvalidate)
    {
        mInvalidate = false;
        for (auto& probe : mProbes)
        {
            probe->mLastUpdateTime = 0.f;
        }
        if (cullLogEnabled())
        {
            LL_INFOS("ProbeCull") << "+invalidated " << mProbes.size() << " probes (sky change), regenerating in place" << LL_ENDL;
        }
    }

    if (cullLogEnabled() && (gFrameTimeSeconds - sLastCullSummary) > 5.f)
    {
        sLastCullSummary = gFrameTimeSeconds;
        if (!sCullCounts.empty())
        {
            U32 with_slot = 0, in_view = 0, occluded = 0;
            for (auto& probe : mProbes)
            {
                with_slot += probe->mCubeIndex != -1 ? 1 : 0;
                in_view += probe->mInView ? 1 : 0;
                occluded += probe->mOccluded ? 1 : 0;
            }

            std::ostringstream counts;
            for (const auto& [reason, count] : sCullCounts)
            {
                counts << " [" << reason << ": " << count << "]";
            }
            LL_INFOS("ProbeCull") << "last 5s:" << counts.str() << " -- probes " << mProbes.size() << ", with slot " << with_slot
                << " of " << mReflectionProbeCount << ", in view " << in_view << ", occluded " << occluded << LL_ENDL;
            sCullCounts.clear();
        }
    }
}

// Occlusion reset, manual probe eclipses, and each probe's distance and in-view state, once per update()
// before the probes are sorted (called from LLReflectionMapManager::update)
void LLReflectionMapManager::updateProbeVisibility(const LLVector4a& camera_pos)
{
    // Occlusion results only mean something while the queries run; they stop whenever sUseOcclusion leaves its
    // "query" level (UseOcclusion, a feature-table veto, wireframe). Clear mOccluded then, or an occluded probe
    // would stay hidden for the rest of the session.
    if (LLPipeline::sUseOcclusion <= 1)
    {
        for (auto& probe : mProbes)
        {
            probe->mOccluded = false;
        }
    }

    // Make probes track the viewer objects they are attached to, then work out which automatic
    // probes a manual probe has made redundant.
    //
    // An automatic probe is a fallback for space nobody placed a probe in. Where a placed probe
    // has swallowed its whole influence volume it can no longer change a single pixel (see
    // eclipses() for what "swallowed" has to mean for that to be true of each volume shape),
    // so the cube slot and the place in the update queue it holds are pure waste. Only probes
    // that are actually rendering get to evict anything, or a probe still generating would
    // leave a hole where the one it displaced used to be.
    {
        LL_PROFILE_ZONE_NAMED_CATEGORY_DISPLAY("rmmu - manual eclipse");

        // Slack, applied in whichever direction preserves the current state: a probe sitting on
        // the boundary of a manual probe that is moving would otherwise flip every frame, and
        // each flip costs it a full twelve-pass regeneration.
        const F32 ECLIPSE_HYSTERESIS = 0.5f;

        std::vector<LLReflectionMap*> manual_probes;

        // Every automatic probe against every manual one each frame showed up in idle profiles.
        // Probes move slowly and the hysteresis absorbs a short delay, so classify a few times a second,
        // or right away when probes come or go. Following the viewer objects stays per frame.
        constexpr F32 ECLIPSE_CHECK_INTERVAL = 0.25f;
        static F32 last_eclipse_check = -1.f;
        static size_t last_probe_count = 0;
        const bool check_eclipses = mProbes.size() != last_probe_count ||
            gFrameTimeSeconds - last_eclipse_check >= ECLIPSE_CHECK_INTERVAL || gFrameTimeSeconds < last_eclipse_check;
        if (check_eclipses)
        {
            last_eclipse_check = gFrameTimeSeconds;
            last_probe_count = mProbes.size();
        }

        for (auto& probe : mProbes)
        {
            probe->syncToViewerObject();

            if (check_eclipses &&
                probe != mDefaultProbe && probe->mViewerObject && probe->mComplete &&
                probe->mCubeIndex != -1 && probe->mFadeIn >= 1.f && probe->isRelevant())
            {
                manual_probes.push_back(probe);
            }
        }

        for (auto& probe : mProbes)
        {
            if (!check_eclipses)
            {
                break;
            }
            if (probe == mDefaultProbe || probe->mViewerObject)
            { // only automatic probes are ever displaced
                continue;
            }

            F32 margin = probe->mInsideManualProbe ? ECLIPSE_HYSTERESIS : -ECLIPSE_HYSTERESIS;

            bool eclipsed = false;
            for (auto* manual : manual_probes)
            {
                if (manual->eclipses(probe, margin))
                {
                    eclipsed = true;
                    break;
                }
            }

            if (eclipsed != probe->mInsideManualProbe)
            {
                logCull(eclipsed ? "eclipsed by manual probe" : "+un-eclipsed (manual probe gone)", probe);
            }
            probe->mInsideManualProbe = eclipsed;
        }
    }

    // Update distance to camera for all probes, before the sort, the cube slot handout and check_priority's
    // tie-break, which all read mDistance (a new probe holds -1, nearer than anything real).
    LLViewerCamera* camera = LLViewerCamera::getInstance();
    for (auto& probe : mProbes)
    {
        // On screen! Spare the poor probe. A few meters of margin, so a probe at the edge of the view
        probe->mInView = probe == mDefaultProbe ||

        if (probe == mDefaultProbe)
        {
            // 64m for the purposes of prioritization once it has been generated once, and a
            // hard boost while it has not
            probe->mDistance = probe->mComplete ? 64.f : -4096.f;
            continue;
        }

        if (!probe->isRelevant())
        { // sorts to the very back, so the release pass below reclaims its cube slot
            probe->mDistance = FLT_MAX;
            probe->mInView = false; // or the in-view ordering would sort it ahead of relevant ones
            probe->mFSRecentlyInView = false;
            continue;
        }

        LLVector4a d;
        d.setSub(camera_pos, probe->mOrigin);
        probe->mDistance = d.getLength3().getF32() - probe->mRadius;
    }
}

// Probe culling stability
//static
bool LLReflectionMapManager::cullLogEnabled()
{
    static LLCachedControl<bool> enabled(gSavedSettings, "FSDebugReflectionProbeCulls", false);
    return enabled;
}

//static
void LLReflectionMapManager::logCull(const char* reason, const LLReflectionMap* probe)
{
    if (!probe || !cullLogEnabled())
    {
        return;
    }

    ++sCullCounts[reason];

    if (!probe->mInView)
    { 
        return;
    }

    const F32* o = probe->mOrigin.getF32ptr();
    LL_INFOS("ProbeCull") << reason << ": " << probe_type_name(probe) << " probe " << (const void*)probe
        << " at <" << o[0] << ", " << o[1] << ", " << o[2] << "> radius " << probe->mRadius
        << " distance " << probe->mDistance << " slot " << probe->mCubeIndex
        << " complete " << probe->mComplete << LL_ENDL;
}

void LLReflectionMapManager::invalidate()
{
    mInvalidate = true;
}

void LLReflectionMapManager::clearSlotOwners()
{
    for (auto& probe : mProbes)
    {
        probe->mRetainedCubeIndex = -1;
        probe->mRetainedComplete = false;
    }
    mSlotOwner.assign(mReflectionProbeCount + 2, nullptr);
}

void LLReflectionMapManager::assignCubeIndex(LLReflectionMap* probe)
{
    S32 idx = -1;
    bool reclaimed = false;

    // Retake same slot if no one took it.
    const S32 retained = probe->mRetainedCubeIndex;
    if (retained > 0 && retained < (S32)mSlotOwner.size() && mSlotOwner[retained] == probe)
    {
        auto iter = std::find(mCubeFree.begin(), mCubeFree.end(), retained);
        if (iter != mCubeFree.end())
        {
            mCubeFree.erase(iter);
            idx = retained;
            reclaimed = true;
        }
    }

    if (idx == -1)
    {
        idx = allocateCubeIndex();
        if (idx <= 0)
        {
            return;
        }
        if (idx < (S32)mSlotOwner.size() && mSlotOwner[idx] && mSlotOwner[idx] != probe)
        { // the probe that held this slot loses what it left in it
            mSlotOwner[idx]->mRetainedCubeIndex = -1;
            mSlotOwner[idx]->mRetainedComplete = false;
        }
    }

    probe->mCubeArray = mTexture;
    probe->mCubeIndex = idx;
    if (idx < (S32)mSlotOwner.size())
    {
        mSlotOwner[idx] = probe;
    }

    if (reclaimed)
    {
        probe->mComplete = probe->mRetainedComplete;
        if (probe->mComplete)
        { // The probe was always correct, so don't fade it back in from nothing!
            probe->mFadeIn = 1.f;
        }
        logCull("+slot reclaimed", probe);
    }
    else
    {
        logCull("+slot assigned (regenerating)", probe);
    }

    probe->mRetainedCubeIndex = -1;
    probe->mRetainedComplete = false;
}

void LLReflectionMapManager::releaseCubeIndex(LLReflectionMap* probe, const char* reason)
{
    logCull(reason, probe);

    // Pushed to the back
    mCubeFree.push_back(probe->mCubeIndex);
    probe->mRetainedCubeIndex = probe->mCubeIndex;
    probe->mRetainedComplete = probe->mComplete;

    probe->mCubeArray = nullptr;
    probe->mCubeIndex = -1;
    probe->mComplete = false;
    probe->mFadeIn = 0;
    // Cleared with the rest of the render.
    probe->mOccluded = false;
    probe->mOccludedResults = 0;
}

bool LLReflectionMapManager::evictCubeIndex(U32 budget)
{
    LLReflectionMap* victim = nullptr;

    // mProbes is sorted placed-first then by distance. 
    // We most certainly never want to kill manually placed probes over all the autoprobes.
    for (U32 i = (U32)mProbes.size(); i-- > budget && i > 0; )
    {
        LLReflectionMap* probe = mProbes[i];
        if (probe->mCubeIndex == -1 || probe == mUpdatingProbe)
        {
            continue;
        }

        if (!victim)
        {
            victim = probe;
        }

        // not seen for a while, rather than just out of view this frame (see CompareProbeDistance)
        if (!probe->mFSRecentlyInView)
        {
            victim = probe;
            break;
        }
    }

    if (!victim)
    {
        return false;
    }

    releaseCubeIndex(victim, "slot evicted (over budget)");
    return true;
}

// The irradiance pass of a probe update, projected onto SH coefficients (called from
// LLReflectionMapManager::updateProbeFace on face 5)
void LLReflectionMapManager::projectIrradianceSH(LLReflectionMap* probe, S32 sourceIdx)
{
    LL_PROFILE_GPU_ZONE("probe sh project");

    // Nine SH coefficients instead of a 16x16x6 irradiance cubemap: the environment is integrated once.
    //
    // Integrate a mip whose faces are mSHProjectionRes, not mip 0. Averaging texels
    // before an integral does not change the integral, and the target basis cannot
    // represent anything the finer mip would add.
    S32 sh_mip = 0;
    U32 sh_res = mProbeResolution;
    while (sh_res > mSHProjectionRes && (size_t)(sh_mip + 1) < mMipChain.size())
    {
        sh_res >>= 1;
        ++sh_mip;
    }

    const bool fs_blend = FSProbeBlend::beginIrradiance(*this, probe); // FSRenderProbeRefreshBlend

    gSHProjectionProgram.bind();
    static LLStaticHashedString sSourceIdx("sourceIdx");
    static LLStaticHashedString sMipLevel("mipLevel");
    static LLStaticHashedString sWidth("u_width");
    S32 channel = gSHProjectionProgram.enableTexture(LLShaderMgr::REFLECTION_PROBES, LLTexUnit::TT_CUBE_MAP_ARRAY);
    mTexture->bind(channel);

    gSHProjectionProgram.uniform1i(sSourceIdx, sourceIdx);
    gSHProjectionProgram.uniform1f(sMipLevel, (GLfloat)sh_mip);
    gSHProjectionProgram.uniform1i(sWidth, (S32)sh_res);
    // FSRenderProbeSHBoost and FSRenderProbeSHAdaptiveDering, applied as the probe is projected
    {
        static LLCachedControl<bool> sh_boost(gSavedSettings, "FSRenderProbeSHBoost", false);
        static LLCachedControl<F32> sh_boost_strength(gSavedSettings, "FSRenderProbeSHBoostStrength", 0.25f);
        static LLCachedControl<bool> sh_adaptive(gSavedSettings, "FSRenderProbeSHAdaptiveDering", false);
        static LLStaticHashedString sSHRefine("fs_sh_refine");
        gSHProjectionProgram.uniform2f(sSHRefine, sh_boost ? llclamp((F32)sh_boost_strength, 0.f, 1.f) : 0.f,
                                       sh_adaptive ? 1.f : 0.f);
    }

    mSHCoeffs.bindTarget();
    // This probe owns one row and must not disturb any other, so the viewport is the
    // write mask: the target is never cleared.
    glViewport(0, probe->mCubeIndex, LL_SH_COEFF_COUNT, 1);

    mVertexBuffer->setBuffer();
    mVertexBuffer->drawArrays(gGL.TRIANGLE_STRIP, 0, 4);

    mSHCoeffs.flush();

    gSHProjectionProgram.unbind();

    // FSRenderProbeRefreshBlend: the new coefficients fade in over the next frames
    if (fs_blend)
    {
        FSProbeBlend::endIrradiance(*this, probe);
    }
}

void renderReflectionProbe(LLReflectionMap* probe,
                           std::map<LLSpatialGroup*, int> group_count,
                           std::map<LLViewerObject*, int> object_count,
                           std::map<F32*, int> location_count)
{
    renderReflectionProbe(probe);
    if (!probe || !probe->isRelevant())
    {
        return;
    }

    const bool duplicate = (probe->mGroup && group_count[probe->mGroup] > 1)
                        || (probe->mViewerObject && object_count[probe->mViewerObject] > 1)
                        || location_count[probe->mOrigin.getF32ptr()] > 1;
    const bool manual = probe->mViewerObject != nullptr;
    const bool automatic = probe->mGroup != nullptr && !manual;
    gGL.diffuseColor4f(manual ? 1.f : 0.f, automatic ? 0.f : 1.f, automatic ? 1.f : 0.f, 1.f);
    glPointSize(duplicate ? 18.f : 9.f);
    gGL.begin(gGL.POINTS);
    gGL.vertex3fv(probe->mOrigin.getF32ptr());
    gGL.end();
    gGL.flush();
}

// Realtime probe faces spread over frames (FSPerfProbeRealtimeFacesPerFrame)

// Unchanged-probe skipping (FSPerfProbeSkipUnchanged)
U64 fs_probe_light_signature(const LLReflectionMap* probe)
    }

    return !probe->mFSSceneDirty;
}


// Debug builds: check ReflectionProbeData's scalar tail against the shader's ReflectionProbes block
#if !LL_RELEASE_FOR_DOWNLOAD
namespace
{
    // Validate the scalar tail against the shader uniform block layout.
    const bool s_probe_layout_registered = []
    {
#define LL_PROBE_LAYOUT(m) \
        { -1, #m, (U32)offsetof(LLReflectionMapManager::ReflectionProbeData, m), false }
        LLGLSLShader::registerEngineBlockLayout("ReflectionProbes",
        {
            LL_PROBE_LAYOUT(refmapCount),
            LL_PROBE_LAYOUT(heroShape),
            LL_PROBE_LAYOUT(heroMipCount),
            LL_PROBE_LAYOUT(heroProbeCount),
        });
#undef LL_PROBE_LAYOUT
        return true;
    }();
}
#endif // !LL_RELEASE_FOR_DOWNLOAD

// Importance-weighted update order (FSPerfProbeUpdatePriority), set once per update()
bool sImportancePriority = false;
bool sMissingInView = false;

// The rest of this file holds parts of LLReflectionMapManager::update() and its other members, called from
// where they stood.

// FSRenderProbeNewFacesPerFrame: a probe in view that has no map yet renders several cube faces a
// frame instead of one, so it shows after 2 frames (6 faces) rather than 12. Refreshes of complete probes
// stay at one face a frame.
void LLReflectionMapManager::fsRunProbeFaces()
{
        llclamp((U32)fs_new_faces, 1U, 12U) : 1U;
    for (U32 k = 0; k < faces && mUpdatingProbe == probe; ++k)
    {
        doProbeUpdate();
    }
}

// Continue the probe update under way (update(), in place of doProbeUpdate())
void LLReflectionMapManager::fsContinueProbeUpdate()
{
    // With many probes the scheduler never runs out of "old" ones, so a face was rendered
    // every frame forever. Refreshing a probe that already has a good map can go slower; new and
    // incomplete probes, the default probe and dynamic ones keep one face per frame.
    //doProbeUpdate();
    static LLCachedControl<U32> refresh_interval(gSavedSettings, "RenderReflectionProbeRefreshFrameInterval", 1);
    // The default (sky) probe and dynamic ones on moving objects refresh the same way once their
    // map is complete: the sky changes slowly, and a moving probe's cube still turns over every
    // 6 x interval frames. A probe still filling its first map keeps one face a frame.
    const bool refreshing = mUpdatingProbe->mComplete;
    // FSRenderFrameBudget: the refresh of complete probes may wait longer
    const U32 fs_refresh_interval = (U32)FSFrameBudget::applyInterval(FSBudgetKnob::ProbeRefreshInterval, (S32)refresh_interval, 6);
    if (!refreshing || mFSUrgentProbeUpdate || fs_refresh_interval <= 1 || (LLFrameTimer::getFrameCount() % fs_refresh_interval) == 0)
    {
        //doProbeUpdate();
        fsRunProbeFaces(); // FSRenderProbeNewFacesPerFrame
    }
}

// Is a probe on screen waiting for its first map? Set once per update(), after the slots are handed out
void LLReflectionMapManager::fsUpdateMissingInView()
{
    // Is a probe on screen waiting for its first map? Then refreshes of complete probes wait.
}

// For each complete probe in update()
void LLReflectionMapManager::fsRefreshStaleNeighbors(LLReflectionMap* probe)
{
    // Rebuild the neighbour graph once the influence volume drifted from the one it was built for: the shader
    // only scans the first covering probe's neighbours, so a stale graph skips probes that cover a pixel.
    if (probe->neighborsAreStale())
    {
        updateNeighbors(probe);
    }
}

// Whether the sky probe takes this update's turn (update(), in place of "oldestProbe = mDefaultProbe;")
void LLReflectionMapManager::fsPickSkyProbe(LLReflectionMap*& oldestProbe, bool fs_slow_sky, bool fs_probe_hold)
{
    // FSPerfProbeSlowSky: while the sun, moon and sky light haven't moved on since the sky probe's
    // last capture, it is retaken every FSPerfProbeSkyUnchangedPeriod seconds instead (the clouds still drift)
    //oldestProbe = mDefaultProbe;
    static LLCachedControl<F32> fs_sky_period(gSavedSettings, "FSPerfProbeSkyUnchangedPeriod", 10.f);
    const F32 since = gFrameTimeSeconds - mDefaultProbe->mLastUpdateTime;
    const bool sky_unchanged = fs_slow_sky && mDefaultProbe->mComplete && mDefaultProbe->mFSUpdateStart >= 0.f &&
                               mDefaultProbe->mFSEnvVersion == mEnvVersion && since >= 0.f && since < (F32)fs_sky_period;
    // FSRenderMovingProbeHold: a held sky probe doesn't take the turn of a probe that has no map yet
    const bool sky_held = fs_probe_hold && mDefaultProbe->mComplete && mDefaultProbe->mLastUpdateTime > 0.f;
    // and a complete sky probe doesn't take the turn of a probe on screen that has no map yet
    const bool sky_waits = sMissingInView && mDefaultProbe->mComplete && oldestProbe != nullptr && !oldestProbe->mComplete;
    if (!sky_unchanged && !sky_held && !sky_waits)
    {
        oldestProbe = mDefaultProbe;
    }
}

// The last say on which probe update() starts next
void LLReflectionMapManager::fsFinalizeOldestProbe(LLReflectionMap*& oldestProbe, bool did_update, bool fs_probe_hold)
{
    // The default probe must be ready before local probes can be sampled.

    // FSRenderMovingProbeHold: while the camera walks, runs or turns (FSRenderLighterWhileMoving), probes
}

// Why probe captures start, counted per capture and logged every 30 s (FSProbes), so a scene that keeps
// capturing while nothing visibly changes shows which test lets it
namespace
{
    enum : U32 { FS_PCR_SKY = 0, FS_PCR_NEW, FS_PCR_DYNAMIC, FS_PCR_ENV, FS_PCR_LIGHTS, FS_PCR_SCENE, FS_PCR_STALE_TEXTURES,
                 FS_PCR_STALE, FS_PCR_OTHER, FS_PCR_COUNT };
    const char* const FS_PCR_NAMES[FS_PCR_COUNT] = { "sky probe", "new or incomplete", "dynamic", "sun or sky changed",
        "lights near it changed", "geometry near it rebuilt", "aged out while textures download (30 s)", "aged out",
        "other (not checked yet, or skipping unchanged probes is off)" };
    U32 sFSCaptureReasons[FS_PCR_COUNT] = {};
    U32 sFSCaptures = 0;
    LLFrameTimer sFSCaptureLogTimer;
}

// A probe update starts (update())
void LLReflectionMapManager::fsBeginProbeCapture(LLReflectionMap* probe, bool fs_reuse_irradiance)
{
    // why it is captured again, from what the last capture remembered (before it is overwritten below)
    {
        const F32 age = gFrameTimeSeconds - probe->mLastUpdateTime;
        U32 reason = FS_PCR_OTHER;
        if (probe == mDefaultProbe)
        {
            reason = FS_PCR_SKY;
        }
        else if (!probe->mComplete || probe->mFSUpdateStart < 0.f || probe->mLastUpdateTime <= 0.f)
        {
            reason = FS_PCR_NEW;
        }
        else if (probe->getIsDynamic())
        {
            reason = FS_PCR_DYNAMIC;
        }
        else if (probe->mFSEnvVersion != mEnvVersion)
        {
            reason = FS_PCR_ENV;
        }
        else if (probe->mFSSceneDirty)
        {
            reason = fs_probe_light_signature(probe) != probe->mFSLightSig ? FS_PCR_LIGHTS : FS_PCR_SCENE;
        }
        else if (mTexturesPending && age >= 30.f)
        {
            reason = FS_PCR_STALE_TEXTURES;
        }
        else if (age >= 30.f)
        {
            reason = FS_PCR_STALE;
        }
        ++sFSCaptureReasons[reason];
        ++sFSCaptures;
        if (sFSCaptureLogTimer.getElapsedTimeF32() >= 30.f)
        {
            std::string line;
            for (U32 i = 0; i < FS_PCR_COUNT; ++i)
            {
                if (sFSCaptureReasons[i])
                {
                    line += llformat("%s%s %u", line.empty() ? "" : ", ", FS_PCR_NAMES[i], sFSCaptureReasons[i]);
                }
                sFSCaptureReasons[i] = 0;
            }
            LL_INFOS("FSProbes") << "Reflection probe captures, last " << llformat("%.0f", sFSCaptureLogTimer.getElapsedTimeF32())
                                 << " s: " << sFSCaptures << ", why: " << line << LL_ENDL;
            sFSCaptures = 0;
            sFSCaptureLogTimer.reset();
        }
    }
    // Remember what the world looked like when this capture started
    probe->mFSUpdateStart = gFrameTimeSeconds;
    probe->mFSEnvVersion = mEnvVersion;
    probe->mFSSceneCheckTime = gFrameTimeSeconds;
    probe->mFSSceneDirty = false;
    probe->mFSLightSig = fs_probe_light_signature(probe); // the lights near it now
    // FSPerfProbeReuseIrradiance: a refresh of a complete probe whose irradiance was captured under the same
    // light, not too long ago, with nothing near it rebuilt since, keeps that irradiance and renders only
    // the six radiance faces. Its irradiance only feeds the bounce light, which the radiance pass bakes in.
    if (fs_reuse_irradiance && reuseIrradiance(probe))
    {
        mRadiancePass = true;
        ++mFSIrradianceReused;
    }
}

// A probe is deleted (deleteProbe())
void LLReflectionMapManager::fsForgetSlotOwner(LLReflectionMap* probe)
{
    for (auto& owner : mSlotOwner)
    {
        if (owner == probe)
        {
            owner = nullptr;
        }
    }
}

void LLReflectionMapManager::fsForgetRealtimeProbe(LLReflectionMap* probe)
{
    // Its partial realtime faces belong to nobody now
}

// The irradiance pass of mUpdatingProbe is done (doProbeUpdate())
void LLReflectionMapManager::fsRecordIrradianceCapture()
{
    // FSPerfProbeReuseIrradiance: what this irradiance was captured under
    mUpdatingProbe->mFSIrradianceTime = mUpdatingProbe->mFSUpdateStart;
    mUpdatingProbe->mFSIrradianceEnv = mUpdatingProbe->mFSEnvVersion;
    mUpdatingProbe->mFSIrradianceLightSig = mUpdatingProbe->mFSLightSig;
    mUpdatingProbe->mFSIrradianceIndex = mUpdatingProbe->mCubeIndex;
    ++mFSIrradianceMade;
}

// One face of a local probe (updateProbeFace(), in place of probe->update(mRenderTarget.getWidth(), face))
void LLReflectionMapManager::fsUpdateLocalProbeFace(LLReflectionMap* probe, U32 face)
{
    // FSRenderProbeAvatars off: probe captures leave out avatars and animesh, with their
    // attachments. Every face redrew the whole crowd, and as a probe refreshes every few
    // seconds the avatars in it were wherever they stood then.
    //probe->update(mRenderTarget.getWidth(), face);
    static LLCachedControl<bool> probe_avatars(gSavedSettings, "FSRenderProbeAvatars", false);
    if (!probe_avatars)
    {
        gPipeline.pushRenderTypeMask();
        gPipeline.clearRenderTypeMask(LLPipeline::RENDER_TYPE_AVATAR, LLPipeline::RENDER_TYPE_CONTROL_AV, LLPipeline::END_RENDER_TYPES);
        probe->update(mRenderTarget.getWidth(), face);
        gPipeline.popRenderTypeMask();
    }
    else
    {
        probe->update(mRenderTarget.getWidth(), face);
    }
}

// The radiance prefilter program is bound (updateProbeFace())
void fs_apply_probe_filter_quality()
{
    // Prefilter sample count multiplier; log2 so an unset uniform (0) means x1
    static LLCachedControl<F32> fs_filter_quality(gSavedSettings, "FSRenderProbeFilterQuality", 1.f);
    static LLStaticHashedString sSampleScaleLog2("sample_scale_log2");
    gRadianceGenProgram.uniform1f(sSampleScaleLog2, log2f(llclamp((F32)fs_filter_quality, 0.25f, 4.f)));
}

// Start of updateUniforms()
void LLReflectionMapManager::fsSyncProbesToViewerObjects()
{
    // Have active manual probes live-track the object they're associated with, BEFORE anything
    // derives from their origin or radius.
    //
    // getReflectionMaps takes mMinDepth/mMaxDepth from these values and sorts the array on
    // mMinDepth, and refBucket (the shader's lower bound for its scan) is only valid while that
    // sort holds. Refreshing afterwards would describe where the probe was in the bucket and upload
    // where it is in refSphere, and the shader scans straight past a probe whose bucket entry no
    // longer covers it.
    for (auto& probe : mProbes)
    {
        probe->syncToViewerObject();
    }
}

// initReflectionMaps() has dropped every probe's slot
void LLReflectionMapManager::fsOnHardReset()
{
    // The cube array may have just been reallocated
    clearSlotOwners();
    if (cullLogEnabled())
    {
        LL_INFOS("ProbeCull") << "hard reset: all " << mProbes.size() << " probes dropped (" << mReflectionProbeCount << " slots)" << LL_ENDL;
    }
}

// cleanup()
void LLReflectionMapManager::fsCleanup()
{
}

// Each probe in LLReflectionMapManager::shift()
void fs_shift_probe(LLReflectionMap* probe, const LLVector4a& offset)
{
    // Carried along, because a rigid translation of every probe at once leaves the neighbour
    // graph describing exactly the same geometry. Without this a region crossing would mark
    // all of them stale on the same frame and rebuild the whole graph against itself.
    if (probe->mNeighborRadius >= 0.f)
    {
        probe->mNeighborOrigin.add(offset);
    }

    probe->mGroupCenter.add(offset); // octree nodes shift with it
}

// Start of LLReflectionMapManager::updateNeighbors()
void fs_stamp_neighbor_volume(LLReflectionMap* probe)
{
    // Recorded whether or not there is a list to build. The default probe never has neighbours,
    // and without this it would report itself stale on every frame forever.
    probe->mNeighborOrigin = probe->mOrigin;
    probe->mNeighborRadius = probe->mRadius;
}

// update(), before the walk over the probes
LLReflectionMapManager::FSProbeScheduling LLReflectionMapManager::fsSchedulingOptions()
{
    // Scheduling options
    return { skip_unchanged, fs_max_stale, fs_reuse_irradiance, fs_slow_sky };
}

// update(), for a probe nothing outside the manager references, before it is deleted
bool LLReflectionMapManager::fsOrphanGrace(LLReflectionMap* probe)
{
    // ...unless it is an automatic probe whose octree group was just torn
    constexpr F32 ORPHAN_GRACE_SECONDS = 10.f;
    if (probe->mOrphaned &&
        (probe->mComplete || probe->mRetainedCubeIndex != -1) &&
        (gFrameTimeSeconds - probe->mOrphanTime) < ORPHAN_GRACE_SECONDS)
    {
        return true;
    }
    logCull(probe->mOrphaned ? "deleted (octree group gone, not rebuilt)" : "deleted (no longer referenced)", probe);
    return false;
}

// update(), for a probe that is a candidate for the next refresh
bool fs_recently_refreshed(LLReflectionMap* probe)
{
    // Once every probe is complete the oldest one was re-rendered forever, one cube face every frame.
    // Leave complete static probes alone until they reach a minimum age, sky changes reset their update time.
    static LLCachedControl<F32> sMinRefresh(gSavedSettings, "RenderReflectionProbeMinRefresh", 0.f);
    const bool recently_refreshed = probe->mComplete && probe->mLastUpdateTime > 0.f && !probe->getIsDynamic() &&
        (gFrameTimeSeconds - probe->mLastUpdateTime) < sMinRefresh;
    return recently_refreshed;
}

// getReflectionMaps(), before its walk over the probes
bool LLReflectionMapManager::fsDefaultProbePending(std::vector<LLReflectionMap*>& maps)
{
    // Index zero belongs to the default probe. Wait for its new maps.
        return true;
    }
    return false;
}

// registerSpatialGroup(), before a new probe is added for the group
LLReflectionMap* LLReflectionMapManager::fsAdoptOrphan(LLSpatialGroup* group, const LLVector4a& center)
{
    // A group rebuilt over the same octree node
    for (auto& probe : mProbes)
    {
        if (probe->mOrphaned && probe->getNumRefs() == 1)
        {
            LLVector4a delta;
            delta.setSub(probe->mGroupCenter, center);
            if (delta.getLength3().getF32() < 0.5f)
            {
                probe->mGroup = group;
                probe->mOrphaned = false;
                logCull("+orphan adopted by rebuilt group", probe);
                return probe;
            }
        }
    }
    return nullptr;
}

// doOcclusion(), for each probe but the default one
bool fs_probe_not_occludable(LLReflectionMap* probe)
{
    // A probe holding no cube data, or one relevance has switched off, cannot reach the
    // frame whatever a query says about it, and each query costs a box draw (up to a couple of
    // hundred a frame for probes with nothing to show).
    // Cleared rather than left to go stale: a probe that becomes eligible again should be
    // culled by a query taken while it had something to show, not by one taken before.
    if (probe->mCubeIndex == -1 || !probe->isRelevant())
    {
        probe->mOccluded = false;
        return true;
    }
    return false;
}
