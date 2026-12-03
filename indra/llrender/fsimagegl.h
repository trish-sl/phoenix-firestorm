/**
 * @file fsimagegl.h
 * @brief Firestorm additions to LLImageGL that llimagegl.cpp calls (see fsimagegl.cpp). The LLImageGL
 * members fsimagegl.cpp defines are declared in llimagegl.h.
#ifndef FS_IMAGEGL_H
#define FS_IMAGEGL_H

#include "stdtypes.h"
#include "fsglretire.h" // FSGLRetire::finish and frame, called in llimagegl.cpp

#include <vector>

// Defined in llimagegl.cpp. Declared extern here, before that definition (llimagegl.cpp includes this header
// first), so the const has external linkage and fsimagegl.cpp uses the same value.
extern const F32 CONVERSION_SCRATCH_BUFFER_GL_VERSION;

// Their handles are retired, and locked textures are taken out of free_list and retired behind a GPU fence
// instead of deleted now.
void fsRetireFreedTextures(std::vector<U32>& free_list);

void fsForgetTextureOwners(S32 numTextures, const U32* textures);

#endif // FS_IMAGEGL_H
