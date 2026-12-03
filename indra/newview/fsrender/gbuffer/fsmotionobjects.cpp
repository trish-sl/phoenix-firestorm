/**
 * @file fsmotionobjects.cpp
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
// stock way, with the palette buffer or the GPU-driven multi-draws: this program doesn't ask for
// object skinning (LLGLSLShader::mFeatures), so none of those paths touch its draws.

#include "llviewerprecompiledheaders.h"

#include "fsrender/gbuffer/fsmotionvectors.h"

#include "fsrender/core/fsframedata.h"
#include "fsrender/core/fsgpu.h"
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
        GLint mLocPaletteSize = -1;
        GLint mLocSkinOrigin = -1;
        GLint mLocPrevSkinOrigin = -1;
    };
    Program sStatic;
    Program sRigged;
        FSGPUBuffer mBuffer;    // the positions (vec4) of mStart..mEnd as the last motion pass saw them
            f.second.mBuffer.release();

    // The rigged programs' two palettes: one uniform buffer, orphaned for each skin drawn and written with only the
    FSGPUBuffer sPaletteBuffer;
        sPaletteBuffer.allocate(half * 2 * sizeof(F32), FSGPU::BUFFER_UNIFORM | FSGPU::BUFFER_UPLOAD, nullptr, GL_STREAM_DRAW);
        const size_t cur_floats = llmin(cur.size(), half);
        const size_t prev_floats = llmin(prev.size(), half);
        if (cur_floats)
        {
            sPaletteBuffer.upload(0, cur_floats * sizeof(F32), cur.data());
        }
        if (prev_floats)
        {
            sPaletteBuffer.upload(half * sizeof(F32), prev_floats * sizeof(F32), prev.data());
        }
        glBindBufferBase(GL_UNIFORM_BUFFER, PALETTE_BINDING, sPaletteBuffer.name());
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

        U32 mFrame = 0;
        bool mHasPrev = false;
    };
    bool enabled()
    {
    }

    void reset_program(Program& prog)
    {
        prog.mShader.unload();
        prog.mTried = false;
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
        sPaletteBuffer.release();
    }

    // Built on first use, after each shader load: the global defines (REVERSE_Z) are those of the G-buffer
    {
        const bool rigged = kind == KIND_RIGGED || kind == KIND_ALPHA_RIGGED;
        if (prog.mTried)
        {
            return prog.mShader.isComplete();
        }
        prog.mTried = true;
        LLGLSLShader& shader = prog.mShader;
        shader.mName = kind == KIND_ALPHA_RIGGED ? "FS Motion Vectors Rigged Alpha" : kind == KIND_ALPHA_STATIC ? "FS Motion Vectors Objects Alpha"
        shader.mShaderFiles.clear();
        shader.clearPermutations();
        shader.mShaderFiles.push_back(std::make_pair("deferred/fsMotionObjectsV.glsl", GL_VERTEX_SHADER));
        shader.mShaderFiles.push_back(std::make_pair("deferred/fsMotionObjectsF.glsl", GL_FRAGMENT_SHADER));
        if (rigged)
        {
            shader.addPermutation("FS_MVO_RIGGED", "1");
        }
            shader.addPermutation("FS_MVO_MASK_OUT", "1"); // the rigged alpha mask with the motion, when attached
        }
        shader.mShaderLevel = LLViewerShaderMgr::instance()->getShaderLevel(LLViewerShaderMgr::SHADER_DEFERRED);
        if (!shader.createShader())
        {
            LL_WARNS("ShaderLoading") << shader.mName << " failed to build, "
            shader.unload();
            return false;
        }
        if (rigged)
        {
            prog.mLocPaletteSize = glGetUniformLocation(shader.mProgramObject, "fs_mvo_palette_size");
            prog.mLocSkinOrigin = glGetUniformLocation(shader.mProgramObject, "fs_mvo_skin_origin");
            prog.mLocPrevSkinOrigin = glGetUniformLocation(shader.mProgramObject, "fs_mvo_prev_skin_origin");
        }
        return true;
    }

    // This frame's and last frame's matrix of a model matrix; the first visit of a frame moves it on
    {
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

    {
        {
            {
                {
                }
                {
                    continue;
                }
                {
                }
            }
        for (U32 type : OPAQUE_TYPES)
        {
            {
                LLDrawInfo* params = *i;
                LLCullResult::increment_iterator(i, end);
    // Whether the camera moved since the last frame (not only turned): then a point's motion on screen depends on its
    // depth. A tenth of a millimetre: below that the difference is far under a pixel.
    bool camera_translated()
        if (!f.mHasPrevCamera || f.mOriginShifted || f.mCameraCut)
        {
            return true;
        }
        return dist_vec_squared(f.mCamera.mOrigin, f.mPrevCamera.mOrigin) > 1e-8f;
    }

        LLGLSLShader& shader = prog.mShader;
        shader.bind();
        set_common(shader, mx, gbuffer);
        const LLMatrix4* last_matrix = nullptr;
        // Only a camera that moved makes the motion depend on depth: turning on the spot (or holding still) moves
        // every point on screen the same, so the camera motion under a blended draw is its own then
        const bool camera_moved = alpha && camera_translated();
            // attachments with the background and back. So a blended draw writes its own, moved or not, whenever
            // the camera moved.
            const bool moved = model && model_moved(*model);
            if (!moved && !(alpha && camera_moved))
        }
        shader.unbindTexture(LLShaderMgr::DEFERRED_DEPTH);
    }

        LLGLSLShader& shader = prog.mShader;
        shader.bind();
        set_common(shader, mx, gbuffer);
            glBindBufferBase(GL_SHADER_STORAGE_BUFFER, FLEXI_BINDING, st.mBuffer.name());
        }
        shader.unbindTexture(LLShaderMgr::DEFERRED_DEPTH);
    }

                // read by the motion shader's storage block, written by the copy below
                st.mBuffer.release();
                st.mBuffer.allocate((size_t)c.mBytes, FSGPU::BUFFER_STORAGE | FSGPU::BUFFER_COPY_DST, nullptr, GL_DYNAMIC_COPY);
            st.mBuffer.copyFrom(c.mSrcBuffer, c.mSrcOffset, 0, (size_t)c.mBytes);
                    it->second.mBuffer.release();
    {
        LLGLSLShader& shader = prog.mShader;
        shader.bind();
        set_common(shader, mx, gbuffer);
        bool have_matrix = false;
        const LLMatrix4* last_matrix = nullptr;
        const SkinState* last_skin = nullptr;
        {
            if (!params.mCount || !params.mVertexBuffer || params.mAvatar.isNull() || params.mSkinInfo.isNull() ||
                FSMotionVectors::tooSmallForMotion(params.mAvatar.get(), params.mAvatar->getPixelArea()))
            {
                return;     // (too small on screen: its own motion is under a pixel or two, the camera's stands)
            }
        }
        shader.unbindTexture(LLShaderMgr::DEFERRED_DEPTH);
    }

        shader.bind();
        set_common(shader, mx, gbuffer);
        }
        shader.unbindTexture(LLShaderMgr::DEFERRED_DEPTH);
        shader.bind();
        set_common(shader, mx, gbuffer);
        shader.unbindTexture(LLShaderMgr::DEFERRED_DEPTH);
    // AfterGBuffer, after the camera motion
    void make(FSFrameHookContext& ctx)
    {
        LLRenderTarget* motion = FSMotionVectors::current();
        if (!enabled())
        {
            return;
        }
        const FSMotionVectors::Matrices& mx = FSMotionVectors::matrices();
        if (!mx.mValid)
        {
            return;     // no last frame: everything stays zero
        }
        {
            return;
        }
        LLPipeline& pipe = ctx.mPipe;
        LLRenderTarget& gbuffer = pipe.mRT->deferredScreen;
        const U32 frame = FSFrameData::get().mFrame;

        // The rigged alpha mask: the same draws, writing their coverage where they wrote motion. Read only by FSR's
        // reactive mask: drawn only for it, and let go when it doesn't run. Drawn with the rigged alpha motion, as its
        // second attachment: a second pass over the same draws (the same cut and the same test against the depth)
                               sAlphaMask->getTexture();

        motion->bindTarget();
        {
            LLGLDepthTest depth(GL_FALSE, GL_FALSE);
            LLGLDisable cull(GL_CULL_FACE);
            LLGLDisable blend(GL_BLEND);
            if (have_static)
            {
            }
            if (have_rigged)
            {
            }
            LLGLSLShader::unbind();
        }
        motion->flush();
        prune(frame);
    }

    LLTrace::BlockTimerStatHandle FTM_FS_MOTION_OBJECTS("FS Motion Vectors Objects");
    FSFrameHooks::Registration sMake(FSFramePoint::AfterGBuffer, 10, "FS Motion Vectors Objects", FTM_FS_MOTION_OBJECTS, &make, &make_active,
                                     { FSFrameHooks::reads(FSFrameResource::DEPTH, FSGPU::SAMPLED_READ),
                                       FSFrameHooks::writes(FSFrameResource::MOTION, FSGPU::ATTACHMENT) });
    FSRenderLifecycle::Registration sLifecycle("FSMotionObjects", &unload_programs, &release_gl);
}
    F32 minPixelArea()
    {
        static LLCachedControl<U32> min_pixels(gSavedSettings, "FSRenderMotionVectorsMinPixels", 24);
        const F32 side = (F32)llmin((U32)min_pixels, 512u);
        return side * side;
    }

    bool tooSmallForMotion(const LLViewerObject* object, F32 pixel_area)
    {
        if (pixel_area >= minPixelArea())
        {
            return false;
        }
