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

// the probes when it is switched); irradiance: two 9 x 3 targets of its own. Only probes that already
// frame anyway). The irradiance waits for the radiance and both start to blend together. One probe's
// radiance blends at a time (two for irradiance): a refresh that completes while another blends ends
// that blend at once. A blend is dropped, leaving the new maps, when the probe loses its slot, the cube
    // Temporarily expose the new irradiance while capturing the probe's radiance.
    static bool beginRadianceCapture(LLReflectionMapManager& mgr, LLReflectionMap* probe);
    static void endRadianceCapture(LLReflectionMapManager& mgr, LLReflectionMap* probe);
    // frees the programs and the irradiance targets
