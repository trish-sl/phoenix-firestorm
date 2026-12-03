/**
 * @file pipeline_postchain.cpp
 * @brief Rendering pipeline: glow, anti-aliasing, CAS, DoF and the post chain (renderFinalize). Split from pipeline.cpp (2026-12-03, render-architecture), code moved unchanged.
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

#if LL_CLANG
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wunused-variable"
#elif LL_GNUC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wrestrict"
#endif
#ifndef LL_WINDOWS
#define A_GCC 1
#endif
#define A_CPU 1
#include "app_settings/shaders/class1/deferred/CASF.glsl" // This is also C++
#if LL_CLANG
#pragma clang diagnostic pop
#elif LL_GNUC
#pragma GCC diagnostic pop
#endif

// ---- pipeline.cpp lines 11531-12915 (from LLPipeline::generateGlow) ----
// </FS:Trish>

void LLPipeline::generateGlow(LLRenderTarget* src)
{
    LL_PROFILE_GPU_ZONE("glow generate");
    if (sRenderGlow)
    {
        mGlow[2].bindTarget();
        mGlow[2].clear();

        gGlowExtractProgram.bind();
        F32 maxAlpha = RenderGlowMaxExtractAlpha;
        F32 warmthAmount = RenderGlowWarmthAmount;
        LLVector3 lumWeights = RenderGlowLumWeights;
        LLVector3 warmthWeights = RenderGlowWarmthWeights;

        gGlowExtractProgram.uniform1f(LLShaderMgr::GLOW_MIN_LUMINANCE, 9999);
        gGlowExtractProgram.uniform1f(LLShaderMgr::GLOW_MAX_EXTRACT_ALPHA, maxAlpha);
        gGlowExtractProgram.uniform3f(LLShaderMgr::GLOW_LUM_WEIGHTS, lumWeights.mV[0], lumWeights.mV[1],
            lumWeights.mV[2]);
        gGlowExtractProgram.uniform3f(LLShaderMgr::GLOW_WARMTH_WEIGHTS, warmthWeights.mV[0], warmthWeights.mV[1],
            warmthWeights.mV[2]);
        gGlowExtractProgram.uniform1f(LLShaderMgr::GLOW_WARMTH_AMOUNT, warmthAmount);

        if (RenderGlowNoise)
        {
            S32 channel = gGlowExtractProgram.enableTexture(LLShaderMgr::GLOW_NOISE_MAP);
            if (channel > -1)
            {
                gGL.getTexUnit(channel)->bindManual(LLTexUnit::TT_TEXTURE, mTrueNoiseMap);
                gGL.getTexUnit(channel)->setTextureFilteringOption(LLTexUnit::TFO_POINT);
            }
            gGlowExtractProgram.uniform2f(LLShaderMgr::DEFERRED_SCREEN_RES,
                                          (GLfloat)mGlow[2].getWidth(),
                                          (GLfloat)mGlow[2].getHeight());
        }

        {
            LLGLEnable blend_on(GL_BLEND);

            gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);

            gGlowExtractProgram.bindTexture(LLShaderMgr::DIFFUSE_MAP, src);

            gGL.color4f(1, 1, 1, 1);
            gPipeline.enableLightsFullbright();

            mScreenTriangleVB->setBuffer();
            mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);

            mGlow[2].flush();
        }

        gGlowExtractProgram.unbind();

        // power of two between 1 and 1024
        U32 glowResPow = RenderGlowResolutionPow;
        const U32 glow_res = llmax(1, llmin(1024, 1 << glowResPow));

        S32 kernel = RenderGlowIterations * 2;
        F32 delta = RenderGlowWidth / glow_res;
        // Use half the glow width if we have the res set to less than 9 so that it looks
        // almost the same in either case.
        if (glowResPow < 9)
        {
            delta *= 0.5f;
        }
        F32 strength = RenderGlowStrength;

        gGlowProgram.bind();
        gGlowProgram.uniform1f(LLShaderMgr::GLOW_STRENGTH, strength);

        for (S32 i = 0; i < kernel; i++)
        {
            mGlow[i % 2].bindTarget();
            mGlow[i % 2].clear();

            if (i == 0)
            {
                gGlowProgram.bindTexture(LLShaderMgr::DIFFUSE_MAP, &mGlow[2]);
            }
            else
            {
                gGlowProgram.bindTexture(LLShaderMgr::DIFFUSE_MAP, &mGlow[(i - 1) % 2]);
            }

            if (i % 2 == 0)
            {
                gGlowProgram.uniform2f(LLShaderMgr::GLOW_DELTA, delta, 0);
            }
            else
            {
                gGlowProgram.uniform2f(LLShaderMgr::GLOW_DELTA, 0, delta);
            }

            mScreenTriangleVB->setBuffer();
            mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);

            mGlow[i % 2].flush();
        }

        gGlowProgram.unbind();

    }
    else // !sRenderGlow, skip the glow ping-pong and just clear the result target
    {
        mGlow[1].bindTarget();
        mGlow[1].clear();
        mGlow[1].flush();
    }
}

void LLPipeline::applyCAS(LLRenderTarget* src, LLRenderTarget* dst)
{
    // <FS:Trish> FSRenderTAA: its own sharpness while it runs
    //static LLCachedControl<F32> cas_sharpness(gSavedSettings, "RenderCASSharpness", 0.4f);
    static LLCachedControl<F32> cas_setting(gSavedSettings, "RenderCASSharpness", 0.4f);
    const F32 cas_sharpness = sFSCASSharpness >= 0.f ? sFSCASSharpness : (F32)cas_setting;
    // </FS:Trish>
    LL_PROFILE_GPU_ZONE("cas");
    if (cas_sharpness == 0.0f || !gCASProgram.isComplete() || !gCASLegacyGammaProgram.isComplete())
    {
        gPipeline.copyRenderTarget(src, dst);
        return;
    }

    LLGLSLShader* sharpen_shader = &gCASProgram;
    static LLCachedControl<bool> should_auto_adjust(gSavedSettings, "RenderSkyAutoAdjustLegacy", false);

    LLSettingsSky::ptr_t psky = LLEnvironment::instance().getCurrentSky();
    //bool legacy_gamma = psky->getReflectionProbeAmbiance(should_auto_adjust) == 0.f;
    bool legacy_gamma = !sFSCASLate && psky->getReflectionProbeAmbiance(should_auto_adjust) == 0.f; // <FS:Trish/> after AA the tone mapper applied it
    if(legacy_gamma)
    {
        sharpen_shader = &gCASLegacyGammaProgram;
    }

    // Bind setup:
    dst->bindTarget();

    sharpen_shader->bind();

    {
        static LLStaticHashedString cas_param_0("cas_param_0");
        static LLStaticHashedString cas_param_1("cas_param_1");
        static LLStaticHashedString out_screen_res("out_screen_res");

        varAU4(const0);
        varAU4(const1);
        CasSetup(const0, const1,
            // <FS:Trish> FSRenderTAA: a value now
            //cas_sharpness(),             // Sharpness tuning knob (0.0 to 1.0).
            cas_sharpness,               // Sharpness tuning knob (0.0 to 1.0).
            // </FS:Trish>
            (AF1)src->getWidth(), (AF1)src->getHeight(),  // Input size.
            (AF1)dst->getWidth(), (AF1)dst->getHeight()); // Output size.

        sharpen_shader->uniform4uiv(cas_param_0, 1, const0);
        sharpen_shader->uniform4uiv(cas_param_1, 1, const1);

        sharpen_shader->uniform2f(out_screen_res, (AF1)dst->getWidth(), (AF1)dst->getHeight());
    }
    // <FS:Trish> Debanding dither; after AA the tone mapper dithered already
    //fs_set_deband(*sharpen_shader, dst == &mPostPingMap && fs_post_chain_8bit()); // <FS:Trish/> Debanding dither
    fs_set_deband(*sharpen_shader, !sFSCASLate && dst == &mPostPingMap && fs_post_chain_8bit());
    static LLStaticHashedString s_cas_srgb("fs_cas_srgb");
    sharpen_shader->uniform1i(s_cas_srgb, sFSCASLate ? 1 : 0); // display encoded input, see CASF.glsl
    // </FS:Trish>

    sharpen_shader->bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, src, false, LLTexUnit::TFO_POINT);

    // Draw
    gPipeline.mScreenTriangleVB->setBuffer();
    gPipeline.mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);

    sharpen_shader->unbind();

    dst->flush();
}

void LLPipeline::applyFXAA(LLRenderTarget* src, LLRenderTarget* dst)
{
    LL_PROFILE_GPU_ZONE("FXAA");
    {
        llassert(!gCubeSnapshot);
        bool multisample = RenderFSAAType == 1 && gFXAAProgram[0].isComplete() && mFXAAMap.isComplete();

        // Present everything.
        if (multisample)
        {
            LL_PROFILE_GPU_ZONE("aa");
            S32 width = dst->getWidth();
            S32 height = dst->getHeight();

            // bake out texture2D with RGBL for FXAA shader
            mFXAAMap.bindTarget();
            //mFXAAMap.clear(GL_COLOR_BUFFER_BIT); // <FS:Trish/> the bake writes every pixel, blend is off in renderFinalize

            LLGLSLShader* shader = &gGlowCombineFXAAProgram;
            shader->bind();

            S32 channel = shader->enableTexture(LLShaderMgr::DEFERRED_DIFFUSE, src->getUsage());
            if (channel > -1)
            {
                src->bindTexture(0, channel, LLTexUnit::TFO_BILINEAR);
            }

            {
                LLGLDepthTest depth_test(GL_TRUE, GL_TRUE, GL_ALWAYS);
                mScreenTriangleVB->setBuffer();
                mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
            }

            shader->disableTexture(LLShaderMgr::DEFERRED_DIFFUSE, src->getUsage());
            shader->unbind();

            mFXAAMap.flush();

            dst->bindTarget();

            static LLCachedControl<U32> aa_quality(gSavedSettings, "RenderFSAASamples", 0U);
            U32 fsaa_quality = std::clamp(aa_quality(), 0U, 3U);

            shader = &gFXAAProgram[fsaa_quality];
            shader->bind();

            channel = shader->enableTexture(LLShaderMgr::DIFFUSE_MAP, mFXAAMap.getUsage());
            if (channel > -1)
            {
                mFXAAMap.bindTexture(0, channel, LLTexUnit::TFO_BILINEAR);
            }

            F32 scale_x = (F32)width / mFXAAMap.getWidth();
            F32 scale_y = (F32)height / mFXAAMap.getHeight();
            shader->uniform2f(LLShaderMgr::FXAA_TC_SCALE, scale_x, scale_y);
            shader->uniform2f(LLShaderMgr::FXAA_RCP_SCREEN_RES, 1.f / width * scale_x, 1.f / height * scale_y);
            shader->uniform4f(LLShaderMgr::FXAA_RCP_FRAME_OPT, -0.5f / width * scale_x, -0.5f / height * scale_y,
                0.5f / width * scale_x, 0.5f / height * scale_y);
            shader->uniform4f(LLShaderMgr::FXAA_RCP_FRAME_OPT2, -2.f / width * scale_x, -2.f / height * scale_y,
                2.f / width * scale_x, 2.f / height * scale_y);

            {
                LLGLDepthTest depth_test(GL_TRUE, GL_TRUE, GL_ALWAYS);
                S32 depth_channel = shader->getTextureChannel(LLShaderMgr::DEFERRED_DEPTH);
                gGL.getTexUnit(depth_channel)->bind(&mRT->deferredScreen, true);

                mScreenTriangleVB->setBuffer();
                mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
            }

            shader->unbind();
            dst->flush();
        }
        else {
            copyRenderTarget(src, dst);
        }
    }
}

void LLPipeline::generateSMAABuffers(LLRenderTarget* src)
{
    llassert(!gCubeSnapshot);
    bool multisample = RenderFSAAType == 2 && gSMAAEdgeDetectProgram[0].isComplete() && mFXAAMap.isComplete() && mSMAABlendBuffer.isComplete();

    // Present everything.
    if (multisample)
    {
        LL_PROFILE_GPU_ZONE("SMAA Edge");
        static LLCachedControl<U32> aa_quality(gSavedSettings, "RenderFSAASamples", 0U);
        U32 fsaa_quality = std::clamp(aa_quality(), 0U, 3U);

        S32 width = src->getWidth();
        S32 height = src->getHeight();

        float rt_metrics[] = { 1.f / width, 1.f / height, (float)width, (float)height };

        LLGLDepthTest    depth(GL_FALSE, GL_FALSE);

        static LLCachedControl<bool> use_sample(gSavedSettings, "RenderSMAAUseSample", false);
        //static LLCachedControl<bool> use_stencil(gSavedSettings, "RenderSMAAUseStencil", true);
        {
            //LLGLState stencil(GL_STENCIL_TEST, use_stencil);

            // Bind setup:
            LLRenderTarget& dest = mFXAAMap;
            LLGLSLShader& edge_shader = gSMAAEdgeDetectProgram[fsaa_quality];

            dest.bindTarget();
            dest.clear(GL_COLOR_BUFFER_BIT);

            edge_shader.bind();
            edge_shader.uniform4fv(sSmaaRTMetrics, 1, rt_metrics);

            S32 channel = edge_shader.enableTexture(LLShaderMgr::DEFERRED_DIFFUSE, src->getUsage());
            if (channel > -1)
            {
                if (!use_sample)
                {
                    src->bindTexture(0, channel, LLTexUnit::TFO_BILINEAR);
                }
                else
                {
                    gGL.getTexUnit(channel)->bindManual(LLTexUnit::TT_TEXTURE, mSMAASampleMap);
                    gGL.getTexUnit(channel)->setTextureFilteringOption(LLTexUnit::TFO_BILINEAR);
                }
                gGL.getTexUnit(channel)->setTextureAddressMode(LLTexUnit::TAM_CLAMP);
            }

            //if (use_stencil)
            //{
            //    glStencilFunc(GL_ALWAYS, 1, 0xFF);
            //    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
            //    glStencilMask(0xFF);
            //}
            mScreenTriangleVB->setBuffer();
            mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);

            edge_shader.unbind();
            dest.flush();

            gGL.getTexUnit(channel)->unbindFast(LLTexUnit::TT_TEXTURE);
        }

        {
            //LLGLState stencil(GL_STENCIL_TEST, use_stencil);

            // Bind setup:
            LLRenderTarget& dest = mSMAABlendBuffer;
            LLGLSLShader& blend_weights_shader = gSMAABlendWeightsProgram[fsaa_quality];

            dest.bindTarget();
            dest.clear(GL_COLOR_BUFFER_BIT);

            blend_weights_shader.bind();
            blend_weights_shader.uniform4fv(sSmaaRTMetrics, 1, rt_metrics);

            S32 edge_tex_channel = blend_weights_shader.enableTexture(LLShaderMgr::SMAA_EDGE_TEX, mFXAAMap.getUsage());
            if (edge_tex_channel > -1)
            {
                mFXAAMap.bindTexture(0, edge_tex_channel, LLTexUnit::TFO_BILINEAR);
                gGL.getTexUnit(edge_tex_channel)->setTextureAddressMode(LLTexUnit::TAM_CLAMP);
            }
            S32 area_tex_channel = blend_weights_shader.enableTexture(LLShaderMgr::SMAA_AREA_TEX, LLTexUnit::TT_TEXTURE);
            if (area_tex_channel > -1)
            {
                gGL.getTexUnit(area_tex_channel)->bindManual(LLTexUnit::TT_TEXTURE, mSMAAAreaMap);
                gGL.getTexUnit(area_tex_channel)->setTextureFilteringOption(LLTexUnit::TFO_BILINEAR);
                gGL.getTexUnit(area_tex_channel)->setTextureAddressMode(LLTexUnit::TAM_CLAMP);
            }
            S32 search_tex_channel = blend_weights_shader.enableTexture(LLShaderMgr::SMAA_SEARCH_TEX, LLTexUnit::TT_TEXTURE);
            if (search_tex_channel > -1)
            {
                gGL.getTexUnit(search_tex_channel)->bindManual(LLTexUnit::TT_TEXTURE, mSMAASearchMap);
                gGL.getTexUnit(search_tex_channel)->setTextureFilteringOption(LLTexUnit::TFO_BILINEAR);
                gGL.getTexUnit(search_tex_channel)->setTextureAddressMode(LLTexUnit::TAM_CLAMP);
            }

            //if (use_stencil)
            //{
            //    glStencilFunc(GL_EQUAL, 1, 0xFF);
            //    glStencilMask(0x00);
            //}
            mScreenTriangleVB->setBuffer();
            mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
            //if (use_stencil)
            //{
            //    glStencilFunc(GL_ALWAYS, 0, 0xFF);
            //}
            blend_weights_shader.unbind();
            dest.flush();
            gGL.getTexUnit(edge_tex_channel)->unbindFast(LLTexUnit::TT_TEXTURE);
            gGL.getTexUnit(area_tex_channel)->unbindFast(LLTexUnit::TT_TEXTURE);
            gGL.getTexUnit(search_tex_channel)->unbindFast(LLTexUnit::TT_TEXTURE);
        }
    }
}

void LLPipeline::applySMAA(LLRenderTarget* src, LLRenderTarget* dst)
{
    LL_PROFILE_GPU_ZONE("SMAA");
    llassert(!gCubeSnapshot);
    bool multisample = RenderFSAAType == 2 && gSMAAEdgeDetectProgram[0].isComplete() && mFXAAMap.isComplete() && mSMAABlendBuffer.isComplete();

    // Present everything.
    if (multisample)
    {
        static LLCachedControl<U32> aa_quality(gSavedSettings, "RenderFSAASamples", 0U);
        U32 fsaa_quality = std::clamp(aa_quality(), 0U, 3U);

        S32 width = src->getWidth();
        S32 height = src->getHeight();

        float rt_metrics[] = { 1.f / width, 1.f / height, (float)width, (float)height };

        LLGLDepthTest    depth(GL_FALSE, GL_FALSE);

        static LLCachedControl<bool> use_sample(gSavedSettings, "RenderSMAAUseSample", false);
        //static LLCachedControl<bool> use_stencil(gSavedSettings, "RenderSMAAUseStencil", true);

        {
            //LLGLDisable stencil(GL_STENCIL_TEST);

            // Bind setup:
            LLRenderTarget* bound_target = dst;
            LLGLSLShader& blend_shader = gSMAANeighborhoodBlendProgram[fsaa_quality];

            bound_target->bindTarget();
            bound_target->clear(GL_COLOR_BUFFER_BIT);

            blend_shader.bind();
            blend_shader.uniform4fv(sSmaaRTMetrics, 1, rt_metrics);

            S32 diffuse_channel = blend_shader.enableTexture(LLShaderMgr::DEFERRED_DIFFUSE);
            if(diffuse_channel > -1)
            {
                src->bindTexture(0, diffuse_channel, LLTexUnit::TFO_BILINEAR);
                gGL.getTexUnit(diffuse_channel)->setTextureAddressMode(LLTexUnit::TAM_CLAMP);
            }

            S32 blend_channel = blend_shader.enableTexture(LLShaderMgr::SMAA_BLEND_TEX);
            if (blend_channel > -1)
            {
                mSMAABlendBuffer.bindTexture(0, blend_channel, LLTexUnit::TFO_BILINEAR);
            }

            mScreenTriangleVB->setBuffer();
            mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);

            bound_target->flush();
            blend_shader.unbind();
            gGL.getTexUnit(diffuse_channel)->unbindFast(LLTexUnit::TT_TEXTURE);
            gGL.getTexUnit(blend_channel)->unbindFast(LLTexUnit::TT_TEXTURE);
        }
    }
    else
    {
        copyRenderTarget(src, dst);
    }
}

void LLPipeline::copyRenderTarget(LLRenderTarget* src, LLRenderTarget* dst)
{

    LL_PROFILE_GPU_ZONE("copyRenderTarget");
    dst->bindTarget();

    gDeferredPostNoDoFProgram.bind();

    gDeferredPostNoDoFProgram.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, src);
    gDeferredPostNoDoFProgram.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &mRT->deferredScreen, true);

    {
        mScreenTriangleVB->setBuffer();
        mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
    }

    gDeferredPostNoDoFProgram.unbind();

    dst->flush();
}

void LLPipeline::combineGlow(LLRenderTarget* src, LLRenderTarget* dst)
{
    LL_PROFILE_GPU_ZONE("glow combine");

    // Go ahead and do our glow combine here in our destination.  We blit this later into the front buffer.
    dst->bindTarget();

    {

        gGlowCombineProgram.bind();

        gGlowCombineProgram.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, src);
        gGlowCombineProgram.bindTexture(LLShaderMgr::DEFERRED_EMISSIVE, &mGlow[1]);

        mScreenTriangleVB->setBuffer();
        mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
    }

    dst->flush();
}

// <FS:Beq> updated Vignette code (based on original Exo Vignette)
bool LLPipeline::renderVignette(LLRenderTarget* src, LLRenderTarget* dst)
{
    if (RenderVignette.mV[0] > 0.f)
    {
        LL_PROFILE_GPU_ZONE("Vignette");
        dst->bindTarget();
        LLGLSLShader *shader = &gPostVignetteProgram;

        // bind the progam and output to screentriangle VBO
        shader->bind();

        S32 channel = shader->enableTexture(LLShaderMgr::DEFERRED_DIFFUSE, src->getUsage());
        if (channel > -1)
        {
            src->bindTexture(0, channel, LLTexUnit::TFO_POINT);
        }
        else
        {
            LL_ERRS("vignette") << "Failed to bind diffuse texture" << LL_ENDL;
        }

        shader->uniform2f(
            LLShaderMgr::DEFERRED_SCREEN_RES,
            (GLfloat)dst->getWidth(),
            (GLfloat)dst->getHeight());
        shader->uniform3fv(
            LLShaderMgr::RENDER_VIGNETTE,
            1,
            RenderVignette.mV);

        mScreenTriangleVB->setBuffer();
        mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
        stop_glerror();

        shader->disableTexture(LLShaderMgr::DEFERRED_DIFFUSE, src->getUsage());
        shader->unbind();
        dst->flush();
        return true;
    }
    else
    {
        return false;
    }
}
// </FS:Beq>

// <FS:Beq> Render Snapshot frame oerlay
bool LLPipeline::renderSnapshotFrame(LLRenderTarget* src, LLRenderTarget* dst)
{
    static LLCachedControl<bool> show_frame(gSavedSettings, "FSSnapshotShowCaptureFrame", false);
    static LLCachedControl<bool> show_guides(gSavedSettings, "FSSnapshotShowGuides", false);

    mSnapshotGuideState.active = false;
    mSnapshotGuideState.show_guides = false;

    // <FS:Trish> The cheap tests first: the style string copy and comparisons and the four floater lookups by
    // name below ran every frame, then this returned anyway whenever the capture frame is off
    if (!show_frame || !gPipeline.hasRenderDebugFeatureMask(LLPipeline::RENDER_DEBUG_FEATURE_UI))
    {
        return false;
    }
    // </FS:Trish>

    float left   = 0.f;
    float top    = 0.f;
    float right  = 1.f;
    float bottom = 1.f;        

    // TODO - add debug settings to control the appearance of the snapshot frameand guides
    static LLCachedControl<LLColor3> border_color(gSavedSettings, "FSSnapshotFrameBorderColor", LLColor3(1.f, 0.f, 0.f));    
    static LLCachedControl<LLColor3> guide_color(gSavedSettings, "FSSnapshotFrameGuideColor", LLColor3(1.f, 1.f, 0.f));    
    static LLCachedControl<F32> border_thickness(gSavedSettings, "FSSnapshotFrameBorderWidth", 2.0f);    
    static LLCachedControl<F32> guide_thickness(gSavedSettings, "FSSnapshotFrameGuideWidth", 2.0f);    
    static LLCachedControl<F32> guide_visibility(gSavedSettings, "FSSnapshotGuideVisibility", 0.5f);
    static LLCachedControl<std::string> guide_style_setting(gSavedSettings, "FSSnapshotGuideStyle", std::string("rule_of_thirds"));

    SnapshotGuideState::Style guide_style = SnapshotGuideState::Style::RuleOfThirds;
    SnapshotGuideState::GoldenOrientation golden_orientation = SnapshotGuideState::GoldenOrientation::TopLeft;
    const std::string style_value = guide_style_setting();
    if (style_value == "golden_ratio" || style_value == "golden_ratio_top_left")
    {
        guide_style = SnapshotGuideState::Style::GoldenRatio;
        golden_orientation = SnapshotGuideState::GoldenOrientation::TopLeft;
    }
    else if (style_value == "golden_ratio_top_right")
    {
        guide_style = SnapshotGuideState::Style::GoldenRatio;
        golden_orientation = SnapshotGuideState::GoldenOrientation::TopRight;
    }
    else if (style_value == "golden_ratio_bottom_left")
    {
        guide_style = SnapshotGuideState::Style::GoldenRatio;
        golden_orientation = SnapshotGuideState::GoldenOrientation::BottomLeft;
    }
    else if (style_value == "golden_ratio_bottom_right")
    {
        guide_style = SnapshotGuideState::Style::GoldenRatio;
        golden_orientation = SnapshotGuideState::GoldenOrientation::BottomRight;
    }
    else if (style_value == "diagonal")
    {
        guide_style = SnapshotGuideState::Style::Diagonal;
    }
    else
    {
        guide_style = SnapshotGuideState::Style::RuleOfThirds;
    }
    const F32 guide_visibility_value = show_guides ? (F32)guide_visibility : 0.f;
    const bool simple_snapshot_visible = LLFloaterReg::instanceVisible("simple_snapshot");
    const bool flickr_snapshot_visible = LLFloaterReg::instanceVisible("flickr");
    const bool primfeed_snapshot_visible = LLFloaterReg::instanceVisible("primfeed"); // <FS:Beq/> Primfeed integration
    const bool snapshot_visible = LLFloaterReg::instanceVisible("snapshot");
    const bool any_snapshot_visible = simple_snapshot_visible || flickr_snapshot_visible || primfeed_snapshot_visible || snapshot_visible; // <FS:Beq/> Primfeed integration
    if (!show_frame || !any_snapshot_visible || !gPipeline.hasRenderDebugFeatureMask(LLPipeline::RENDER_DEBUG_FEATURE_UI))
    {
        return false;
    }
    LLSnapshotLivePreview * previewView = nullptr;
    if (snapshot_visible)
    {
        auto * floater =dynamic_cast<LLFloaterSnapshotBase*>(LLFloaterReg::findInstance("snapshot"));
        previewView = floater->impl->getPreviewView();
    }
    // Note: simple_snapshot not supported as there can be more than one active and more complex selection is required
    if (flickr_snapshot_visible && !previewView)
    {
        auto * floater = dynamic_cast<LLFloaterFlickr*>(LLFloaterReg::findInstance("flickr"));
        previewView = floater->getPreviewView();
    }
     // <FS:Beq> Primfeed integration
    if (primfeed_snapshot_visible && !previewView)
    {
        auto * floater = dynamic_cast<FSFloaterPrimfeed*>(LLFloaterReg::findInstance("primfeed"));
        previewView = floater->getPreviewView();
    }
    // </FS:Beq>
    if(!previewView)
    {
        return false;
    }
    
    static LLCachedControl<bool> keep_aspect(gSavedSettings, "KeepAspectForSnapshot", false);
    
    S32 snapshot_width;
    S32 snapshot_height;
    previewView->getSize(snapshot_width, snapshot_height);
    F32 screen_aspect = float(gViewerWindow->getWindowWidthRaw()) / float(gViewerWindow->getWindowHeightRaw());
    F32 snapshot_aspect = float(snapshot_width) / float(snapshot_height);

    if (keep_aspect || (std::fabs(screen_aspect - snapshot_aspect) < 1e-6f) )
    {
        top    = 0.0f;
        left   = 0.0f;
        bottom = 1.0f;
        right  = 1.0f;
    }

    float w = screen_aspect;
    float h = 1.0;
    if (snapshot_aspect > screen_aspect)
    {
        float frame_width = w;
        float frame_height = frame_width / snapshot_aspect;
        // Centre this box in [0..1]x[0..1]
        float y_offset = 0.5f * (h - frame_height);
        left   = 0.f;
        top    = y_offset / h;
        right  = 1.f;
        bottom = (y_offset + frame_height) / h;        
    }
    else
    {
        float frame_height = h;
        float frame_width = h * snapshot_aspect;
        // Centre this box in [0..1]x[0..1]
        float x_offset = 0.5f * (w - frame_width);
        left   = x_offset / w;
        top    = 0.f;
        right  = (x_offset + frame_width) / w;
        bottom = 1.f;        

    }
    LL_PROFILE_GPU_ZONE("Snapshot Frame");
    dst->bindTarget();
    LLGLSLShader *shader = &gPostSnapshotFrameProgram;

    // bind the program and output to screentriangle VBO
    shader->bind();

    S32 channel = shader->enableTexture(LLShaderMgr::DEFERRED_DIFFUSE, src->getUsage());
    if (channel > -1)
    {
        src->bindTexture(0, channel, LLTexUnit::TFO_POINT);
    }
    else
    {
        LL_ERRS("snapshot_frame") << "Failed to bind diffuse texture" << LL_ENDL;
    }

    shader->uniform2f(
        LLShaderMgr::DEFERRED_SCREEN_RES,
        (GLfloat)dst->getWidth(),
        (GLfloat)dst->getHeight());

    // Assuming frame_rect is a static or accessible variable containing the frame dimensions
    shader->uniform4f(
        LLShaderMgr::SNAPSHOT_FRAME_RECT,
        (GLfloat)left,
        (GLfloat)top,
        (GLfloat)right,
        (GLfloat)bottom);

    shader->uniform3fv(
        LLShaderMgr::SNAPSHOT_BORDER_COLOR,
        1,
        border_color().mV);

    shader->uniform1f(
        LLShaderMgr::SNAPSHOT_BORDER_THICKNESS,
        (GLfloat)border_thickness);

    // Guides are rendered in a later UI pass; no additional uniforms required here.

    mScreenTriangleVB->setBuffer();
    mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
    stop_glerror();

    shader->disableTexture(LLShaderMgr::DEFERRED_DIFFUSE, src->getUsage());
    shader->unbind();
    dst->flush();

    if (show_frame && show_guides && gPipeline.hasRenderDebugFeatureMask(LLPipeline::RENDER_DEBUG_FEATURE_UI))
    {
        mSnapshotGuideState.active = true;
        mSnapshotGuideState.show_guides = true;
        mSnapshotGuideState.left = left;
        mSnapshotGuideState.right = right;
        mSnapshotGuideState.bottom = bottom;
        mSnapshotGuideState.top = top;
        mSnapshotGuideState.color = guide_color();
        mSnapshotGuideState.thickness = guide_thickness();
        mSnapshotGuideState.visibility = llclamp(guide_visibility_value, 0.f, 1.f);
        mSnapshotGuideState.style = guide_style;
        mSnapshotGuideState.golden_orientation = golden_orientation;
    }

    return true;
}
// </FS:Beq>

void LLPipeline::renderDoF(LLRenderTarget* src, LLRenderTarget* dst)
{
    LL_PROFILE_GPU_ZONE("dof");
    {
        sDoFEnabled = // <FS:Beq/> // FIRE-32023 Render focus point
            (RenderDepthOfFieldInEditMode || !LLToolMgr::getInstance()->inBuildMode()) &&
            RenderDepthOfField &&
            !gCubeSnapshot;

        gViewerWindow->setup3DViewport();

        if (sDoFEnabled) // <FS:Beq/> // FIRE-32023 Render focus point
        {
            LLGLDisable blend(GL_BLEND);

            // depth of field focal plane calculations
            static F32 current_distance = 16.f;
            static F32 start_distance = 16.f;
            static F32 transition_time = 1.f;

            LLVector3 focus_point;

            // <FS:Beq> FIRE-16728 focus point lock & free focus DoF - based on a feature developed by NiranV Dean
            
            if (LLPipeline::FSFocusPointLocked && !sLastFocusPoint.isExactlyZero())
            {
                focus_point = sLastFocusPoint;
            }
            else
            {
            // </FS:Beq>
            LLViewerObject* obj = LLViewerMediaFocus::getInstance()->getFocusedObject();
            if (obj && obj->mDrawable && obj->isSelected())
            { // focus on selected media object
                S32 face_idx = LLViewerMediaFocus::getInstance()->getFocusedFace();
                if (obj && obj->mDrawable)
                {
                    LLFace* face = obj->mDrawable->getFace(face_idx);
                    if (face)
                    {
                        focus_point = face->getPositionAgent();
                    }
                }
            }
            }// <FS:Beq/> support focus point lock

            if (focus_point.isExactlyZero())
            {
                if (gAgent.isCameraExternallyDriven() || LLPipeline::FSFocusPointFollowsPointer) // <FS:Beq/> FIRE-16728 Add free aim mouse and focus lock
                { // focus on point under cursor
                    focus_point.set(gDebugRaycastIntersection.getF32ptr());
                }
                else if (gAgentCamera.cameraMouselook())
                { // focus on point under mouselook crosshairs
                    LLVector4a result;
                    result.clear();

                    gViewerWindow->cursorIntersect(-1, -1, 512.f, nullptr, -1, false, false, true, true, nullptr, nullptr, nullptr, &result);

                    focus_point.set(result.getF32ptr());
                }
                else
                {
                    // focus on alt-zoom target
                    LLViewerRegion* region = gAgent.getRegion();
                    if (region)
                    {
                        focus_point = LLVector3(gAgentCamera.getFocusGlobal() - region->getOriginGlobal());
                    }
                }
            }

            // <FS:Beq> FIRE-16728 Add free aim mouse and focus lock
            sLastFocusPoint = focus_point;
            // </FS:Beq>
            LLVector3 eye = LLViewerCamera::getInstance()->getOrigin();
            F32 target_distance = 16.f;
            if (!focus_point.isExactlyZero())
            {
                target_distance = LLViewerCamera::getInstance()->getAtAxis() * (focus_point - eye);
            }

            if (transition_time >= 1.f && fabsf(current_distance - target_distance) / current_distance > 0.01f)
            { // large shift happened, interpolate smoothly to new target distance
                transition_time = 0.f;
                start_distance = current_distance;
            }
            else if (transition_time < 1.f)
            { // currently in a transition, continue interpolating
                transition_time += 1.f / CameraFocusTransitionTime * gFrameIntervalSeconds.value();
                transition_time = llmin(transition_time, 1.f);

                F32 t = cosf(transition_time * F_PI + F_PI) * 0.5f + 0.5f;
                current_distance = start_distance + (target_distance - start_distance) * t;
            }
            else
            { // small or no change, just snap to target distance
                current_distance = target_distance;
            }

            // convert to mm
            F32 subject_distance = current_distance * 1000.f;
            F32 fnumber = CameraFNumber;
            F32 default_focal_length = CameraFocalLength;

            F32 fov = LLViewerCamera::getInstance()->getView();

            const F32 default_fov = CameraFieldOfView * F_PI / 180.f;

            // F32 aspect_ratio = (F32) mRT->screen.getWidth()/(F32)mRT->screen.getHeight();

            F32 dv = 2.f * default_focal_length * tanf(default_fov / 2.f);

            F32 focal_length = dv / (2 * tanf(fov / 2.f));

            // F32 tan_pixel_angle = tanf(LLDrawable::sCurPixelAngle);

            // from wikipedia -- c = |s2-s1|/s2 * f^2/(N(S1-f))
            // where     N = fnumber
            //           s2 = dot distance
            //           s1 = subject distance
            //           f = focal length
            //

            F32 blur_constant = focal_length * focal_length / (fnumber * (subject_distance - focal_length));
            blur_constant /= 1000.f; // convert to meters for shader
            F32 magnification = focal_length / (subject_distance - focal_length);
            // <FS:Beq> FIRE-13989 DOF should be equivalent in all resolutions of the same rendered image
            F32 screen_to_target_scale_factor = (F32)gViewerWindow->getWindowHeightRaw()/dst->getHeight();
            F32 adj_COF = CameraMaxCoF / screen_to_target_scale_factor;
            // </FS:Beq>
            // <FS:Trish> Chromatic aberration can follow the depth of field's blur
            mLensDoF.mActive = true;
            mLensDoF.mFocalDistance = -subject_distance / 1000.f;
            mLensDoF.mBlurConstant = blur_constant;
            mLensDoF.mTanPixelAngle = tanf(1.f / LLDrawable::sCurPixelAngle) * screen_to_target_scale_factor;
            mLensDoF.mMagnification = magnification;
            mLensDoF.mMaxCoF = adj_COF;
            // </FS:Trish>
            { // build diffuse+bloom+CoF
                mRT->deferredLight.bindTarget();

                gDeferredCoFProgram.bind();

                gDeferredCoFProgram.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, src, LLTexUnit::TFO_POINT);
                gDeferredCoFProgram.bindTexture(LLShaderMgr::DEFERRED_DEPTH, &mRT->deferredScreen, true);

                gDeferredCoFProgram.uniform1f(LLShaderMgr::DEFERRED_DEPTH_CUTOFF, RenderEdgeDepthCutoff);
                gDeferredCoFProgram.uniform1f(LLShaderMgr::DEFERRED_NORM_CUTOFF, RenderEdgeNormCutoff);
                gDeferredCoFProgram.uniform2f(LLShaderMgr::DEFERRED_SCREEN_RES, (GLfloat)dst->getWidth(), (GLfloat)dst->getHeight());
                gDeferredCoFProgram.uniform1f(LLShaderMgr::DOF_FOCAL_DISTANCE, -subject_distance / 1000.f);
                gDeferredCoFProgram.uniform1f(LLShaderMgr::DOF_BLUR_CONSTANT, blur_constant);
                // <FS:Beq> FIRE-13989 DOF should be equivalent in all resolutions of the same rendered image
                // gDeferredCoFProgram.uniform1f(LLShaderMgr::DOF_TAN_PIXEL_ANGLE, tanf(1.f / LLDrawable::sCurPixelAngle));
                gDeferredCoFProgram.uniform1f(LLShaderMgr::DOF_TAN_PIXEL_ANGLE, tanf(1.f / LLDrawable::sCurPixelAngle) * screen_to_target_scale_factor);
                // </FS:Beq>
                gDeferredCoFProgram.uniform1f(LLShaderMgr::DOF_MAGNIFICATION, magnification);
                // <FS:Beq> FIRE-13989 DOF should be equivalent in all resolutions of the same rendered image
                // gDeferredCoFProgram.uniform1f(LLShaderMgr::DOF_MAX_COF, CameraMaxCoF);
                // divide by the screen->target ratio so tha a larger target (ratio < 1) has a higher MaxCoF value
                gDeferredCoFProgram.uniform1f(LLShaderMgr::DOF_MAX_COF, adj_COF);
                // </FS:Beq>
                gDeferredCoFProgram.uniform1f(LLShaderMgr::DOF_RES_SCALE, CameraDoFResScale);

                mScreenTriangleVB->setBuffer();
                mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
                gDeferredCoFProgram.unbind();
                mRT->deferredLight.flush();
            }

            U32 dof_width = (U32)(mRT->screen.getWidth() * CameraDoFResScale);
            U32 dof_height = (U32)(mRT->screen.getHeight() * CameraDoFResScale);

            { // perform DoF sampling at half-res (preserve alpha channel)
                src->bindTarget();
                glViewport(0, 0, dof_width, dof_height);

                gGL.setColorMask(true, false);

                gDeferredPostProgram.bind();
                gDeferredPostProgram.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, &mRT->deferredLight, LLTexUnit::TFO_POINT);

                gDeferredPostProgram.uniform2f(LLShaderMgr::DEFERRED_SCREEN_RES, (GLfloat)dst->getWidth(), (GLfloat)dst->getHeight());
                // <FS:Beq> FIRE-13989 DOF should be equivalent in all resolutions of the same rendered image
                // gDeferredPostProgram.uniform1f(LLShaderMgr::DOF_MAX_COF, CameraMaxCoF);
                gDeferredPostProgram.uniform1f(LLShaderMgr::DOF_MAX_COF, adj_COF);
                // </FS:Beq>
                gDeferredPostProgram.uniform1f(LLShaderMgr::DOF_RES_SCALE, CameraDoFResScale);

                mScreenTriangleVB->setBuffer();
                mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);

                gDeferredPostProgram.unbind();

                src->flush();
                gGL.setColorMask(true, true);
            }

            { // combine result based on alpha

                dst->bindTarget();
                glViewport(0, 0, dst->getWidth(), dst->getHeight());

                gDeferredDoFCombineProgram.bind();
                gDeferredDoFCombineProgram.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, src, LLTexUnit::TFO_POINT);
                gDeferredDoFCombineProgram.bindTexture(LLShaderMgr::DEFERRED_LIGHT, &mRT->deferredLight, LLTexUnit::TFO_POINT);

                gDeferredDoFCombineProgram.uniform2f(LLShaderMgr::DEFERRED_SCREEN_RES, (GLfloat)dst->getWidth(), (GLfloat)dst->getHeight());
                // <FS:Beq> FIRE-13989 DOF should be equivalent in all resolutions of the same rendered image
                // gDeferredDoFCombineProgram.uniform1f(LLShaderMgr::DOF_MAX_COF, CameraMaxCoF);
                gDeferredDoFCombineProgram.uniform1f(LLShaderMgr::DOF_MAX_COF, adj_COF);
                // </FS:Beq>
                gDeferredDoFCombineProgram.uniform1f(LLShaderMgr::DOF_RES_SCALE, CameraDoFResScale);
                gDeferredDoFCombineProgram.uniform1f(LLShaderMgr::DOF_WIDTH, (dof_width - 1) / (F32)src->getWidth());
                gDeferredDoFCombineProgram.uniform1f(LLShaderMgr::DOF_HEIGHT, (dof_height - 1) / (F32)src->getHeight());

                mScreenTriangleVB->setBuffer();
                mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);

                gDeferredDoFCombineProgram.unbind();

                dst->flush();
            }
        }
        else
        {
            copyRenderTarget(src, dst);
        }
    }
}

// <FS:Trish> FSRenderMergePostPasses: the sun or underwater rays' composite, held back by renderSunRays or
// renderUnderwaterRays for renderSpotVolumetrics to add in its own composite; renderFinalize draws what is left
// the old way after it (fs_composite_rays)
LLRenderTarget* sFSPendingRayMap = nullptr;
LLColor3 sFSPendingRayColor;
// FSRenderMergePostPasses: renderLensEffects applies the vignette too, and the levels of the targets the
// separate passes would have stored the image in between (255 for 8 bit, 0 for float or none)
bool sFSFoldVignette = false;
F32 sFSVignetteQuantize[2] = { 0.f, 0.f };
// </FS:Trish>

void LLPipeline::renderFinalize()
{
    llassert(!gCubeSnapshot);
    LLVertexBuffer::unbind();
    LLGLState::checkStates();

    assertInitialized();

    LL_RECORD_BLOCK_TIME(FTM_RENDER_BLOOM);
    LL_PROFILE_GPU_ZONE("renderFinalize");

    gGL.color4f(1, 1, 1, 1);
    LLGLDepthTest depth(GL_FALSE);
    LLGLDisable blend(GL_BLEND);
    LLGLDisable cull(GL_CULL_FACE);

    enableLightsFullbright();

    gGL.setColorMask(true, true);
    glClearColor(0, 0, 0, 0);

    static LLCachedControl<bool> has_hdr(gSavedSettings, "RenderHDREnabled", true);
    bool hdr = gGLManager.mGLVersion > 4.05f && has_hdr();

    mLensDoF.mActive = false; // <FS:Trish/> renderDoF sets it again when depth of field runs
    mFSNoPost = fs_tonemap_no_post(); // <FS:Trish/> bloom is skipped when tonemap won't read it

    // <FS:Trish> Avatars only snapshot. These passes reuse the exposure and the SSR history of the
    // full scene render taken just before them, so the avatars are exposed and reflect as they do
    // in the world. Effects that spread light across the frame (glow, bloom, sun rays, depth of
    // field, anti-aliasing, lens effects, vignette) are skipped: they would smear the avatars into
    // a background that is about to be removed.
    const S32 avatar_pass = (hdr && isAvatarOnlyRender()) ? sAvatarOnlyPass : (S32)AVATAR_ONLY_OFF;
    const bool avatars_only = avatar_pass != AVATAR_ONLY_OFF;
    if (avatar_pass == AVATAR_ONLY_ALPHA)
    {
        presentAvatarOnlyAlpha();
        return;
    }
    // </FS:Trish>

    bool fs_cas_late = false; // <FS:Trish/> FSRenderCASAfterAA, decided with the tone mapping below
    bool fs_taa_done = false; // <FS:Trish/> FSRenderTAA: it replaces FXAA and SMAA below
    sFSTonemapVignette = false; // <FS:Trish/> FSRenderVignetteInTonemap, the same
    if (hdr)
    {
        // <FS:Trish> Avatars only snapshot
        //copyScreenSpaceReflections(&mRT->screen, &mSceneMap);
        LLRenderTarget* tonemap_src = &mRT->screen;
        if (avatars_only)
        {
            mBloomLevelCount = 0;
            if (avatar_pass == AVATAR_ONLY_BLACK)
            {
                const U32 width = mRT->screen.getWidth();
                const U32 height = mRT->screen.getHeight();
                if (!mAvatarOnlyBlack.isComplete() || mAvatarOnlyBlack.getWidth() != width || mAvatarOnlyBlack.getHeight() != height)
                {
                    mAvatarOnlyBlack.release();
                    mAvatarOnlyBlack.allocate(width, height, GL_RGBA16F);
                }
                if (mAvatarOnlyBlack.isComplete())
                {
                    mAvatarOnlyBlack.copyContents(mRT->screen, 0, 0, width, height, 0, 0, width, height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
                }
            }
            else if (renderAvatarOnlyMatte())
            {
                tonemap_src = &mAvatarOnlyColor;
            }
        }
        else
        {
        // <FS:Trish> FSRenderTAA: on the HDR scene, before anything reads it (the SSR copy, bloom,
        // exposure, tone mapping); the rays and dust motes added below need no anti-aliasing
        fs_taa_done = FSTAA::resolve(mRT->screen, mRT->deferredScreen, &mFSTagDepth, &mExposureMap, mScreenTriangleVB);
        // The highlights and debug displays the alpha pass held back: into the resolved scene, so they
        // are neither in the history nor counted as reactive, and go through bloom and tone mapping as before
        // The conservative depth they test against is built only when something will use it, here or
        // after the present (FSTAA::PresentedDepthScope)
        bool fs_taa_debug_alpha = false;
        const bool fs_taa_held = FSTAA::takeDeferredOverlays(fs_taa_debug_alpha);
        if (fs_taa_held && fs_taa_overlays_visible(*this, fs_taa_debug_alpha))
        {
            FSTAA::prepareOverlayDepth(mRT->deferredScreen, mRT->screen.getWidth(), mRT->screen.getHeight(), mScreenTriangleVB);
        }
        if (FSTAA::frameActive() && fs_taa_presented_overlays_visible(*this))
        {
            // from the depth the present will write (the same test as there): the depth before alpha
            // when name tags ignore alpha, what the outlines were tested against before
            const bool fs_present_tag_depth = mFSTagDepth.isComplete() && mFSTagDepthFrame == LLFrameTimer::getFrameCount() &&
                mFSTagDepth.getWidth() == mRT->deferredScreen.getWidth() && mFSTagDepth.getHeight() == mRT->deferredScreen.getHeight();
            FSTAA::preparePresentedDepth(fs_present_tag_depth ? mFSTagDepth : mRT->deferredScreen,
                                         mRT->screen.getWidth(), mRT->screen.getHeight(), mScreenTriangleVB);
        }
        if (fs_taa_held)
        {
            pushRenderTypeMask();
            memcpy(mRenderTypeEnabled, sFSTAAOverlayRenderTypes, sizeof(mRenderTypeEnabled));
            fs_render_taa_overlays(*this, fs_taa_debug_alpha);
            popRenderTypeMask();
        }
        // </FS:Trish>
        // <FS:Trish> GCP: the scene the next frame's screen-space reflections trace, and its Hi-Z
        // pyramid. The scene staged before the post-water alpha, not mRT->screen (see there).
        copyScreenSpaceReflections(&mRT->screen, &mSceneMap);
        buildHiZBuffer();
        // </FS:Trish>
        // </FS:Trish>

        // <FS:Trish> Added into the HDR scene before exposure is measured, so the exposure accounts
        // for them. After the SSR copy, so reflections don't pick them up a second time.
        renderSunRays();
        renderUnderwaterRays(); // <FS:Trish/> Underwater light rays, instead of the sun rays under water
        renderSpotVolumetrics();
        // <FS:Trish> FSRenderMergePostPasses: the rays the projector light did not take into its composite
        if (sFSPendingRayMap)
        {
            fs_composite_rays(mRT->screen, mRT->deferredScreen, mScreenTriangleVB, sFSPendingRayMap, sFSPendingRayColor);
            sFSPendingRayMap = nullptr;
        }
        // </FS:Trish>
        renderDustMotes(); // <FS:Trish/> Dust motes, lit by the two passes above
        renderBloom();
        // </FS:Trish>

        // <FS:Trish> With a fixed exposure range the exposure shader's target doesn't depend on luminance
        //generateLuminance(&mRT->screen, &mLuminanceMap);
        F32 exp_min, exp_max;
        getExposureRange(exp_min, exp_max);
        if (exp_min != exp_max)
        {
            generateLuminance(&mRT->screen, &mLuminanceMap);
        }
        // </FS:Trish>

        generateExposure(&mLuminanceMap, &mExposureMap);
        // <FS:Trish> FSRenderLensFlareHQ: how much of the sun is uncovered and how bright, on the resolved
        // HDR scene with this frame's exposure, for the lens effects pass to draw the flare from
        FSLensFlare::measureSun(mRT->screen, mRT->deferredScreen, mExposureMap, mScreenTriangleVB);
        // </FS:Trish>
        } // <FS:Trish/> Avatars only snapshot

        // <FS:Trish> FSRenderTAA: CAS is TAA's sharpening, once, at FSRenderTAASharpness (applyCAS)
        //static LLCachedControl<F32> cas_sharpness(gSavedSettings, "RenderCASSharpness", 0.4f);
        static LLCachedControl<F32> cas_setting(gSavedSettings, "RenderCASSharpness", 0.4f);
        sFSCASSharpness = fs_taa_done ? FSTAA::casSharpness() : -1.f;
        const F32 cas_sharpness = fs_taa_done ? sFSCASSharpness : (F32)cas_setting;
        // </FS:Trish>
        // <FS:Trish> Avatars only snapshot: sharpening would ring against the black background
        //bool apply_cas = cas_sharpness != 0.0f && gCASProgram.isComplete() && gCASLegacyGammaProgram.isComplete();
        //tonemap(&mRT->screen, apply_cas ? &mRT->deferredLight : &mPostPingMap, !apply_cas);
        bool apply_cas = !avatars_only && cas_sharpness != 0.0f && gCASProgram.isComplete() && gCASLegacyGammaProgram.isComplete();
        apply_cas = apply_cas && !FSDynamicResolution::upscalerReplacesCAS(&mRT->screen); // <FS:Trish/> NIS present sharpens instead
        // <FS:Trish> FSRenderCASAfterAA: sharpen after anti-aliasing (below), so CAS doesn't harden the
        // stair steps the anti-aliasing then has to fight; the tone mapper writes the post buffer itself
        static LLCachedControl<bool> cas_after_aa(gSavedSettings, "FSRenderCASAfterAA", false);
        // FSRenderVignetteInTonemap: only where the tone mapper writes the display encoded image and
        // nothing that should come before the vignette runs between (RLVa's sphere runs after lens effects).
        // CAS sharpening before anti-aliasing would take the tone mapper's output: with the vignette there, it
        // sharpens after anti-aliasing instead (the vignette did nothing with CAS on, its default).
        static LLCachedControl<bool> vignette_in_tonemap(gSavedSettings, "FSRenderVignetteInTonemap", false);
        const bool fs_vignette_wanted = vignette_in_tonemap && !avatars_only && RenderVignette.mV[0] > 0.f &&
                                        !RlvActions::hasBehaviour(RLV_BHVR_SETSPHERE);
        fs_cas_late = apply_cas && (cas_after_aa || fs_vignette_wanted);
        apply_cas = apply_cas && !fs_cas_late;
        sFSTonemapVignette = fs_vignette_wanted && !apply_cas;
        // </FS:Trish>
        tonemap(tonemap_src, apply_cas ? &mRT->deferredLight : &mPostPingMap, !apply_cas);
        // </FS:Trish>

        if (apply_cas)
        {
            // Gamma Corrects
            applyCAS(&mRT->deferredLight, &mPostPingMap);
        }
    }
    else
    {
        gammaCorrect(&mRT->screen, &mPostPingMap);
    }

    LLVertexBuffer::unbind();

    // <FS:Trish> Avatars only snapshot: no glow
    //generateGlow(&mPostPingMap);
    if (!avatars_only)
    {
        generateGlow(&mPostPingMap);
    }
    // </FS:Trish>

    LLRenderTarget* sourceBuffer = &mPostPingMap;
    LLRenderTarget* targetBuffer = &mPostPongMap;

    // <FS:Trish> With glow off this was a full screen copy adding a cleared buffer
    //combineGlow(sourceBuffer, targetBuffer);
    //std::swap(sourceBuffer, targetBuffer);
    if (sRenderGlow && !avatars_only) // <FS:Trish/> Avatars only snapshot: no glow
    {
        combineGlow(sourceBuffer, targetBuffer);
        std::swap(sourceBuffer, targetBuffer);
    }
    // </FS:Trish>

    gGLViewport[0] = gViewerWindow->getWorldViewRectRaw().mLeft;
    gGLViewport[1] = gViewerWindow->getWorldViewRectRaw().mBottom;
    gGLViewport[2] = gViewerWindow->getWorldViewRectRaw().getWidth();
    gGLViewport[3] = gViewerWindow->getWorldViewRectRaw().getHeight();
    glViewport(gGLViewport[0], gGLViewport[1], gGLViewport[2], gGLViewport[3]);

    if((RenderDepthOfFieldInEditMode || !LLToolMgr::getInstance()->inBuildMode()) &&
        RenderDepthOfField &&
        !gCubeSnapshot &&
        !avatars_only) // <FS:Trish/> Avatars only snapshot
    {
        renderDoF(sourceBuffer, targetBuffer);
        std::swap(sourceBuffer, targetBuffer);
    }

    FSVRS::buildRateImage(sourceBuffer, &mRT->deferredScreen); // <FS:Trish/> Variable rate shading: next frame's rates

    // <FS:Trish> Avatars only snapshot: anti-aliasing would blend the edges with the black background
    // if (RenderFSAAType == 1)
    if (avatars_only || fs_taa_done) // FSRenderTAA: anti-aliased already
    {
    }
    else if (RenderFSAAType == 1)
    // </FS:Trish>
    {
        applyFXAA(sourceBuffer, targetBuffer);
        std::swap(sourceBuffer, targetBuffer);
    }
    else if (RenderFSAAType == 2)
    {
        generateSMAABuffers(sourceBuffer);
        applySMAA(sourceBuffer, targetBuffer);
        std::swap(sourceBuffer, targetBuffer);
    }

    // <FS:Trish> FSRenderCASAfterAA: sharpen the anti-aliased image
    if (fs_cas_late)
    {
        sFSCASLate = true;
        applyCAS(sourceBuffer, targetBuffer);
        sFSCASLate = false;
        std::swap(sourceBuffer, targetBuffer);
    }
    // </FS:Trish>

    // <FS:Beq> Restore shader post proc for Vignette
    LLRenderTarget* auxActiveBuffer = sourceBuffer;
    // <FS:Trish> Use whichever ping/pong buffer isn't the source, it depends on glow and DoF
    //LLRenderTarget* auxTargetBuffer = RenderFSAAType ? &mRT->screen : &mPostPingMap;
    LLRenderTarget* auxTargetBuffer = RenderFSAAType ? &mRT->screen : (sourceBuffer == &mPostPingMap ? &mPostPongMap : &mPostPingMap);
    // </FS:Trish>
    // <FS:Trish> FSRenderMergePostPasses: the vignette in the lens effects pass, when nothing runs between them
    sFSFoldVignette = !avatars_only && fs_merge_post_passes() && RenderVignette.mV[0] > 0.f &&
                      !RlvActions::hasBehaviour(RLV_BHVR_SETSPHERE) &&
                      !sFSTonemapVignette; // <FS:Trish/> FSRenderVignetteInTonemap: done already
    if (sFSFoldVignette)
    {
        // The lens effects pass stores its image in its target, the vignette pass reads it back and stores its own
        // in the lens effects' source: the merged pass rounds as those 8 bit targets would. A 16 bit float one in
        // between rounds less than the 8 bit output does.
        auto levels = [this](LLRenderTarget* target)
        {
            return ((target == &mPostPingMap || target == &mPostPongMap) && fs_post_chain_8bit()) ? 255.f : 0.f;
        };
        sFSVignetteQuantize[0] = levels(auxTargetBuffer);
        sFSVignetteQuantize[1] = sFSVignetteQuantize[0] > 0.f ? 0.f : levels(auxActiveBuffer); // it writes to the target itself
    }
    bool fs_vignette_done = sFSTonemapVignette; // <FS:Trish/> FSRenderVignetteInTonemap
    // </FS:Trish>
    // <FS:Trish> Lens effects, on the anti-aliased image so the aberration and grain stay crisp
    if (!avatars_only && renderLensEffects(auxActiveBuffer, auxTargetBuffer))
    {
        std::swap(auxActiveBuffer, auxTargetBuffer);
        fs_vignette_done = fs_vignette_done || sFSFoldVignette; // FSRenderMergePostPasses (or FSRenderVignetteInTonemap)
    }
    sFSFoldVignette = false; // FSRenderMergePostPasses
    // </FS:Trish>
// [RLVa:KB] - @setsphere
    if (RlvActions::hasBehaviour(RLV_BHVR_SETSPHERE))
    {
        LLShaderEffectParams params(auxActiveBuffer, auxTargetBuffer, false);
        LLVfxManager::instance().runEffect(EVisualEffect::RlvSphere, &params);
        // flip the buffers round
        auxActiveBuffer = params.m_pDstBuffer;
        auxTargetBuffer = params.m_pSrcBuffer;
    }
// [/RLVa:KB]

    // <FS:Trish> Avatars only snapshot: a vignette would darken the avatars toward the corners
    //if (renderVignette(auxActiveBuffer, auxTargetBuffer))
    if (!avatars_only && !fs_vignette_done && renderVignette(auxActiveBuffer, auxTargetBuffer)) // FSRenderMergePostPasses: unless the lens effects did it
    // </FS:Trish>
    {
        std::swap(auxActiveBuffer, auxTargetBuffer);
    };
    // </FS:Beq>
    // <FS:Beq> new shader for snapshot frame helper
    // <FS:Trish> Avatars only snapshot
    //if (renderSnapshotFrame(auxActiveBuffer, auxTargetBuffer))
    if (!avatars_only && renderSnapshotFrame(auxActiveBuffer, auxTargetBuffer))
    // </FS:Trish>
    {
        std::swap(auxActiveBuffer, auxTargetBuffer);
    };

    sourceBuffer = auxActiveBuffer;
    // </FS:Beq>
    if (RenderBufferVisualization > -1)
    {
        switch (RenderBufferVisualization)
        {
        case 0:
        case 1:
        case 2:
        case 3:
            visualizeBuffers(&mRT->deferredScreen, sourceBuffer, RenderBufferVisualization);
            break;
        case 4:
            visualizeBuffers(&mLuminanceMap, sourceBuffer, 0);
            break;
        case 5:
        {
            if (RenderFSAAType > 0)
            {
                visualizeBuffers(&mFXAAMap, sourceBuffer, 0);
            }
            break;
        }
        case 6:
        {
            if (RenderFSAAType == 2)
            {
                visualizeBuffers(&mSMAABlendBuffer, sourceBuffer, 0);
            }
            break;
        }
        default:
            break;
        }
    }

    gFSPointLightShadows.drawDebugAtlas(sourceBuffer, mScreenTriangleVB); // <FS:Trish/> FSRenderLocalLightShadowDebug 2 and up

    // Present the screen target.

    // <FS:Trish> Avatars only snapshot: no dither noise, the colour has to line up with the matte
    //gDeferredPostNoDoFNoiseProgram.bind(); // Add noise as part of final render to screen pass to avoid damaging other post effects
    //LLGLSLShader& present_shader = avatars_only ? gDeferredPostNoDoFProgram : gDeferredPostNoDoFNoiseProgram; // <FS:Trish/> Dynamic resolution
    //LLGLSLShader& present_shader = avatars_only ? gDeferredPostNoDoFProgram : FSDynamicResolution::presentShader(gDeferredPostNoDoFNoiseProgram, sourceBuffer); // <FS:Trish/> Dynamic resolution: sharpened upscale
    // Debanding dither: an 8 bit post chain was dithered when it was written, so the present
    // copies it unchanged; a 16 bit float one is dithered here, in place of the stock noise.
    // The dynamic resolution upscale resamples, so it always dithers.
    LLGLSLShader& present_noise = (fs_deband_enabled() && fs_post_chain_8bit()) ? gDeferredPostNoDoFProgram : gDeferredPostNoDoFNoiseProgram;
    LLGLSLShader& present_shader = avatars_only ? gDeferredPostNoDoFProgram : FSDynamicResolution::presentShader(present_noise, sourceBuffer);
    present_shader.bind(); // Add noise as part of final render to screen pass to avoid damaging other post effects
    FSDynamicResolution::setupPresent(present_shader); // <FS:Trish/> Dynamic resolution
    fs_set_deband(present_shader, true);
    // </FS:Trish>

    // Whatever is last in the above post processing chain should _always_ be rendered directly here.  If not, expect problems.
    present_shader.bindTexture(LLShaderMgr::DEFERRED_DIFFUSE, sourceBuffer);
    // <FS:Trish> FSNameTagIgnoreAlpha: the depth before alpha, taken this frame, for the UI over the world
    const bool fs_tag_depth = !avatars_only && mFSTagDepth.isComplete() && mFSTagDepthFrame == LLFrameTimer::getFrameCount() &&
        mFSTagDepth.getWidth() == mRT->deferredScreen.getWidth() && mFSTagDepth.getHeight() == mRT->deferredScreen.getHeight();
    present_shader.bindTexture(LLShaderMgr::DEFERRED_DEPTH, fs_tag_depth ? &mFSTagDepth : &mRT->deferredScreen, true);
    // </FS:Trish>

    present_shader.uniform2f(LLShaderMgr::DEFERRED_SCREEN_RES, (GLfloat)sourceBuffer->getWidth(), (GLfloat)sourceBuffer->getHeight());

    {
        LLGLDepthTest depth_test(GL_TRUE, GL_TRUE, GL_ALWAYS);
        mScreenTriangleVB->setBuffer();
        mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
    }

    present_shader.unbind();

    gGL.setSceneBlendType(LLRender::BT_ALPHA);

    renderSnapshotGuidesOverlay(); // <FS:Beq/> Render snapshot guides as part of UI
    renderFocusPoint(); // <FS:Beq/> FIRE-32023 render focus point

    if (hasRenderDebugMask(LLPipeline::RENDER_DEBUG_PHYSICS_SHAPES))
    {
        FSTAA::PresentedDepthScope fs_taa_depth; // <FS:Trish/> FSRenderTAA: tested against the conservative depth
        renderPhysicsDisplay();
    }

    /*if (LLRenderTarget::sUseFBO && !gCubeSnapshot)
    { // copy depth buffer from mRT->screen to framebuffer
        LLRenderTarget::copyContentsToFramebuffer(mRT->screen, 0, 0, mRT->screen.getWidth(), mRT->screen.getHeight(), 0, 0,
                                                  mRT->screen.getWidth(), mRT->screen.getHeight(),
                                                  GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT, GL_NEAREST);
    }*/

    LLVertexBuffer::unbind();

    LLGLState::checkStates();

    // flush calls made to "addTrianglesDrawn" so far to stats machinery
    recordTrianglesDrawn();
}
