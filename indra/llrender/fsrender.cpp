/**
 * @file fsrender.cpp
 * @brief Firestorm's LLRender and LLTexUnit members: filter state cache, sampler objects, premultiplied UI alpha, FSR jitter uniforms. Moved from llrender.cpp (2026-12-11), code unchanged.
 *
 * $LicenseInfo:firstyear=2026&license=fsviewerlgpl$
#include "linden_common.h"

#include "fsrender.h"
#include "fstaajitter.h"

#include "llrender.h"
#include "llgl.h"
#include "llglslshader.h"
#include "llimagegl.h" // LLImageGL::fsMakeNameWritable

bool LLTexUnit::sFSDSABinds = false;

// Never destroyed: a thread's thread_local objects go before the static ones, and gPipeline's render targets,
// released by its destructor after main returned, unregistered their textures from a map already gone (an
// access violation on every exit). One small map per GL thread, left to the process's exit.
std::unordered_map<U32, U32>& filter_cache_state()
{
    thread_local std::unordered_map<U32, U32>* state = new std::unordered_map<U32, U32>();
    return *state;
}

// See LLGLSLShader::sFSLazyTextureEnable

// Render target filter state cache
//static
void LLTexUnit::registerFilterCacheTexture(U32 tex)
{
    if (tex)
    {
    }
}

//static
void LLTexUnit::unregisterFilterCacheTexture(U32 tex)
{
}

bool LLTexUnit::isFilteringOptionCached(eTextureFilterOptions option) const
{
    {
        return false;
    }

        && it->second == (FILTER_CACHE_VALID | (mHasMipMaps ? FILTER_CACHE_MIPS : 0) | (U32)option);
}

// Material shader uniforms that follow FSR's camera jitter, set with the projection (LLRender::syncMatrices).
void fsSyncJitterUniforms(LLGLSLShader* shader)
{
    // FSRenderFSR: the material shaders' texture LOD bias follows the jitter, which reloads the
    // projection whenever it is set or cleared (fstaajitter.h)
    if (FSTAAJitter::lodBiasCompiled())
    {
        static LLStaticHashedString s_jitter_lod_bias("fs_jitter_lod_bias");
        shader->uniform1f(s_jitter_lod_bias, FSTAAJitter::lodBias());
    }
}

void LLRender::fsSetPremultipliedAlpha(bool on)
{
    if (mFSPremultipliedAlpha != on)
    {
        flush();
        mFSPremultipliedAlpha = on;
        // the next blendFunc must reach GL whatever it asks for
        mCurrBlendColorSFactor = mCurrBlendColorDFactor = BF_UNDEF;
        mCurrBlendAlphaSFactor = mCurrBlendAlphaDFactor = BF_UNDEF;
        // and GL must not keep the old func until then: draws that rely on the current blend
        // state would use the wrong form, so issue BT_ALPHA (premultiplied or not) right away
        blendFunc(BF_SOURCE_ALPHA, BF_ONE_MINUS_SOURCE_ALPHA);
    }
}

// Forget bindFast's bound texture on every unit
void LLRender::invalidateFastBinds()
{
    for (LLTexUnit& unit : mTexUnits)
    {
        unit.invalidateFastBind();
    }
}

// LLTexUnit::setTextureAddressModeFast(): true when the texture took the mode here.
bool LLTexUnit::fsAddressModeWritable(eTextureAddressMode mode, eTextureType tex_type)
{
            return true;
        }
    }
    return false;
}

// LLTexUnit::setTextureFilteringOptionFast(): true when the texture took the filtering here.
bool LLTexUnit::fsFilteringOptionWritable(eTextureFilterOptions option, eTextureType tex_type)
{
            return true;
        }
    }
    return false;
}

// LLTexUnit::setTextureFilteringOptionFast(), last
void LLTexUnit::fsRecordFilteringOption(eTextureFilterOptions option, eTextureType tex_type)
{
    // Record what was just applied for the texture bound to the active unit
    {
        // glTexParameter acts on the active unit, which is not necessarily this one
        const LLTexUnit* active = gGL.getTexUnit(gGL.getCurrentTexUnitIndex());
        if (active && active->mCurrTexType == tex_type && active->mCurrTexture != 0)
        {
            {
                // anisotropic level is a global that can change, never cache it
                it->second = (option == TFO_ANISOTROPIC) ? 0 : (FILTER_CACHE_VALID | (mHasMipMaps ? FILTER_CACHE_MIPS : 0) | (U32)option);
            }
        }
        else
        { // can't tell which texture was affected, forget everything
            {
                entry.second = 0;
            }
        }
    }
}

// LLRender::blendFunc(eBlendFactor, eBlendFactor): true when it blended here (premultiplied).
bool LLRender::fsBlendFuncPremultiplied(eBlendFactor sfactor, eBlendFactor dfactor)
{
    // FSRenderUICap: the UI buffer keeps coverage in alpha, so it stays premultiplied
        return true;
    }
    return false;
}
