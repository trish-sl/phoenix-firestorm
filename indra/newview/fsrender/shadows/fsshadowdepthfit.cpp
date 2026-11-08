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

#include "fsrender/shadows/fsshadowdepthfit.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/core/fsgpu.h"
    constexpr S32 BLOCK = 16;               // texels per side one output texel covers (FS_FIT_BLOCK in the shader)
    FSGPUFence sFence;
    F32 sResult[2] = { 0.f, 0.f };   // nearest, farthest: the RG32F texel as it is stored
    FSGPUBuffer sPBO;               // main thread; the GL thread reads it by the name gl_poll is given
    // The read back buffer mapped for good (OpenGL 4.4), so the result is read from memory once the fence has passed.
    // glGetBufferSubData waited on the AMD driver's own worker threads, up to 8 s at a time when they were busy,
    // although the GPU had long finished the copy. Main thread; sPBO is the fallback without it.
        sFence.signal();
        if (!sFence.pending())
        if (!sFence.pending())
        // A failed wait counts as done: the read below then waits for the copy itself
        if (!sFence.done())
        sFence.reset();
        sPBO.release();
        if (sMapBuffer)
        {
            // recorded after every gl_poll that reads through the map; deleting it unmaps it
            glDeleteBuffers(1, &sMapBuffer);
        fsDrawScreenTriangle(screen_triangle);
        if (!sLevels.empty() || sPBO.isAllocated() || sHave)
    // Not for snapshots either: getRange() doesn't use the fit in them, and their size made the levels
    // reallocate twice a snapshot (a live preview takes several), each with framebuffer and error checks
    // that wait for the render thread
    if (gCubeSnapshot || gSnapshot || !screen_triangle || !depth_target.getDepth() || !programs_ready())

    LLGLDepthTest depth(GL_FALSE, GL_FALSE);
    LLGLDisable blend(GL_BLEND);
    // target is still bound, so glReadPixels reads it. In the texture's own format (RG, float): read
    // as RGBA it needs a format conversion, which a driver may do outside the plain asynchronous copy
    // path, by waiting for the GPU to finish all the work before it (a GPU left idle shows up in the
    // "shadow depth fit" GPU zone: 1.5 to 2.5 ms on an AMD RX 7900 XTX, 0.14 ms on NVIDIA).
        glReadPixels(0, 0, 1, 1, GL_RG, GL_FLOAT, nullptr);
