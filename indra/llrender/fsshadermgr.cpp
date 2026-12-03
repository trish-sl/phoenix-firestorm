/**
 * @file fsshadermgr.cpp
 * @brief Firestorm additions to LLShaderMgr, see fsshadermgr.h.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
#include "linden_common.h"

#include "fsshadermgr.h"

#include "llshadermgr.h"
#include "llrender.h"
#include "llgl.h"
#include "lltimer.h"
#include "llstring.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <set>

// Parallel shader compile: every object compiled while a batch runs. A failed batch must delete
std::vector<GLuint> sFSBatchObjects;

void fsAddGlobalShaderDefines(GLchar** extra_code_text, GLuint& extra_code_count, std::map<std::string, std::string>* defines)
{
    // Shader binary cache hardening and rigged mesh defines (ad57913d7d1)
    {
}

void fsAddFeatureShaderCode(GLchar** extra_code_text, GLuint& extra_code_count, GLenum type, std::map<std::string, std::string>* defines, const std::string& filename)
{
    // Skin SSS (FSRenderSkinSSS): avatar g-buffer writers, the rigged variants
    if (type == GL_FRAGMENT_SHADER)
    {
    }

    if (type == GL_FRAGMENT_SHADER)
    {
                                                         "#define texture(s, c) texture((s), (c), fs_jitter_lod_bias)\n");
        }
    }
}

void fsAddDiffuseLookupLod(GLchar** extra_code_text, GLuint& extra_code_count, GLenum type, S32 texture_index_channels)
{
    // FSRenderAlphaCoverage: the mip level diffuseLookup samples, for FS_ALPHA_SCALE
}

void fsCheckShaderCacheSupport(bool& mShaderCacheEnabled)
{
    // Shader binary cache hardening (ad57913d7d1)
}

void fsAddReservedUniforms(std::vector<std::string>& mReservedUniforms)
{
    // Coloured shadows
}

// Parallel shader compile (FSPerfParallelShaderCompile)
    bool success = load_phase();
                {
                    mFSBatchFailed = true;
                }
            {
                mFSBatchFailed = true;
            }
        }
    }

    success = success && !mFSBatchFailed;

    mFSBatching = batching;
    {
        mFSBatchFailed = true;
    }
    return success;
}

    mFSObjectsCompiled = 0;
    mFSBatchRetries = 0;
}

// LLShaderMgr::attachShaderFeatures(), hasShadows: true when the program can't be built.
bool fsAttachShadowFadeFails(LLGLSLShader* shader)
{
    // Smooth sun shadow fade: its helpers, compiled with the basic shaders while the
    // global define is set (LLViewerShaderMgr::loadBasicShaders)
    if (LLGLSLShader::sGlobalDefines.count("FS_SHADOW_EDGE_FADE") && !shader->attachFragmentObject("deferred/fsShadowFadeF.glsl"))
    {
        return true;
    }
    return false;
}

// LLShaderMgr::attachShaderFeatures(), the water fog's helpers: true when the program can't be built.
bool fsAttachFogFails(LLGLSLShader* shader)
{
    // Height fog, used by applySkyAndWaterFog and the haze pass, compiled with the
    // basic shaders while the global define is set (LLViewerShaderMgr::loadBasicShaders)
    if (LLGLSLShader::sGlobalDefines.count("FS_HEIGHT_FOG") && !shader->attachFragmentObject("deferred/fsHeightFogF.glsl"))
    {
        return true;
    }

    // FSRenderAerialPerspectiveLUT: the haze from the main view's table, used by the haze pass and
    // the forward alpha in place of applySkyAndWaterFog's haze (LLViewerShaderMgr::loadBasicShaders)
    if (LLGLSLShader::sGlobalDefines.count("FS_AERIAL_LUT") && !shader->attachFragmentObject("deferred/fsAerialPerspectiveF.glsl"))
    {
        return true;
    }
    return false;
}

// LLShaderMgr::loadShaderFile(): true when the object joins the open batch, its compile status read later.
bool LLShaderMgr::fsBatchShaderObject(GLenum error, GLuint ret)
{
    // Parallel shader compile: inside a batch the compile status is read later
        return true;
    }
    return false;
}
