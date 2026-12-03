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


#include "fsrender/budget/fsdynamicresolution.h"
#include "fsrender/core/fsgpu.h"
#include "fsrender/core/fsframedata.h"
#include "fsrender/core/fsframehooks.h"
#include "fsrender/core/fsrenderlifecycle.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llrendertarget.h"
            const F32 t = llclamp((F32)target, 15.f, 2000.f);
#include "fsglstream_funcs.inl"
#undef FSGL_FN
#undef FSGL_WGL
        LLRenderTarget* motion = FSMotionVectors::current();
        static LLCachedControl<F32> sharpness(gSavedSettings, "FSRenderFSRSharpness", 0.5f);
        LLRenderTarget* motion = FSMotionVectors::current();
        gGL.getTexUnit(0)->activate(); // the unit the pass puts back at its end, as before
        FSComputePass pass(sReactiveProgram);
        pass.texture(unit_media, use_media ? sMediaMask->getTexture() : prev->getTexture());
        pass.texture(unit_hair, use_hair ? hair->getTexture() : prev->getTexture());
        pass.texture(unit_pre, pre->getTexture());
        pass.texture(unit_post, post->getTexture());
        pass.texture(unit_prev, prev->getTexture());
        pass.texture(unit_motion, use_motion ? motion->getTexture() : prev->getTexture());
        glUniform1i(sRxLocPre, unit_pre);
        glUniform1i(sRxLocPost, unit_post);
        pass.image(0, sReactive->getTexture(), GL_WRITE_ONLY, GL_R8);
        pass.dispatch2D(w, h, 8, 8);
        // fsr3gl samples the mask, and the next frame's pass samples the contribution (and writes the other one)
        pass.end(FSGPU::IMAGE_WRITE, FSGPU::SAMPLED_READ | FSGPU::IMAGE_WRITE);
        sContribIndex = 1 - sContribIndex;
        gPipeline.mScreenTriangleVB->setBuffer();
        gPipeline.mScreenTriangleVB->drawArrays(LLRender::TRIANGLES, 0, 3);
                                              &build_media_mask, &media_mask_active,
                                              { FSFrameHooks::reads(FSFrameResource::DEPTH, FSGPU::ATTACHMENT),
                                                FSFrameHooks::writes(FSFrameResource::MEDIA_MASK, FSGPU::ATTACHMENT) });
                                             &build_reactive, &reactive_active,
                                             { FSFrameHooks::reads(FSFrameResource::SCENE, FSGPU::SAMPLED_READ),
                                               FSFrameHooks::reads(FSFrameResource::PRE_ALPHA, FSGPU::SAMPLED_READ),
                                               FSFrameHooks::reads(FSFrameResource::MOTION, FSGPU::SAMPLED_READ),
                                               FSFrameHooks::reads(FSFrameResource::HAIR_MASK, FSGPU::SAMPLED_READ),
                                               FSFrameHooks::reads(FSFrameResource::MEDIA_MASK, FSGPU::SAMPLED_READ),
                                               FSFrameHooks::readsWrites(FSFrameResource::REACTIVE_HISTORY, FSGPU::SAMPLED_READ, FSGPU::IMAGE_WRITE),
                                               FSFrameHooks::writes(FSFrameResource::REACTIVE, FSGPU::IMAGE_WRITE) });
    // after FXAA/SMAA's place, before the lens effects, grain and vignette
    FSFrameHooks::Registration sUpscale(FSFramePoint::PostAfterAntiAlias, 2000, "FS FSR Upscale", FTM_FS_FSR, &upscale, &upscale_active,
                                        { FSFrameHooks::reads(FSFrameResource::SCENE, FSGPU::SAMPLED_READ),
                                          FSFrameHooks::reads(FSFrameResource::DEPTH, FSGPU::SAMPLED_READ),
                                          FSFrameHooks::reads(FSFrameResource::MOTION, FSGPU::SAMPLED_READ),
                                          FSFrameHooks::reads(FSFrameResource::REACTIVE, FSGPU::SAMPLED_READ),
                                          FSFrameHooks::reads(FSFrameResource::MEDIA_MASK, FSGPU::SAMPLED_READ),
                                          FSFrameHooks::writes(FSFrameResource::POST_TARGET, FSGPU::IMAGE_WRITE) });
                                      &flush_held_present, &flush_active,
                                      { FSFrameHooks::writes(FSFrameResource::BACK_BUFFER, FSGPU::ATTACHMENT) });
        const U32 width = screen.getWidth();
        const U32 height = screen.getHeight();
