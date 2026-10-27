/**
 * @file fsshadermgrmembers.h
 * @brief The fork's LLShaderMgr members, kept out of llshadermgr.h. That header includes this file once, as the last
 * thing in the LLShaderMgr class body, just before its closing brace. No include guard: it is only ever
 * included there, inside the class, so it must not be included anywhere else.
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

// Included inside class LLShaderMgr (llshadermgr.h), once, at the end of the class body: no include guard.

public:
    // Parallel shader compile (FSPerfParallelShaderCompile).
    bool fsBatchShaderObject(GLenum error, GLuint ret); // loadShaderFile(): true when the object joins the open batch


    // The binary cache's index (shaderdata.llsd) is written at the end of a shader load (persistShaderCacheMetadata).
    // A program built after that (the tiled sun light's class programs, built at their first use) saved its binary
    // but stayed out of the index, so it was compiled again at every launch: seconds of a frozen first frame.
    // saveCachedProgramBinary marks the index dirty; fsPersistCacheIndexIfDirty() writes it on the disk thread once
    // nothing was saved for a few seconds. The end of a load, which wrote it, marks it clean.
    F64 mFSCacheIndexDirtySince = 0.0;          // 0 clean, else when the last binary was saved
    void fsPersistCacheIndexIfDirty();

