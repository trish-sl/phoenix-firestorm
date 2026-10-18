/**
 * @file fsreflectionmapmembers.h
 * @brief The fork's LLReflectionMap members, kept out of llreflectionmap.h. That header includes this file once, as the last
 * thing in the LLReflectionMap class body, just before its closing brace. No include guard: it is only ever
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

// Included inside class LLReflectionMap (llreflectionmap.h), once, at the end of the class body: no include guard.

public:
    // True if this probe's influence volume completely swallows other's, to the point where
    // other cannot change any pixel this one already covers. Stricter than plain containment
    // for sphere volumes (see the implementation).
    bool eclipses(const LLReflectionMap* other, F32 margin) const;

    // Refresh origin and radius from the viewer object this probe is attached to, if any.
    void syncToViewerObject();

    // True if this probe has moved or resized enough that its neighbor list may be stale.
    bool neighborsAreStale() const;

    // Parts of doOcclusion, defined in fsreflectionmap.cpp
    // out of the frustum: not occluded, no query (true: doOcclusion returns)
    bool fsSkipOcclusionOutOfFrustum(bool in_frustum);
    // FSRenderThread: whether the previous query's result is available, without a read that waits for it
    void fsCheckOcclusionAvailable(GLuint& result, bool& fs_ready, GLuint& fs_result, bool& do_query);
    // cull only once every result for a while has said occluded
    void fsApplyOcclusionResult(GLuint result);
    // a result pending too many frames is from an old view: discard it
    void fsDiscardStaleOcclusion();

    // automatic probe completely covered by a manual probe
    bool mInsideManualProbe = false;

    // influence volume the neighbor list was built against
    LLVector4a mNeighborOrigin;
    F32 mNeighborRadius = -1.f;

    // Probe culling stability
    U8 mOccludedResults = 0;
    bool mDiscardOcclusionResult = false;
    bool mInView = false;
    S32 mRetainedCubeIndex = -1;
    bool mRetainedComplete = false;
    bool mOrphaned = false;
    F32 mOrphanTime = 0.f;
    LLVector4a mGroupCenter;


    // Irradiance kept across refreshes (FSPerfProbeReuseIrradiance): when its last irradiance
