/**
 * @file fsjitter.h
 * @brief The main camera's sub-pixel jitter for FSR (FSRenderFSR), and what a jittered frame needs around it.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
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

#ifndef FS_JITTER_H
//  - What is drawn after the present unjittered (selection and hover outlines, parcel lines, beacons, name tags,
//    physics shapes) tests against a steadied depth built from the jittered one (PresentedDepthScope): against the
//    jittered depth, their edges flickered with the jitter.
//
// Snapshots, avatars only snapshots, reflection probes, mirrors, impostors, HUDs and the UI are never jittered.
// Main thread only. Without FSR nothing is allocated and nothing is jittered: every entry point returns after a
// cached bool read.
namespace FSJitter
{
    // display(), once a frame once the screen targets are sized: whether the jitter runs this frame (FSR wants it,
    // HDR, not a snapshot) and this frame's offset.
    void beginFrame(const LLRenderTarget& screen);
    bool frameActive();

    // The jitter on for its lifetime, when main_view (the pipeline's test for the main camera's own passes) and the
