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
#include "fsrender/textures/fsparalleltexture.h"
#include <emmintrin.h>
                waitUntil([this, count] { return mDone.load() >= count; });
            waitUntil([this] { return mActive.load() == 0; });
                if (mDone.fetch_add(1) + 1 == mCount)
                {
                    signalDone();
                }
            }
        }

        // Spins briefly (the in-flight chunks are usually short), then blocks until a worker
        // signals mDoneCV, rather than yielding a core away for the whole wait.
        template <typename Pred> void waitUntil(Pred done)
        {
            for (U32 i = 0; i < 1024; ++i)
            {
                if (done())
                {
                    return;
                }
                _mm_pause();
            std::unique_lock<std::mutex> lock(mDoneMutex);
            mDoneCV.wait(lock, done);
        }

        // after the state waitUntil tests changed: taking the mutex orders this with a waiter
        // between its test and its wait, so the wake isn't lost
        void signalDone()
        {
            {
                std::lock_guard<std::mutex> lock(mDoneMutex);
            }
            mDoneCV.notify_all();
                if (mActive.fetch_sub(1) == 1)
                {
                    signalDone();
                }
        std::mutex mDoneMutex;
        std::condition_variable mDoneCV;    // mDone reached mCount, or mActive reached 0
    // a cache line each: workers push_back into neighbouring chunks at the same time
    struct alignas(64) FSChunkFaces
    {
        std::vector<LLFace*> mFaces;
    };
    std::vector<FSChunkFaces> sChunkFaces;               // step 1 output, per texture chunk
    static LLCachedControl<F32> bias_distance_scale(gSavedSettings, "FSTextureBiasDistanceScale", 8.f);
    bias.mDistanceScale = bias_ramp ? llclamp((F32)bias_distance_scale, 0.f, 64.f) : 0.f;
F32 FSTextureFaceBias::faceDivisor(bool in_view, F32 importance, F32 vsize_bias, F32 bias_level, F32 desired_bias, F32 distance,
                                   F32 max_discard) const
    F32 divisor = levels > 0.f ? exp2f(2.f * levels) : 1.f;
    // FSTextureBiasDistanceScale, from the Alchemy viewer 7.1.9 (vsize /= max(1, (bias - 1) * (1 + distance *
    // TextureBiasDistanceScale))): far faces give memory back first, what the camera is close to keeps its
    // detail. At bias 1.15 a face 50 m away loses three levels and one at 2 m none. Never below the texture's
    if (mDistanceScale > 0.f && desired_bias > 1.f)
    {
        const F32 by_distance = (desired_bias - 1.f) * (1.f + llmax(distance, 0.f) * mDistanceScale);
        const F32 max_levels = llclamp(max_discard - 2.f, 1.f, 4.f);
        divisor = llclamp(llmax(divisor, by_distance), 1.f, exp2f(2.f * max_levels));
    }
    return divisor;
                // FSTextureBiasRamp, FSTextureBiasDistanceScale: as in updateImageDecodePriority
                                                 face->getFSCameraDistance(), max_discard);
            std::vector<LLFace*>& out = sChunkFaces[chunk].mFaces;
            for (LLFace* face : sChunkFaces[chunk].mFaces)
