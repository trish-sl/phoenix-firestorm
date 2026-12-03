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

    bool postSortBuildRenderMapParallel(LLCamera& camera); // FSPerfParallelPostSort




    // Reflection probe faces share two sun cascades fitted around the probe instead of

    // FSRenderVolumetricFog: the drawables of the local lights near the camera (mNearbyLights), nearest first

    const LLDrawable::ordered_drawable_set_t& getLights() const { return mLights; } // probe light signatures


    // The scene before the post-water alpha pass, colour and depth together, for the
    void fsStageScreenSpaceReflections();

    // GCP: screen-space reflections, traced before the lighting pass. Opaque surfaces,

    // Sun rays, bloom, colour grading and lens effects
    LLRenderTarget          mSunRayMap;
    LLRenderTarget          mUnderwaterRayMap;  // Underwater light rays, as mSunRayMap
    static constexpr U32    FS_BLOOM_MAX_LEVELS = 8;
    void renderSpotVolumetrics();
    // Dust motes in the sunbeams and projector cones (FSRenderDustMotes). The two

    // Weighted blended order-independent transparency (the hybrid OIT's fringe, FSRenderAlphaVBOIT). One target,

    // FSRenderAlphaGlassScattering (McGuire and Mara 2016): with it, mWBOITTarget's second attachment is

    // Coloured shadows (FSRenderColoredShadows). Sun cascades 0-1 each get an RGBA8

    // Projector shadow slots past the first two. Slots 0 and 1 keep the stock path

    // Coloured projector shadows (FSRenderColoredShadows and

    // Water scratch targets for the pack being rendered (see RenderTargetPack::waterDis)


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
