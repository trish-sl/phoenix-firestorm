/**
 * @file fsmeshretry.h
 * @brief Which failed mesh requests are asked again, how often and how far apart.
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

#ifndef FS_MESHRETRY_H
#define FS_MESHRETRY_H

#include "httpcommon.h"

#include <random>

// Used by LLMeshRepoThread (any of its threads) for header, LOD, skin, physics shape and
// decomposition requests that fail over HTTP.
namespace FSMeshRetry
{
    // Asked again this many times after the first failure, then given up.
    constexpr unsigned int ASK_AGAIN_COUNT = 3;
    constexpr double ASK_AGAIN_SECONDS = 5.0;
    constexpr double ASK_AGAIN_JITTER = 0.2; // +-20 %, so meshes that failed together don't come back together

    // Worth another try: anything llcorehttp calls retryable (5xx, 499, transport errors), and the
    // HTTP answers that say "not now" rather than "no": 403 (an old region's capability after a
    // crossing), 408, 425 and 429.
    inline bool isTransient(const LLCore::HttpStatus& status)
    {
        if (status.isRetryable())
        {
            return true;
        }
        if (!status.isHttpStatus())
        {
            return false;
        }
        switch (status.getType())
        {
        case 403:
        case 408:
        case 425:
        case 429:
            return true;
        default:
            return false;
        }
    }

    // The simulator says the data does not exist and will not: 404, 410 and every 4xx not listed above.
    inline bool isFinal(const LLCore::HttpStatus& status)
    {
        if (!status.isHttpStatus() || isTransient(status))
        {
            return false;
        }
        const int code = status.getType();
        return code >= 400 && code < 500;
    }

    // failures: how many times in a row the request has failed, this one included.
    inline bool mayAskAgain(unsigned int failures)
    {
        return failures <= ASK_AGAIN_COUNT;
    }

    // Seconds until the next try, from any thread.
    inline double askAgainDelay()
    {
        thread_local std::minstd_rand rng{ std::random_device{}() };
        std::uniform_real_distribution<double> spread(1.0 - ASK_AGAIN_JITTER, 1.0 + ASK_AGAIN_JITTER);
        return ASK_AGAIN_SECONDS * spread(rng);
    }
}

#endif // FS_MESHRETRY_H
