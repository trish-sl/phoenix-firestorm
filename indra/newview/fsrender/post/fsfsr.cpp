/**
 * @file fsfsr.cpp
 * @brief FSRenderFSR: AMD FidelityFX Super Resolution 3.1 upscaling (see fsfsr.h).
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

#include "fsrender/post/fsfsr.h"

#include "fsrender/budget/fsdynamicresolution.h"
#include "fsrender/core/fsframedata.h"
#include "fsrender/core/fsframehooks.h"
#include "fsrender/core/fsrenderlifecycle.h"
#include "fsrender/core/fstargetutil.h"
#include "fsrender/gbuffer/fsmotionvectors.h"
#include "fsrender/post/fstaa.h"

#include "fsglstream.h"
#include "fsreversez.h"
#include "llappviewer.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerdisplay.h"
#include "pipeline.h"

#include <cmath>
#include <cstring>

#if FS_HAVE_FSR3GL
#include <fsr3gl/fsr3gl.h>
#endif

extern bool gSnapshot;
extern bool gCubeSnapshot;

namespace
{
    bool sFrameWanted = false;      // FSR runs this frame (decided in beginFrame, before FSTAA's)
    F32 sAppliedScale = 1.f;        // the main view's targets were last (re)allocated at this scale
    U32 sJitterIndex = 0;
    F32 sLodBias = 0.f;

    bool setting_on()
    {
        static LLCachedControl<bool> on(gSavedSettings, "FSRenderFSR", false);
        return on;
    }

#if FS_HAVE_FSR3GL
    fsr3gl::Context* sContext = nullptr;
    U32 sCtxMaxW = 0;
    U32 sCtxMaxH = 0;
    U32 sCtxDisplayW = 0;
    U32 sCtxDisplayH = 0;
    U32 sCtxFlags = 0;
    bool sCtxFailed = false;        // don't try again every frame (until the shaders are loaded again); renders as without FSR
    U32 sInputFailures = 0;         // frames in a row whose inputs were missing: past a few, FSR turns off like sCtxFailed
    U32 sTexUnitBase = 0;           // fsr3gl's 16 texture units
    bool sReset = true;             // the next dispatch starts without history
    LLRenderTarget* sOutput = nullptr;

    // Window size / render size on each axis (FSRenderFSRRatio, in hundredths: 150 is 1.5)
    F32 ratio()
    {
        static LLCachedControl<S32> r(gSavedSettings, "FSRenderFSRRatio", 150);
        return (F32)llclamp((S32)r, 100, 300) / 100.f;
    }

    // fsr3gl's loader: the viewer's own GL function pointers, which are FSGLStream's proxies while the
    // render thread records, so every call FSR makes is recorded and replayed in order like the viewer's
    void* gl_proc(const char* name)
    {
#define FSGL_FN(n) if (std::strcmp(name, #n) == 0) { return reinterpret_cast<void*>(::n); }
#define FSGL_WGL(n)
#include "fsglstream_funcs.inl"
#undef FSGL_FN
#undef FSGL_WGL
        return nullptr;
    }

    void message(int severity, const char* text, void*)
    {
        if (severity >= 2)
        {
            LL_WARNS("FSR") << text << LL_ENDL;
        }
        else if (severity == 1)
        {
            LL_INFOS("FSR") << "warning: " << text << LL_ENDL;
        }
        else
        {
            LL_DEBUGS("FSR") << text << LL_ENDL;
        }
    }

    void destroy_context()
    {
        if (sContext)
        {
            fsr3gl::destroyContext(sContext);
            sContext = nullptr;
            glUseProgram(LLGLSLShader::sCurBoundShader);
        }
        sCtxMaxW = sCtxMaxH = sCtxDisplayW = sCtxDisplayH = 0;
        sReset = true;
    }

    // fsr3gl leaves program 0 bound and its texture units empty: the viewer's caches must agree
    void restore_viewer_state()
    {
        glUseProgram(LLGLSLShader::sCurBoundShader);
        for (U32 unit = sTexUnitBase; unit < sTexUnitBase + 16 && unit < LL_NUM_TEXTURE_LAYERS; ++unit)
        {
            LLTexUnit* tex_unit = gGL.getTexUnit(unit);
            tex_unit->unbind(tex_unit->getCurrType());
        }
        gGL.getTexUnit(0)->activate();
    }

    GLint gl_int(GLenum what)
    {
        GLint v = 0;
        glGetIntegerv(what, &v);
        return v;
    }

    // Made or resized when the window, the largest render size or the depth convention changes. Synchronous GL
    // (shader builds, limits): under a DirectScope, like the viewer's own shader loads.
    bool ensure_context(U32 render_w, U32 render_h, U32 display_w, U32 display_h)
    {
        const U32 flags = FSReverseZ::enabled() ? fsr3gl::CONTEXT_DEPTH_INVERTED : 0u;
        // the largest render size: the scale FSR set; dynamic resolution only goes below it
        const U32 max_w = llmax(render_w, (U32)std::ceil((F32)display_w * sAppliedScale));
        const U32 max_h = llmax(render_h, (U32)std::ceil((F32)display_h * sAppliedScale));
        if (sContext && flags != sCtxFlags)
        {
            destroy_context();
        }
        if (sContext)
        {
            if (display_w == sCtxDisplayW && display_h == sCtxDisplayH && render_w <= sCtxMaxW && render_h <= sCtxMaxH)
            {
                return true;
            }
            FSGLStream::DirectScope direct;
            const fsr3gl::Result r = fsr3gl::resizeContext(sContext, max_w, max_h, display_w, display_h);
            restore_viewer_state();
            if (r != fsr3gl::Result::Ok)
            {
                LL_WARNS("FSR") << "Resize to " << max_w << "x" << max_h << " -> " << display_w << "x" << display_h
                                << " failed: " << fsr3gl::resultToString(r) << LL_ENDL;
                destroy_context();
                sCtxFailed = true;
                return false;
            }
            sCtxMaxW = max_w;
            sCtxMaxH = max_h;
            sCtxDisplayW = display_w;
            sCtxDisplayH = display_h;
            sReset = true;
            return true;
        }
        if (sCtxFailed)
        {
            return false;
        }

        FSGLStream::DirectScope direct;
        fsr3gl::ContextDesc desc;
        desc.maxRenderWidth = max_w;
        desc.maxRenderHeight = max_h;
        desc.displayWidth = display_w;
        desc.displayHeight = display_h;
        desc.flags = flags;
        desc.outputFormat = GL_RGBA16F;
        desc.getProcAddress = &gl_proc;
        desc.messageCallback = &message;
        // Texture units: the top 16 a compute shader can reach (32 on NVIDIA: units 16 to 31); the viewer's cache of
        // those units is cleared after each call (restore_viewer_state). Buffer bindings past the fork's (storage 0 to
        // 7, uniform blocks up to 15); image units are bound only for a dispatch anyway.
        const GLint tex_units = gl_int(GL_MAX_COMPUTE_TEXTURE_IMAGE_UNITS);
        const GLint ubo_bindings = gl_int(GL_MAX_UNIFORM_BUFFER_BINDINGS);
        const GLint ssbo_bindings = gl_int(GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS);
        desc.textureUnitBase = (U32)llmax(tex_units - 16, 0);
        sTexUnitBase = desc.textureUnitBase;
        desc.imageUnitBase = 0;
        desc.uniformBufferBindingBase = ubo_bindings >= 22 ? 20u : (U32)llmax(ubo_bindings - 2, 0);
        desc.storageBufferBindingBase = ssbo_bindings >= 9 ? 8u : (U32)llmax(ssbo_bindings - 1, 0);

        const fsr3gl::Result r = fsr3gl::createContext(desc, &sContext);
        restore_viewer_state();
        if (r != fsr3gl::Result::Ok)
        {
            LL_WARNS("FSR") << "FSR 3.1 is unavailable: " << fsr3gl::resultToString(r) << LL_ENDL;
            sContext = nullptr;
            sCtxFailed = true;
            return false;
        }
        sCtxMaxW = max_w;
        sCtxMaxH = max_h;
        sCtxDisplayW = display_w;
        sCtxDisplayH = display_h;
        sCtxFlags = flags;
        sReset = true;
        LL_INFOS("FSR") << "FSR 3.1 context: render up to " << max_w << "x" << max_h << ", display " << display_w << "x"
                        << display_h << ((flags & fsr3gl::CONTEXT_DEPTH_INVERTED) ? ", reverse-Z" : "") << LL_ENDL;
        return true;
    }

    // PostAfterFinishing, last: the finished image, upscaled to the window
    void upscale(FSFrameHookContext& ctx)
    {
        if (!FSFSR::frameActive() || !ctx.mSource || !*ctx.mSource)
        {
            return;
        }
        LLRenderTarget* src = *ctx.mSource;
        LLRenderTarget* motion = FSMotionVectors::current();
        LLRenderTarget& depth = ctx.mPipe.mRT->deferredScreen;
        const U32 rw = src->getWidth();
        const U32 rh = src->getHeight();
        if (!motion || !depth.getDepth() || motion->getWidth() != rw || motion->getHeight() != rh ||
            depth.getWidth() != rw || depth.getHeight() != rh)
        {
            // A frame or two can miss them (a resize); more, and the jitter would reach the screen without anything
            // resolving it: off, as when the context fails, until the shaders load again
            if (++sInputFailures >= 3)
            {
                LL_WARNS("FSR") << "Inputs missing or of another size (motion vectors " << (motion ? "made" : "missing")
                                << "): FSR is off until the shaders are reloaded" << LL_ENDL;
                sCtxFailed = true;
            }
            return;
        }
        sInputFailures = 0;
        const FSFrameData& frame = FSFrameData::get();
        const U32 dw = frame.mOutputWidth ? frame.mOutputWidth : rw;
        const U32 dh = frame.mOutputHeight ? frame.mOutputHeight : rh;
        if (!ensure_context(rw, rh, dw, dh) || fsEnsureTarget(sOutput, dw, dh, GL_RGBA16F) == FSTargetResult::Failed)
        {
            return;
        }

        static LLCachedControl<F32> sharpness(gSavedSettings, "FSRenderFSRSharpness", 1.f);
        static LLCachedControl<bool> debug(gSavedSettings, "FSRenderFSRDebug", false);
        const LLViewerCamera* camera = LLViewerCamera::getInstance();

        fsr3gl::UpscaleDesc d;
        d.color = { src->getTexture(), rw, rh };
        d.depth = { depth.getDepth(), rw, rh };
        d.motionVectors = { motion->getTexture(), rw, rh };
        d.output = { sOutput->getTexture(), dw, dh };
        d.renderWidth = rw;
        d.renderHeight = rh;
        d.upscaleWidth = dw;
        d.upscaleHeight = dh;
        // FSFrameData's jitter is in NDC (2 / width a pixel)
        d.jitterX = frame.mJitterX * 0.5f * (F32)rw;
        d.jitterY = frame.mJitterY * 0.5f * (F32)rh;
        d.frameTimeDeltaMs = llclamp(gFrameIntervalSeconds.value() * 1000.f, 1.f, 200.f);
        d.cameraNear = llmax(camera->getNear(), 0.01f);
        d.cameraFar = llmax(camera->getFar(), d.cameraNear + 1.f);
        d.cameraFovAngleVertical = camera->getView();
        d.viewSpaceToMetersFactor = 1.f;
        d.sharpness = llclamp((F32)sharpness, 0.f, 1.f);
        d.enableSharpening = d.sharpness > 0.f;
        d.reset = sReset || !FSMotionVectors::matrices().mValid;
        d.debugView = debug;

        const fsr3gl::Result r = fsr3gl::dispatchUpscale(sContext, d);
        restore_viewer_state();
        if (r != fsr3gl::Result::Ok)
        {
            LL_WARNS_ONCE("FSR") << "Upscale failed: " << fsr3gl::resultToString(r) << LL_ENDL;
            return;
        }
        sReset = false;
        *ctx.mSource = sOutput;     // the present takes the window sized image, 1:1
    }

    void unload_programs()
    {
        destroy_context();
        sCtxFailed = false;
        sInputFailures = 0;
    }

    void release_gl()
    {
        unload_programs();
        fsDeleteTarget(sOutput);
    }

    LLTrace::BlockTimerStatHandle FTM_FS_FSR("FS FSR Upscale");
    FSFrameHooks::Registration sUpscale(FSFramePoint::PostAfterFinishing, 2000, "FS FSR Upscale", FTM_FS_FSR, &upscale);
    FSRenderLifecycle::Registration sLifecycle("FSFSR", &unload_programs, &release_gl);
#endif // FS_HAVE_FSR3GL
}

namespace FSFSR
{
    bool supported()
    {
#if FS_HAVE_FSR3GL
        return gGLManager.mGLVersion >= 4.45f;
#else
        return false;
#endif
    }

    bool wanted()
    {
        static LLCachedControl<bool> has_hdr(gSavedSettings, "RenderHDREnabled", true);
#if FS_HAVE_FSR3GL
        if (sCtxFailed)
        {
            return false;   // it couldn't start: full resolution and no jitter, as without it
        }
#endif
        return setting_on() && supported() && LLPipeline::sRenderDeferred && has_hdr;
    }

    void beginFrame(bool for_snapshot)
    {
        // Snapshots (a SnapshotGuard lives: scaleMainTarget renders them at full size) and reflection probes leave the
        // scale alone; the targets go back to it on the first frame after (ensureMainScale)
        const bool snapshot = for_snapshot || gSnapshot || gCubeSnapshot || FSDynamicResolution::suspended();
        sFrameWanted = wanted() && !snapshot;
#if FS_HAVE_FSR3GL
        if (!setting_on() && sContext)
        {
            release_gl();
        }
#endif
        if (snapshot)
        {
            return;
        }
        F32 scale = 1.f;
#if FS_HAVE_FSR3GL
        if (sFrameWanted)
        {
            scale = 1.f / ratio();
        }
#endif
        if (scale != sAppliedScale)
        {
            sAppliedScale = scale;
#if FS_HAVE_FSR3GL
            sReset = true;
#endif
        }
        FSDynamicResolution::ensureMainScale("FSR");
    }

    F32 appliedScale()
    {
        return sAppliedScale;
    }

    bool frameActive()
    {
        return sFrameWanted && FSTAA::frameActive();
    }

    bool jitterWanted()
    {
        return sFrameWanted;
    }

    void nextJitter(U32 render_width, F32& px_x, F32& px_y)
    {
        px_x = px_y = 0.f;
#if FS_HAVE_FSR3GL
        const U32 out = FSFrameData::get().mOutputWidth;
        const U32 display_width = out ? out : (U32)std::lround((F32)render_width / llmax(sAppliedScale, 0.1f));
        const S32 phases = llmax(fsr3gl::getJitterPhaseCount(render_width, display_width), 1);
        sJitterIndex = (sJitterIndex + 1) % (U32)phases;
        fsr3gl::getJitterOffset((S32)sJitterIndex, phases, &px_x, &px_y);
        static LLCachedControl<F32> taa_bias(gSavedSettings, "FSRenderTAATextureBias", -0.5f);
        const F32 ratio = display_width ? (F32)render_width / (F32)display_width : 1.f;
        sLodBias = llclamp(std::log2(llmax(ratio, 0.01f)) + llmin((F32)taa_bias, 0.f), -2.f, 0.f);
#endif
    }

    F32 lodBias()
    {
        return sLodBias;
    }

    bool configured()
    {
        return setting_on() && supported();
    }
}
