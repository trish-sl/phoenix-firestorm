/**
 * @file fsmotionobjects.cpp
 * @brief FSRenderMotionVectorsObjects: the motion of moving objects and avatars over the camera motion.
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

// After the camera motion (fsmotionvectors.cpp, same frame point, later order), every draw of the main view's
// opaque G-buffer passes that moved since the last frame is drawn again into the motion target
// (fsMotionObjectsV/F.glsl), writing its own motion where it is the visible surface:
//  - draws with a model matrix (active drawables: moving objects, vehicles, attachments) whose matrix changed;
//  - rigged draws whose palette was rebuilt (MatrixPaletteCache::mFSBuildSerial: joints moved) or whose
//    model matrix changed, skinned with this frame's palette and last frame's.
// Last frame's state is kept here per model matrix (the drawable's, by address) and per avatar and skin, for
// the draws seen in the last frame; a draw seen for the first time keeps the camera motion for a frame.
// The draws come from the cull result's render maps, so it doesn't matter whether the G-buffer drew them the
// stock way, with skin-once, the palette buffer or the GPU-driven multi-draws: this program doesn't ask for
// object skinning (LLGLSLShader::mFeatures), so none of those paths touch its draws.
// Not covered yet: the system avatar body (LLDrawPoolAvatar), trees and grass, flexible prims (their vertices
// are rebuilt on the CPU), particles and blended alpha (not in the depth).

#include "llviewerprecompiledheaders.h"

#include "fsrender/gbuffer/fsmotionvectors.h"

#include "fsrender/core/fsframedata.h"
#include "fsrender/core/fsframehooks.h"
#include "fsrender/core/fsrenderlifecycle.h"

#include "lldrawpool.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llspatialpartition.h"
#include "llviewercontrol.h"
#include "llviewershadermgr.h"
#include "llvoavatar.h"
#include "pipeline.h"

#include "glm/gtc/type_ptr.hpp"

#include <cstring>
#include <unordered_map>

namespace
{
    // The opaque G-buffer pass types; each one's rigged type is the next
    const U32 OPAQUE_TYPES[] = {
        LLRenderPass::PASS_SIMPLE,
        LLRenderPass::PASS_FULLBRIGHT,
        LLRenderPass::PASS_FULLBRIGHT_SHINY,
        LLRenderPass::PASS_SHINY,
        LLRenderPass::PASS_BUMP,
        LLRenderPass::PASS_MATERIAL,
        LLRenderPass::PASS_MATERIAL_ALPHA_MASK,
        LLRenderPass::PASS_MATERIAL_ALPHA_EMISSIVE,
        LLRenderPass::PASS_SPECMAP,
        LLRenderPass::PASS_SPECMAP_MASK,
        LLRenderPass::PASS_SPECMAP_EMISSIVE,
        LLRenderPass::PASS_NORMMAP,
        LLRenderPass::PASS_NORMMAP_MASK,
        LLRenderPass::PASS_NORMMAP_EMISSIVE,
        LLRenderPass::PASS_NORMSPEC,
        LLRenderPass::PASS_NORMSPEC_MASK,
        LLRenderPass::PASS_NORMSPEC_EMISSIVE,
        LLRenderPass::PASS_ALPHA_MASK,
        LLRenderPass::PASS_FULLBRIGHT_ALPHA_MASK,
        LLRenderPass::PASS_GLTF_PBR,
        LLRenderPass::PASS_GLTF_PBR_ALPHA_MASK,
    };

    struct Program
    {
        LLGLSLShader mShader;
        bool mTried = false;
        GLint mLocPalette = -1;
        GLint mLocPrevPalette = -1;
        GLint mLocPaletteSize = -1;
        GLint mLocSkinOrigin = -1;
        GLint mLocPrevSkinOrigin = -1;
    };
    Program sStatic;
    Program sRigged;

    LLStaticHashedString sModelView("fs_mvo_modelview");
    LLStaticHashedString sPrevModelView("fs_mvo_prev_modelview");
    LLStaticHashedString sDepthProj("fs_mvo_depth_proj");
    LLStaticHashedString sProj("fs_mvo_proj");
    LLStaticHashedString sEyeToPrevClip("fs_mvo_eye_to_prev_clip");
    LLStaticHashedString sInvDepthProj("fs_mvo_inv_depth_proj");
    LLStaticHashedString sSize("fs_mvo_size");

    // ---- last frame's state ----
    struct ModelState
    {
        glm::mat4 mCur{ 1.f };
        glm::mat4 mPrev{ 1.f };
        U32 mFrame = 0;         // FSFrameData::mFrame of mCur
        bool mHasPrev = false;  // mPrev is the last frame's
    };
    std::unordered_map<const LLMatrix4*, ModelState> sModels;

    // By the avatar's id, not its address: a new avatar can be allocated where one that left was
    struct SkinKey
    {
        LLUUID mAvatar;
        U64 mHash;
        bool operator==(const SkinKey& o) const { return mAvatar == o.mAvatar && mHash == o.mHash; }
    };
    struct SkinKeyHash
    {
        size_t operator()(const SkinKey& k) const
        {
            return (size_t)k.mAvatar.getDigest64() ^ (size_t)(k.mHash * 0x9E3779B97F4A7C15ull);
        }
    };

    // Model matrices are kept by address (an LLDrawInfo names no stable id): a new object at
    // the address of one deleted the frame before would get its history. A move this long in one frame is taken for
    // that (or a teleport of the object) and gets no motion: the camera's stands.
    constexpr F32 MAX_FRAME_MOVE = 20.f;    // metres
    struct SkinState
    {
        std::vector<F32> mCur;      // 12 floats a joint, as uploaded (MatrixPaletteCache::mGLMp)
        std::vector<F32> mPrev;
        LLVector3 mCurOrigin;
        LLVector3 mPrevOrigin;
        U32 mCurSerial = 0;
        U32 mPrevSerial = 0;
        U32 mFrame = 0;
        bool mHasPrev = false;
    };
    std::unordered_map<SkinKey, SkinState, SkinKeyHash> sSkins;

    bool enabled()
    {
        static LLCachedControl<bool> on(gSavedSettings, "FSRenderMotionVectorsObjects", true);
        return on;
    }

    void reset_program(Program& prog)
    {
        prog.mShader.unload();
        prog.mTried = false;
        prog.mLocPalette = prog.mLocPrevPalette = prog.mLocPaletteSize = -1;
        prog.mLocSkinOrigin = prog.mLocPrevSkinOrigin = -1;
    }

    void unload_programs()
    {
        reset_program(sStatic);
        reset_program(sRigged);
    }

    void release_gl()
    {
        unload_programs();
        sModels.clear();
        sSkins.clear();
    }

    // Built on first use, after each shader load: the global defines (REVERSE_Z) are those of the G-buffer
    bool ensure(Program& prog, bool rigged)
    {
        if (prog.mTried)
        {
            return prog.mShader.isComplete();
        }
        prog.mTried = true;
        LLGLSLShader& shader = prog.mShader;
        shader.mName = rigged ? "FS Motion Vectors Rigged" : "FS Motion Vectors Objects";
        shader.mShaderFiles.clear();
        shader.clearPermutations();
        shader.mShaderFiles.push_back(std::make_pair("deferred/fsMotionObjectsV.glsl", GL_VERTEX_SHADER));
        shader.mShaderFiles.push_back(std::make_pair("deferred/fsMotionObjectsF.glsl", GL_FRAGMENT_SHADER));
        if (rigged)
        {
            shader.addPermutation("FS_MVO_RIGGED", "1");
        }
        shader.mShaderLevel = LLViewerShaderMgr::instance()->getShaderLevel(LLViewerShaderMgr::SHADER_DEFERRED);
        if (!shader.createShader())
        {
            LL_WARNS("ShaderLoading") << shader.mName << " failed to build, "
                                      << (rigged ? "avatars keep" : "moving objects keep") << " the camera motion" << LL_ENDL;
            shader.unload();
            return false;
        }
        if (rigged)
        {
            prog.mLocPalette = glGetUniformLocation(shader.mProgramObject, "fs_mvo_palette");
            prog.mLocPrevPalette = glGetUniformLocation(shader.mProgramObject, "fs_mvo_prev_palette");
            prog.mLocPaletteSize = glGetUniformLocation(shader.mProgramObject, "fs_mvo_palette_size");
            prog.mLocSkinOrigin = glGetUniformLocation(shader.mProgramObject, "fs_mvo_skin_origin");
            prog.mLocPrevSkinOrigin = glGetUniformLocation(shader.mProgramObject, "fs_mvo_prev_skin_origin");
        }
        return true;
    }

    // This frame's and last frame's matrix of a model matrix; the first visit of a frame moves it on
    const ModelState& visit_model(const LLMatrix4* m, U32 frame)
    {
        ModelState& s = sModels[m];
        if (s.mFrame != frame)
        {
            s.mHasPrev = s.mFrame != 0 && s.mFrame + 1 == frame;
            s.mPrev = s.mCur;
            s.mCur = glm::make_mat4((const F32*)m->mMatrix);
            s.mFrame = frame;
            if (s.mHasPrev && glm::length(glm::vec3(s.mCur[3]) - glm::vec3(s.mPrev[3])) > MAX_FRAME_MOVE)
            {
                s.mHasPrev = false;
            }
        }
        return s;
    }

    bool model_moved(const ModelState& s)
    {
        return s.mHasPrev && std::memcmp(&s.mCur, &s.mPrev, sizeof(glm::mat4)) != 0;
    }

    // As visit_model, for a skin's palette (built this frame by the G-buffer's draws)
    const SkinState* visit_skin(LLVOAvatar* avatar, const LLMeshSkinInfo* skin, U32 frame)
    {
        const LLVOAvatar::MatrixPaletteCache& mpc = avatar->updateSkinInfoMatrixPalette(skin);
        const size_t count = mpc.mMatrixPalette.size();
        if (count == 0 || mpc.mGLMp.size() < count * 12)
        {
            return nullptr;
        }
        SkinState& s = sSkins[SkinKey{ avatar->getID(), skin->mHash }];
        if (s.mFrame != frame)
        {
            s.mHasPrev = s.mFrame != 0 && s.mFrame + 1 == frame;
            s.mPrev.swap(s.mCur);
            s.mPrevOrigin = s.mCurOrigin;
            s.mPrevSerial = s.mCurSerial;
            s.mCur.assign(mpc.mGLMp.begin(), mpc.mGLMp.begin() + count * 12);
            s.mCurOrigin = mpc.mSkinOrigin;
            s.mCurSerial = mpc.mFSBuildSerial;
            s.mFrame = frame;
            if (s.mPrev.size() != s.mCur.size())
            {
                s.mHasPrev = false;
            }
        }
        return &s;
    }

    // Drops what wasn't seen in the last two frames, now and then
    void prune(U32 frame)
    {
        if ((frame & 127) != 0)
        {
            return;
        }
        for (auto it = sModels.begin(); it != sModels.end();)
        {
            it = (it->second.mFrame + 2 < frame) ? sModels.erase(it) : std::next(it);
        }
        for (auto it = sSkins.begin(); it != sSkins.end();)
        {
            it = (it->second.mFrame + 2 < frame) ? sSkins.erase(it) : std::next(it);
        }
    }

    void set_common(LLGLSLShader& shader, const FSMotionVectors::Matrices& mx, LLRenderTarget& gbuffer)
    {
        shader.uniformMatrix4fv(sDepthProj, 1, GL_FALSE, glm::value_ptr(mx.mDepthProj));
        shader.uniformMatrix4fv(sProj, 1, GL_FALSE, glm::value_ptr(mx.mProj));
        shader.uniformMatrix4fv(sEyeToPrevClip, 1, GL_FALSE, glm::value_ptr(mx.mEyeToPrevClip));
        shader.uniformMatrix4fv(sInvDepthProj, 1, GL_FALSE, glm::value_ptr(mx.mInvDepthProj));
        shader.uniform2f(sSize, (F32)gbuffer.getWidth(), (F32)gbuffer.getHeight());
        shader.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &gbuffer, true, LLTexUnit::TFO_POINT);
    }

    // model null: the draw's vertices are in agent space (view alone)
    void set_model(LLGLSLShader& shader, const FSMotionVectors::Matrices& mx, const ModelState* model)
    {
        const glm::mat4 cur = model ? mx.mView * model->mCur : mx.mView;
        const glm::mat4 prev = model ? mx.mView * (model->mHasPrev ? model->mPrev : model->mCur) : mx.mView;
        shader.uniformMatrix4fv(sModelView, 1, GL_FALSE, glm::value_ptr(cur));
        shader.uniformMatrix4fv(sPrevModelView, 1, GL_FALSE, glm::value_ptr(prev));
    }

    void draw(LLDrawInfo& params)
    {
        params.mVertexBuffer->setBuffer();
        params.mVertexBuffer->drawRange(LLRender::TRIANGLES, params.mStart, params.mEnd, params.mCount, params.mOffset);
    }

    void draw_objects(LLPipeline& pipe, const FSMotionVectors::Matrices& mx, LLRenderTarget& gbuffer, U32 frame)
    {
        LLGLSLShader& shader = sStatic.mShader;
        shader.bind();
        set_common(shader, mx, gbuffer);
        const LLMatrix4* last_matrix = nullptr;
        for (U32 type : OPAQUE_TYPES)
        {
            auto* end = pipe.endRenderMap(type);
            for (LLCullResult::drawinfo_iterator i = pipe.beginRenderMap(type); i != end;)
            {
                LLDrawInfo* params = *i;
                LLCullResult::increment_iterator(i, end);
                if (!params || !params->mCount || !params->mVertexBuffer || !params->mModelMatrix)
                {
                    continue;   // no model matrix: static, its vertices are where they were
                }
                const ModelState& model = visit_model(params->mModelMatrix, frame);
                if (!model_moved(model))
                {
                    continue;
                }
                if (params->mModelMatrix != last_matrix)
                {
                    last_matrix = params->mModelMatrix;
                    set_model(shader, mx, &model);
                }
                draw(*params);
            }
        }
        shader.unbindTexture(LLShaderMgr::DEFERRED_DEPTH);
    }

    void draw_rigged(LLPipeline& pipe, const FSMotionVectors::Matrices& mx, LLRenderTarget& gbuffer, U32 frame)
    {
        LLGLSLShader& shader = sRigged.mShader;
        shader.bind();
        set_common(shader, mx, gbuffer);
        bool have_matrix = false;
        const LLMatrix4* last_matrix = nullptr;
        const SkinState* last_skin = nullptr;
        for (U32 type : OPAQUE_TYPES)
        {
            const U32 rigged_type = type + 1;
            auto* end = pipe.endRenderMap(rigged_type);
            for (LLCullResult::drawinfo_iterator i = pipe.beginRenderMap(rigged_type); i != end;)
            {
                LLDrawInfo* params = *i;
                LLCullResult::increment_iterator(i, end);
                if (!params || !params->mCount || !params->mVertexBuffer || params->mAvatar.isNull() || params->mSkinInfo.isNull())
                {
                    continue;
                }
                const SkinState* skin = visit_skin(params->mAvatar.get(), params->mSkinInfo.get(), frame);
                if (!skin || !skin->mHasPrev)
                {
                    continue;
                }
                const ModelState* model = params->mModelMatrix ? &visit_model(params->mModelMatrix, frame) : nullptr;
                if (skin->mCurSerial == skin->mPrevSerial && (!model || !model_moved(*model)))
                {
                    continue;   // nothing moved: the camera motion is right
                }
                if (!have_matrix || params->mModelMatrix != last_matrix)
                {
                    have_matrix = true;
                    last_matrix = params->mModelMatrix;
                    set_model(shader, mx, model);
                }
                if (skin != last_skin)
                {
                    last_skin = skin;
                    const GLsizei count = (GLsizei)(skin->mCur.size() / 12);
                    glUniformMatrix3x4fv(sRigged.mLocPalette, count, GL_FALSE, skin->mCur.data());
                    glUniformMatrix3x4fv(sRigged.mLocPrevPalette, count, GL_FALSE, skin->mPrev.data());
                    glUniform1i(sRigged.mLocPaletteSize, count);
                    glUniform3fv(sRigged.mLocSkinOrigin, 1, skin->mCurOrigin.mV);
                    glUniform3fv(sRigged.mLocPrevSkinOrigin, 1, skin->mPrevOrigin.mV);
                }
                draw(*params);
            }
        }
        shader.unbindTexture(LLShaderMgr::DEFERRED_DEPTH);
    }

    // AfterGBuffer, after the camera motion
    void make(FSFrameHookContext& ctx)
    {
        LLRenderTarget* motion = FSMotionVectors::current();
        if (!motion || !enabled())
        {
            return;
        }
        const FSMotionVectors::Matrices& mx = FSMotionVectors::matrices();
        if (!mx.mValid)
        {
            return;     // no last frame: everything stays zero
        }
        const bool have_static = ensure(sStatic, false);
        const bool have_rigged = ensure(sRigged, true);
        if (!have_static && !have_rigged)
        {
            return;
        }
        LLPipeline& pipe = ctx.mPipe;
        LLRenderTarget& gbuffer = pipe.mRT->deferredScreen;
        const U32 frame = FSFrameData::get().mFrame;

        motion->bindTarget();
        {
            LLGLDepthTest depth(GL_FALSE, GL_FALSE);
            LLGLDisable cull(GL_CULL_FACE);
            LLGLDisable blend(GL_BLEND);
            if (have_static)
            {
                draw_objects(pipe, mx, gbuffer, frame);
            }
            if (have_rigged)
            {
                draw_rigged(pipe, mx, gbuffer, frame);
            }
            LLGLSLShader::unbind();
        }
        motion->flush();
        prune(frame);
    }

    LLTrace::BlockTimerStatHandle FTM_FS_MOTION_OBJECTS("FS Motion Vectors Objects");
    FSFrameHooks::Registration sMake(FSFramePoint::AfterGBuffer, 10, "FS Motion Vectors Objects", FTM_FS_MOTION_OBJECTS, &make);
    FSRenderLifecycle::Registration sLifecycle("FSMotionObjects", &unload_programs, &release_gl);
}
