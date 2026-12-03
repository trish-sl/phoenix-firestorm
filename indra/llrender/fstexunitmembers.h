/**
 * @file fstexunitmembers.h
 * @brief The fork's LLTexUnit members, kept out of llrender.h. That header includes this file once, as the last
 * thing in the LLTexUnit class body, just before its closing brace. No include guard: it is only ever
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

// Included inside class LLTexUnit (llrender.h), once, at the end of the class body: no include guard.

public:
    // FSPerfDSATextureBinds (GL 4.5 only): bindFast binds with glBindTextureUnit, which needs no

    // Filter state cache for render target textures (per GL thread).

    // true when the texture took the parameters here; then the filter state cache records what was applied
    bool fsAddressModeWritable(eTextureAddressMode mode, eTextureType tex_type);
    bool fsFilteringOptionWritable(eTextureFilterOptions option, eTextureType tex_type);
    void fsRecordFilteringOption(eTextureFilterOptions option, eTextureType tex_type);

protected:
    // texture name and target bindFast last bound on this unit (0 = unknown)
