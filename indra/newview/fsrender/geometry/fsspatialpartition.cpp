/**
 * @file fsspatialpartition.cpp
 * @brief The fork's spatial group code: static shadow cache change notes and the alpha re-sort check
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

#include "llviewerprecompiledheaders.h"

#include "fsrender/geometry/fsspatialpartition.h"

#include "lldrawable.h"
#include "llface.h"
#include "llspatialpartition.h"
#include "llviewerregion.h"
#include "llvertexbuffer.h"
#include "pipeline.h"
#include "fsrender/budget/fslighterwhilemoving.h"

#include <algorithm>
#include <vector>

// FSPerfShadowStaticCache: report static geometry changes (agent space extents) to the
void fs_note_static_shadow_change(LLSpatialGroup* group, const LLVector4a* extents, bool no_depth_change,
                                  bool lod_only, const LLDrawable* who, FSShadowCacheOffenders::EKind kind)
    LLSpatialPartition* part = group->getSpatialPartition();
const LLDrawable* fs_group_culprit(LLSpatialGroup* group, FSShadowCacheOffenders::EKind& kind)
bool fs_group_lod_only(LLSpatialGroup* group)
        return false;
    }
    bool any = false;
    bool all_lod = true;
bool fs_extents_close(const LLVector4a* before, const LLVector4a* after)
bool fs_group_moves_vertices(LLSpatialGroup* group)

FSGroupRebuildNote::FSGroupRebuildNote(LLSpatialGroup* group) : mGroup(group)
{
    fs_geom_dirty = group->hasState(LLSpatialGroup::GEOM_DIRTY);
    if (fs_geom_dirty)
    {
        fs_before[0] = group->getObjectExtents()[0];
        fs_before[1] = group->getObjectExtents()[1];
        fs_moves = fs_group_moves_vertices(group);
        fs_lod_only = fs_group_lod_only(group);
        if (gPipeline.mFSShadowCacheInUse)
        {
            fs_who = fs_group_culprit(group, fs_kind);
        }
    }
}

void FSGroupRebuildNote::after()
{
    if (fs_geom_dirty)
    {
        LLVector4a fs_changed[2] = { mGroup->getObjectExtents()[0], mGroup->getObjectExtents()[1] };
        // FSPerfShadowStaticCacheStable: no vertex moved, and the bounds are the same
        // FSPerfShadowStaticCacheFilter: a rebuild with no drawable of the group changed only re-batches the same
        // triangles after drawables joined or left the group, which were noted as they did (moving objects'
        // bridges aren't drawn into the cache): its bounds may have changed, its static depth has not
        const bool fs_no_depth_change = (!fs_moves && !fs_before[0].equals3(fs_before[1]) &&
                                         fs_before[0].equals3(fs_changed[0]) && fs_before[1].equals3(fs_changed[1])) ||
                                        (fs_kind == FSShadowCacheOffenders::KIND_REGROUPED && FSShadowCacheOffenders::filterEnabled());
        if (!fs_before[0].equals3(fs_before[1]))    // a group never built has empty extents
        {
            fs_changed[0].setMin(fs_before[0], fs_changed[0]);
            fs_changed[1].setMax(fs_before[1], fs_changed[1]);
        }
        // FSRenderMovingShadowCache: detail changes only, with about the same bounds before and after
        fs_lod_only = fs_lod_only && !fs_before[0].equals3(fs_before[1]) && fs_extents_close(fs_before, mGroup->getObjectExtents());
        fs_note_static_shadow_change(mGroup, fs_changed, fs_no_depth_change, fs_lod_only, fs_who, fs_kind);
    }
}

void fs_note_mesh_rebuild(LLSpatialGroup* group)
{
    if (group->hasState(LLSpatialGroup::MESH_DIRTY))
    {
        const LLDrawable* fs_who = gPipeline.mFSShadowCacheInUse ? fs_group_culprit(group, fs_kind) : nullptr;
        fs_note_static_shadow_change(group, group->getObjectExtents(), !fs_group_moves_vertices(group), false, fs_who, fs_kind); // FSPerfShadowStaticCacheStable
    }
}

// Check whether a distance re-sort of the group's blended alpha faces would keep the current
// draw order. rebuildGeom sorts the alpha faces by LLFace::mDistance (farthest first) and lays them out in
// that order in the alpha vertex buffers, and the alpha pool draws the PASS_ALPHA draw infos in vector
// order. So the current draw order is (buffer order in PASS_ALPHA, geometry index in the buffer), and a
// rebuild would only reproduce it if the current face distances are already non-increasing in that order.
// The distances are worked out here for this camera, as LLDrawable::updateDistance would: LLFace::mDistance
// is only refreshed by the rebuild this check skips, so testing it froze the order while orbiting.
bool fs_alpha_sort_order_unchanged(LLSpatialGroup* group, const LLCamera& camera)
{
    const LLVector3& cam_origin = camera.getOrigin();
    const LLVector3 cam_at = camera.getAtAxis();

    LLSpatialGroup::draw_map_t::const_iterator alpha_it = group->mDrawMap.find(LLRenderPass::PASS_ALPHA);
    if (alpha_it == group->mDrawMap.end())
    {
        return true;
    }

    // vertex buffers used by blended alpha draw infos, with their draw order
    std::vector<std::pair<LLVertexBuffer*, U32> > buffers;
    for (const LLPointer<LLDrawInfo>& info : alpha_it->second)
    {
        LLVertexBuffer* vb = info->mVertexBuffer.get();
        bool found = false;
        for (const auto& entry : buffers)
        {
            if (entry.first == vb)
            {
                found = true;
                break;
            }
        }
        if (!found)
        {
            buffers.emplace_back(vb, (U32)buffers.size());
        }
    }
    std::sort(buffers.begin(), buffers.end());

    struct FaceOrder
    {
        U32 mBuffer;
        U32 mGeomIndex;
        F32 mDistance;
        bool operator<(const FaceOrder& rhs) const
        {
            return mBuffer != rhs.mBuffer ? mBuffer < rhs.mBuffer : mGeomIndex < rhs.mGeomIndex;
        }
    };
    std::vector<FaceOrder> faces;

        LLDrawable* drawablep = (LLDrawable*)(*it)->getDrawable();
        if (!drawablep || drawablep->isDead())
        {
            continue;
        }
        for (S32 i = 0; i < drawablep->getNumFaces(); ++i)
        {
            LLFace* facep = drawablep->getFace(i);
            if (!facep || !facep->getVertexBuffer() || facep->isState(LLFace::RIGGED))
            {
                continue;
            }
            std::vector<std::pair<LLVertexBuffer*, U32> >::const_iterator buf_it =
                std::lower_bound(buffers.begin(), buffers.end(), std::make_pair(facep->getVertexBuffer(), (U32)0));
            if (buf_it == buffers.end() || buf_it->first != facep->getVertexBuffer())
            {
                continue;
            }
            LLVector4a box;
            box.setSub(facep->mExtents[1], facep->mExtents[0]);
            box.mul(0.25f);
            LLVector3 v = facep->mCenterLocal - cam_origin;
            for (U32 j = 0; j < 3; j++)
            {
                v.mV[j] -= box[j] * cam_at.mV[j];
            }
            faces.push_back({ buf_it->second, facep->getGeomIndex(), v * cam_at });
        }
    }

    std::sort(faces.begin(), faces.end());
    for (size_t i = 1; i < faces.size(); ++i)
    {
        if (faces[i].mDistance > faces[i - 1].mDistance)
        {
            return false;
        }
    }
    return true;
}
