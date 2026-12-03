/**
 * @file fsglslshader.h
 * @brief Firestorm's LLGLSLShader helpers, see fsglslshader.cpp.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
#ifndef FS_GLSLSHADER_H
#define FS_GLSLSHADER_H

#include "stdtypes.h"
#include "llglheaders.h"
#include "fsglstream.h" // FSGLStream::DirectScope (LLGLSLShader::createShader)

// Indexed texture channels to generate into one shader file of a program (LLGLSLShader::createShader).
S32 fsIndexedChannelsFor(GLenum type, S32 channels, bool& lookup_done);

// Binds the fork's uniform blocks with fixed binding points (LLGLSLShader::mapUniforms).
void fsBindUniformBlocks(GLuint program_object);

#endif // FS_GLSLSHADER_H
