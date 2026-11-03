// until the GPU has consumed them. When the ring is full a main thread
// upload falls back to the old client-memory path rather than waiting, so
// this can never add a stall there; the texture thread (stage()) waits up to
// a tenth of a second for room first, as its fallback goes through its own
// GL context and holds the driver's lock while the render thread waits.
// The ring's size is FSPerfTextureUploadRingMB (setRingSizeMB()).
// Only for uncompressed 8-bit formats, and only on GL 4.4+ (glBufferStorage).
//
// With the render thread (FSRenderThread) the uploads and their fences are
// recorded like any other GL call: the fences are made and polled on the render
// thread, so nothing on the main thread ever waits for one. The texture thread
// can then also stage levels in the ring without a GL context of its own
// (stage()), and the main thread records the upload from there
// (texImage2DStaged()): only the render thread's context touches the driver.
//
// Main thread only, except stage() and release().
        U32 mStaged = 0;        // levels the texture thread staged (no GL context used)
        U32 mStageFull = 0;     // levels it couldn't stage because the ring was busy
        U32 mStageWaited = 0;   // levels it staged after waiting for room
    // Main thread, before setPBOEnabled(): the ring's size (0: the default). A ring that exists at
    // another size is released and made again at this one on the next upload.
    void setRingSizeMB(U32 mb);
    // A level the texture thread copied into the ring, waiting for the main
    // thread to upload it.
    struct Staged
    {
        U64 mSeq = 0;           // 0: nothing staged
        U32 mOffset = 0;
        U32 mFormat = 0;        // format of the bytes in the ring (RGB is expanded to RGBA)
        S32 mWidth = 0;
        S32 mHeight = 0;
    };

    // Whether stage() can be used now: the ring exists and its uploads run on the render thread.
    bool canStage();
    // Any thread. Copies a level into the ring; false (nothing staged) when it isn't eligible
    // or there is no room right now.
    bool stage(const void* pixels, S32 width, S32 height, U32 pixformat, U32 pixtype, Staged& out);
    // Main thread. Whether staged is still in the ring, waiting for its upload (releaseGL()
    // drops everything staged).
    bool isStaged(const Staged& staged);
    // Main thread. glTexImage2D of a staged level into the texture bound to target. False when
    // it is no longer staged. Consumes it either way.
    bool texImage2DStaged(Staged& staged, U32 target, S32 miplevel, S32 intformat);
    // Any thread. Gives back a staged level that won't be uploaded.
    void release(Staged& staged);

