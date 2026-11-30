/**
 * @file fsproberelight.cpp
 * @brief Reflection probe faces relit from a stored G-buffer instead of rendered again (FSPerfProbeRelight)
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

#include "fsproberelight.h"

#include "llappviewer.h"
#include "lldrawable.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llglslshader.h"
#include "llreflectionmap.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llspatialpartition.h"
#include "llstaticstringtable.h"
#include "lltexturefetch.h"
#include "llvertexbuffer.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerregion.h"
#include "llviewershadermgr.h"
#include "llworld.h"
#include "pipeline.h"

namespace
{
    // Texture unit used only while the storage is allocated and the G-buffer formats are read, its previous
    // bindings put back after. Untracked by LLRender (see the list of untracked units in use: 40/41 VBOIT,
    // 42 SPD source, 43 fog, 44 SPD Hi-Z, 45 aerial perspective, 46/47 PPR and screen-space shadows, 48 probe
    // interior map).
    constexpr GLuint FS_RELIGHT_SETUP_UNIT = 60;

    constexpr U32 FACES = 6;
    constexpr U32 NORMAL_ATTACHMENT = 2;    // frag_data[2]: normal, with the G-buffer flags in alpha
    constexpr F32 LOG_INTERVAL = 10.f;
    constexpr F32 TEXTURE_SETTLE_STALE = 30.f;

    struct Face
    {
        bool mValid = false;
        F32 mTime = 0.f;        // when it was captured
        bool mTexturesPending = false;
        U64 mCameraKey = 0;
        U64 mSceneKey = 0;
    };

    struct Slot
    {
        const LLReflectionMap* mProbe = nullptr;
        std::vector<GLuint> mTex;   // a 2D array of FACES layers per colour attachment, then depth
        Face mFaces[FACES];
        F32 mLastUse = 0.f;

        void clearFaces()
        {
            for (Face& f : mFaces)
            {
                f = Face();
            }
        }
    };

    // The G-buffer layout the storage was made for
    struct Layout
    {
        U32 mWidth = 0;
        U32 mHeight = 0;
        std::vector<GLint> mFormats;    // colour attachments, then depth
        std::vector<GLuint> mNames;     // the G-buffer textures they were read from
        U64 mBytesPerProbe = 0;
        bool mValid = false;
    };

    std::vector<Slot> sSlots;
    Layout sLayout;
    U32 sMaxSlots = 0;
    bool sFailed = false;       // a copy failed: off for the rest of the session
    bool sCheckErrors = false;  // check the next copies for GL errors (new storage)

    LLGLSLShader sSkyResetProgram;  // postDeferredNoTCV.glsl + fsProbeRelightF.glsl
    bool sProgramTried = false;

    // the face being captured (beginFace .. endFace)
    LLReflectionMap* sProbe = nullptr;
    U32 sFace = 0;
    bool sEligible = false;
    bool sSceneKeyReady = false;    // restoreGBuffer worked the keys out for storeGBuffer
    bool sSceneStable = false;
    U64 sCameraKey = 0;
    U64 sSceneKey = 0;

    // counts for the log
    U32 sRelit = 0;
    U32 sFull = 0;
    U32 sMissNone = 0;
    U32 sMissCamera = 0;
    U32 sMissScene = 0;
    U32 sMissAge = 0;
    U32 sStored = 0;
    U32 sEvicted = 0;

    bool setting_on()
    {
        static LLCachedControl<bool> on(gSavedSettings, "FSPerfProbeRelight", false);
        return on;
    }

    bool supported()
    {
        return !sFailed && gGLManager.mGLVersion >= 4.29f && glCopyImageSubData != nullptr && glTexImage3D != nullptr;
    }

    // FNV-1a
    struct Hasher
    {
        U64 mHash = 0xcbf29ce484222325ULL;
        void mix(const void* data, size_t bytes)
        {
            const U8* p = (const U8*)data;
            for (size_t i = 0; i < bytes; ++i)
            {
                mHash = (mHash ^ p[i]) * 0x100000001b3ULL;
            }
        }
        template <typename T> void add(const T& v) { mix(&v, sizeof(T)); }
    };

    U32 bytes_per_texel(GLint fmt)
    {
        switch (fmt)
        {
        case GL_RGBA:
        case GL_RGBA8:
        case GL_RGB10_A2:
        case GL_R11F_G11F_B10F:
        case GL_RGB:
        case GL_RGB8:
        case GL_DEPTH_COMPONENT24:
        case GL_DEPTH_COMPONENT32F:
        case GL_DEPTH24_STENCIL8:
        case GL_DEPTH_COMPONENT:
            return 4;
        default:
            return 8; // 16 bit channels, and anything unexpected counted large
        }
    }

    bool is_depth_format(GLint fmt)
    {
        return fmt == GL_DEPTH_COMPONENT || fmt == GL_DEPTH_COMPONENT16 || fmt == GL_DEPTH_COMPONENT24 ||
               fmt == GL_DEPTH_COMPONENT32 || fmt == GL_DEPTH_COMPONENT32F ||
               fmt == GL_DEPTH24_STENCIL8 || fmt == GL_DEPTH32F_STENCIL8;
    }

    void release_slot(Slot& slot)
    {
        if (!slot.mTex.empty())
        {
            glDeleteTextures((GLsizei)slot.mTex.size(), slot.mTex.data());
            slot.mTex.clear();
        }
        slot.mProbe = nullptr;
        slot.clearFaces();
    }

    void release_all()
    {
        for (Slot& slot : sSlots)
        {
            release_slot(slot);
        }
        sSlots.clear();
        sLayout = Layout();
        sMaxSlots = 0;
    }

    U32 budget_slots()
    {
        static LLCachedControl<U32> budget_mb(gSavedSettings, "FSPerfProbeRelightBudgetMB", 256);
        if (!sLayout.mValid || sLayout.mBytesPerProbe == 0)
        {
            return 0;
        }
        const U64 budget = (U64)llclamp((U32)budget_mb, 64U, 2048U) * 1024 * 1024;
        return (U32)llmin(budget / sLayout.mBytesPerProbe, (U64)256);
    }

    // The G-buffer's attachments and their formats; a different layout drops the storage
    bool check_layout(LLRenderTarget& gbuffer)
    {
        const U32 count = gbuffer.getNumTextures();
        if (count == 0 || !gbuffer.getDepth())
        {
            return false;
        }

        // The formats are read again whenever the G-buffer's textures are new: any change of size or format
        // (HDR or the emissive buffer toggled) reallocates them
        std::vector<GLuint> names(count + 1);
        for (U32 i = 0; i <= count; ++i)
        {
            names[i] = i < count ? gbuffer.getTexture(i) : gbuffer.getDepth();
        }
        if (sLayout.mValid && sLayout.mWidth == gbuffer.getWidth() && sLayout.mHeight == gbuffer.getHeight() &&
            sLayout.mNames == names && (U32)sLayout.mFormats.back() == gbuffer.getFSDepthFormat())
        {
            return true;
        }

        Layout layout;
        layout.mWidth = gbuffer.getWidth();
        layout.mHeight = gbuffer.getHeight();
        layout.mFormats.resize(count + 1);
        layout.mNames = names;

        glActiveTexture(GL_TEXTURE0 + FS_RELIGHT_SETUP_UNIT);
        GLint prev_2d = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev_2d);
        for (U32 i = 0; i <= count; ++i)
        {
            GLint fmt = 0;
            glBindTexture(GL_TEXTURE_2D, names[i]);
            glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &fmt);
            layout.mFormats[i] = fmt;
        }
        glBindTexture(GL_TEXTURE_2D, (GLuint)prev_2d);
        glActiveTexture(GL_TEXTURE0 + gGL.getCurrentTexUnitIndex());

        U64 bytes = 0;
        for (GLint fmt : layout.mFormats)
        {
            if (fmt == 0)
            {
                return false;
            }
            bytes += bytes_per_texel(fmt);
        }
        layout.mBytesPerProbe = bytes * layout.mWidth * layout.mHeight * FACES;
        layout.mValid = true;

        const bool same = sLayout.mValid && sLayout.mWidth == layout.mWidth && sLayout.mHeight == layout.mHeight &&
                          sLayout.mFormats == layout.mFormats;
        if (same)
        {
            sLayout.mNames = names; // reallocated as before: what is stored still fits
        }
        else
        {
            if (sLayout.mValid)
            {
                LL_INFOS("FSProbes") << "Probe relight: G-buffer layout changed, stored faces dropped" << LL_ENDL;
            }
            release_all();
            sLayout = layout;
            sMaxSlots = budget_slots();
            LL_INFOS("FSProbes") << "Probe relight: " << layout.mWidth << "x" << layout.mHeight << " G-buffer with "
                                 << count << " colour attachments, " << (layout.mBytesPerProbe / (1024 * 1024))
                                 << " MB per probe, storage for " << sMaxSlots << " probes" << LL_ENDL;
        }
        return true;
    }

    bool allocate_slot_textures(Slot& slot)
    {
        const size_t n = sLayout.mFormats.size();
        slot.mTex.assign(n, 0);
        glGenTextures((GLsizei)n, slot.mTex.data());

        glActiveTexture(GL_TEXTURE0 + FS_RELIGHT_SETUP_UNIT);
        GLint prev_array = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D_ARRAY, &prev_array);
        clear_glerror();
        for (size_t i = 0; i < n; ++i)
        {
            const GLint fmt = sLayout.mFormats[i];
            GLenum base = GL_RGBA;
            GLenum type = GL_UNSIGNED_BYTE;
            if (fmt == GL_DEPTH24_STENCIL8)
            {
                base = GL_DEPTH_STENCIL;
                type = GL_UNSIGNED_INT_24_8;
            }
            else if (fmt == GL_DEPTH32F_STENCIL8)
            {
                base = GL_DEPTH_STENCIL;
                type = GL_FLOAT_32_UNSIGNED_INT_24_8_REV;
            }
            else if (is_depth_format(fmt))
            {
                base = GL_DEPTH_COMPONENT;
                type = GL_FLOAT;
            }
            glBindTexture(GL_TEXTURE_2D_ARRAY, slot.mTex[i]);
            glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, fmt, (GLsizei)sLayout.mWidth, (GLsizei)sLayout.mHeight, (GLsizei)FACES, 0,
                         base, type, nullptr);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAX_LEVEL, 0);
        }
        glBindTexture(GL_TEXTURE_2D_ARRAY, (GLuint)prev_array);
        glActiveTexture(GL_TEXTURE0 + gGL.getCurrentTexUnitIndex());

        if (glGetError() != GL_NO_ERROR)
        {
            LL_WARNS("FSProbes") << "Probe relight: storage allocation failed, probe faces are rendered in full" << LL_ENDL;
            release_slot(slot);
            sFailed = true;
            return false;
        }
        sCheckErrors = true;
        return true;
    }

    // Copies one face between the storage and the G-buffer. GL errors are checked on the first copies into
    // new storage only (a format the copy can't take shows up there).
    bool copy_face(Slot& slot, U32 face, LLRenderTarget& gbuffer, bool to_storage)
    {
        const size_t n = sLayout.mFormats.size();
        if (slot.mTex.size() != n)
        {
            return false;
        }
        const bool check = sCheckErrors;
        if (check)
        {
            clear_glerror();
        }
        const U32 colour_count = (U32)n - 1;
        for (U32 i = 0; i < n; ++i)
        {
            const GLuint gb = i < colour_count ? gbuffer.getTexture(i) : gbuffer.getDepth();
            if (to_storage)
            {
                glCopyImageSubData(gb, GL_TEXTURE_2D, 0, 0, 0, 0,
                                   slot.mTex[i], GL_TEXTURE_2D_ARRAY, 0, 0, 0, (GLint)face,
                                   (GLsizei)sLayout.mWidth, (GLsizei)sLayout.mHeight, 1);
            }
            else
            {
                glCopyImageSubData(slot.mTex[i], GL_TEXTURE_2D_ARRAY, 0, 0, 0, (GLint)face,
                                   gb, GL_TEXTURE_2D, 0, 0, 0, 0,
                                   (GLsizei)sLayout.mWidth, (GLsizei)sLayout.mHeight, 1);
            }
        }
        if (check)
        {
            sCheckErrors = false;
            if (glGetError() != GL_NO_ERROR)
            {
                LL_WARNS("FSProbes") << "Probe relight: G-buffer copy failed, probe faces are rendered in full from now on" << LL_ENDL;
                sFailed = true;
                release_all();
                return false;
            }
        }
        return true;
    }

    Slot* find_slot(const LLReflectionMap* probe)
    {
        for (Slot& slot : sSlots)
        {
            if (slot.mProbe == probe)
            {
                return &slot;
            }
        }
        return nullptr;
    }

    // The slot to keep a probe's faces in: its own, a free one, a new one within the budget, or the one used
    // longest ago
    Slot* take_slot(const LLReflectionMap* probe)
    {
        if (Slot* own = find_slot(probe))
        {
            return own;
        }
        Slot* pick = nullptr;
        for (Slot& slot : sSlots)
        {
            if (!slot.mProbe)
            {
                pick = &slot;
                break;
            }
        }
        if (!pick && sSlots.size() < sMaxSlots)
        {
            sSlots.emplace_back();
            pick = &sSlots.back();
        }
        if (!pick)
        {
            for (Slot& slot : sSlots)
            {
                if (!pick || slot.mLastUse < pick->mLastUse)
                {
                    pick = &slot;
                }
            }
            if (pick)
            {
                ++sEvicted;
            }
        }
        if (!pick)
        {
            return nullptr;
        }
        if (pick->mTex.empty() && !allocate_slot_textures(*pick))
        {
            return nullptr;
        }
        pick->mProbe = probe;
        pick->clearFaces();
        return pick;
    }

    // The camera of this face: origin, direction, planes, field of view and the render types in effect
    U64 camera_key()
    {
        const LLViewerCamera* camera = LLViewerCamera::getInstance();
        Hasher h;
        h.mix(camera->getOrigin().mV, sizeof(F32) * 3);
        h.mix(camera->getAtAxis().mV, sizeof(F32) * 3);
        h.mix(camera->getUpAxis().mV, sizeof(F32) * 3);
        const F32 values[] = { camera->getNear(), camera->getFar(), camera->getView(), camera->getAspect() };
        h.mix(values, sizeof(values));
        for (U32 i = 0; i < LLPipeline::NUM_RENDER_TYPES; ++i)
        {
            const bool on = gPipeline.hasRenderType(i);
            h.add(on);
        }
        return h.mHash;
    }

    // Every octree group the face can see geometry from: which ones, when each last rebuilt, and whether one is
    // waiting to. Prunes on each group's extents (this node and all its children).
    class SceneWalk : public OctreeTraveler
    {
    public:
        SceneWalk(Hasher& hash, const LLVector4a& center, F32 reach, bool bridges)
            : mHash(hash), mBridges(bridges)
        {
            LLVector4a r;
            r.splat(reach);
            mMin.setSub(center, r);
            mMax.setAdd(center, r);
        }

        void traverse(const OctreeNode* node) override
        {
            if (!node || node->getListenerCount() == 0)
            {
                return;
            }
            LLSpatialGroup* group = (LLSpatialGroup*)node->getListener(0);
            if (!group || group->isDead())
            {
                return;
            }
            const LLVector4a* ext = group->getExtents();
            if ((ext[0].greaterThan(mMax).getGatheredBits() & 0x7) ||
                (ext[1].lessThan(mMin).getGatheredBits() & 0x7))
            {
                return;
            }
            if (!group->isEmpty())
            {
                if (mBridges)
                {
                    visitBridges(group);
                }
                else
                {
                    addGroup(mHash, group, mDirty);
                }
            }
            OctreeTraveler::traverse(node);
        }

        void visit(const OctreeNode*) override {}

        static void addGroup(Hasher& hash, const LLSpatialGroup* group, bool& dirty)
        {
            const bool geom_dirty = group->hasState(LLSpatialGroup::GEOM_DIRTY);
            dirty = dirty || geom_dirty;
            const LLSpatialGroup* id = group;
            hash.add(id);
            hash.add(group->mLastUpdateTime);
            hash.add(geom_dirty);
        }

        // every group of a bridge, unpruned (its extents are in the bridge's frame)
        class BridgeWalk : public OctreeTraveler
        {
        public:
            BridgeWalk(Hasher& hash, bool& dirty) : mHash(hash), mDirty(dirty) {}
            void traverse(const OctreeNode* node) override
            {
                if (!node || node->getListenerCount() == 0)
                {
                    return;
                }
                LLSpatialGroup* group = (LLSpatialGroup*)node->getListener(0);
                if (!group || group->isDead())
                {
                    return;
                }
                if (!group->isEmpty())
                {
                    addGroup(mHash, group, mDirty);
                }
                OctreeTraveler::traverse(node);
            }
            void visit(const OctreeNode*) override {}
            Hasher& mHash;
            bool& mDirty;
        };

        // A linkset that can move (a spatial bridge) carries its own octree, in its own frame: its transform,
        // and every group in it
        void visitBridges(LLSpatialGroup* group)
        {
            for (LLSpatialGroup::element_iter i = group->getDataBegin(); i != group->getDataEnd(); ++i)
            {
                LLDrawable* drawable = (LLDrawable*)(*i)->getDrawable();
                if (!drawable || !drawable->isSpatialBridge() || drawable->isDead())
                {
                    continue;
                }
                // attachments are left out of probe captures with their avatars (relight requires that)
                const LLViewerObject* vobj = drawable->getVObj();
                if (vobj && vobj->isAttachment())
                {
                    continue;
                }
                const LLVector4a* ext = drawable->getSpatialExtents();
                if (ext && ((ext[0].greaterThan(mMax).getGatheredBits() & 0x7) ||
                            (ext[1].lessThan(mMin).getGatheredBits() & 0x7)))
                {
                    continue;
                }
                const LLDrawable* id = drawable;
                mHash.add(id);
                mHash.mix(&drawable->getWorldMatrix().mMatrix[0][0], sizeof(F32) * 16);
                LLSpatialBridge* bridge = (LLSpatialBridge*)drawable;
                if (bridge->mOctree)
                {
                    BridgeWalk walk(mHash, mDirty);
                    walk.traverse(bridge->mOctree);
                }
            }
        }

        Hasher& mHash;
        LLVector4a mMin;
        LLVector4a mMax;
        bool mBridges;
        bool mDirty = false;
    };

    // The scene the face can see, as a hash; stable is false while a group in reach waits for a rebuild
    U64 scene_key(bool& stable)
    {
        LL_PROFILE_ZONE_SCOPED_CATEGORY_DISPLAY;
        const LLViewerCamera* camera = LLViewerCamera::getInstance();
        LLVector4a center;
        center.load3(camera->getOrigin().mV);
        // everything the face draws lies within its far plane
        const F32 reach = llclamp(camera->getFar(), 1.f, 1024.f);

        static const U32 partitions[] =
        {
            LLViewerRegion::PARTITION_TERRAIN,
            LLViewerRegion::PARTITION_TREE,
            LLViewerRegion::PARTITION_GRASS,
            LLViewerRegion::PARTITION_VOLUME,
            LLViewerRegion::PARTITION_BRIDGE,
        };

        Hasher h;
        stable = true;
        for (LLViewerRegion* region : LLWorld::getInstance()->getRegionList())
        {
            const LLViewerRegion* id = region;
            h.add(id);
            if (!region)
            {
                continue;
            }
            for (U32 type : partitions)
            {
                LLSpatialPartition* part = region->getSpatialPartition(type);
                h.add(type);
                if (!part || !part->mOctree)
                {
                    continue;
                }
                SceneWalk walk(h, center, reach, type == LLViewerRegion::PARTITION_BRIDGE);
                walk.traverse(part->mOctree);
                stable = stable && !walk.mDirty;
            }
        }
        return h.mHash;
    }

    bool program_ready()
    {
        if (sProgramTried)
        {
            return sSkyResetProgram.isComplete();
        }
        sProgramTried = true;

        sSkyResetProgram.mName = "FS Probe Relight Sky Reset";
        sSkyResetProgram.mShaderFiles.clear();
        sSkyResetProgram.mShaderFiles.push_back(std::make_pair("deferred/postDeferredNoTCV.glsl", GL_VERTEX_SHADER));
        sSkyResetProgram.mShaderFiles.push_back(std::make_pair("deferred/fsProbeRelightF.glsl", GL_FRAGMENT_SHADER));
        sSkyResetProgram.mShaderLevel = LLViewerShaderMgr::instance()->getShaderLevel(LLViewerShaderMgr::SHADER_DEFERRED);
        if (!sSkyResetProgram.createShader())
        {
            LL_WARNS("ShaderLoading") << "Probe relight program failed to build, probe faces are rendered in full" << LL_ENDL;
            sSkyResetProgram.unload();
            return false;
        }
        return true;
    }

    // With the stored face copied into the bound G-buffer: every pixel that isn't opaque geometry goes back to
    // what the G-buffer clear just left there (fsProbeRelightF.glsl), so the sky pool draws as in a full render
    bool reset_sky(Slot& slot, U32 face)
    {
        if (slot.mTex.size() <= NORMAL_ATTACHMENT + 1 || !program_ready() || gPipeline.mScreenTriangleVB.isNull())
        {
            return false;
        }

        GLfloat clear_color[4] = { 1.f, 0.f, 1.f, 1.f };
        GLfloat clear_depth = 1.f;
        glGetFloatv(GL_COLOR_CLEAR_VALUE, clear_color);
        glGetFloatv(GL_DEPTH_CLEAR_VALUE, &clear_depth);

        sSkyResetProgram.bind();
        static LLStaticHashedString sNorm("fs_relight_norm");
        static LLStaticHashedString sLayer("fs_relight_layer");
        static LLStaticHashedString sClearColor("fs_relight_clear_color");
        static LLStaticHashedString sClearDepth("fs_relight_clear_depth");
        sSkyResetProgram.uniform1i(sNorm, (GLint)FS_RELIGHT_SETUP_UNIT);
        sSkyResetProgram.uniform1i(sLayer, (GLint)face);
        sSkyResetProgram.uniform4fv(sClearColor, 1, clear_color);
        sSkyResetProgram.uniform1f(sClearDepth, clear_depth);

        glActiveTexture(GL_TEXTURE0 + FS_RELIGHT_SETUP_UNIT);
        GLint prev_array = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D_ARRAY, &prev_array);
        glBindTexture(GL_TEXTURE_2D_ARRAY, slot.mTex[NORMAL_ATTACHMENT]);
        glActiveTexture(GL_TEXTURE0 + gGL.getCurrentTexUnitIndex());

        {
            LLGLDepthTest depth(GL_TRUE, GL_TRUE, GL_ALWAYS);
            LLGLDisable blend(GL_BLEND);
            LLGLDisable cull(GL_CULL_FACE);
            gGL.setColorMask(true, true);
            gPipeline.mScreenTriangleVB->setBuffer();
            gPipeline.mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
        }

        glActiveTexture(GL_TEXTURE0 + FS_RELIGHT_SETUP_UNIT);
        glBindTexture(GL_TEXTURE_2D_ARRAY, (GLuint)prev_array);
        glActiveTexture(GL_TEXTURE0 + gGL.getCurrentTexUnitIndex());

        sSkyResetProgram.unbind();
        return true;
    }

    bool textures_pending()
    {
        LLTextureFetch* fetch = LLAppViewer::getTextureFetch();
        return fetch && fetch->getNumRequests() > 0;
    }

    // May this face be captured into, or relit from, storage at all?
    bool face_usable(LLRenderTarget& gbuffer)
    {
        if (!sEligible || !sProbe || !setting_on() || !supported() || gUseWireframe ||
            gPipeline.mRT != &gPipeline.mAuxillaryRT || &gbuffer != &gPipeline.mAuxillaryRT.deferredScreen)
        {
            return false;
        }
        static LLCachedControl<bool> probe_avatars(gSavedSettings, "FSRenderProbeAvatars", false);
        if (probe_avatars || sProbe->getIsDynamic() || sFace >= FACES)
        {
            return false;
        }
        // the sky reset tells opaque geometry by the G-buffer flags that the class 3 deferred shaders write
        if (LLViewerShaderMgr::instance()->getShaderLevel(LLViewerShaderMgr::SHADER_DEFERRED) < 3)
        {
            return false;
        }
        return check_layout(gbuffer);
    }
}

//static
void FSProbeRelight::beginFace(LLReflectionMap* probe, U32 face, bool eligible)
{
    sProbe = probe;
    sFace = face;
    sEligible = eligible;
    sSceneKeyReady = false;
}

//static
void FSProbeRelight::endFace()
{
    sProbe = nullptr;
    sEligible = false;
    sSceneKeyReady = false;
}

//static
bool FSProbeRelight::restoreGBuffer(LLRenderTarget& gbuffer)
{
    sSceneKeyReady = false;
    if (!face_usable(gbuffer))
    {
        return false;
    }
    LL_PROFILE_ZONE_SCOPED_CATEGORY_DISPLAY;

    sCameraKey = camera_key();
    sSceneKey = scene_key(sSceneStable);
    sSceneKeyReady = true;

    Slot* slot = find_slot(sProbe);
    const Face* stored = slot ? &slot->mFaces[sFace] : nullptr;
    if (!stored || !stored->mValid)
    {
        ++sMissNone;
        ++sFull;
        return false;
    }
    if (stored->mCameraKey != sCameraKey)
    {
        ++sMissCamera;
        ++sFull;
        return false;
    }
    if (!sSceneStable || stored->mSceneKey != sSceneKey)
    {
        ++sMissScene;
        ++sFull;
        return false;
    }
    static LLCachedControl<F32> max_stale(gSavedSettings, "FSPerfProbeMaxStaleSeconds", 120.f);
    F32 max_age = llclamp((F32)max_stale, 10.f, 600.f);
    if (stored->mTexturesPending || textures_pending())
    {
        max_age = llmin(max_age, TEXTURE_SETTLE_STALE);
    }
    const F32 age = gFrameTimeSeconds - stored->mTime;
    if (age < 0.f || age >= max_age)
    {
        ++sMissAge;
        ++sFull;
        return false;
    }

    {
        LL_PROFILE_GPU_ZONE("probe relight restore");
        if (!copy_face(*slot, sFace, gbuffer, false))
        {
            gbuffer.clear(); // a partial copy may have landed
            ++sFull;
            return false;
        }
        if (!reset_sky(*slot, sFace))
        {
            // back to the cleared G-buffer the full render expects
            gbuffer.clear();
            ++sFull;
            return false;
        }
    }
    slot->mLastUse = gFrameTimeSeconds;
    ++sRelit;
    return true;
}

//static
void FSProbeRelight::storeGBuffer(LLRenderTarget& gbuffer)
{
    if (!sSceneKeyReady || !sSceneStable || !face_usable(gbuffer))
    {
        return;
    }
    LL_PROFILE_ZONE_SCOPED_CATEGORY_DISPLAY;
    LL_PROFILE_GPU_ZONE("probe relight store");

    Slot* slot = take_slot(sProbe);
    if (!slot)
    {
        return;
    }
    Face& face = slot->mFaces[sFace];
    face.mValid = false;
    if (!copy_face(*slot, sFace, gbuffer, true))
    {
        return;
    }
    face.mValid = true;
    face.mTime = gFrameTimeSeconds;
    face.mTexturesPending = textures_pending();
    face.mCameraKey = sCameraKey;
    face.mSceneKey = sSceneKey;
    slot->mLastUse = gFrameTimeSeconds;
    ++sStored;
}

//static
void FSProbeRelight::frameUpdate()
{
    if (!setting_on() || sFailed)
    {
        if (!sSlots.empty() || sLayout.mValid)
        {
            release_all();
        }
        return;
    }

    // the budget may have changed
    if (sLayout.mValid)
    {
        sMaxSlots = budget_slots();
        while (sSlots.size() > sMaxSlots)
        {
            // drop the one used longest ago
            size_t oldest = 0;
            for (size_t i = 1; i < sSlots.size(); ++i)
            {
                if (sSlots[i].mLastUse < sSlots[oldest].mLastUse)
                {
                    oldest = i;
                }
            }
            release_slot(sSlots[oldest]);
            sSlots.erase(sSlots.begin() + oldest);
        }
    }

    static LLFrameTimer timer;
    if (timer.getElapsedTimeF32() < LOG_INTERVAL)
    {
        return;
    }
    timer.reset();
    if (sRelit == 0 && sFull == 0)
    {
        return;
    }
    U32 used = 0;
    for (const Slot& slot : sSlots)
    {
        used += slot.mProbe ? 1 : 0;
    }
    LL_INFOS("FSProbes") << "Probe relight, last " << (S32)LOG_INTERVAL << " s: " << sRelit << " faces relit from stored G-buffers, "
                         << sFull << " rendered in full (" << sMissNone << " not stored, " << sMissCamera << " probe moved, "
                         << sMissScene << " scene changed, " << sMissAge << " too old), " << sStored << " stored, "
                         << sEvicted << " probes evicted; storage " << used << " of " << sMaxSlots << " probes, "
                         << (U32)((sSlots.size() * sLayout.mBytesPerProbe) / (1024 * 1024)) << " MB" << LL_ENDL;
    sRelit = sFull = sMissNone = sMissCamera = sMissScene = sMissAge = sStored = sEvicted = 0;
}

//static
void FSProbeRelight::forget(const LLReflectionMap* probe)
{
    if (sProbe == probe)
    {
        sProbe = nullptr;
        sEligible = false;
    }
    for (Slot& slot : sSlots)
    {
        if (slot.mProbe == probe)
        {
            // keep the textures for the next probe
            slot.mProbe = nullptr;
            slot.clearFaces();
            slot.mLastUse = 0.f;
        }
    }
}

//static
void FSProbeRelight::loadShaders()
{
    sSkyResetProgram.unload();
    sProgramTried = false;
}

//static
void FSProbeRelight::release()
{
    loadShaders();
    release_all();
    sProbe = nullptr;
    sEligible = false;
    sSceneKeyReady = false;
}
