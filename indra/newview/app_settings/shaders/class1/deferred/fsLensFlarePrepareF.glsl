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

// Every pixel of the lens effects pass took the same light records, the same exposure and worked
// out the same positions and strengths from them. This pass does that once, into an 8 x 2 float
// target the lens effects pass reads in place of the selected lights (fsLensFlareSelectF):
    }
    // Twice: first only the lights within the easing's reach (still or barely moving, the same light for certain),
    // then the rest by the wide search. In one pass a brighter new light ranked first took a still lamp's slot from
    // under it, and the lamp started over at a tenth of its strength.
    for (int pass = 0; pass < 2; ++pass)
    {
        float reach = pass == 0 ? fs_flare_history.z : max(fs_flare_match, fs_flare_history.z);
        for (int i = 0; i < KEEP; ++i)
            if (cur[i].w <= 0.0 || match[i] >= 0)
                continue;
            }
            float best = reach;
            vec3 cur_colour = texelFetch(bloomMap, ivec2(i, 1), 0).rgb;
            for (int j = 0; j < KEEP; ++j)
            {
                float d = distance(cur[i].xy, prev[j].xy);
                // the wide search only between lights of about the same colour (each scaled to its brightest channel)
                bool same_colour = pass == 0 || distance(cur_colour, texelFetch(sceneMap, ivec2(j, 1), 0).rgb) < 0.5;
                if (prev[j].w > 0.0 && !used[j] && d < best && same_colour)
                {
                    best = d;
                    match[i] = j;
                }
            }
            if (match[i] >= 0)
            {
                used[match[i]] = true;
