/**
 * @file fssceneimpostors.h
 * @brief Impostors for the far parts of the scene (FSRenderSceneImpostors)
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

#ifndef FS_SCENEIMPOSTORS_H
#define FS_SCENEIMPOSTORS_H

class LLCamera;
class LLSpatialGroup;

// Scene impostors: the far parts of the scene drawn as cards, the way far avatars are.
//
// The unit is a static octree group (LLSpatialGroup of a region's volume partition): the prims and meshes the
// region keeps together in one node, drawn from that node's own draw map. A group whose nearest point is past
// FSRenderSceneImpostorDistance, small on screen, opaque (only G-buffer passes, no blended alpha, fullbright,
// glow or rigged ones) and not being rebuilt, is rendered once from the camera into its own small G-buffer
// (albedo, specular/ORM, normal with its material flags, emissive, depth), and from then on the main view
// skips the group's draw infos and puts the card in the G-buffer in their place. The card carries every pixel's
// depth, so it is lit by the sun, local lights, shadows, probes and haze like the geometry was, and intersects
// the terrain and other cards correctly.
//
// A card is made again when the camera's direction to it has turned more than FSRenderSceneImpostorAngle
// (parallax), when its distance has changed by a tenth, when its group's geometry changed, a few seconds after it
// was first made (textures still loading) and every FSRenderSceneImpostorRefresh seconds. At most
// FSRenderSceneImpostorUpdates are made per frame, nearest and largest first; until a group has a card it is
// drawn as geometry. Cards not wanted for a few seconds are freed, and at most FSRenderSceneImpostorMax are kept.
// Shadow maps, reflection probes, mirrors and snapshots of other cameras still draw the geometry.
namespace FSSceneImpostors
{
    bool enabled();

    // postSort's render map loop, the main view only: true when this group is drawn by its card this frame (its
    // draw infos are then not pushed). Records the groups that want a card made.
    bool replaces(LLSpatialGroup* group, LLCamera& camera);

    // Before the main view's state sort, next to the avatar impostors (llviewerdisplay.cpp): makes the cards
    // the last frame asked for, frees those no longer wanted. Saves and restores the matrices it changes.
    void update();

    // In the main view's G-buffer pass, after the opaque pools: draws this frame's cards.
    void render(LLCamera& camera);

    // Frees every card (setting off, GL release)
    void releaseAll();
}

#endif // FS_SCENEIMPOSTORS_H
