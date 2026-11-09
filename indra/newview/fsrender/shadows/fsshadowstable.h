 * @brief Keeps shadows still while the view and the sun change: sun map sizes and texel grid, projector map slots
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


    // Hands out count projector shadow maps. wanted: the best ranked of the lights drawn last frame, null past them.
    // in_view: whether a light can be seen this frame. fade: how much of each light's shadow shows; amount: its step.
    // held, set here: the light is out of view, so its map isn't drawn and nothing may sample it. idle, kept here:
    // how close a light that isn't wanted is to giving up its map, at 1.
    // A light out of view isn't drawn and so never wanted. It used to lose its map, and each turn back to it showed
    // it with no shadow at all, fading in over a second. It keeps the map until another light has waited a second for one.
    template <typename LIGHT, typename IN_VIEW>
    void updateSlots(LIGHT* lights, float* fade, bool* held, float* idle, const LIGHT* wanted, int count, float amount,
                     const IN_VIEW& in_view)
    {
        auto among = [count](const LIGHT& light, const LIGHT* list)
        {
            for (int i = 0; i < count; ++i)
            {
                if (list[i] == light)
                {
                    return true;
                }
            }
            return false;
        };
        // the best ranked light without a map, or count
        auto waiting = [&]()
        {
            int i = 0;
            while (i < count && (!wanted[i] || among(wanted[i], lights)))
            {
                ++i;
            }
            return i;
        };
        for (int i = 0; i < count; ++i)
        {
            held[i] = false;
            if (lights[i])
            {
                if (among(lights[i], wanted))
                {
                    idle[i] = 0.f;
                    fade[i] = fade[i] + amount < 1.f ? fade[i] + amount : 1.f;
                    continue;
                }
                if (!in_view(lights[i]))
                {
                    idle[i] = waiting() == count ? 0.f : idle[i] + amount;
                    if (idle[i] < 1.f)
                    {
                        held[i] = true;
                        continue;
                    }
                    fade[i] = 0.f; // nobody sees it go
                }
                else if (idle[i] < 1.f)
                {
                    idle[i] += 0.3f; // it may have come into view just now, and is ranked with this frame's lights
                    continue;
                }
                else
                {
                    fade[i] = fade[i] > amount ? fade[i] - amount : 0.f;
                }
                if (fade[i] > 0.f)
                {
                    continue;
                }
            }
            const int next = waiting();
            lights[i] = next < count ? wanted[next] : LIGHT();
            fade[i] = 0.f;
            idle[i] = 0.f;
        }
    }
