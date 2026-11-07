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

#include "linden_common.h"


        // Main thread while recording: whether n objects of target can be made now without
        // waiting. When not, a refill (growing as call's) is queued so they can be shortly after.
        static bool reserve(GLenum target, GLsizei n)
        {
            takeIncoming();
            std::vector<GLuint>& pool = sPools[target];
            if (pool.size() >= (size_t)n)
            {
                return true;
            }
            bool& queued = sRefillQueued[target];
            if (!queued)
            {
                GLsizei& next_batch = sBatches.emplace(target, 64).first->second;
                const GLsizei batch = std::max<GLsizei>(n, next_batch);
                next_batch = std::min<GLsizei>(next_batch * 2, OBJECT_BATCH_MAX);
                queued = true;
                FSGLStream::recordCall(&refill, ((U64)target << 32) | (U64)(U32)batch);
            }
            return false;
        }
    }

    bool reserveTextures(U32 target, U32 count)
    {
        {
            return true;
        }
        return Custom<FSGL_ID_glCreateTextures>::reserve((GLenum)target, (GLsizei)count);
    }

    bool reserveTextures(U32, U32) { return true; }
    bool peekQueryResult(U32, U64&) { return false; }
