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
#include "fsrender/shadows/fsshadowdepthfit.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/core/fsgpu.h"
    FSGPUFence sFence;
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
