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
//  - the classic avatar body (LLViewerJointMesh::drawShape): its draws and palettes are recorded while the
//    main view's G-buffer draws them (noteAvatarPalette, noteAvatarDraw) and drawn again with last frame's
//    palette of the same mesh. Its palettes hold the view, so last frame's lands in last frame's eye space.
//  - blended draws (the culled alpha groups' PASS_ALPHA and PASS_ALPHA_RIGGED lists: hair, sheer clothing, blended
//    leaves) that moved, last: not in the depth, so where their diffuse alpha is at least half and they aren't
//    behind the G-buffer's surface (FS_MVO_ALPHA).
// Not covered yet: trees and grass, flexible prims (their vertices are rebuilt on the CPU), the classic
// skirt's wind, particles.

#include "llviewerprecompiledheaders.h"

#include "fsrender/gbuffer/fsmotionvectors.h"

#include "fsrender/core/fsframedata.h"
#include "fsrender/core/fsframehooks.h"
#include "fsrender/core/fsrenderlifecycle.h"

#include "lldrawpool.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llskinningutil.h"
#include "llspatialpartition.h"
#include "llvertexbuffer.h"
#include "llviewercontrol.h"
#include "llviewershadermgr.h"
#include "llviewertexture.h"
#include "llvoavatar.h"
#include "llfetchedgltfmaterial.h"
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
        GLint mLocPaletteSize = -1;
        GLint mLocSkinOrigin = -1;
        GLint mLocPrevSkinOrigin = -1;
        GLint mLocAvatar = -1;
        GLint mLocAvatarPrev = -1;
        GLint mLocPrevProj = -1;
    };
    enum Kind { KIND_STATIC, KIND_RIGGED, KIND_AVATAR, KIND_ALPHA_STATIC, KIND_ALPHA_RIGGED };
    Program sStatic;
    Program sRigged;
    Program sAvatar;
    Program sAlphaStatic;   // blended draws (FS_MVO_ALPHA): their diffuse alpha instead of the depth match
    Program sAlphaRigged;

    // The rigged programs' two palettes: one uniform buffer, written again (orphaned) for each skin drawn
    constexpr GLuint PALETTE_BINDING = 12;  // past LLGLSLShader's UB_* blocks (0 to 4), below the fork's (13 to 15)
    GLuint sPaletteBuffer = 0;
    std::vector<F32> sPaletteScratch;

    void upload_palettes(const std::vector<F32>& cur, const std::vector<F32>& prev)
    {
        const size_t joint_floats = 12;
        const size_t max_joints = (size_t)LLSkinningUtil::getMaxJointCount();
        const size_t half = max_joints * joint_floats;
        sPaletteScratch.assign(half * 2, 0.f);
        std::copy(cur.begin(), cur.begin() + llmin(cur.size(), half), sPaletteScratch.begin());
        std::copy(prev.begin(), prev.begin() + llmin(prev.size(), half), sPaletteScratch.begin() + half);
        if (!sPaletteBuffer)
        {
            glGenBuffers(1, &sPaletteBuffer);
        }
        glBindBuffer(GL_UNIFORM_BUFFER, sPaletteBuffer);
        glBufferData(GL_UNIFORM_BUFFER, (GLsizeiptr)(sPaletteScratch.size() * sizeof(F32)), sPaletteScratch.data(), GL_STREAM_DRAW);
        glBindBufferBase(GL_UNIFORM_BUFFER, PALETTE_BINDING, sPaletteBuffer);
        glBindBuffer(GL_UNIFORM_BUFFER, 0);
    }

    LLStaticHashedString sModelView("fs_mvo_modelview");
    LLStaticHashedString sPrevModelView("fs_mvo_prev_modelview");
    LLStaticHashedString sDepthProj("fs_mvo_depth_proj");
    LLStaticHashedString sProj("fs_mvo_proj");
    LLStaticHashedString sEyeToPrevClip("fs_mvo_eye_to_prev_clip");
    LLStaticHashedString sInvDepthProj("fs_mvo_inv_depth_proj");
    LLStaticHashedString sSize("fs_mvo_size");
    LLStaticHashedString sTexMatrix("fs_mvo_tex_matrix");
    LLStaticHashedString sAlphaFactor("fs_mvo_alpha_factor");

    // A blended draw's texture matrix and material alpha, for its alpha test
    void set_alpha_inputs(LLGLSLShader& shader, LLDrawInfo& params)
    {
        const glm::mat4 tex = params.mTextureMatrix ? glm::make_mat4((const F32*)params.mTextureMatrix->mMatrix) : glm::mat4(1.f);
        shader.uniformMatrix4fv(sTexMatrix, 1, GL_FALSE, glm::value_ptr(tex));
        const F32 factor = params.mGLTFMaterial.notNull() ? params.mGLTFMaterial->mBaseColor.mV[VW] : 1.f;
        shader.uniform1f(sAlphaFactor, factor);
    }

    // ---- last frame's state ----
    struct ModelState
    {
        glm::mat4 mCur{ 1.f };
        glm::mat4 mPrev{ 1.f };
        U32 mFrame = 0;         // FSFrameData::mFrame of mCur
        bool mHasPrev = false;  // mPrev is the last frame's
    };
    // By the model matrix's address and its batch's owner (LLDrawInfo::mFSOwner): an address reused by another object
    // starts without history
    struct ModelKey
    {
        const LLMatrix4* mMatrix;
        U64 mOwner;
        bool operator==(const ModelKey& o) const { return mMatrix == o.mMatrix && mOwner == o.mOwner; }
    };
    struct ModelKeyHash
    {
        size_t operator()(const ModelKey& k) const { return std::hash<const void*>()(k.mMatrix) ^ (size_t)(k.mOwner * 0x9E3779B97F4A7C15ull); }
    };
    std::unordered_map<ModelKey, ModelState, ModelKeyHash> sModels;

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

    // A move this long in one frame is a teleport of the object (or something reusing an address with the same owner
    // id): no motion, the camera's stands.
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

    // ---- the classic avatar body, recorded during the G-buffer ----
    constexpr size_t AV_FLOATS = 45 * 4;
    struct AvatarDraw
    {
        const void* mMesh;
        U64 mAvatar;
        LLPointer<LLVertexBuffer> mVB;
        U32 mStart, mEnd, mCount, mOffset;
        size_t mPalette;            // index of its palette in sAvPalettes, in AV_FLOATS
    };
    std::vector<F32> sAvPalettes;   // this frame's, AV_FLOATS each
    std::vector<AvatarDraw> sAvDraws;
    S64 sAvCurrent = -1;            // the palette the next weighted draws use
    U32 sAvFrame = 0;               // the frame being recorded
    U32 sAvClosed = 0;              // the frame whose motion pass ran: nothing more is recorded for it
    struct AvatarState
    {
        std::vector<F32> mCur;
        std::vector<F32> mPrev;
        U32 mFrame = 0;
        bool mHasPrev = false;
    };
    struct AvatarKey
    {
        const void* mMesh;
        U64 mAvatar;    // the avatar's id: a mesh address reused by another avatar starts without history
        bool operator==(const AvatarKey& o) const { return mMesh == o.mMesh && mAvatar == o.mAvatar; }
    };
    struct AvatarKeyHash
    {
        size_t operator()(const AvatarKey& k) const { return std::hash<const void*>()(k.mMesh) ^ (size_t)(k.mAvatar * 0x9E3779B97F4A7C15ull); }
    };
    std::unordered_map<AvatarKey, AvatarState, AvatarKeyHash> sAvStates;

    bool enabled()
    {
        static LLCachedControl<bool> on(gSavedSettings, "FSRenderMotionVectorsObjects", true);
        return on && FSMotionVectors::enabled();
    }

    // The main view's G-buffer of this frame is being drawn, before its motion pass
    bool recording_avatars()
    {
        const FSFrameData& f = FSFrameData::get();
        if (!f.mActive || f.mFrame == sAvClosed || !enabled() || !FSFrameData::isScenePass() ||
            !LLPipeline::sRenderDeferred || LLPipeline::isAvatarOnlyRender())
        {
            return false;
        }
        if (f.mFrame != sAvFrame)
        {
            sAvFrame = f.mFrame;
            sAvPalettes.clear();
            sAvDraws.clear();
            sAvCurrent = -1;
        }
        return true;
    }

    void reset_program(Program& prog)
    {
        prog.mShader.unload();
        prog.mTried = false;
        prog.mLocPaletteSize = -1;
        prog.mLocSkinOrigin = prog.mLocPrevSkinOrigin = -1;
        prog.mLocAvatar = prog.mLocAvatarPrev = prog.mLocPrevProj = -1;
    }

    void unload_programs()
    {
        reset_program(sStatic);
        reset_program(sRigged);
        reset_program(sAvatar);
        reset_program(sAlphaStatic);
        reset_program(sAlphaRigged);
    }

    void release_gl()
    {
        unload_programs();
        sModels.clear();
        sSkins.clear();
        sAvStates.clear();
        sAvDraws.clear();
        sAvPalettes.clear();
        sAvCurrent = -1;
        if (sPaletteBuffer)
        {
            glDeleteBuffers(1, &sPaletteBuffer);
            sPaletteBuffer = 0;
        }
    }

    // Built on first use, after each shader load: the global defines (REVERSE_Z) are those of the G-buffer
    bool ensure(Program& prog, Kind kind)
    {
        const bool rigged = kind == KIND_RIGGED || kind == KIND_ALPHA_RIGGED;
        const bool alpha = kind == KIND_ALPHA_STATIC || kind == KIND_ALPHA_RIGGED;
        if (prog.mTried)
        {
            return prog.mShader.isComplete();
        }
        prog.mTried = true;
        LLGLSLShader& shader = prog.mShader;
        shader.mName = kind == KIND_ALPHA_RIGGED ? "FS Motion Vectors Rigged Alpha" : kind == KIND_ALPHA_STATIC ? "FS Motion Vectors Objects Alpha"
                     : rigged ? "FS Motion Vectors Rigged" : kind == KIND_AVATAR ? "FS Motion Vectors Avatars" : "FS Motion Vectors Objects";
        shader.mShaderFiles.clear();
        shader.clearPermutations();
        shader.mShaderFiles.push_back(std::make_pair("deferred/fsMotionObjectsV.glsl", GL_VERTEX_SHADER));
        shader.mShaderFiles.push_back(std::make_pair("deferred/fsMotionObjectsF.glsl", GL_FRAGMENT_SHADER));
        if (rigged)
        {
            shader.addPermutation("FS_MVO_RIGGED", "1");
            // the shader manager defines it only for programs with object skinning, which this one isn't
            shader.addPermutation("MAX_JOINTS_PER_MESH_OBJECT", std::to_string(LLSkinningUtil::getMaxJointCount()));
        }
        else if (kind == KIND_AVATAR)
        {
            shader.addPermutation("FS_MVO_AVATAR", "1");
        }
        if (alpha)
        {
            shader.addPermutation("FS_MVO_ALPHA", "1");
        }
        shader.mShaderLevel = LLViewerShaderMgr::instance()->getShaderLevel(LLViewerShaderMgr::SHADER_DEFERRED);
        if (!shader.createShader())
        {
            LL_WARNS("ShaderLoading") << shader.mName << " failed to build, "
                                      << (kind == KIND_STATIC || kind == KIND_ALPHA_STATIC ? "moving objects keep" : "avatars keep") << " the camera motion" << LL_ENDL;
            shader.unload();
            return false;
        }
        if (rigged)
        {
            const GLuint block = glGetUniformBlockIndex(shader.mProgramObject, "FSMotionPalettes");
            if (block != GL_INVALID_INDEX)
            {
                glUniformBlockBinding(shader.mProgramObject, block, PALETTE_BINDING);
            }
            prog.mLocPaletteSize = glGetUniformLocation(shader.mProgramObject, "fs_mvo_palette_size");
            prog.mLocSkinOrigin = glGetUniformLocation(shader.mProgramObject, "fs_mvo_skin_origin");
            prog.mLocPrevSkinOrigin = glGetUniformLocation(shader.mProgramObject, "fs_mvo_prev_skin_origin");
        }
        else if (kind == KIND_AVATAR)
        {
            prog.mLocAvatar = glGetUniformLocation(shader.mProgramObject, "fs_mvo_av");
            prog.mLocAvatarPrev = glGetUniformLocation(shader.mProgramObject, "fs_mvo_av_prev");
            prog.mLocPrevProj = glGetUniformLocation(shader.mProgramObject, "fs_mvo_prev_proj");
        }
        return true;
    }

    // This frame's and last frame's matrix of a model matrix; the first visit of a frame moves it on
    const ModelState& visit_model(const LLMatrix4* m, U64 owner, U32 frame)
    {
        ModelState& s = sModels[ModelKey{ m, owner }];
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

    // Each draw of the opaque render maps, or (alpha) of the culled alpha groups' blended lists
    template <typename F>
    void for_each_draw(LLPipeline& pipe, bool rigged, bool alpha, F&& fn)
    {
        if (alpha)
        {
            const U32 type = rigged ? LLRenderPass::PASS_ALPHA_RIGGED : LLRenderPass::PASS_ALPHA;
            for (LLCullResult::sg_iterator i = pipe.beginAlphaGroups(), end = pipe.endAlphaGroups(); i != end; ++i)
            {
                LLSpatialGroup* group = *i;
                if (!group || group->isDead())
                {
                    continue;
                }
                auto draws = group->mDrawMap.find(type);
                if (draws == group->mDrawMap.end())
                {
                    continue;
                }
                for (LLDrawInfo* params : draws->second)
                {
                    if (params)
                    {
                        fn(*params);
                    }
                }
            }
            return;
        }
        for (U32 type : OPAQUE_TYPES)
        {
            const U32 t = rigged ? type + 1 : type;
            auto* end = pipe.endRenderMap(t);
            for (LLCullResult::drawinfo_iterator i = pipe.beginRenderMap(t); i != end;)
            {
                LLDrawInfo* params = *i;
                LLCullResult::increment_iterator(i, end);
                if (params)
                {
                    fn(*params);
                }
            }
        }
    }

    // A blended draw's diffuse texture, whose alpha decides where it is the surface seen; null: no test possible
    LLViewerTexture* alpha_texture(LLDrawInfo& params)
    {
        if (params.mTexture.notNull())
        {
            return params.mTexture.get();
        }
        if (params.mGLTFMaterial.notNull() && params.mGLTFMaterial->mBaseColorTexture.notNull())
        {
            return params.mGLTFMaterial->mBaseColorTexture.get();
        }
        return nullptr;
    }

    void draw_objects(LLPipeline& pipe, Program& prog, bool alpha, const FSMotionVectors::Matrices& mx, LLRenderTarget& gbuffer, U32 frame)
    {
        LLGLSLShader& shader = prog.mShader;
        shader.bind();
        set_common(shader, mx, gbuffer);
        const LLMatrix4* last_matrix = nullptr;
        for_each_draw(pipe, false, alpha, [&](LLDrawInfo& params)
        {
            if (!params.mCount || !params.mVertexBuffer || !params.mModelMatrix)
            {
                return;     // no model matrix: static, its vertices are where they were
            }
            const ModelState& model = visit_model(params.mModelMatrix, params.mFSOwner, frame);
            if (!model_moved(model))
            {
                return;
            }
            LLViewerTexture* tex = alpha ? alpha_texture(params) : nullptr;
            if (alpha && !tex)
            {
                return;
            }
            if (params.mModelMatrix != last_matrix)
            {
                last_matrix = params.mModelMatrix;
                set_model(shader, mx, &model);
            }
            if (tex)
            {
                shader.bindTexture(LLShaderMgr::DIFFUSE_MAP, tex);
                set_alpha_inputs(shader, params);
            }
            draw(params);
        });
        if (alpha)
        {
            shader.unbindTexture(LLShaderMgr::DIFFUSE_MAP);
        }
        shader.unbindTexture(LLShaderMgr::DEFERRED_DEPTH);
    }

    void draw_rigged(LLPipeline& pipe, Program& prog, bool alpha, const FSMotionVectors::Matrices& mx, LLRenderTarget& gbuffer, U32 frame)
    {
        LLGLSLShader& shader = prog.mShader;
        shader.bind();
        set_common(shader, mx, gbuffer);
        bool have_matrix = false;
        const LLMatrix4* last_matrix = nullptr;
        const SkinState* last_skin = nullptr;
        for_each_draw(pipe, true, alpha, [&](LLDrawInfo& params)
        {
            if (!params.mCount || !params.mVertexBuffer || params.mAvatar.isNull() || params.mSkinInfo.isNull())
            {
                return;
            }
            const SkinState* skin = visit_skin(params.mAvatar.get(), params.mSkinInfo.get(), frame);
            if (!skin || !skin->mHasPrev)
            {
                return;
            }
            const ModelState* model = params.mModelMatrix ? &visit_model(params.mModelMatrix, params.mFSOwner, frame) : nullptr;
            if (skin->mCurSerial == skin->mPrevSerial && (!model || !model_moved(*model)))
            {
                return;     // nothing moved: the camera motion is right
            }
            LLViewerTexture* tex = alpha ? alpha_texture(params) : nullptr;
            if (alpha && !tex)
            {
                return;
            }
            if (!have_matrix || params.mModelMatrix != last_matrix)
            {
                have_matrix = true;
                last_matrix = params.mModelMatrix;
                set_model(shader, mx, model);
            }
            if (skin != last_skin)
            {
                last_skin = skin;
                const GLsizei count = (GLsizei)(skin->mCur.size() / 12);
                upload_palettes(skin->mCur, skin->mPrev);
                glUniform1i(prog.mLocPaletteSize, count);
                glUniform3fv(prog.mLocSkinOrigin, 1, skin->mCurOrigin.mV);
                glUniform3fv(prog.mLocPrevSkinOrigin, 1, skin->mPrevOrigin.mV);
            }
            if (tex)
            {
                shader.bindTexture(LLShaderMgr::DIFFUSE_MAP, tex);
                set_alpha_inputs(shader, params);
            }
            draw(params);
        });
        if (alpha)
        {
            shader.unbindTexture(LLShaderMgr::DIFFUSE_MAP);
        }
        shader.unbindTexture(LLShaderMgr::DEFERRED_DEPTH);
    }

    void draw_avatars(const FSMotionVectors::Matrices& mx, LLRenderTarget& gbuffer, U32 frame)
    {
        LLGLSLShader& shader = sAvatar.mShader;
        shader.bind();
        set_common(shader, mx, gbuffer);
        const glm::mat4 prev_proj = FSFrameData::get().mPrevCamera.mProj;
        glUniformMatrix4fv(sAvatar.mLocPrevProj, 1, GL_FALSE, glm::value_ptr(prev_proj));
        const AvatarState* last = nullptr;
        for (AvatarDraw& d : sAvDraws)
        {
            if (d.mVB.isNull())
            {
                continue;
            }
            const F32* palette = &sAvPalettes[d.mPalette * AV_FLOATS];
            AvatarState& st = sAvStates[AvatarKey{ d.mMesh, d.mAvatar }];
            if (st.mFrame != frame)
            {
                st.mHasPrev = st.mFrame != 0 && st.mFrame + 1 == frame;
                st.mPrev.swap(st.mCur);
                st.mFrame = frame;
                st.mCur.assign(palette, palette + AV_FLOATS);
            }
            else if (std::memcmp(st.mCur.data(), palette, AV_FLOATS * sizeof(F32)) != 0)
            {
                continue;   // a second palette for the same mesh this frame: which one was last frame's is unknown
            }
            if (!st.mHasPrev || st.mPrev.size() != AV_FLOATS ||
                std::memcmp(st.mCur.data(), st.mPrev.data(), AV_FLOATS * sizeof(F32)) == 0)
            {
                continue;
            }
            // joint 0's translation (rows at 0, 15 and 30, w): a jump means another mesh at this address, or a teleport
            const glm::vec3 t_cur(st.mCur[3], st.mCur[15 * 4 + 3], st.mCur[30 * 4 + 3]);
            const glm::vec3 t_prev(st.mPrev[3], st.mPrev[15 * 4 + 3], st.mPrev[30 * 4 + 3]);
            if (glm::length(t_cur - t_prev) > MAX_FRAME_MOVE)
            {
                continue;
            }
            if (&st != last)
            {
                last = &st;
                glUniform4fv(sAvatar.mLocAvatar, 45, st.mCur.data());
                glUniform4fv(sAvatar.mLocAvatarPrev, 45, st.mPrev.data());
            }
            d.mVB->setBuffer();
            d.mVB->drawRange(LLRender::TRIANGLES, d.mStart, d.mEnd, d.mCount, d.mOffset);
        }
        shader.unbindTexture(LLShaderMgr::DEFERRED_DEPTH);
        if ((frame & 127) == 0)
        {
            for (auto it = sAvStates.begin(); it != sAvStates.end();)
            {
                it = (it->second.mFrame + 2 < frame) ? sAvStates.erase(it) : std::next(it);
            }
        }
    }

    // AfterGBuffer, after the camera motion
    void make(FSFrameHookContext& ctx)
    {
        // the classic avatar body recorded for this frame stops here (its later alpha draws aren't in the depth)
        sAvClosed = FSFrameData::get().mFrame;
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
        const bool have_static = ensure(sStatic, KIND_STATIC);
        const bool have_rigged = ensure(sRigged, KIND_RIGGED);
        const bool have_avatar = ensure(sAvatar, KIND_AVATAR) && sAvFrame == FSFrameData::get().mFrame && !sAvDraws.empty();
        const bool have_alpha_static = ensure(sAlphaStatic, KIND_ALPHA_STATIC);
        const bool have_alpha_rigged = ensure(sAlphaRigged, KIND_ALPHA_RIGGED);
        if (!have_static && !have_rigged && !have_avatar && !have_alpha_static && !have_alpha_rigged)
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
                draw_objects(pipe, sStatic, false, mx, gbuffer, frame);
            }
            if (have_rigged)
            {
                draw_rigged(pipe, sRigged, false, mx, gbuffer, frame);
            }
            if (have_avatar)
            {
                draw_avatars(mx, gbuffer, frame);
            }
            // blended last: hair and sheer layers are in front of what the opaque draws wrote
            if (have_alpha_static)
            {
                draw_objects(pipe, sAlphaStatic, true, mx, gbuffer, frame);
            }
            if (have_alpha_rigged)
            {
                draw_rigged(pipe, sAlphaRigged, true, mx, gbuffer, frame);
            }
            LLGLSLShader::unbind();
        }
        motion->flush();
        prune(frame);
    }

    LLTrace::BlockTimerStatHandle FTM_FS_MOTION_OBJECTS("FS Motion Vectors Objects");
    bool make_active()
    {
        // also while motion vectors are off: the classic body records until the pass closes the frame
        return enabled() || !sAvDraws.empty();
    }
    FSFrameHooks::Registration sMake(FSFramePoint::AfterGBuffer, 10, "FS Motion Vectors Objects", FTM_FS_MOTION_OBJECTS, &make, &make_active);
    FSRenderLifecycle::Registration sLifecycle("FSMotionObjects", &unload_programs, &release_gl);
}

