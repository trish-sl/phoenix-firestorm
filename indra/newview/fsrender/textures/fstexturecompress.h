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

#include "stdtypes.h"

// (LLImageGL::fsAdoptCompressed). Only textures of one role (LLImageGL::mFSRoles): colour (diffuse, base colour,
// FSRenderTextureCompressMetallicRoughness); not legacy normal or specular maps, which keep a value in alpha. With

    struct Stats
    {
        U32 mHeld = 0;          // textures held compressed now
        U32 mColor = 0;         // of them colour (BC1, BC3)
        U64 mHeldBytes = 0;     // what they take, all levels
        U64 mSavedBytes = 0;    // less than the same levels uncompressed
        U32 mQueued = 0;        // waiting to be encoded
        U32 mEncodes = 0;       // since login
    };
    // Main thread; walks every image at most once a second
    Stats stats();
