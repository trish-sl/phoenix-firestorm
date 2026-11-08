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

//    vertex at the same index in each) and one 16 bit index buffer. Chunks are 256 MB (128 MB on cards
//    under 12 GB, 64 MB under 8 GB) big and never resized or moved; a group grows by adding one. A buffer too big for a chunk gets a
    FSGDDRangeAllocator mVerts;     // in vertices
    FSGDDRangeAllocator mIndices;   // in indices
    // Once a frame, main thread: FSPerfGeometryStore, the chunk size, FSPerfGeometryStoreVerify.
    // Moves on with every release, and when chunks are sealed or all deleted: while it hasn't, every slice
    // handed out is still its buffer's, where it was (the GPU-driven build cache relies on this)
    U32 releases();
