/**
 * @file fsvertexbuffer.h
 * @brief Firestorm additions to LLVertexBuffer, kept out of llvertexbuffer.cpp: the state that file and
 * fsvertexbuffer.cpp share. The LLVertexBuffer members are declared in llvertexbuffer.h.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
#ifndef FS_VERTEXBUFFER_H
#define FS_VERTEXBUFFER_H

#include "stdtypes.h"
#include "fsglstream.h" // FSRenderThread (gen_buffer)
#include "llthread.h"   // on_main_thread (delete_buffers)

#include <atomic>
#include <vector>

// CPU copies the VBO pool lets go of, freed on a worker thread when this goes out of scope (fsvertexbuffer.cpp)
struct FSFreeLater
{
    std::vector<U8*> mBlocks;
    ~FSFreeLater();
};

// fsAddExternalBytes: vertex memory held outside the pool, counted in LLVertexBuffer::getBytesAllocated
extern std::atomic<S64> sFSExternalBytes;

// see LLVertexBuffer::getFSContentSerial()
extern std::atomic<U32> sFSNextContentSerial;

// Parallel geometry: see FSMapRecorder in llvertexbuffer.h
extern std::atomic<bool> sFSMapRecordingActive;

// Defined in llvertexbuffer.cpp, for fsvertexbuffer.cpp: the calling thread's attribute setup cache, and new
// layout identities (both in an anonymous namespace there)
U64& fsConfiguredAttributeLayoutID();
U32& fsConfiguredAttributeBuffer();
U32& fsConfiguredAttributeMask();
U64 fsNextAttributeLayoutID();

// gen_buffer() (llvertexbuffer.cpp) while the render thread records: true when ret holds a new name
bool fsGenBufferRecording(U32& ret); // U32: GLuint, without the GL headers here

#endif // FS_VERTEXBUFFER_H
