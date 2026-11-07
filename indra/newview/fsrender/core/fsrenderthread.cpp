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

#include "fsrender/core/fsrenderthread.h"
        // the new name runs after the upload. Each thread has its own gGL.
        // With the PBO upload ring (FSPerfTextureUploadPBO) the texture worker
        // doesn't use its context for most textures: it stages the pixels in
        // the ring and the main thread records the upload from there
        // (LLImageGL::fsPrepareUpload), so the driver lock the contexts share
        // is no longer held by uploads while the render thread waits for it.
        // Without the workers, every upload is copied into the stream (or the
        // ring) inside the frame.
