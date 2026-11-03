#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include <vector>
    // Host-visible staging memory, FSPerfTextureUploadRingMB (192 MB; 64 to 512). The largest level
    // that may use it is a quarter of that, so several 2048x2048 RGBA (or RGB expanded to RGBA) base
    // levels, 16 MB each, can be in flight. With a 32 MB ring (one such level in flight) the texture
    // thread found it full 2160 times in the first minute after a login and fell back to uploading
    // through its own GL context, which holds the driver's lock while the render thread waits.
    constexpr U32 RING_MIN_MB = 64;
    constexpr U32 RING_MAX_MB = 512;
    constexpr U32 RING_DEFAULT_MB = 192;
    std::atomic<U32> sRingSize{ RING_DEFAULT_MB * 1024u * 1024u };    // wanted; the ring is remade when it changes
    std::atomic<U32> sRingMade{ 0 };                                    // size of the ring that exists
    U32 max_upload() { return sRingSize.load(std::memory_order_relaxed) / 4; }
    constexpr size_t MAX_IN_FLIGHT = 4096;
    // stage(): how long the texture thread waits for room before giving up (the render thread frees
    // regions once a frame), and how often it looks
    constexpr F32 STAGE_WAIT_SECONDS = 0.1f;
    constexpr S32 STAGE_WAIT_POLL_MS = 2;
    enum : U8
    {
        REGION_STAGED,      // written (or being written), its upload not recorded yet
        REGION_IN_FLIGHT,   // upload recorded, waiting for the GPU to have read it
        REGION_DONE         // free once every older region is too
    };

    struct UploadRegion
        U64 mSeq;
        GLsync mFence;      // without the render thread only
        U8 mState;
    std::atomic<bool> sEnabled{ false };
    std::atomic<bool> sStreamMode{ false }; // made while the render thread runs: its fences live there
    std::atomic<U8*> sMapped{ nullptr };
    FSTextureUpload::Stats sStats;      // main thread
    std::atomic<U32> sStagedCount{ 0 };
    std::atomic<U32> sStageFullCount{ 0 };
    std::atomic<U32> sStageWaitedCount{ 0 };

    // Region bookkeeping, shared by the main thread, the texture thread (stage) and the render
    // thread (fences). Held only for bookkeeping, never across a copy or a GL call.
    std::mutex sMutex;
    std::deque<UploadRegion> sRegions;        // in ring order
    U64 sNextSeq = 1;                   // never reset, so a stale Staged never matches
    // Render thread fences, oldest first (render thread only, plus releaseGL once it has stopped)
    std::deque<std::pair<U64, GLsync>> sRenderFences;
    std::atomic<bool> sPollQueued{ false };

    // Held by whoever copies into the mapping, so releaseGL() can't unmap it underneath them
    std::mutex sCopyMutex;

    // sMutex held
    UploadRegion* find_locked(U64 seq)
    {
        if (sRegions.empty() || seq < sRegions.front().mSeq)
        {
            return nullptr;
        }
        const U64 index = seq - sRegions.front().mSeq;
        if (index >= sRegions.size())
        {
            return nullptr;
        }
        UploadRegion& r = sRegions[(size_t)index];
        return r.mSeq == seq ? &r : nullptr;
    }
    // Main thread
        if (sMapped.load(std::memory_order_acquire))
        // With the render thread, glMapBufferRange is one synchronous call, once
        const U32 ring_size = sRingSize.load(std::memory_order_relaxed);
        glBufferStorage(GL_PIXEL_UNPACK_BUFFER, ring_size, nullptr, flags);
        U8* mapped = (U8*)glMapBufferRange(GL_PIXEL_UNPACK_BUFFER, 0, ring_size, flags);
        if (!mapped)
        {
            std::lock_guard<std::mutex> lock(sMutex);
            sHead = 0;
        }
        sRingMade = ring_size;
        sStreamMode.store(FSGLStream::isRecording(), std::memory_order_release);
        sMapped.store(mapped, std::memory_order_release);
        LL_INFOS("Texture") << "FSPerfTextureUploadPBO: " << (ring_size >> 20) << " MB upload ring created"
                            << (sStreamMode.load() ? " (render thread)" : "") << LL_ENDL;
    // sMutex held. Frees the regions the GPU is done with, oldest first. Without the render
    // thread the main thread polls their fences here (and only it gets here then).
    void retire_locked()
        while (!sRegions.empty())
            if (r.mState == REGION_IN_FLIGHT && r.mFence)
                const GLenum status = glClientWaitSync(r.mFence, 0, 0);
                if (status == GL_TIMEOUT_EXPIRED)
                {
                    break;
                }
                if (status == GL_WAIT_FAILED)
                {
                    // The fence can't tell us: make sure the GPU is done with the region before it
                    // is written again
                    glFinish();
                }
                glDeleteSync(r.mFence);
                r.mFence = nullptr;
                r.mState = REGION_DONE;
            if (r.mState != REGION_DONE)
                break;
            sRegions.pop_front();
        if (sRegions.empty())
    // sMutex held. Finds room for size bytes without overwriting anything still in use, and
    // adds it as a staged region.
    bool allocate_locked(U32 size, U32& offset, U64& seq)
        bool ok = false;
        const U32 ring_size = sRingMade.load(std::memory_order_relaxed);
        if (sRegions.empty())
            ok = size <= ring_size;
        else if (sRegions.size() < MAX_IN_FLIGHT)
        {
            const U32 tail = sRegions.front().mOffset;
            const bool wrapped = sRegions.back().mOffset < tail;
            if (!wrapped)
            {
                // In use: [tail, sHead). Free: [sHead, end) and [0, tail).
                if (sHead + size <= ring_size)
                {
                    offset = sHead;
                    ok = true;
                }
                else if (size <= tail)
                {
                    offset = 0;
                    ok = true;
                }
            }
            else if (sHead + size <= tail)
            {
                // In use: [tail, end) and [0, sHead). Free: [sHead, tail).
                offset = sHead;
                ok = true;
            }
        }
        if (!ok)
        sHead = offset + size;
        seq = sNextSeq++;
        sRegions.push_back({ seq, offset, size, nullptr, REGION_STAGED });
        return true;
    }

    // Render thread, in stream order right after the upload from region seq
    void fence_on_render(U64 seq)
    {
        if (!fence)
        std::lock_guard<std::mutex> lock(sMutex);
        if (fence)
        {
            sRenderFences.emplace_back(seq, fence);
        }
        else if (UploadRegion* r = find_locked(seq))
        {
            r->mState = REGION_DONE;
        }
    }
    // Render thread: marks the regions whose fences have signalled as done, oldest first.
    // Never waits.
    void poll_on_render(U64)
    {
        while (true)
            std::pair<U64, GLsync> front;
                std::lock_guard<std::mutex> lock(sMutex);
                if (sRenderFences.empty())
                {
                    break;
                }
                front = sRenderFences.front();
            const GLenum status = glClientWaitSync(front.second, 0, 0);
                break;
                glFinish();
            }
            glDeleteSync(front.second);
            std::lock_guard<std::mutex> lock(sMutex);
            sRenderFences.pop_front();
            if (UploadRegion* r = find_locked(front.first))
            {
                r->mState = REGION_DONE;
            }
        }
        sPollQueued.store(false, std::memory_order_release);
    }

    // Render thread, in stream order: drops the fences (releaseGL() while the stream runs)
    void clear_on_render(U64)
    {
        std::deque<std::pair<U64, GLsync>> fences;
        {
            std::lock_guard<std::mutex> lock(sMutex);
            fences.swap(sRenderFences);
        for (auto& fence : fences)
        {
            glDeleteSync(fence.second);
        }
    }
    // Main thread, after an upload from region seq was issued (recorded with the render thread)
    void fence_region(U64 seq)
    {
        if (sStreamMode.load(std::memory_order_acquire))
            {
                std::lock_guard<std::mutex> lock(sMutex);
                if (UploadRegion* r = find_locked(seq))
                {
                    r->mState = REGION_IN_FLIGHT;
                }
            }
            FSGLStream::recordCall(&fence_on_render, seq);
            return;
        }
        if (!fence)
        std::lock_guard<std::mutex> lock(sMutex);
        if (UploadRegion* r = find_locked(seq))
        {
            r->mFence = fence;
            r->mState = fence ? REGION_IN_FLIGHT : REGION_DONE;
        }
        else if (fence)
        {
            glDeleteSync(fence);
        }
    }

    // How a level is laid out in the ring: false when it can't go through it
    bool upload_format(U32 pixformat, U32 pixtype, S32 width, S32 height, U32& format, bool& expand_rgb, U64& bytes)
    {
        if (pixtype != GL_UNSIGNED_BYTE || width <= 0 || height <= 0)
        {
            return false;
        }
        format = pixformat;
        expand_rgb = false;
            format = GL_RGBA;
        bytes = (U64)width * (U64)height * (expand_rgb ? 4 : src_components);
        return bytes >= MIN_UPLOAD && bytes <= max_upload();

    // sCopyMutex held. Allocates and fills a region; false when there is no room.
    bool fill(const void* pixels, S32 width, S32 height, bool expand_rgb, U64 bytes, U32& offset, U64& seq)
    {
        U8* mapped = sMapped.load(std::memory_order_acquire);
        if (!mapped)
        {
            return false;
        }
        const U32 aligned = ((U32)bytes + OFFSET_ALIGN - 1) & ~(OFFSET_ALIGN - 1);
        {
            std::lock_guard<std::mutex> lock(sMutex);
            retire_locked();
            if (!allocate_locked(aligned, offset, seq))
            {
                return false;
            }
        }
        if (expand_rgb)
        {
            copy_rgb_to_rgba((const U8*)pixels, mapped + offset, (U32)((U64)width * (U64)height));
        }
        else
        {
            memcpy(mapped + offset, pixels, (size_t)bytes);
        }
        return true;
    }
        // A ring made with the render thread keeps its fences there, one made without it on the
        // main thread: start over when that changed
        if (sMapped.load(std::memory_order_acquire) && sStreamMode.load() != FSGLStream::isRecording())
            releaseGL();

        if (enabled && FSGLStream::isRecording())
        {
            // The texture thread can't make the ring (no GL there), so it is made up front
            if (ensure_buffer())
            {
                // Fences are polled once a frame on the render thread
                bool pending = false;
                {
                    std::lock_guard<std::mutex> lock(sMutex);
                    pending = !sRenderFences.empty() || !sRegions.empty();
                }
                if (pending && !sPollQueued.exchange(true, std::memory_order_acq_rel))
                {
                    FSGLStream::recordCall(&poll_on_render, 0);
                }
            }
        }
        // Wait out a texture thread copy into the mapping
        std::lock_guard<std::mutex> copy_lock(sCopyMutex);
        U8* mapped = sMapped.exchange(nullptr, std::memory_order_acq_rel);
        // No GL call while sMutex is held: a recorded one can wait for room in the stream while
        // the render thread waits for sMutex
        std::vector<GLsync> fences;
        {
            std::lock_guard<std::mutex> lock(sMutex);
            for (UploadRegion& r : sRegions)
            {
                if (r.mFence)
                {
                    fences.push_back(r.mFence);
                }
            }
            sRegions.clear();
            sHead = 0;
        }
        for (GLsync fence : fences)
        {
            glDeleteSync(fence);
        }
        if (FSGLStream::isRecording())
        {
            // The render thread may be polling them right now: drop them in stream order
            FSGLStream::recordCall(&clear_on_render, 0);
        }
        else
            clear_on_render(0);
            if (mapped)
        sRingMade.store(0, std::memory_order_relaxed);
        sStreamMode = false;
        if (!sEnabled || !sInScope || !pixels)
        U32 format = 0;
        U64 upload_bytes = 0;
        if (!upload_format(pixformat, pixtype, width, height, format, expand_rgb, upload_bytes))
        U64 seq = 0;
            std::lock_guard<std::mutex> copy_lock(sCopyMutex);
            if (!fill(pixels, width, height, expand_rgb, upload_bytes, offset, seq))
            {
                ++sStats.mRingFull;
                return false;
            }
        glTexImage2D(target, miplevel, intformat, width, height, 0, format, GL_UNSIGNED_BYTE, (const void*)(uintptr_t)offset);
        fence_region(seq);
    bool canStage()
    {
        return sEnabled.load(std::memory_order_relaxed) && sStreamMode.load(std::memory_order_acquire) &&
               sMapped.load(std::memory_order_acquire) != nullptr;
    }

    bool stage(const void* pixels, S32 width, S32 height, U32 pixformat, U32 pixtype, Staged& out)
    {
        out = Staged();
        if (!pixels || !canStage())
            return false;
        U32 format = 0;
        bool expand_rgb = false;
        U64 bytes = 0;
        if (!upload_format(pixformat, pixtype, width, height, format, expand_rgb, bytes))
            return false;
        LL_PROFILE_ZONE_NAMED_CATEGORY_TEXTURE("stage upload");
        U32 offset = 0;
        U64 seq = 0;
        // No room: wait a little for the render thread to free regions (once a frame) before giving
        // up, as giving up means the texture thread uploads through its own GL context, which holds
        // the driver's lock while the render thread waits
        LLTimer wait;
        bool waited = false;
        while (true)
            {
                std::lock_guard<std::mutex> copy_lock(sCopyMutex);
                if (!sStreamMode.load(std::memory_order_acquire))
                {
                    sStageFullCount.fetch_add(1, std::memory_order_relaxed);
                    return false;
                }
                if (fill(pixels, width, height, expand_rgb, bytes, offset, seq))
                {
                    break;
                }
            }
            if (wait.getElapsedTimeF32() >= STAGE_WAIT_SECONDS)
            {
                sStageFullCount.fetch_add(1, std::memory_order_relaxed);
                return false;
            }
            waited = true;
            std::this_thread::sleep_for(std::chrono::milliseconds(STAGE_WAIT_POLL_MS));
        }
        if (waited)
        {
            sStageWaitedCount.fetch_add(1, std::memory_order_relaxed);
        out.mSeq = seq;
        out.mOffset = offset;
        out.mFormat = format;
        out.mWidth = width;
        out.mHeight = height;
        sStagedCount.fetch_add(1, std::memory_order_relaxed);
        return true;
    }

    bool isStaged(const Staged& staged)
    {
        if (!staged.mSeq || !sMapped.load(std::memory_order_acquire))
            return false;
        std::lock_guard<std::mutex> lock(sMutex);
        const UploadRegion* r = find_locked(staged.mSeq);
        return r && r->mState == REGION_STAGED;
    }
    bool texImage2DStaged(Staged& staged, U32 target, S32 miplevel, S32 intformat)
    {
        const Staged s = staged;
        staged = Staged();
        if (!isStaged(s))
        {
            return false;
        }
        LL_PROFILE_ZONE_NAMED_CATEGORY_TEXTURE("glTexImage2D staged");
        glTexImage2D(target, miplevel, intformat, s.mWidth, s.mHeight, 0, s.mFormat, GL_UNSIGNED_BYTE, (const void*)(uintptr_t)s.mOffset);
        fence_region(s.mSeq);
        const U64 components = (s.mFormat == GL_RGBA || s.mFormat == GL_BGRA) ? 4 : (s.mFormat == GL_RG ? 2 : 1);
        sStats.mPBOBytes += (U64)s.mWidth * (U64)s.mHeight * components;
    void release(Staged& staged)
    {
        if (staged.mSeq)
        {
            std::lock_guard<std::mutex> lock(sMutex);
            UploadRegion* r = find_locked(staged.mSeq);
            if (r && r->mState == REGION_STAGED)
            {
                r->mState = REGION_DONE;
            }
        }
        staged = Staged();
    }

        out.mStaged = sStagedCount.exchange(0, std::memory_order_relaxed);
        out.mStageFull = sStageFullCount.exchange(0, std::memory_order_relaxed);
        out.mStageWaited = sStageWaitedCount.exchange(0, std::memory_order_relaxed);

    void setRingSizeMB(U32 mb)
    {
        const U32 wanted = (mb == 0 ? RING_DEFAULT_MB : (mb < RING_MIN_MB ? RING_MIN_MB : (mb > RING_MAX_MB ? RING_MAX_MB : mb))) * 1024u * 1024u;
        sRingSize.store(wanted, std::memory_order_relaxed);
        if (sMapped.load(std::memory_order_acquire) && sRingMade.load(std::memory_order_relaxed) != wanted)
        {
            // Remade at the new size on the next upload
            releaseGL();
        }
    }