namespace FSMotionVectors
{
    void noteAvatarPalette(const F32* palette)
    {
        if (!recording_avatars())
        {
            return;
        }
        sAvCurrent = (S64)(sAvPalettes.size() / AV_FLOATS);
        sAvPalettes.insert(sAvPalettes.end(), palette, palette + AV_FLOATS);
    }

    void noteAvatarDraw(const void* mesh, U64 avatar, LLVertexBuffer* vb, U32 start, U32 end, U32 count, U32 offset,
                        const glm::mat4* modelview)
    {
        if (!vb || !count || !recording_avatars())
        {
            return;
        }
        size_t index;
        if (modelview)
        {
            // no weights: the modelview as joint 0 (the weight attribute reads 0), rows as matrixPalette has them
            index = sAvPalettes.size() / AV_FLOATS;
            sAvPalettes.resize(sAvPalettes.size() + AV_FLOATS, 0.f);
            F32* p = &sAvPalettes[index * AV_FLOATS];
            const glm::mat4& m = *modelview;
            for (int row = 0; row < 3; ++row)
            {
                F32* r = p + (size_t)row * 15 * 4;
                r[0] = m[0][row];
                r[1] = m[1][row];
                r[2] = m[2][row];
                r[3] = m[3][row];
            }
        }
        else if (sAvCurrent >= 0)
        {
            index = (size_t)sAvCurrent;
        }
        else
        {
            return;     // a weighted draw whose palette wasn't seen (uploaded before recording began)
        }
        sAvDraws.push_back({ mesh, avatar, vb, start, end, count, offset, index });
    }
}
