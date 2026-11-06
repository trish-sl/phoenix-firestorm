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

// rotated for the channel whose removal leaves the other two closest to a line (that channel on its own 8-bit line,
// the other two on a 7-bit line, 4 levels each), both fitted the same way. The rotations keep a channel that varies unlike the others (metallic
    // start from the covariance's longest row: already pointing along the colours' spread. Not the row of the most
    // varying channel: a channel varying on its own (red ramp, green and blue moving together) has no covariance
    // with the others, and an axis started on it stays on it however often it is multiplied, though the pair
    // together varies more
    vec3 r0 = vec3(xx, xy, xz);
    vec3 r1 = vec3(xy, yy, yz);
    vec3 r2 = vec3(xz, yz, zz);
    float l0 = dot(r0, r0);
    float l1 = dot(r1, r1);
    float l2 = dot(r2, r2);
    vec3 axis = l0 >= l1 && l0 >= l2 ? r0 : (l1 >= l2 ? r1 : r2);
    // mode 5 with the channel whose removal leaves the two others closest to a line on their own: the pair shares
    // indices, the lone channel has its own. Each pair's error off its best line is the smaller eigenvalue of its
    // 2 x 2 covariance. Picking the channel furthest off mode 6's line chose wrong where one channel varied alone
    // and pulled that line onto itself (a roughness ramp beside occlusion and metallic that move together).
    float cxx = 0.0, cxy = 0.0, cxz = 0.0, cyy = 0.0, cyz = 0.0, czz = 0.0;
        cxx += d.x * d.x;
        cxy += d.x * d.y;
        cxz += d.x * d.z;
        cyy += d.y * d.y;
        cyz += d.y * d.z;
        czz += d.z * d.z;
    }
    // pair (g, b) for red alone, (r, b) for green, (r, g) for blue
    vec3 pa = vec3(cyy, cxx, cxx);
    vec3 pc = vec3(czz, czz, cyy);
    vec3 pb = vec3(cyz, cxz, cxy);
    vec3 pair_err = 0.5 * (pa + pc) - sqrt(0.25 * (pa - pc) * (pa - pc) + pb * pb);
    int ch = pair_err.r <= pair_err.g && pair_err.r <= pair_err.b ? 0 : (pair_err.g <= pair_err.b ? 1 : 2);
