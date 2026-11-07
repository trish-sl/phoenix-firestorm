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

// The radiance pass of a refresh takes the G-buffer of its own irradiance pass a few frames earlier without the
// scene check (up to 5 s old), so a refresh draws the opaque scene for six faces instead of twelve even where
// something always moves; a refresh after a sky or sun change, of a
// When fewer than FSPerfProbeRelightMinHitRate of the faces of kept probes were relit in the last 30 s (up to 120 s
// when there were few), all but one probe's storage is freed (for 60 s, doubling to 10 min while it stays useless):
// the one left serves the radiance half of every refresh, and no scene check is made. Needs glCopyImageSubData
