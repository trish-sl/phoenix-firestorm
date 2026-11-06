/**
 * @file pipeline_avataronly.cpp
 * @brief Rendering pipeline: avatar shadow distance and avatar-only rendering. Split from pipeline.cpp.
 *
 * $LicenseInfo:firstyear=2005&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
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
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */


#include "llviewerprecompiledheaders.h"

#include "fsrender/core/pipeline_internal.h"

// </FS:Ansariel>
// Avatars and animesh past FSRenderAvatarShadowDistance from the camera cast no shadow
//static
bool LLPipeline::isBeyondAvatarShadowDistance(const LLVOAvatar* avatar)
{
    static LLCachedControl<F32> avatar_shadow_distance(gSavedSettings, "FSRenderAvatarShadowDistance", 0.f);
    const F32 max_dist = avatar_shadow_distance;
    if (fsShadowSkipsAvatar(avatar))
    {
        return true;
    }
    if (max_dist <= 0.f || !avatar || avatar->isSelf())
    {
        return false;
    }
}

// FSRenderAvatarShadowCascades: other avatars and animesh, with their rigged attachments, cast only
// into the nearest sun cascades. Each cascade draws every rigged mesh again, so in a crowd the far
// cascades were most of the avatars' shadow cost, for shadows a few texels across. Checked where the
// cascade is known: the avatar's own shadow draw, every rigged draw (LLRenderPass::uploadMatrixPalette)
// and the single pass shadow recording. Your own avatar always casts.
//static
bool LLPipeline::fsShadowSkipsAvatar(const LLVOAvatar* avatar)
{
    if (!sShadowRender || gCubeSnapshot || !avatar || gPipeline.mFSSunShadowCascade < 0 || avatar->isSelf())
    {
        return false;
    }
    static LLCachedControl<U32> cascades(gSavedSettings, "FSRenderAvatarShadowCascades", 4);
    return gPipeline.mFSSunShadowCascade >= (S32)cascades;
}

void fs_check_avatar_only_session()
void fs_end_avatar_only_session(bool restore)
    static LLStaticHashedString s_exposure("exposure");
    static LLCachedControl<F32> exposure(gSavedSettings, "RenderExposure", 1.f);
        fsDrawScreenTriangle(mScreenTriangleVB);
        fsDrawScreenTriangle(mScreenTriangleVB);
