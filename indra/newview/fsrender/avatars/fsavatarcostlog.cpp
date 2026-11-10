 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, The Phoenix Firestorm Project, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * The Phoenix Firestorm Project, Inc., 1831 Oakwood Drive, Fairmont, Minnesota 56031-3225 USA
 * http://www.firestormviewer.org
 * $/LicenseInfo$
 */

#include "llviewerprecompiledheaders.h"

#include "fsrender/avatars/fsavatarcostlog.h"
    // The texture's alpha, as far as it is known
    enum TextureAlpha
    {
        TXA_OPAQUE,      // no alpha channel, or none of its alpha is below full
        TXA_MASK,        // on/off
        TXA_SOFT,        // real partial alpha
        TXA_UNKNOWN      // not loaded yet
    };

    TextureAlpha texture_alpha(const LLFace* face)
    {
            return TXA_UNKNOWN;
            return TXA_OPAQUE;
        }
        return tex->getIsAlphaMask() ? TXA_MASK : TXA_SOFT;
    }

    // The texture is looked at before the tint: a tinted face whose texture has soft alpha blends for the
    // texture's sake whatever its tint, so the tint classes hold only the faces the tint alone sends to blend
        const TextureAlpha ta = texture_alpha(face);
        if (ta == TXA_SOFT)
        {
            return AC_SOFT_TEXTURE;
        }
        if (ta == TXA_UNKNOWN)
        if (ta == TXA_OPAQUE)
    // opaque, half or sheer
    enum TintBucket
    {
        TB_NEAR_OPAQUE,     // [0.95, 0.999)
        TB_HALF,            // [0.5, 0.95)
        TB_SHEER,           // (0, 0.5)
        TB_COUNT
    };
    const char* const TINT_BUCKET_NAMES[TB_COUNT] = { "0.95 to 0.999", "0.5 to 0.95", "under 0.5" };
    // split by the texture: opaque, or with an alpha channel (on/off or soft) or not loaded yet
    const char* const TINT_TEXTURE_NAMES[2] = { "opaque texture", "alpha texture or not loaded" };

    S32 tint_bucket(F32 alpha)
    {
        return alpha >= 0.95f ? TB_NEAR_OPAQUE : alpha >= 0.5f ? TB_HALF : TB_SHEER;
    }

        S32 mTintFaces[TB_COUNT][2] = {};   // rigged alpha faces with a face colour alpha below 1, by bucket and texture
        U32 mTintTris[TB_COUNT][2] = {};
                        const F32 tint = te ? te->getColor().mV[3] : 1.f;
                        if (c != AC_PBR && tint < 1.f)
                        {
                            const S32 opaque_tex = texture_alpha(face) == TXA_OPAQUE ? 0 : 1;
                            ++row.mTintFaces[tint_bucket(tint)][opaque_tex];
                            row.mTintTris[tint_bucket(tint)][opaque_tex] += tris;
                        }
                for (S32 b = 0; b < TB_COUNT; ++b)
                {
                    for (S32 t = 0; t < 2; ++t)
                    {
                        drawn_sum.mTintFaces[b][t] += row.mTintFaces[b][t];
                        drawn_sum.mTintTris[b][t] += row.mTintTris[b][t];
                    }
                }

            // The tinted rigged faces by their face colour alpha, those with an opaque texture apart (their tint
            // alone sends them to the blend pass; a texture with alpha has to blend whatever the tint)
            std::string tints;
            for (S32 b = 0; b < TB_COUNT; ++b)
            {
                for (S32 t = 0; t < 2; ++t)
                {
                    if (drawn_sum.mTintFaces[b][t] > 0)
                    {
                        tints += llformat("%s%s, %s: %d faces %uk triangles", tints.empty() ? "" : "; ", TINT_BUCKET_NAMES[b],
                                          TINT_TEXTURE_NAMES[t], drawn_sum.mTintFaces[b][t], (drawn_sum.mTintTris[b][t] + 500) / 1000);
                    }
                }
            }
            if (!tints.empty())
            {
                LL_INFOS("FSAvatarCost") << "Tinted rigged alpha faces of the avatars drawn in full, by face colour alpha: " << tints
                                         << LL_ENDL;
            }
