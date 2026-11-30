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

#include "llframetimer.h"
#include "llgl.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llvertexbuffer.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerobjectlist.h"
#include "llvoavatar.h"
#include "pipeline.h"

#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

extern bool gCubeSnapshot;
extern bool gSnapshot;

namespace
{
    constexpr F64 STEP = 1.0 / 60.0;
    constexpr S32 MAX_STEPS = 4;

    struct Source
    {
        LLVector3d mFrom;
        LLVector3d mTo;
        F32 mRadius;
        for (const LLPointer<LLViewerObject>& ptr : gObjectList.getActiveObjects())
        {
    {
        if (!sMaps[i])
        {
            sMaps[i] = new LLRenderTarget();
        }
        return *sMaps[i];
    }

    bool mapsComplete()
    {
        return sMaps[0] && sMaps[1] && sMaps[0]->isComplete() && sMaps[1]->isComplete();
    }

    void releaseMaps()
    {
        LLGLDisable scissor(GL_SCISSOR_TEST);
        gGL.setColorMask(true, true);
        for (LLRenderTarget* target : sMaps)
        {
            target->bindTarget();
        {
            return true;
        }
        if (sFailedAt >= 0.0 && now - sFailedAt < FAILED_RETRY_SECONDS)
        {
            return false;
        }
        releaseMaps();
        sFailedAt = -1.0;
        sValid = false; // cleared before use
        return true;
    }

        static LLStaticHashedString s_prev("fs_ripple_prev");
        static LLStaticHashedString s_shift("fs_ripple_shift");
        static LLStaticHashedString s_sim("fs_ripple_sim");
        static LLStaticHashedString s_cell("fs_ripple_cell");
        static LLStaticHashedString s_count("fs_ripple_count");
        static LLStaticHashedString s_seg("fs_ripple_seg");
        static LLStaticHashedString s_src("fs_ripple_src");
        static LLStaticHashedString s_wind("fs_ripple_wind");
        static LLStaticHashedString s_wind_o1("fs_ripple_wind_o1");
        static LLStaticHashedString s_wind_o2("fs_ripple_wind_o2");
        static LLStaticHashedString s_wind_s("fs_ripple_wind_s");

        // Sources in cells of the grid as it is after this frame's shift
        GLfloat seg[MAX_SOURCES * 4];
        GLfloat src[MAX_SOURCES * 4];
        const S32 count = llmin((S32)sources.size(), MAX_SOURCES);
        for (S32 i = 0; i < count; ++i)
        {
            const Source& source = sources[i];
            seg[i * 4 + 3] = axis_y;
            src[i * 4 + 0] = radius;
            src[i * 4 + 1] = (GLfloat)llclamp(source.mAmount, -0.5f, 0.5f);

        gGL.flush();
        LLGLDepthTest depth(GL_FALSE, GL_FALSE);
        LLGLDisable blend(GL_BLEND);
        LLGLDisable cull(GL_CULL_FACE);
        LLGLDisable scissor(GL_SCISSOR_TEST);
        gGL.setColorMask(true, true);

        sSimProgram.bind();
        if (count > 0)
        {
            sSimProgram.uniform4fv(s_seg, count, seg);
            sSimProgram.uniform4fv(s_src, count, src);
        }
        for (S32 step = 0; step < steps; ++step)
        {
            LLRenderTarget& read = *sMaps[sCurrent];
            LLRenderTarget& write = *sMaps[1 - sCurrent];
            write.bindTarget();
            sSimProgram.uniform2f(s_shift, step == 0 ? (F32)shift_x : 0.f, step == 0 ? (F32)shift_y : 0.f);
            sSimProgram.uniform1i(s_count, step == 0 ? count : 0);
            fsDrawScreenTriangle(screen_triangle);
            write.flush();
            sCurrent = 1 - sCurrent;
        }
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        sSimProgram.unbind();
    sSimProgram.mShaderFiles.clear();
    sSimProgram.clearPermutations();
    sSimProgram.mShaderFiles.push_back(std::make_pair("deferred/postDeferredNoTCV.glsl", GL_VERTEX_SHADER));
    sSimProgram.mShaderFiles.push_back(std::make_pair("environment/fsWaterRippleSimF.glsl", GL_FRAGMENT_SHADER));
    sSimProgram.mShaderLevel = shader_level;
    if (!sSimProgram.createShader())
    {
    {
        return;
    }
    const U32 frame = LLFrameTimer::getFrameCount();
    if (frame == sLastFrame)
    {
        return;
    }
    const F64 now = LLFrameTimer::getElapsedSeconds();
        return;
    }

    LL_PROFILE_ZONE_SCOPED_CATEGORY_DISPLAY;

    const LLVector3 camera = LLViewerCamera::getInstance()->getOrigin();
        return;
    }

    // Time owed, in whole steps
    const F64 elapsed = sLastTime < 0.0 ? 0.0 : now - sLastTime;
    sLastTime = now;
    if (sLastStepTime < 0.0 || now - sLastStepTime > GAP_SECONDS)
    {
        sAccum = STEP;
    }
    else
    {
        sAccum += llclamp(elapsed, 0.0, 0.25);
    }
    S32 steps = (S32)(sAccum / STEP);
    if (steps > MAX_STEPS)
    {
        steps = MAX_STEPS;
        sAccum = 0.0;
    }
    else
    {
        sAccum -= steps * STEP;
    }
    if (steps <= 0 && sValid)
    {
    const bool unit_ok = unit >= 0 && unit < llmin(gGLManager.mNumTextureImageUnits, (S32)LL_NUM_TEXTURE_LAYERS);
