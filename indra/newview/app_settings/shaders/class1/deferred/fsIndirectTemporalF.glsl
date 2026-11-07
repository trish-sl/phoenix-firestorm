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

// FSRenderTemporalFilter: the motion vectors (RG16F, last frame's UV - this frame's), where they were made
// this frame: a moving avatar or vehicle finds its own history instead of what stood behind it
uniform sampler2D fs_ind_motion;
uniform int fs_ind_use_motion;
uniform vec2 fs_ind_prev_jitter;            // last frame's jitter less this frame's, in texture coordinates (FSR)
            // (the object moved on its own); its depth then isn't known, so this frame's stands in for the test below
            float fs_prev_z = -prev_view.z;
            if (fs_ind_use_motion != 0)
            {
                // nearest texel: a filtered read blends an edge's vector with the background's
                ivec2 msize = textureSize(fs_ind_motion, 0);
                {
                    prev_tc = by_motion;
                    fs_prev_z = z;
                }
            }
            prev_tc += fs_ind_prev_jitter;  // this frame's jitter off, last frame's grid on
