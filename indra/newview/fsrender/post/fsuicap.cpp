/**
 * @file fsuicap.cpp
 * @brief FSRenderUICap: the 2D UI drawn into a buffer of its own and composited over each frame. Moved from llviewerdisplay.cpp (2026-12-11), code unchanged.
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

#include "fsrender/post/fsuicap.h"

#include "fsgamecontrolhold.h"
#include "llagentcamera.h"
#include "llappviewer.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llprogressview.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "lltoolfocus.h"
#include "lltoolmgr.h"
#include "llui.h"
#include "llview.h"
#include "llviewermedia.h"
extern bool gSnapshot;      // llviewerdisplay.cpp
extern bool gCubeSnapshot;  // llviewerdisplay.cpp

// FSRenderUICap: the 2D UI is drawn into a buffer of its own, only as often as it
}

bool fs_ui_cap_active()
{
    static LLCachedControl<U32> cap(gSavedSettings, "FSRenderUICap", 0);
    if (cap == 0 || LLPipeline::RenderUIBuffer || !gViewerWindow)
    {
        return false;
    }
    // Not in mouselook: the crosshair, IFF markers and range text there move with the
    // camera every frame. Not while a progress screen is up (teleport, the fade into the world
    // after login, logout, GL restore): its bar, text and fades change every frame and mark
    // nothing dirty.
    const LLProgressView* progress = gViewerWindow->getProgressView();
    if (gSnapshot || gCubeSnapshot || gAgentCamera.cameraMouselook() || gTeleportDisplay || gRestoreGL ||
        LLAppViewer::instance()->logoutRequestSent() || (progress && progress->getVisible()))
    {
        // Drawn the stock way below: the buffer goes stale, and that draw needs the same
        // protection from views changing while drawn (see fs_ui_draw_direct)
        if (!gSnapshot && !gCubeSnapshot)
        {
            ++sFSUIStats.mBypassed;
            fs_ui_log_stats();
        }
        sFSUILastDraw = -1.0;
        LLView::sIsRectDirty = true;
        return false;
    }
    fs_ui_log_stats();
    return true;
}

void fs_render_ui_cached()
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_UI;
    // Redrawn every frame anyway: the buffer saves nothing then, so draw straight to the frame
    // as with the cap off (going through the buffer made the whole UI blink while the colour
    // picker was dragged). The buffer is stale afterwards: redraw it once the UI is idle.
    if (fs_ui_in_use())
    {
        ++sFSUIStats.mDirectInUse;
        fs_ui_draw_direct();
        return;
    }
    const U32 width = (U32)gViewerWindow->getWindowWidthRaw();
    const U32 height = (U32)gViewerWindow->getWindowHeightRaw();
    // A minimised window can be 0x0: allocate(0, 0) then "succeeds" with no framebuffer, and
    // binding that drew into the default one and logged an invalid attachment every frame
    if (!width || !height)
    {
        ++sFSUIStats.mDirectNoSize;
        fs_ui_draw_direct();
        return;
    }
    if (!sFSUIBuffer)
    {
        sFSUIBuffer = new LLRenderTarget();
    }
    bool resized = false;
    if (!sFSUIBuffer->isComplete() || sFSUIBuffer->getWidth() != width || sFSUIBuffer->getHeight() != height)
    {
        ++sFSUIStats.mAllocs;
        sFSUIBuffer->release();
        sFSUILastDraw = -1.0;   // nothing drawn into the new buffer yet
        if (!sFSUIBuffer->allocate(width, height, GL_RGBA, false) || !sFSUIBuffer->isComplete())
        {
            sFSUIBuffer->release();
            ++sFSUIStats.mDirectFailed;
            fs_ui_draw_direct(); // no buffer: draw it directly
            return;
        }
        resized = true;
    }

    const FSUIRedraw redraw = fs_ui_redraw_due(resized);
    if (redraw != FSUIRedraw::NONE)
    {
        LL_PROFILE_ZONE_NAMED_CATEGORY_UI("fs ui redraw");
        switch (redraw)
        {
            case FSUIRedraw::ALLOC: ++sFSUIStats.mRedrawAlloc; break;
            case FSUIRedraw::STALE: ++sFSUIStats.mRedrawStale; break;
            case FSUIRedraw::DIRTY: ++sFSUIStats.mRedrawDirty; break;
            default:                ++sFSUIStats.mRedrawIdle; break;
        }
        // Every draw here is of the whole UI, so the whole screen is dirty. sIsRectDirty stays
        // set during the draw: cleared, the first view to change while drawn (shown, hidden,
        // resized or deleted) replaced LLView::sDirtyRect with its own rectangle, and
        // LLView::drawChildren left out every later view outside it. The buffer then held a
        // UI with parts missing until the next redraw: the random flicker. Marks made during
        // the draw are counted instead, and leave it set for the next redraw.
        const U32 marks = gFSUIDirtyMarks;

        sFSUIBuffer->bindTarget();
        gGL.setColorMask(true, true);
        glClearColor(0.f, 0.f, 0.f, 0.f);
        {
            // The clear must reach the whole buffer: a scissor left on would keep old UI
            LLGLDisable scissor(GL_SCISSOR_TEST);
            sFSUIBuffer->clear(GL_COLOR_BUFFER_BIT);
        }
        gGL.fsSetPremultipliedAlpha(true);
        gViewerWindow->draw();
        gGL.flush();
        gGL.fsSetPremultipliedAlpha(false);
        sFSUIBuffer->flush();
        gGL.setColorMask(true, false);

        sFSUILastDraw = LLFrameTimer::getElapsedSeconds();
        LLView::sIsRectDirty = gFSUIDirtyMarks != marks;
        if (LLView::sIsRectDirty)
        {
            ++sFSUIStats.mMarkedWhileDrawn;
        }
    }

    // Over the frame: the buffer holds premultiplied colour
    LL_PROFILE_ZONE_NAMED_CATEGORY_UI("fs ui composite");
    ++sFSUIStats.mComposites;
    sFSUILastComposite = LLFrameTimer::getElapsedSeconds();
    // Over the whole window, as the UI itself is drawn: the buffer's flush restores
    // gGLViewport, which a view changing it while drawn would leave behind on the frames
    // that redraw, and only on those
    gViewerWindow->setup2DViewport();
    gUIProgram.bind();
    LLGLDisable cull(GL_CULL_FACE);
    LLGLDepthTest depth(GL_FALSE, GL_FALSE);
    LLGLEnable blend(GL_BLEND);
    gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    gGL.matrixMode(LLRender::MM_PROJECTION);
    gGL.pushMatrix();
    gGL.loadIdentity();
    gGL.matrixMode(LLRender::MM_MODELVIEW);
    gGL.pushMatrix();
    gGL.loadIdentity();
    gGL.getTexUnit(0)->bind(sFSUIBuffer);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.texCoord2f(0.f, 0.f); gGL.vertex2f(-1.f, -1.f);
    gGL.texCoord2f(1.f, 0.f); gGL.vertex2f(1.f, -1.f);
    gGL.texCoord2f(0.f, 1.f); gGL.vertex2f(-1.f, 1.f);
    gGL.texCoord2f(1.f, 1.f); gGL.vertex2f(1.f, 1.f);
    gGL.end();
    gGL.flush();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.popMatrix();
    gGL.matrixMode(LLRender::MM_PROJECTION);
    gGL.popMatrix();
    gGL.matrixMode(LLRender::MM_MODELVIEW);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gUIProgram.unbind();
