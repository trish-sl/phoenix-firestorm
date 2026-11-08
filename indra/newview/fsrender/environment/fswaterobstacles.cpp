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

#include "fsrender/environment/fswaterobstacles.h"
#include "fsrender/core/fsgpu.h"
#include "fsglstream.h"
#include <atomic>
    // FSRenderWaterRippleStats only: counts the mask's cells. solid: what the simulation treats as
    // solid; line: of those, marked by a water line strip; shallow: open cells in the shallow-water fade.
    void countTexels(const std::vector<F32>& texels, U32& solid, U32& line, U32& shallow)

    // With the render thread on, the mask goes into a pack buffer and the render thread reads and counts
    // it later, in stream order, so the main thread never waits for it (a synchronous glReadPixels waited
    // for the render thread to replay everything queued, 300 to 400 ms with the GPU behind). The counts
    // are logged on a line of their own once they are in.
    FSGPUBuffer sCountPBO;                   // main thread makes it; deleted with the stream's order kept
    S32 sCountPBORes = 0;
    std::atomic<bool> sCountPending{ false }; // a read back is queued and not counted yet
    std::atomic<bool> sCountReady{ false };   // counts below are in, not logged yet
    std::atomic<U32> sCountSolid{ 0 };
    std::atomic<U32> sCountLine{ 0 };
    std::atomic<U32> sCountShallow{ 0 };

    {
        const GLuint pbo = (GLuint)(packed & 0xffffffffu);
        const S32 res = (S32)(packed >> 32);
        countTexels(texels, solid, line, shallow);
        sCountSolid.store(solid, std::memory_order_relaxed);
        sCountLine.store(line, std::memory_order_relaxed);
        sCountShallow.store(shallow, std::memory_order_relaxed);
        sCountReady.store(true, std::memory_order_release);
        sCountPending.store(false, std::memory_order_release);
    }

    // Main thread: true with the counts when they could be read now (no render thread), otherwise queues
    // the read back (unless one is still on its way) and returns false
    bool countMask(S32 res, U32& solid, U32& line, U32& shallow)
    {
        solid = line = shallow = 0;
        if (!FSGLStream::isRecording())
        {
            static std::vector<F32> texels;
            texels.resize((size_t)res * (size_t)res * 4);
            sMask->bindTarget();
            glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
            glReadPixels(0, 0, res, res, GL_RGBA, GL_FLOAT, texels.data());
            sMask->flush();
            countTexels(texels, solid, line, shallow);
            return true;
        }
        if (sCountPending.load(std::memory_order_acquire))
        {
            return false;
        }
        const GLsizeiptr bytes = (GLsizeiptr)res * res * 4 * sizeof(F32);
        if (!sCountPBO.isAllocated() || sCountPBORes != res)
        {
            // a pixel pack target the CPU reads back
            if (!sCountPBO.allocate((size_t)bytes, FSGPU::BUFFER_COPY_DST | FSGPU::BUFFER_READBACK, nullptr, GL_STREAM_READ))
            {
                return false;
            }
            sCountPBORes = res;
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, sCountPBO.name());
        sMask->bindTarget();
        glReadPixels(0, 0, res, res, GL_RGBA, GL_FLOAT, nullptr);
        sMask->flush();
        sCountPending.store(true, std::memory_order_relaxed);
        return false;
    }

    // Main thread: logs counts a queued read back has delivered
    void logCountedMask()
    {
        if (!sCountReady.exchange(false, std::memory_order_acquire))
        {
            return;
        }
        LL_INFOS("FSWaterRipples") << "Obstacle mask cells (read back without waiting, for the last mask drawn before it): "
                                   << sCountSolid.load(std::memory_order_relaxed) << " solid ("
                                   << sCountLine.load(std::memory_order_relaxed) << " on a water line), "
                                   << sCountShallow.load(std::memory_order_relaxed) << " in shallow water" << LL_ENDL;
    }

    void releaseCountPBO()
    {
        if (sCountPBO.isAllocated())
        {
            sCountPBO.release();
            sCountPBORes = 0;
        }
    }
        const bool counted = countMask(mask_res, solid, line, shallow);
                                   << (counted ? llformat("%u cells solid (%u on a water line), %u in shallow water", solid, line, shallow)
                                               : std::string("cells counted on a later line"))
                                   << "; " << llformat("%.2f", ms) << " ms to gather and draw" << LL_ENDL;
    logCountedMask();
    releaseCountPBO();
