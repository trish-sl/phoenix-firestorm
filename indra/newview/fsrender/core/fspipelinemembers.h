/**
 * @file fspipelinemembers.h
 * @brief The fork's LLPipeline member declarations, a fragment of the class body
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

// Not a normal header. pipeline.h includes it exactly once, inside class LLPipeline, as the last
// thing before the class's closing brace, so the fork's members (defined in fsrender/**) stay out
// of the Linden file. It has no include guard on purpose (no #ifndef, no #pragma once): it must
// not be included anywhere else, and the class it belongs to is defined only once.
//
// Each group keeps the access it had in pipeline.h, under an explicit label. Since the include is
// the last thing in the class, these labels can't change the access of any Linden declaration.
// Groups are in their original order, comments as they were.

private:
    friend class FSPostChain; // render-architecture: renderFinalize's stages (fsrender/post/fspostchain.h)
    // render-architecture 1c: renderDeferredLighting's stages (fsrender/lighting/pipeline_deferredlighting.cpp).
    // What they share, under the names the code had as locals.
    struct FSLightingFrame
    {
        F32 light_scale = 1.f;
        LLRenderTarget* screen_target = nullptr;
        LLRenderTarget* deferred_light_target = nullptr;
        bool fs_tiles_classified = false;
        LLViewerCamera* camera = nullptr;
        glm::mat4 mat{ 1.f };
        bool fs_cl_collected = false;
    };
    void fsLightSunShadowAndAO(FSLightingFrame& f);
    void fsLightBlurLightMap(FSLightingFrame& f);
    void fsLightPhotoShadows(FSLightingFrame& f);
    void fsLightSoften(FSLightingFrame& f);
    void fsLightLocalLights(FSLightingFrame& f);
    // render-architecture 1c: the local lights stage's parts and what they share
    struct FSLocalLightsFrame
    {
        std::list<LLVector4> fullscreen_lights;             // point lights the camera is inside
        LLDrawable::drawable_list_t spot_lights;            // spotlights the camera is outside
        LLDrawable::drawable_list_t fullscreen_spot_lights; // and inside
        std::shared_ptr<LLSettingsSky> psky;
        std::list<LLVector4> light_colors;
        std::list<S32> fs_light_slots;                      // FSRenderLocalLightShadows: each full screen light's slot
        U64 fs_count = 0;                                   // FSRenderGPUTimings: 1 when this view's lights are counted
        bool fs_fast_lights = false;                        // FSPerfProbeFastLights
        bool fs_batch_spots = false;                        // FSPerfBatchedSpotLights
        S32 local_light_count = 0;                          // RenderLocalLightCount
    };
    void fsLocalLightVolumes(FSLightingFrame& f, FSLocalLightsFrame& l);
    void fsLocalQueueBatchedSpots(FSLightingFrame& f, FSLocalLightsFrame& l);
    void fsLocalSpotVolumes(FSLightingFrame& f, FSLocalLightsFrame& l);
    void fsLocalFullscreenLights(FSLightingFrame& f, FSLocalLightsFrame& l);
    void fsLocalFlushBatchedSpots(FSLightingFrame& f, FSLocalLightsFrame& l);
    void fsLightRlvSphereDepth(FSLightingFrame& f);
    void fsLightForwardPass(FSLightingFrame& f);
    // render-architecture 1c: generateSunShadow's stages (fsrender/shadows/pipeline_sunshadow.cpp).
    // What they share, under the names the code had as locals.
    struct FSSunShadowFrame
    {
        LLCamera* camera = nullptr;
        glm::mat4 saved_proj;
        glm::mat4 saved_view;
        glm::mat4 inv_view;
        glm::mat4 view[6];
        glm::mat4 proj[6];
        LLPlane shadow_near_clip;
        LLVector3 lightDir;
        LLVector3 at;
        LLVector3 up;
        bool texel_snap = false;
        LLCullResult* fs_main_cull = nullptr;
        F32 near_clip = 0.f;
        bool skip_cascade[4] = { false, false, false, false };
        F32 dist[5] = {};
        bool have_union_cull = false;           // RenderShadowCullMode 1: one cull for every cascade, in union_result
        LLCullResult* union_result = nullptr;
    };
    void fsShadowSunCascades(FSSunShadowFrame& f);
    void fsShadowCascade(FSSunShadowFrame& f, S32 j);
    void fsShadowProjectors(FSSunShadowFrame& f);

public:
    // GCP: screen-space reflections
    void buildHiZBuffer();
    void renderSSRTrace();
    void renderSSRWater();
    void filterSSRBuffer();

    void getExposureRange(F32& exp_min, F32& exp_max);
    void setExposureAdaptation(LLGLSLShader* shader, F32& exp_min, F32& exp_max); // Eye adaptation controls

    // FSPerfShadowPointCloudFromCull: shadow receiver bounds taken once per sun shadow update from the camera cull
    void gatherShadowReceiverBounds();
    bool getCulledVisibleExtents(LLCamera& camera, LLVector3& min, LLVector3& max);
    std::vector<LLVector4a> mShadowReceiverBounds;  // per group: object bounds center, size, extents min, max
    bool mUseShadowReceiverBounds = false;
    // FSPerfShadowMergedBatches: the untextured opaque shadow batches of every pass type in one
    // With FSPerfShadowSinglePassAlpha the grass (FS_SHADOW_SP_GRASS) and the GLTF alpha masked casters
    // (FS_SHADOW_SP_GLTF_MASK) are recorded too.
                           FS_SHADOW_SP_MATERIAL_MASK, FS_SHADOW_SP_GRASS, FS_SHADOW_SP_GLTF_MASK,
                           FS_SHADOW_SP_KINDS };
    // once over the union cull; each cascade then only takes its groups' draw infos and marks its drawables
    bool                    mFSShadowSharedSort = false;    // the sun cascade loop uses the shared sort
    void fsShadowSharedSortBegin(LLCamera& camera, LLCullResult& union_result);
    void fsShadowSharedSortCascade(LLCamera& camera, LLCullResult& result);
    void fsShadowSharedSortEnd();
    // FSPerfParallelShadowCull (fsparallelcull.cpp): the sun cascade loop sets every cascade up and

    bool postSortBuildRenderMapParallel(LLCamera& camera); // FSPerfParallelPostSort




    // Reflection probe faces share two sun cascades fitted around the probe instead of
    // culling and rendering their own pair for each of the 12 faces. Returns false to use the normal path.
    bool generateProbeSunShadow(LLCamera& camera, const LLVector3& light_dir, const LLPlane& shadow_near_clip,
                                const glm::mat4& inv_view, glm::mat4* view, glm::mat4* proj);
    struct ProbeShadowCache
    {
        bool mValid = false;
        LLVector3 mEye;
        LLVector3 mLightDir;
        U32 mShadowTex[2] = { 0, 0 };
        U32 mShadowWidth = 0;
        U32 mCasterTypes = 0; // caster render types enabled (dynamic probes add avatars, the default probe has no objects)
        F32 mTime = 0.f;
        LLVector4 mClipPlanes;
        glm::mat4 mView[2];
        glm::mat4 mProj[2];
    };
    ProbeShadowCache mProbeShadowCache;

    // FSRenderVolumetricFog: the drawables of the local lights near the camera (mNearbyLights), nearest first

    const LLDrawable::ordered_drawable_set_t& getLights() const { return mLights; } // probe light signatures

    // culled (0 = no limit), see RenderShadowMinCasterTexels
    static F32              sShadowMinCasterSize;
    static bool             isShadowCasterTooSmall(LLSpatialGroup* group, F32 min_size);

    // The scene before the post-water alpha pass, colour and depth together, for the
    void fsStageScreenSpaceReflections();

    // GCP: screen-space reflections, traced before the lighting pass. Opaque surfaces,

    // Sun rays, bloom, colour grading and lens effects
    LLRenderTarget          mSunRayMap;
    LLRenderTarget          mUnderwaterRayMap;  // Underwater light rays, as mSunRayMap
    static constexpr U32    FS_BLOOM_MAX_LEVELS = 8;
    static constexpr U32    FS_BLOOM_MAX_EXTRA = 3;     // levels above the screen's, for a scene larger than the screen
    LLRenderTarget          mBloomLevels[FS_BLOOM_MAX_LEVELS + FS_BLOOM_MAX_EXTRA];
    U32                     mBloomLevelCount = 0;       // levels summed this frame, 0 when bloom is off
    LLPointer<LLImageGL>    mColorGradeLUT;
    std::string             mColorGradeLUTName;
    S32                     mColorGradeLUTSize = 0;
    struct LensDoF          // this frame's depth of field, for chromatic aberration that follows it
    {
        bool mActive = false;
        F32 mFocalDistance = 0.f;
        F32 mBlurConstant = 0.f;
        F32 mTanPixelAngle = 0.f;
        F32 mMagnification = 0.f;
        F32 mMaxCoF = 0.f;
    } mLensDoF;

    void renderSunRays();
    void renderUnderwaterRays(); // Underwater light rays
    void renderSpotVolumetrics();
    // Dust motes in the sunbeams and projector cones (FSRenderDustMotes). The two
    void renderBloom();
    bool renderLensEffects(LLRenderTarget* src, LLRenderTarget* dst);
    void bindColorGrading(LLGLSLShader* shader);
    void loadColorGradeLUT(const std::string& name);
    void releaseFSPostTargets();

    // Avatars only snapshot. A snapshot renders each tile four times: the full scene (exposure,
    // reflections, shadows and probes), the avatars over a black background, the avatars over a
    // white one, then the coverage mask through the same final pass as the colour.
    enum EAvatarOnlyPass : S32
    {
        AVATAR_ONLY_OFF = 0,
        AVATAR_ONLY_BLACK,  // keep the linear HDR frame for the white pass to compare with
        AVATAR_ONLY_WHITE,  // build the matte, then tone map the un-premultiplied colour
        AVATAR_ONLY_ALPHA,  // present the coverage mask instead of the scene
    };
    static S32              sAvatarOnlyPass;
    static bool             isAvatarOnlyRender();       // the main camera of an avatars only pass
    static bool             canRenderAvatarOnly();
    LLRenderTarget          mAvatarOnlyBlack;           // linear HDR, avatars over black
    LLRenderTarget          mAvatarOnlyColor;           // linear HDR, un-premultiplied avatar colour
    LLRenderTarget          mAvatarOnlyAlpha;           // coverage in rgb
    void renderAvatarOnlyBackground();
    bool renderAvatarOnlyMatte();
    void presentAvatarOnlyAlpha();
    void releaseAvatarOnlyTargets();

    // What an avatars only snapshot includes besides avatars and attachments, read from
    // the settings by beginAvatarOnlySnapshot(). Options inspired by secondlife/viewer#6074 (shadoskill).
    static bool             sAvatarOnlyAnimesh;         // FSSnapshotAvatarsOnlyAnimesh: animesh that is not worn
    static bool             sAvatarOnlySitObjects;      // FSSnapshotAvatarsOnlySitObjects: the linksets avatars sit on
    static bool             sAvatarOnlyParticles;       // FSSnapshotAvatarsOnlyParticles: particles scripts in attachments emit
    static bool             sAvatarOnlySelectedObjects; // FSSnapshotAvatarsOnlySelectedObjects: the linksets in the selection
    static std::set<const LLViewerObject*> sAvatarOnlySelectedRoots;
    static void             setAvatarOnlyPass(S32 pass);
    static bool             isAvatarOnlyPartition(U32 partition);           // culled by the avatars only passes
    static bool             isAvatarOnlyObject(const LLViewerObject* root); // kept by the avatars only passes
    void beginAvatarOnlySnapshot();
    void endAvatarOnlySnapshot();
    void dirtyAvatarOnlyParticles();
    std::vector<LLPointer<LLDrawable> > mAvatarOnlyActivated; // static selected roots given a bridge for the snapshot

    // Weighted blended order-independent transparency (the hybrid OIT's fringe, FSRenderAlphaVBOIT). One target,
    // two colour attachments: RGBA16F rgb = sum(colour * alpha * weight), a = product(1 - alpha),
    // and R16F sum(alpha * weight). Shares the main camera's depth buffer, never written.
    LLRenderTarget          mWBOITTarget;
    bool                    canUseWBOIT();              // this alpha pass may accumulate (main camera, an OIT setting on)
    void                    endWBOIT();                 // unbind, composite over mRT->screen
    void                    releaseWBOITTarget();
    // The frame endWBOIT last composited the main view's alpha in: mWBOITTarget's revealage (attachment 0 alpha) then
    // holds the last pool's see-through layers, which the sun rays' composites dim the rays behind them by
    U32                     mFSWBOITFrame = U32_MAX;

    // FSRenderAlphaGlassScattering (McGuire and Mara 2016): with it, mWBOITTarget's second attachment is

    // Coloured shadows (FSRenderColoredShadows). Sun cascades 0-1 each get an RGBA8
    S32                     mFSSunShadowCascade = -1;       // sun cascade renderShadow is drawing, -1 for any other shadow (FSRenderShadowAlphaCascades)
    // Shadow performance
    static bool             isBeyondAvatarShadowDistance(const LLVOAvatar* avatar);
    static bool             fsShadowSkipsAvatar(const LLVOAvatar* avatar); // FSRenderAvatarShadowCascades
    U32                     mShadowFrame = 0;               // main view shadow updates so far
    bool                    mFarCascadeValid[4] = {};       // the map holds a render the throttle can reuse
    U32                     mFarCascadeTex[4] = {};         // ...in this depth texture
    F32                     mFarCascadeClip[4] = {};        // split distances the far maps were rendered for
    LLVector3               mFarCascadeEye;                 // camera and sun at the last forced update
    LLVector3               mFarCascadeAt;
    LLVector3               mFarCascadeLight;
    struct SpotShadowState
    {
        const LLDrawable*   mLight = nullptr;               // identity only, never dereferenced
        LLVector3           mCenter;
        LLQuaternion        mRotation;
        LLVector3           mScale;
        LLVector3           mParams;
        F32                 mRadius = 0.f;
        U32                 mTex = 0;
        U32                 mFrame = 0;
        bool                mValid = false;

    // Projector shadow slots past the first two. Slots 0 and 1 keep the stock path

    // Coloured projector shadows (FSRenderColoredShadows and

    // Water scratch targets for the pack being rendered (see RenderTargetPack::waterDis)
    LLRenderTarget& getWaterDisTarget() { return mRT == &mAuxillaryRT ? mRT->waterDis : mWaterDis; }
    // Optional pre-alpha depth snapshot for RLVa sphere post effect.
    LLRenderTarget              mRlvSphereDepth;


private:
    // pipeline.cpp's fork steps in allocating and releasing the screen and shadow targets
    // (fsrender/core/fspipeline.cpp). The allocations return false where the caller returns false.
    bool fsAllocateLightMap(U32 resX, U32 resY, S32 shadow_detail, bool ssao);   // allocateScreenBufferInternal
    void fsAllocateShadowBufferFullRes(U32 full_res_x, U32 full_res_y);          // allocateScreenBufferInternal
    bool fsAllocateRlvSphereDepth(U32 resX, U32 resY);                          // allocateScreenBufferInternal
    void fsAllocateSceneMap(U32 resX, U32 resY, GLuint screenFormat);           // allocateScreenBufferInternal, with SSR on
    void fsReleaseGLStages();                                                   // releaseGLBuffers
    void fsReleaseScreenBuffers();                                              // releaseScreenBuffers
    void fsReleaseSpotShadowState();                                            // releaseSpotShadowTargets
