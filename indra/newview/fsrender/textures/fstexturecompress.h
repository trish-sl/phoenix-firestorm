/**
 * @file fstexturecompress.h
 * @brief FSRenderTextureCompress: colour textures encoded on the GPU as BC1 or BC3 after they load.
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

#ifndef FS_TEXTURECOMPRESS_H
#define FS_TEXTURECOMPRESS_H

// Every texture that gets new pixels (LLImageGL::sFSNewTexture) is queued; a few a frame (at AfterPresent) are
// encoded by fsBCEncodeC.glsl into a fresh BC texture, level by level, which then replaces the image's GL texture
// (LLImageGL::fsAdoptCompressed). Only textures of one role (LLImageGL::mFSRoles): colour (diffuse, base colour,
// emissive), PBR normal maps (BC5, FSRenderTextureCompressNormals) or PBR metallic-roughness maps (BC1, linear,
// FSRenderTextureCompressMetallicRoughness); not legacy normal or specular maps, which keep a value in alpha. With
// mips, 8 bits a channel, at least FSRenderTextureCompressMinSize on each side. RGB: BC1 (an eighth of the memory
// the driver gives it as RGBA8); RGBA: BC3 (a quarter). Any later upload makes the texture uncompressed again,
// and it is queued again.
namespace FSTextureCompress
{
    bool enabled();
}

#endif // FS_TEXTURECOMPRESS_H
