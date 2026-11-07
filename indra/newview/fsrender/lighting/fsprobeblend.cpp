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

#include "fsrender/lighting/fsprobeblend.h"
    // Two irradiance blends: the next probe's coefficients are ready six faces after this one's maps start to
    // blend, too soon to end its blend. One stash each: rows 0 and 1 hold the old and new coefficients; row 2
    // saves the on-screen blend during capture.
    constexpr U32 SH_BLENDS = 2;
    LLRenderTarget sSHStash[SH_BLENDS];
        bool mWaiting = false;              // irradiance: starts together with the probe's radiance
            mWaiting = false;
    Blend sIrradiance[SH_BLENDS];
    U32 sSHBlend = 0;                       // the one beginIrradiance picked, for endIrradiance

    // the irradiance blend of probe that still has its slot, or -1
    S32 find_irradiance(const LLReflectionMap* probe)
    {
        for (U32 i = 0; i < SH_BLENDS; ++i)
        {
            const Blend& b = sIrradiance[i];
            if (probe && b.mActive && b.mProbe.get() == probe && probe->mCubeIndex == b.mIndex)
            {
                return (S32)i;
            }
        }
        return -1;
    }
        for (LLRenderTarget& stash : sSHStash)
            if (stash.isComplete())
            {
                continue;
            }
            if (!stash.allocate(SH_COEFFS, 3, GL_RGBA16F))
            {
                return false;
            }
            // defined contents before the first copy (some drivers hand out garbage, NaNs included)
            stash.bindTarget();
            glClearColor(0.f, 0.f, 0.f, 0.f);
            stash.clear(GL_COLOR_BUFFER_BIT);
            stash.flush();
    const S32 sh = find_irradiance(probe);
    if (sh >= 0 && sIrradiance[sh].mWaiting)
    {
        sIrradiance[sh].mWaiting = false;
        sIrradiance[sh].mStart = sRadiance.mStart;
    }
    // the probe's own blend, else a free one, else the older one; ends it if it still runs
    const S32 own = find_irradiance(probe);
    sSHBlend = own >= 0 ? (U32)own :
               !sIrradiance[0].mActive ? 0 :
               !sIrradiance[1].mActive ? 1 :
               sIrradiance[0].mStart <= sIrradiance[1].mStart ? 0 : 1;
    if (sIrradiance[sSHBlend].mActive)
        sIrradiance[sSHBlend].mStart = -1.e6f;
        sIrradiance[sSHBlend].mWaiting = false;
    copy_sh_row(mgr.mSHCoeffs, (U32)probe->mCubeIndex, sSHStash[sSHBlend], 0);
    copy_sh_row(mgr.mSHCoeffs, row, sSHStash[sSHBlend], 1);
    copy_sh_row(sSHStash[sSHBlend], 0, mgr.mSHCoeffs, row);
    Blend& b = sIrradiance[sSHBlend];
    b.mProbe = probe;
    b.mIndex = (S32)row;
    b.mStart = (F32)gFrameTimeSeconds;
    b.mActive = true;
    b.mWaiting = true; // the old coefficients stay until endRadiance, so light and reflections change together
// The radiance pass must see the new irradiance, even while the main view is
// fading from the old coefficients. Restore the displayed blend after each face.
bool FSProbeBlend::beginRadianceCapture(LLReflectionMapManager& mgr, LLReflectionMap* probe)
{
    const S32 sh = find_irradiance(probe);
    if (sh < 0 || !mgr.mSHCoeffs.isComplete() || !sSHStash[sh].isComplete())
    {
        return false;
    }
    const U32 row = (U32)sIrradiance[sh].mIndex;
    copy_sh_row(mgr.mSHCoeffs, row, sSHStash[sh], 2);
    copy_sh_row(sSHStash[sh], 1, mgr.mSHCoeffs, row);
    return true;
}

void FSProbeBlend::endRadianceCapture(LLReflectionMapManager& mgr, LLReflectionMap* probe)
{
    const S32 sh = find_irradiance(probe);
    if (sh >= 0 && mgr.mSHCoeffs.isComplete() && sSHStash[sh].isComplete())
    {
        copy_sh_row(sSHStash[sh], 2, mgr.mSHCoeffs, (U32)sIrradiance[sh].mIndex);
    }
}

    if (!sRadiance.mActive && !sIrradiance[0].mActive && !sIrradiance[1].mActive)
        if (b.mProbe.isNull() || b.mIndex < 0 || b.mProbe->mCubeIndex != b.mIndex)
        {
            return false;
        }
        // Slot zero is reserved for the default sky probe; it is not assigned through
        // assignCubeIndex and therefore has no entry in mSlotOwner.
        if (b.mIndex == 0)
        {
            return b.mProbe == mgr.mDefaultProbe;
        }
        return (size_t)b.mIndex < mgr.mSlotOwner.size() && mgr.mSlotOwner[b.mIndex] == b.mProbe.get();
    for (U32 i = 0; i < SH_BLENDS; ++i)
        Blend& b = sIrradiance[i];
        LLRenderTarget& stash = sSHStash[i];
        if (!b.mActive)
            continue;
        if (!owns(b) || !mgr.mSHCoeffs.isComplete() || !stash.isComplete() || mgr.mVertexBuffer.isNull())
            b.clear();
            continue;
        }
        if (b.mWaiting)
        {
            if (mgr.mUpdatingProbe == b.mProbe.get())
                continue; // its radiance is still being captured
            b.mWaiting = false; // the refresh ended without a radiance blend
            b.mStart = now;
        }
        const U32 row = (U32)b.mIndex;
        const F32 t = (now - b.mStart) / duration;
        if (t >= 1.f || !programs_ready())
        {
            copy_sh_row(stash, 1, mgr.mSHCoeffs, row);
            b.clear();
            continue;
        static LLStaticHashedString sT("fs_blend_t");
        mgr.mSHCoeffs.bindTarget();
        // this probe's row only: the viewport is the write mask, as for the projection
        glViewport(0, row, SH_COEFFS, 1);
        sSHProgram.bind();
        const S32 channel = sSHProgram.enableTexture(LLShaderMgr::DEFERRED_DIFFUSE);
        gGL.getTexUnit(channel)->bind(&stash);
        sSHProgram.uniform1f(sT, t * t * (3.f - 2.f * t));
        mgr.mVertexBuffer->setBuffer();
        mgr.mVertexBuffer->drawArrays(gGL.TRIANGLE_STRIP, 0, 4);
        gGL.getTexUnit(channel)->unbind(LLTexUnit::TT_TEXTURE);
        sSHProgram.unbind();
        mgr.mSHCoeffs.flush();
    for (Blend& b : sIrradiance)
    {
        b.clear();
    }
    for (LLRenderTarget& stash : sSHStash)
    {
        stash.release();
    }
