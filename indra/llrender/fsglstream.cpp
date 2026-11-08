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

#include "linden_common.h"

    // A geometry rebuild burst uploads dozens of vertex and index buffers over CHUNK_SIZE in one
    // frame, each in a chunk of its own: with only a few kept, most were allocated, first touched
    // and freed (large blocks go back to the OS) again every burst, several ms on the main thread.
    constexpr size_t MAX_FREE_LARGE_CHUNKS = 64;
    constexpr size_t MAX_FREE_LARGE_BYTES = 160 * 1024 * 1024;
        // Each entry keeps the generation its buffer had when it was attached; deleting a buffer
        // bumps its generation (mBufferGen), which makes every other VAO's entry for it unknown
        // without walking the map for each deleted buffer (a burst of thousands of deletes over
        // thousands of VAOs froze the main thread for seconds).
        struct EBOEntry
        {
            GLuint mBuffer = 0;
            U32 mGen = 0;
        };
    U32 bufferGen(GLuint buffer)
    {
        if (buffer == 0)
        {
            return 0;
        }
    }

    void setVAOEBO(GLuint vao, GLuint buffer)
    {
        sSh.mEBO[vao] = { buffer, bufferGen(buffer) };
    }

    // The bound VAO's element buffer, known
                setVAOEBO(sSh.mVAO, sSh.mCurEBO);
        // known only while its buffer hasn't been deleted since it was attached
                setVAOEBO(vao, buffer);
        static GLsizei sBatch;              // main thread
        // Names made by an asynchronous refill on the render thread, taken by the main thread
        static std::mutex sIncomingMutex;
        static std::vector<GLuint> sIncoming;
        static std::atomic<bool> sHasIncoming;
        static bool sRefillQueued;          // main thread

        // Render thread, in stream order
        static void refill(U64 batch)
        {
            std::vector<GLuint> fresh((size_t)batch);
            P::real()((GLsizei)batch, fresh.data());
            std::lock_guard<std::mutex> lock(sIncomingMutex);
            sIncoming.insert(sIncoming.end(), fresh.rbegin(), fresh.rend());
            sHasIncoming.store(true, std::memory_order_release);
        }

        static void takeIncoming()
        {
            if (!sHasIncoming.load(std::memory_order_acquire))
            {
                return;
            }
            std::lock_guard<std::mutex> lock(sIncomingMutex);
            sPool.insert(sPool.begin(), sIncoming.begin(), sIncoming.end());
            sIncoming.clear();
            sHasIncoming.store(false, std::memory_order_relaxed);
            sRefillQueued = false;
        }
            takeIncoming();
                // Each synchronous refill waits for the render thread to work through everything
                // queued, which in a busy scene is tens of milliseconds: a pool that runs dry
                // before its asynchronous refill arrives refills in growing batches (to MAX_BATCH
                // names) so a burst costs a few waits. The wait also runs a queued refill.
                const GLsizei batch = std::max<GLsizei>(n, sBatch);
                sBatch = std::min<GLsizei>(sBatch * 2, MAX_BATCH);
                takeIncoming();
                        setVAOEBO(out[i], 0);
            // Top up before running dry, without waiting: the render thread makes the names
            // when it gets to this point of the stream
            if (!sRefillQueued && sPool.size() < (size_t)sBatch / 2)
            {
                sRefillQueued = true;
                FSGLStream::recordCall(&refill, (U64)sBatch);
            }
    GLsizei PoolCall<ID, PFN, VAO, MAX_BATCH>::sBatch = std::min<GLsizei>(256, MAX_BATCH);
    std::mutex PoolCall<ID, PFN, VAO, MAX_BATCH>::sIncomingMutex;
    std::vector<GLuint> PoolCall<ID, PFN, VAO, MAX_BATCH>::sIncoming;
    std::atomic<bool> PoolCall<ID, PFN, VAO, MAX_BATCH>::sHasIncoming{ false };
    bool PoolCall<ID, PFN, VAO, MAX_BATCH>::sRefillQueued = false;
        static std::unordered_map<GLenum, GLsizei> sBatches;            // main thread
        static std::unordered_map<GLenum, bool> sRefillQueued;          // main thread
        // As PoolCall: names made by asynchronous refills, per target
        static std::mutex sIncomingMutex;
        static std::unordered_map<GLenum, std::vector<GLuint>> sIncoming;
        static std::atomic<bool> sHasIncoming;

        // Render thread, in stream order. Target in the high half, batch in the low half.
        static void refill(U64 packed)
        {
            const GLenum target = (GLenum)(packed >> 32);
            const GLsizei batch = (GLsizei)(packed & 0xffffffffu);
            std::vector<GLuint> fresh((size_t)batch);
            P::real()(target, batch, fresh.data());
            std::lock_guard<std::mutex> lock(sIncomingMutex);
            std::vector<GLuint>& incoming = sIncoming[target];
            incoming.insert(incoming.end(), fresh.rbegin(), fresh.rend());
            sHasIncoming.store(true, std::memory_order_release);
        }

        static void takeIncoming()
        {
            if (!sHasIncoming.load(std::memory_order_acquire))
            {
                return;
            }
            std::lock_guard<std::mutex> lock(sIncomingMutex);
            for (auto& [target, incoming] : sIncoming)
            {
                if (!incoming.empty())
                {
                    std::vector<GLuint>& pool = sPools[target];
                    pool.insert(pool.begin(), incoming.begin(), incoming.end());
                    incoming.clear();
                    sRefillQueued[target] = false;
                }
            }
            sHasIncoming.store(false, std::memory_order_relaxed);
        }
            takeIncoming();
            GLsizei& next_batch = sBatches.emplace(target, 64).first->second;
                takeIncoming();
            // As PoolCall: top up before running dry, without waiting
            bool& queued = sRefillQueued[target];
            if (!queued && pool.size() < (size_t)next_batch / 2)
            {
                queued = true;
                FSGLStream::recordCall(&refill, ((U64)target << 32) | (U64)(U32)next_batch);
            }

        // Main thread while recording: whether n objects of target can be made now without
        // waiting. When not, a refill (growing as call's) is queued so they can be shortly after.
        static bool reserve(GLenum target, GLsizei n)
        {
            takeIncoming();
            std::vector<GLuint>& pool = sPools[target];
            if (pool.size() >= (size_t)n)
            {
                return true;
            }
            bool& queued = sRefillQueued[target];
            if (!queued)
            {
                GLsizei& next_batch = sBatches.emplace(target, 64).first->second;
                const GLsizei batch = std::max<GLsizei>(n, next_batch);
                next_batch = std::min<GLsizei>(next_batch * 2, OBJECT_BATCH_MAX);
                queued = true;
                FSGLStream::recordCall(&refill, ((U64)target << 32) | (U64)(U32)batch);
            }
            return false;
        }
    std::unordered_map<GLenum, GLsizei> TargetPoolCall<ID, PFN>::sBatches;
    std::unordered_map<GLenum, bool> TargetPoolCall<ID, PFN>::sRefillQueued;
    std::mutex TargetPoolCall<ID, PFN>::sIncomingMutex;
    std::unordered_map<GLenum, std::vector<GLuint>> TargetPoolCall<ID, PFN>::sIncoming;
    std::atomic<bool> TargetPoolCall<ID, PFN>::sHasIncoming{ false };
                // the orphan attached under a name that is free again: what they hold is unknown,
                // which the bumped generation says for every entry that recorded this buffer.
                ++sSh.mBufferGen[id];
        constexpr U64 POLL_INTERVAL_NS = 500000;   // after replayed chunks, at most every 0.5 ms
        U64 last_poll_ns = 0;
                // Chunks come every 32 KB, about 150 a frame: polling queries and readbacks after
                // each meant hundreds of availability calls into the driver per frame. Results only
                // need to arrive within a frame or so; the idle wait above polls as well.
                const U64 t_poll = nowNs();
                if (t_poll - last_poll_ns >= POLL_INTERVAL_NS)
                {
                    last_poll_ns = t_poll;
                    pollQueries();
                    poll_pending = runRenderPoll();
                }
                else
                {
                    poll_pending = poll_pending || sRenderPoll.load(std::memory_order_relaxed) != nullptr;
                }
    }

    bool reserveTextures(U32 target, U32 count)
    {
        {
            return true;
        }
        return Custom<FSGL_ID_glCreateTextures>::reserve((GLenum)target, (GLsizei)count);
    }

    bool reserveTextures(U32, U32) { return true; }
    bool peekQueryResult(U32, U64&) { return false; }
