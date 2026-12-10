/**
 * @file fssceneimpostors.cpp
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

#include "llviewerprecompiledheaders.h"

#include "fsrender/geometry/fssceneimpostors.h"

#include "fsrender/core/pipeline_internal.h" // set_current_projection, addDeferredAttachments, the pipeline's includes
#include "fsrender/core/fsframedata.h"
#include "fsrender/core/fsrenderlifecycle.h"
#include "fsreversez.h"

#include "lldrawpool.h"
#include "llrendertarget.h"
#include "llspatialpartition.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerregion.h"
#include "llviewershadermgr.h"
#include "llviewerwindow.h"

#include <algorithm>
#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace
{
    // A card is kept while it is wanted; one not drawn for this long is freed
    constexpr U32 FS_SI_UNUSED_FRAMES = 300;
    // Resolution of a card, in pixels on each side
    constexpr U32 FS_SI_MIN_RES = 32;
    constexpr U32 FS_SI_MAX_RES = 256;
    // The first card of a group is made again this long after it, for the textures that were still loading
    constexpr F32 FS_SI_FIRST_REFRESH = 4.f;

    struct Entry
    {
        LLPointer<LLSpatialGroup> mGroup;
        std::unique_ptr<LLRenderTarget> mTarget;
        LLVector3 mDir;             // unit direction from the camera to the group's centre when made
        F32 mDistance = 0.f;        // and the distance
        F32 mRadius = 0.f;          // the card's half size (the group's bounding sphere)
        F32 mDepthA = 0.f;          // the capture's depth row (impostorF.glsl's fs_imp_depth.xy)
        F32 mDepthB = 0.f;
        U64 mSignature = 0;         // the draw map it was made from
        F32 mMadeAt = 0.f;          // gFrameTimeSeconds
        U32 mCaptures = 0;
        U32 mWantedFrame = 0;       // the last frame the main view drew it or asked for it
        U32 mDrawnFrame = 0;        // the frame it is in the draw list for
        bool mValid = false;
    };

    struct Want
    {
        LLPointer<LLSpatialGroup> mGroup;
        F32 mPriority;
    };

    std::unordered_map<LLSpatialGroup*, std::unique_ptr<Entry>> sEntries;
    std::vector<Entry*> sDrawList;              // this frame's cards, in postSort's order
    U32 sDrawListFrame = 0;
    std::vector<Want> sWanted;                  // groups the last main view wanted a card made for
    std::unordered_set<LLSpatialGroup*> sWantedSet;

    // The passes the G-buffer pools draw from a group's draw map. A group with anything else (blended alpha,
    // fullbright, emissive legacy materials, glow, invisible water exclusion, rigged) keeps its geometry: those are
    // drawn after the lighting or need what the card does not carry.
    bool fs_si_pass_allowed(U32 pass)
    {
        switch (pass)
        {
        case LLRenderPass::PASS_SIMPLE:
        case LLRenderPass::PASS_SHINY:
        case LLRenderPass::PASS_BUMP:
        case LLRenderPass::PASS_MATERIAL:
        case LLRenderPass::PASS_MATERIAL_ALPHA_MASK:
        case LLRenderPass::PASS_SPECMAP:
        case LLRenderPass::PASS_SPECMAP_MASK:
        case LLRenderPass::PASS_NORMMAP:
        case LLRenderPass::PASS_NORMMAP_MASK:
        case LLRenderPass::PASS_NORMSPEC:
        case LLRenderPass::PASS_NORMSPEC_MASK:
        case LLRenderPass::PASS_ALPHA_MASK:
        case LLRenderPass::PASS_GLTF_PBR:
        case LLRenderPass::PASS_GLTF_PBR_ALPHA_MASK:
            return true;
        default:
            return false;
        }
    }

    // The draw map's shape, and whether every pass in it is one the card can stand in for. Any rebuild of the
    // group's geometry gives new draw infos, so a card made from an older map is not used.
    bool fs_si_signature(LLSpatialGroup* group, U64& signature)
    {
        U64 sig = 1469598103934665603ULL;
        bool any = false;
        for (LLSpatialGroup::draw_map_t::const_iterator it = group->mDrawMap.begin(); it != group->mDrawMap.end(); ++it)
        {
            if (it->second.empty())
            {
                continue;
            }
            if (!fs_si_pass_allowed(it->first))
            {
                return false;
            }
            any = true;
            sig = (sig ^ (U64)it->first) * 1099511628211ULL;
            for (const LLPointer<LLDrawInfo>& info : it->second)
            {
                sig = (sig ^ (U64)(uintptr_t)info.get()) * 1099511628211ULL;
                sig = (sig ^ (U64)info->mCount) * 1099511628211ULL;
            }
        }
        signature = sig;
        return any;
    }

    U32 fs_si_resolution(F32 pixels, U32 current)
    {
        pixels = llclamp(pixels, (F32)FS_SI_MIN_RES, (F32)FS_SI_MAX_RES);
        if (current && (F32)current >= pixels * 0.85f && (F32)current <= pixels * 1.6f)
        {
            return current;
        }
        const U32 up = nhpo2((U32)ceilf(pixels));
        return llclamp((up > FS_SI_MIN_RES && (F32)(up / 2) >= pixels * 0.85f) ? up / 2 : up, FS_SI_MIN_RES, FS_SI_MAX_RES);
    }

    void fs_si_release(Entry& entry)
    {
        if (entry.mTarget)
        {
            entry.mTarget->release();
            entry.mTarget.reset();
        }
        entry.mValid = false;
    }

    void fs_si_want(LLSpatialGroup* group, F32 priority)
    {
        if (sWantedSet.insert(group).second)
        {
            sWanted.push_back({ LLPointer<LLSpatialGroup>(group), priority });
        }
    }

    // Renders the group alone into the entry's G-buffer from the viewer camera's position, as generateImpostor does
    // an avatar: its draw infos only, through the same deferred pools, so the materials are the scene's own
    bool fs_si_capture(Entry& entry, LLSpatialGroup* group, const LLVector3& centre, F32 radius, const U64 signature)
    {
        LLPipeline& pipe = gPipeline;
        LLViewerCamera* viewer_camera = LLViewerCamera::getInstance();
        const LLVector3 origin = viewer_camera->getOrigin();
        LLVector3 to_centre = centre - origin;
        const F32 distance = to_centre.normalize();
        if (distance <= radius * 1.5f)
        {
            return false;
        }

        // pixels on screen across the card now, and a target that size
        const F32 pixels_per_radian = (F32)gViewerWindow->getWindowHeightRaw() / llmax(viewer_camera->getView(), 0.01f);
        const F32 half_angle = atanf(radius / distance);
        const U32 current = entry.mTarget && entry.mTarget->isComplete() ? entry.mTarget->getWidth() : 0;
        const U32 res = fs_si_resolution(2.f * half_angle * pixels_per_radian, current);
        if (!entry.mTarget)
        {
            entry.mTarget = std::make_unique<LLRenderTarget>();
        }
        LLRenderTarget& target = *entry.mTarget;
        if (!target.isComplete())
        {
            if (!target.allocate(res, res, GL_RGBA, true) || !addDeferredAttachments(target, true))
            {
                fs_si_release(entry);
                return false;
            }
        }
        else if (res != target.getWidth())
        {
            target.resize(res, res);
        }

        static LLCullResult result;
        result.clear();
        pipe.grabReferences(result);

        pipe.pushRenderTypeMask();
        // everything but the volumes: the group's draw map is all that is pushed, this keeps the face pools out
        pipe.clearRenderTypeMask(
            LLPipeline::RENDER_TYPE_SKY,
            LLPipeline::RENDER_TYPE_WL_SKY,
            LLPipeline::RENDER_TYPE_TERRAIN,
            LLPipeline::RENDER_TYPE_GRASS,
            LLPipeline::RENDER_TYPE_AVATAR,
            LLPipeline::RENDER_TYPE_CONTROL_AV,
            LLPipeline::RENDER_TYPE_TREE,
            LLPipeline::RENDER_TYPE_VOIDWATER,
            LLPipeline::RENDER_TYPE_WATER,
            LLPipeline::RENDER_TYPE_ALPHA_PRE_WATER,
            LLPipeline::RENDER_TYPE_PASS_GRASS,
            LLPipeline::RENDER_TYPE_HUD,
            LLPipeline::RENDER_TYPE_PARTICLES,
            LLPipeline::RENDER_TYPE_CLOUDS,
            LLPipeline::RENDER_TYPE_HUD_PARTICLES,
            LLPipeline::END_RENDER_TYPES);

        const S32 occlusion = LLPipeline::sUseOcclusion;
        LLPipeline::sUseOcclusion = 0;
        LLPipeline::sReflectionRender = false;
        LLPipeline::sShadowRender = true;
        LLPipeline::sImpostorRender = true;

        result.pushVisibleGroup(group);
        pipe.stateSort(*viewer_camera, result);

        LLCamera camera = *viewer_camera;
        camera.lookAt(origin, centre, viewer_camera->getUpAxis());

        // a square frustum just around the group's bounding sphere, near and far planes hugging it for the depth
        const F32 fov = half_angle * 2.f * RAD_TO_DEG;
        const F32 near_clip = llmax(distance - radius * 1.05f, 0.5f);
        const F32 far_clip = distance + radius * 1.05f;
        const glm::mat4 persp = glm::perspective(glm::radians(fov), 1.f, near_clip, far_clip);

        gGL.matrixMode(LLRender::MM_PROJECTION);
        gGL.pushMatrix();
        set_current_projection(persp);
        gGL.loadMatrix(glm::value_ptr(persp));
        const glm::mat4 depth_proj = FSReverseZ::depthProjection(persp);

        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.pushMatrix();
        F32 ogl_mat[16];
        camera.getOpenGLTransform(ogl_mat);
        const glm::mat4 mat = glm::make_mat4((GLfloat*)OGL_TO_CFR_ROTATION) * glm::make_mat4(ogl_mat);
        gGL.loadMatrix(glm::value_ptr(mat));
        set_current_modelview(mat);

        glClearColor(0.f, 0.f, 0.f, 0.f);
        gGL.setColorMask(true, true);
        target.bindTarget();
        target.clear();
        pipe.renderGeomDeferred(camera);
        target.flush();

        LLPipeline::sUseOcclusion = occlusion;
        LLPipeline::sReflectionRender = false;
        LLPipeline::sImpostorRender = false;
        LLPipeline::sShadowRender = false;
        pipe.popRenderTypeMask();

        gGL.matrixMode(LLRender::MM_PROJECTION);
        gGL.popMatrix();
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.popMatrix();

        LLVertexBuffer::unbind();
        LLGLState::checkStates();

        entry.mDir = to_centre;
        entry.mDistance = distance;
        entry.mRadius = radius;
        entry.mDepthA = depth_proj[2][2];
        entry.mDepthB = depth_proj[3][2];
        entry.mSignature = signature;
        entry.mMadeAt = gFrameTimeSeconds;
        ++entry.mCaptures;
        entry.mValid = true;
        return true;
    }

    FSRenderLifecycle::Registration sLifecycle("FSSceneImpostors", nullptr, &FSSceneImpostors::releaseAll);
}

bool FSSceneImpostors::enabled()
{
    static LLCachedControl<bool> scene_impostors(gSavedSettings, "FSRenderSceneImpostors", false);
    return scene_impostors && LLPipeline::sRenderDeferred;
}

bool FSSceneImpostors::replaces(LLSpatialGroup* group, LLCamera& camera)
{
    if (!enabled() || !FSFrameData::isMainView(gPipeline, camera) || LLViewerCamera::sCurCameraID != LLViewerCamera::CAMERA_WORLD)
    {
        return false;
    }

    const U32 frame = LLFrameTimer::getFrameCount();
    if (sDrawListFrame != frame)
    {
        sDrawList.clear();
        sDrawListFrame = frame;
    }

    LLSpatialPartition* part = group->getSpatialPartition();
    if (!part || part->isBridge() || part->mPartitionType != LLViewerRegion::PARTITION_VOLUME)
    {
        return false;
    }
    if (group->hasState(LLSpatialGroup::GEOM_DIRTY | LLSpatialGroup::MESH_DIRTY | LLSpatialGroup::NEW_DRAWINFO |
                        LLSpatialGroup::ALPHA_DIRTY | LLSpatialGroup::IMAGE_DIRTY))
    {
        return false;
    }

    // the nearest point of the group's objects must be past the distance
    static LLCachedControl<F32> min_distance(gSavedSettings, "FSRenderSceneImpostorDistance", 256.f);
    const LLVector4a* ext = group->getObjectExtents();
    LLVector4a eye;
    eye.load3(camera.getOrigin().mV);
    LLVector4a nearest;
    nearest.setMax(ext[0], eye);
    nearest.setMin(nearest, ext[1]);
    nearest.sub(eye);
    const F32 near_dist = nearest.getLength3().getF32();
    if (near_dist < llmax((F32)min_distance, 32.f))
    {
        return false;
    }

    const LLVector4a* bounds = group->getObjectBounds();
    const F32 radius = bounds[1].getLength3().getF32();
    LLVector3 centre(bounds[0].getF32ptr());
    LLVector3 to_centre = centre - camera.getOrigin();
    const F32 distance = to_centre.normalize();
    // a card turns with the camera around its centre: only for groups small on screen
    if (radius < 0.25f || radius > distance * 0.3f || radius > 256.f)
    {
        return false;
    }

    U64 signature = 0;
    if (!fs_si_signature(group, signature))
    {
        return false;
    }

    // larger on screen first
    const F32 priority = radius / distance;

    auto found = sEntries.find(group);
    Entry* entry = found != sEntries.end() ? found->second.get() : nullptr;
    if (!entry || !entry->mValid || entry->mSignature != signature || !entry->mTarget || !entry->mTarget->isComplete())
    {
        if (entry)
        {
            entry->mValid = entry->mValid && entry->mSignature == signature;
            entry->mWantedFrame = frame;
        }
        fs_si_want(group, priority);
        return false;
    }

    static LLCachedControl<F32> angle_deg(gSavedSettings, "FSRenderSceneImpostorAngle", 2.f);
    static LLCachedControl<F32> refresh(gSavedSettings, "FSRenderSceneImpostorRefresh", 30.f);
    const F32 angle = llclamp((F32)angle_deg, 0.25f, 15.f) * DEG_TO_RAD;
    const F32 cos_turn = to_centre * entry->mDir;
    const F32 ratio = distance / llmax(entry->mDistance, 0.01f);
    const F32 age = gFrameTimeSeconds - entry->mMadeAt;

    const bool stale = cos_turn < cosf(angle) || ratio < 0.9f || ratio > 1.1f ||
                       (entry->mCaptures == 1 && age > FS_SI_FIRST_REFRESH) || (refresh > 0.f && age > (F32)refresh);
    // past twice the turn, or a quarter nearer or further, the card no longer stands in for the group
    const bool usable = cos_turn >= cosf(llmin(angle * 2.f, F_PI_BY_TWO)) && ratio >= 0.8f && ratio <= 1.25f;

    entry->mWantedFrame = frame;
    if (stale)
    {
        fs_si_want(group, priority);
    }
    if (!usable)
    {
        return false;
    }
    if (entry->mDrawnFrame != frame)
    {
        entry->mDrawnFrame = frame;
        sDrawList.push_back(entry);
    }
    return true;
}

void FSSceneImpostors::update()
{
    if (!enabled())
    {
        if (!sEntries.empty())
        {
            releaseAll();
        }
        sWanted.clear();
        sWantedSet.clear();
        return;
    }

    LL_PROFILE_ZONE_SCOPED_CATEGORY_PIPELINE;
    LL_PROFILE_GPU_ZONE("FS scene impostors");

    const U32 frame = LLFrameTimer::getFrameCount();

    // groups gone, or not wanted for a while
    for (auto it = sEntries.begin(); it != sEntries.end();)
    {
        Entry& entry = *it->second;
        if (entry.mGroup.isNull() || entry.mGroup->isDead() || frame - entry.mWantedFrame > FS_SI_UNUSED_FRAMES)
        {
            fs_si_release(entry);
            it = sEntries.erase(it);
        }
        else
        {
            ++it;
        }
    }

    if (sWanted.empty())
    {
        return;
    }

    static LLCachedControl<U32> max_cards(gSavedSettings, "FSRenderSceneImpostorMax", 128);
    static LLCachedControl<U32> per_frame(gSavedSettings, "FSRenderSceneImpostorUpdates", 2);
    const size_t cap = llclamp((U32)max_cards, 8U, 1024U);
    U32 budget = llclamp((U32)per_frame, 1U, 16U);

    std::sort(sWanted.begin(), sWanted.end(), [](const Want& a, const Want& b) { return a.mPriority > b.mPriority; });

    const LLVector3 origin = LLViewerCamera::getInstance()->getOrigin();
    for (const Want& want : sWanted)
    {
        if (budget == 0)
        {
            break;
        }
        LLSpatialGroup* group = want.mGroup.get();
        if (!group || group->isDead() || group->hasState(LLSpatialGroup::GEOM_DIRTY | LLSpatialGroup::MESH_DIRTY |
                                                         LLSpatialGroup::NEW_DRAWINFO | LLSpatialGroup::ALPHA_DIRTY |
                                                         LLSpatialGroup::IMAGE_DIRTY))
        {
            continue;
        }
        U64 signature = 0;
        if (!fs_si_signature(group, signature))
        {
            continue;
        }

        auto found = sEntries.find(group);
        if (found == sEntries.end())
        {
            if (sEntries.size() >= cap)
            {
                // the card wanted longest ago makes room, if it was not wanted this frame or the last
                auto oldest = sEntries.end();
                for (auto it = sEntries.begin(); it != sEntries.end(); ++it)
                {
                    if (oldest == sEntries.end() || it->second->mWantedFrame < oldest->second->mWantedFrame)
                    {
                        oldest = it;
                    }
                }
                if (oldest == sEntries.end() || frame - oldest->second->mWantedFrame < 2)
                {
                    break;
                }
                fs_si_release(*oldest->second);
                sEntries.erase(oldest);
            }
            std::unique_ptr<Entry> created = std::make_unique<Entry>();
            created->mGroup = group;
            created->mWantedFrame = frame;
            found = sEntries.emplace(group, std::move(created)).first;
        }

        const LLVector4a* bounds = group->getObjectBounds();
        const F32 radius = bounds[1].getLength3().getF32();
        const LLVector3 centre(bounds[0].getF32ptr());
        if ((centre - origin).length() <= radius * 1.5f)
        {
            continue;
        }
        if (fs_si_capture(*found->second, group, centre, radius, signature))
        {
            --budget;
        }
    }

    sWanted.clear();
    sWantedSet.clear();
}

void FSSceneImpostors::render(LLCamera& camera)
{
    if (sDrawList.empty() || sDrawListFrame != LLFrameTimer::getFrameCount() || !enabled() ||
        !FSFrameData::isMainView(gPipeline, camera))
    {
        return;
    }

    LLGLSLShader& shader = gDeferredImpostorProgram;
    if (!shader.isComplete())
    {
        return;
    }

    LL_PROFILE_ZONE_SCOPED_CATEGORY_PIPELINE;
    LL_PROFILE_GPU_ZONE("FS scene impostor cards");

    static LLStaticHashedString s_depth_map("fs_impostor_depth");
    static LLStaticHashedString s_imp_depth("fs_imp_depth");
    static LLStaticHashedString s_keep("fs_imp_keep_gbuffer");
    static LLStaticHashedString s_fade("fs_impostor_fade");

    const S32 specular_channel = shader.enableTexture(LLViewerShaderMgr::SPECULAR_MAP);
    const S32 normal_channel = shader.enableTexture(LLViewerShaderMgr::NORMAL_MAP);
    const S32 diffuse_channel = shader.enableTexture(LLViewerShaderMgr::DIFFUSE_MAP);
    shader.bind();
    shader.setMinimumAlpha(0.01f);

    const S32 depth_unit = shader.mActiveTextureChannels;
    const bool have_depth_unit = depth_unit < llmin(gGLManager.mNumTextureImageUnits, (S32)LL_NUM_TEXTURE_LAYERS) &&
                                 shader.getUniformLocation(s_imp_depth) >= 0 && shader.getUniformLocation(s_keep) >= 0;
    if (have_depth_unit && specular_channel > -1 && normal_channel > -1)
    {
        shader.uniform1i(s_depth_map, depth_unit);
        shader.uniform1f(s_keep, 1.f);
        shader.uniform1f(s_fade, 0.f);

        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.loadMatrix(gGLModelView);
        gGLLastMatrix = NULL;

        LLGLDepthTest depth(GL_TRUE, GL_TRUE);
        LLGLDisable blend(GL_BLEND);
        LLGLDisable cull(GL_CULL_FACE);

        LLViewerCamera* viewer_camera = LLViewerCamera::getInstance();
        const LLVector3 origin = viewer_camera->getOrigin();
        const LLVector3 up_axis = viewer_camera->getUpAxis();
        gGL.color4f(1.f, 1.f, 1.f, 1.f);

        for (Entry* entry : sDrawList)
        {
            if (!entry->mValid || !entry->mTarget || !entry->mTarget->isComplete() || entry->mGroup.isNull() ||
                entry->mGroup->isDead() || entry->mTarget->getNumTextures() < 3 || !entry->mTarget->getDepth())
            {
                continue;
            }
            LLRenderTarget& target = *entry->mTarget;
            const LLVector3 pos(entry->mGroup->getObjectBounds()[0].getF32ptr());
            LLVector3 at = pos - origin;
            at.normalize();
            LLVector3 left = up_axis % at;
            left.normalize();
            LLVector3 up = at % left;
            left *= entry->mRadius;
            up *= entry->mRadius;

            gGL.getTexUnit(diffuse_channel)->bind(&target);
            target.bindTexture(1, specular_channel, LLTexUnit::TFO_POINT);
            target.bindTexture(2, normal_channel, LLTexUnit::TFO_POINT);
            gGL.getTexUnit(depth_unit)->bindManual(LLTexUnit::TT_TEXTURE, target.getDepth());
            // the depth offsets reach as far as the group's radius (avatars keep impostorF.glsl's 4 m)
            shader.uniform4f(s_imp_depth, entry->mDepthA, entry->mDepthB, entry->mDistance, llmax(entry->mRadius, 1.01f));

            gGL.begin(LLRender::TRIANGLES);
            {
                gGL.texCoord2f(0.f, 0.f);
                gGL.vertex3fv((pos + left - up).mV);
                gGL.texCoord2f(1.f, 0.f);
                gGL.vertex3fv((pos - left - up).mV);
                gGL.texCoord2f(1.f, 1.f);
                gGL.vertex3fv((pos - left + up).mV);

                gGL.texCoord2f(0.f, 0.f);
                gGL.vertex3fv((pos + left - up).mV);
                gGL.texCoord2f(1.f, 1.f);
                gGL.vertex3fv((pos - left + up).mV);
                gGL.texCoord2f(0.f, 1.f);
                gGL.vertex3fv((pos + left + up).mV);
            }
            gGL.end();
            gGL.flush();
        }

        shader.uniform1f(s_keep, 0.f);
        shader.uniform4f(s_imp_depth, 0.f, 0.f, 0.f, 0.f);
        gGL.getTexUnit(depth_unit)->unbind(LLTexUnit::TT_TEXTURE);
    }

    shader.disableTexture(LLViewerShaderMgr::NORMAL_MAP);
    shader.disableTexture(LLViewerShaderMgr::SPECULAR_MAP);
    shader.disableTexture(LLViewerShaderMgr::DIFFUSE_MAP);
    shader.unbind();
    LLVertexBuffer::unbind();
}

void FSSceneImpostors::releaseAll()
{
    for (auto& it : sEntries)
    {
        fs_si_release(*it.second);
    }
    sEntries.clear();
    sDrawList.clear();
    sWanted.clear();
    sWantedSet.clear();
}
