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

#include "fsrender/lighting/fsprobeblend.h"
// The radiance pass must see the new irradiance, even while the main view is
// fading from the old coefficients. Restore the displayed blend after each face.
bool FSProbeBlend::beginRadianceCapture(LLReflectionMapManager& mgr, LLReflectionMap* probe)
{
    {
        return false;
    }
    return true;
}

void FSProbeBlend::endRadianceCapture(LLReflectionMapManager& mgr, LLReflectionMap* probe)
{
    {
    }
}

        if (b.mProbe.isNull() || b.mIndex < 0 || b.mProbe->mCubeIndex != b.mIndex)
        {
            return false;
        }
        // Slot zero is reserved for the default sky probe; it is not assigned through
        // assignCubeIndex and therefore has no entry in mSlotOwner.
        if (b.mIndex == 0)
        {
            return b.mProbe == mgr.mDefaultProbe;
        }
        return (size_t)b.mIndex < mgr.mSlotOwner.size() && mgr.mSlotOwner[b.mIndex] == b.mProbe.get();
