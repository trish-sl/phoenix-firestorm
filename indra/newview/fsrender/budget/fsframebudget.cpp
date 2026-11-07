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

    F64 sLowerSince = -1.0;
    F64 sRaiseSince = -1.0;
    F64 sCPUBoundSince = -1.0;

    // Whether lowering a knob can save anything with the settings as they are. One that can't would take its
    // ladder steps for nothing, and every step waits for the averages to settle, so recovery came slower.
    bool knob_useful(FSBudgetKnob knob)
    {
        switch (knob)
        {
        case FSBudgetKnob::SpotVolumetricSteps:
        // Lower: too slow, and the GPU alone is what can't keep up
        sLowerSince = want_lower ? (sLowerSince < 0.0 ? now : sLowerSince) : -1.0;
            {
                sRaiseHoldoff = llmin(sRaiseHoldoff * 2.0, MAX_RAISE_HOLDOFF); // the last raise didn't hold
            }
        sRaiseSince = headroom ? (sRaiseSince < 0.0 ? now : sRaiseSince) : -1.0;
        sCPUBoundSince = !gpu_bound ? (sCPUBoundSince < 0.0 ? now : sCPUBoundSince) : -1.0;
