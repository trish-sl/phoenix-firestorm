/**
 * @file fshudnametag.cpp
 * @brief Firestorm additions to LLHUDNameTag: pill style name tags (FSNameTagPillStyle) with profile pictures
 * (FSNameTagProfilePictures) and the chat range dot (FSNameTagChatRangeRing). Split from llhudnametag.cpp
 * (2026-12-11), code moved unchanged. The members are declared in llhudnametag.h.
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, The Phoenix Firestorm Project, Inc.
 *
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
 * The Phoenix Firestorm Project, Inc., 1831 Oakwood Drive, Fairmont, Minnesota 56031-3225 USA
 * http://www.firestormviewer.org
 * $/LicenseInfo$
 */

#include "llviewerprecompiledheaders.h"

#include "fsrender/post/fshudnametag.h"

#include <deque>
#include <map>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "llhudnametag.h"

#include "llavatarpropertiesprocessor.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llui.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llviewerwindow.h"

// Pill style name tags (FSNameTagPillStyle). A rounded pill sized to the text, with less

        struct Entry
        {
            F64     mLastUsed = 0.0; // LLFrameTimer::getElapsedSeconds when get() last asked
}

// LLHUDNameTag::updateSize: Pill style: less padding, round ends, room for the picture or the range dot
bool LLHUDNameTag::fsUpdatePillSize(S32 start_segment, F32& width)
{
        return true;
    }
    mFSPortrait = false;
    mFSShrink = 0.f;
    mFSScale = 1.f;
    return false;
}

// LLHUDNameTag::updateAll: Pill style name tags: ask for the next profile picture
void fsNameTagPortraitsIdle()
{
}
