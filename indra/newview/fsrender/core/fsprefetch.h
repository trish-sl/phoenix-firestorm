/**
 * @file fsprefetch.h
 * @brief Starts loading an object into the processor caches
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, Trish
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

#ifndef FS_PREFETCH_H
#define FS_PREFETCH_H

#include "llsimdmath.h" // the SSE intrinsics, sse2neon on ARM

// The scene is a web of objects all over the heap: a loop over groups or drawables waits for memory at nearly every
// one. Called for an object a few steps ahead of the loop, this has it on its way by the time the loop gets there.
// Reads nothing itself: any address will do, a null or dead one costs nothing.
template <size_t BYTES>
inline void fsPrefetch(const void* object)
{
    for (size_t i = 0; i < BYTES; i += 64)
    {
        _mm_prefetch((const char*)object + i, _MM_HINT_T0);
    }
}

#endif // FS_PREFETCH_H
