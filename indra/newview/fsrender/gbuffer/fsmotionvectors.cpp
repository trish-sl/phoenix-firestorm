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

#include "fsrender/core/fsgpu.h"
    // Whether this view draws water, as LLDrawPoolWater decides it (fs_water_will_draw in fsdrawpoolwater.cpp)
    // What reads the vectors next: the passes that sample them, the moving objects and blended draws that write their
    // own into the same target (fsmotionobjects.cpp), and the water pass that reads and writes them as an image
    constexpr U32 MOTION_READERS = FSGPU::SAMPLED_READ | FSGPU::IMAGE_READ | FSGPU::ATTACHMENT;
        FSComputePass pass(sMotion.mProgram);
        pass.texture(UNIT_INPUT, gbuffer.getDepth());
        pass.image(0, sTarget->getTexture(), GL_WRITE_ONLY, GL_RG16F);
        pass.dispatch2D(width, height, GROUP, GROUP);
        pass.end(FSGPU::IMAGE_WRITE, MOTION_READERS);
        FSComputePass pass(sWater.mProgram);
        pass.texture(UNIT_INPUT, gbuffer.getDepth());
        pass.image(0, sTarget->getTexture(), GL_READ_WRITE, GL_RG16F);
        pass.dispatch2D(width, height, GROUP, GROUP);
        pass.end(FSGPU::IMAGE_WRITE, MOTION_READERS);
        FSComputePass pass(sDebug.mProgram);
        pass.texture(UNIT_INPUT, motion->getTexture());
        pass.image(0, sDebugTarget->getTexture(), GL_WRITE_ONLY, GL_RGBA8);
        pass.dispatch2D(width, height, GROUP, GROUP);
        pass.end(FSGPU::IMAGE_WRITE, MOTION_READERS); // as before: the copy below reads it as a framebuffer
    FSFrameHooks::Registration sMake(FSFramePoint::AfterGBuffer, 0, "FS Motion Vectors", FTM_FS_MOTION_VECTORS, &make, &make_active,
                                     { FSFrameHooks::reads(FSFrameResource::DEPTH, FSGPU::SAMPLED_READ),
                                       FSFrameHooks::writes(FSFrameResource::MOTION, FSGPU::IMAGE_WRITE) });
                                          &water, &water_active,
                                          { FSFrameHooks::reads(FSFrameResource::DEPTH, FSGPU::SAMPLED_READ),
                                            FSFrameHooks::readsWrites(FSFrameResource::MOTION, FSGPU::IMAGE_READ, FSGPU::IMAGE_WRITE) });
                                          FTM_FS_MOTION_VECTORS_DEBUG, &debug, &debug_active,
                                          { FSFrameHooks::reads(FSFrameResource::MOTION, FSGPU::SAMPLED_READ),
                                            FSFrameHooks::readsWrites(FSFrameResource::DEBUG_VIEW, FSGPU::PIXEL_TRANSFER, FSGPU::IMAGE_WRITE),
                                            FSFrameHooks::writes(FSFrameResource::POST_TARGET, FSGPU::PIXEL_TRANSFER) });
        // and an object pass every frame for nothing.
        // The settings are read rather than FSFSR::frameActive(): that goes false for a snapshot frame, and turning
        // the vectors off for one frame frees their target and programs only to make them again the next.
        static LLCachedControl<bool> debug(gSavedSettings, "FSRenderMotionVectorsDebug", false);
        return FSFSR::wanted() || debug;
