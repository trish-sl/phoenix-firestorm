/**
 * @file fsvovolume.cpp
 * @brief LLVOVolume's and LLVolumeGeometryManager's Firestorm code (terse update resyncs, reflection probe
 * registration, mesh face swaps, media URL filter, skin bake batching), kept out of llvovolume.cpp
 * Copyright (C) 2010, Linden Research, Inc.
#include "llviewerprecompiledheaders.h"

#include "fsrender/geometry/fsvovolume.h"

#include "llvovolume.h"

#include <unordered_map>

#include "llappviewer.h" // gFrameTimeSeconds
#include "llavatarappearancedefines.h"
#include "llcallbacklist.h"
#include "lldatapacker.h"
#include "lldrawable.h"
#include "llfetchedgltfmaterial.h"
#include "llframetimer.h"
#include "llgltfmaterial.h"
#include "llmeshrepository.h" // gMeshRepo
#include "lltextureentry.h"
#include "llviewercontrol.h"
#include "llviewerregion.h"
#include "llviewertexture.h"
#include "message.h"
#include "pipeline.h"


bool gltf_blend_has_transparency(const LLGLTFMaterial* mat)
{
    if (!mat || (mat->mAlphaMode != LLGLTFMaterial::ALPHA_MODE_BLEND &&
        mat->mAlphaMode != LLGLTFMaterial::ALPHA_MODE_MASK))
    {
        return false;
    }

    if (mat->mAlphaMode == LLGLTFMaterial::ALPHA_MODE_BLEND)
    {
        if (mat->mBaseColor.mV[3] < 0.999f)
        {
            return true;
        }
    }
    else if (mat->mAlphaMode == LLGLTFMaterial::ALPHA_MODE_MASK)
    {
        if (mat->mBaseColor.mV[3] + 0.0001f < mat->mAlphaCutoff)
        {
            return true;
        }
    }

    const LLFetchedGLTFMaterial* fetched = dynamic_cast<const LLFetchedGLTFMaterial*>(mat);
    if (fetched && fetched->mBaseColorTexture.notNull())
    {
        const S32 comps = fetched->mBaseColorTexture->getComponents();
        return (comps == 4 || comps == 2);
    }

    return mat->mTextureId[LLGLTFMaterial::GLTF_TEXTURE_INFO_BASE_COLOR].notNull();
}

// TE data in a terse update, from LLVOVolume::processUpdateMessage; an update that couldn't be applied
// asks for a full one, and large linksets are resynced after a burst
S32 LLVOVolume::fsUnpackTerseTE(LLMessageSystem* mesgsys, U32 block_num, S32 texture_length, EObjectUpdateType update_type)
{
    // TE data in terse updates is serialized through LLDataPacker::packBinaryData(),
    // which adds a 4-byte length prefix in front of the TE payload.
    constexpr S32 max_texture_dp_size = (S32)LLTEContents::MAX_TE_BUFFER + (S32)sizeof(S32);
    U8 tdpbuffer[max_texture_dp_size];
    S32 result = TEM_INVALID;
    if (texture_length >= max_texture_dp_size)
    {
        LL_WARNS("TEXTUREENTRY") << "Excessive terse TextureEntry size " << texture_length
                                 << " for object " << getID() << ". Rejecting update." << LL_ENDL;
    }
    else
    {
        LLDataPackerBinaryBuffer tdp(tdpbuffer, texture_length);
        mesgsys->getBinaryDataFast(_PREHASH_ObjectData, _PREHASH_TextureEntry,
            tdpbuffer, 0, block_num, texture_length);
        result = unpackTEMessage(tdp);
    }

    // If a terse TE update arrives before this object has valid TE state,
    // the update can be effectively dropped. Ask for a full update to resync.
    if (update_type == OUT_TERSE_IMPROVED &&
        (result == TEM_INVALID || (result == TEM_CHANGE_NONE && getNumTEs() == 0)))
    {
        requestTEFullResync(this);
    }
    else if (update_type == OUT_TERSE_IMPROVED && texture_length > 0)
    {
        requestLargeLinksetResync(this);
    }
    return result;
}

// FSMeshLODRebuild

// LL #1173: see LLVOVolume::updateReflectionProbePtr, which calls this
void LLVOVolume::fsUpdateReflectionProbePtr()
{
        if (mIsHeroProbe)
        {
            gPipeline.mHeroProbeManager.unregisterViewerObject(this);
            mIsHeroProbe = false;
        }

        if (!isReflectionProbe())
        {
            mReflectionProbe = nullptr;
        }
        else if (mReflectionProbe.isNull())
        {
            mReflectionProbe = gPipeline.mReflectionMapManager.registerViewerObject(this);
        }
    }
}

// URLs of the browser's own pages (error pages, blank pages, page-made data and blob
// URLs) mean nothing to other viewers and are never broadcast
bool fs_is_internal_media_url(const std::string& url)
{
    static const char* const internal_schemes[] = { "data:", "about:", "blob:", "javascript:", "chrome:", "chrome-error:",
                                                    "chrome-extension:", "devtools:", "view-source:", "file:" };
    std::string lower = url.substr(0, 24);
    LLStringUtil::toLower(lower);
    LLStringUtil::trimHead(lower);
    for (const char* scheme : internal_schemes)
    {
        if (lower.rfind(scheme, 0) == 0)
        {
            return true;
        }
    }
    return false;
}

// Skin SSS (FSRenderSkinBakesOnly): whether this rigged face shows one of the avatar's bakes
// (Bakes on Mesh). The texture entry keeps the IMG_USE_BAKED_* id while the face draws the avatar's
// composited bake (LLViewerObject::refreshBakeTexture swaps only the image); PBR uses its base colour.
bool fs_face_skin_bake(bool rigged, const LLGLTFMaterial* gltf_mat, const LLTextureEntry* te)
{
    return skin_bake;
}

// LLVOVolume::animateTextures, in place of its test for a live drawable: true when this call animates nothing. The
// texture matrix and render batch are prepared once even while off-screen, the animation runs only while visible.
bool fs_texture_anim_skipped(LLVOVolume* vol, bool& mTextureAnimWasVisible, bool& mTextureAnimPrepared)
{
    if (vol->isDead() || !vol->mDrawable || !vol->mTextureAnimp || vol->mDrawable->getNumFaces() == 0)
    {
        mTextureAnimWasVisible = false;
    }

    const bool visible = vol->isVisible();
            vol->updateTextureVirtualSize();
        }
        mTextureAnimPrepared = true;
        return false;
    }
}

