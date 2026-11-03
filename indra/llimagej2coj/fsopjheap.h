/**
 * @file fsopjheap.h
 * @brief Per thread reuse of the OpenJPEG decoder's large buffers (FSPerfOpenJPEGBufferCacheMB)
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
#ifndef FS_OPJHEAP_H
#define FS_OPJHEAP_H

namespace FSOpjHeap
{
    // Before the first OpenJPEG call; does nothing after the first time, or where it isn't supported
    void install();
}

#endif // FS_OPJHEAP_H
