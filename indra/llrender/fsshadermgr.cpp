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
#include "llsdserialize.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <set>
#include <sstream>

// Parallel shader compile: every object compiled while a batch runs. A failed batch must delete
std::vector<GLuint> sFSBatchObjects;

void fsAddGlobalShaderDefines(GLchar** extra_code_text, GLuint& extra_code_count, std::map<std::string, std::string>* defines)
{
    // Shader binary cache hardening and rigged mesh defines (ad57913d7d1)
    if (LLRender::sGBufferNormHDR)
    {
        extra_code_text[extra_code_count++] = strdup("#define GBUFFER_NORM_HDR 1\n");
    }

    // Keep the PBR punctual-light scale and safety ceiling consistent across
    // separately compiled shader objects.
    extra_code_text[extra_code_count++] = strdup("#define PUNCTUAL_LIGHT_SCALE      3.0\n");
    extra_code_text[extra_code_count++] = strdup("#define MAX_PUNCTUAL_RADIANCE     65504.0\n");

    // Skinning helpers and their consumers are compiled as separate shader
    // objects. Supply the test defines to both without changing the scope of
    // the other global defines used to load basic shader dependencies.
    // FSRenderReverseZ: the depth convention reaches every object too (fsreversez.h)
    {
        auto global = LLGLSLShader::sGlobalDefines.find(name);
        if (global != LLGLSLShader::sGlobalDefines.end() && (!defines || defines->count(name) == 0))
        {
            std::string define = "#define " + global->first + " " + global->second + "\n";
            extra_code_text[extra_code_count++] = (GLchar*)strdup(define.c_str());
        }
    }
}

void fsAddFeatureShaderCode(GLchar** extra_code_text, GLuint& extra_code_count, GLenum type, std::map<std::string, std::string>* defines, const std::string& filename)
{
    // Skin SSS (FSRenderSkinSSS): avatar g-buffer writers, the rigged variants
    // (HAS_SKIN) and the system avatar (AVATAR_CLOTH is only defined for it), bias their flag by
    // 0.05 so fsSkinSSSF.glsl can find avatar pixels. GET_GBUFFER_FLAG's 0.1 tolerance still
    // matches, so every other reader is unaffected.
    if (type == GL_FRAGMENT_SHADER && LLGLSLShader::sGlobalDefines.count("FS_SKIN_SSS"))
    {
                                                     "#undef GBUFFER_FLAG_HAS_ATMOS\n#define GBUFFER_FLAG_HAS_ATMOS 0.39\n"
                                                     "#undef GBUFFER_FLAG_HAS_PBR\n#define GBUFFER_FLAG_HAS_PBR 0.72\n"
                                                     "#endif\n");
    }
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
    if (mShaderCacheEnabled)
    {
        GLint num_binary_formats = 0;
        glGetIntegerv(GL_NUM_PROGRAM_BINARY_FORMATS, &num_binary_formats);
        const bool have_entry_points = glProgramParameteri && glGetProgramBinary && glProgramBinary;
        if (!have_entry_points || num_binary_formats <= 0)
        {
            LL_WARNS("ShaderMgr") << "Disabling shader binary cache: "
                                   << (have_entry_points ? "driver reports " : "required entry point missing; driver reports ")
                                   << num_binary_formats << " program binary format(s)" << LL_ENDL;
            mShaderCacheEnabled = false;
        }
    }
}

// The binary cache's index, as persistShaderCacheMetadata writes it (without its pruning of old entries, which the
// next load does), for programs built after a load. Built here, written on the disk thread through a temporary file
// so a reader never sees half of it; written in place when the disk thread is off.
void LLShaderMgr::fsPersistCacheIndexIfDirty()
{
    constexpr F64 QUIET_SECONDS = 5.0; // a batch of programs built together is written once
    if (mFSCacheIndexDirtySince == 0.0 || LLTimer::getTotalSeconds() - mFSCacheIndexDirtySince < QUIET_SECONDS)
    {
        return;
    }
    mFSCacheIndexDirtySince = 0.0;
    if (!mShaderCacheEnabled || mShaderCacheVersion.isNull() || mShaderCacheDir.empty() || mShaderBinaryCache.empty())
    {
        return;
    }

    LLSD out;
    out["version"] = mShaderCacheVersion;
    out["shaders"] = LLSD::emptyMap();
    LLSD& shaders = out["shaders"];
    for (const auto& entry : mShaderBinaryCache)
    {
        LLSD data = LLSD::emptyMap();
        data["binary_format"] = LLSD::Integer(entry.second.mBinaryFormat);
        data["binary_size"] = LLSD::Integer(entry.second.mBinaryLength);
        data["last_used"] = LLSD::Real(entry.second.mLastUsedTime);
        shaders[entry.first.asString()] = data;
    }
    auto bytes = std::make_shared<std::string>();
    {
        std::ostringstream stream;
        LLSDSerialize::toBinary(out, stream);
        *bytes = stream.str();
    }
    const std::string path = gDirUtilp->add(mShaderCacheDir, "shaderdata.llsd");
    auto write = [path, bytes]()
    {
        const std::string temp = path + ".tmp";
        std::error_code ec;
        {
            LLFile filep = LLFile(temp, LLFile::out | LLFile::binary, ec);
            if (!filep)
            {
                return;
            }
        if (!ec)
        {
            LLFile::rename(temp, path);
        }
        else
        {
            LLFile::remove(temp, ENOENT);
        }
    };
    if (!FSDiskThread::post(write))
    {
        write();
    }
    LL_INFOS("FSShaderLoad") << "Shader binary cache index written again for programs built after the load ("
                             << shaders.size() << " entries)" << LL_ENDL;
}

void fsAddReservedUniforms(std::vector<std::string>& mReservedUniforms)
{
    // Coloured shadows
    mReservedUniforms.push_back("coloredShadowMap0");
    mReservedUniforms.push_back("coloredShadowMap1");
    // Water fog variation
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
    mFSCacheIndexDirtySince = 0.0; // setShaders has just written the index (persistShaderCacheMetadata)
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
