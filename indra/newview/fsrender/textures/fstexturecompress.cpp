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

#include "fsrender/core/fsgpu.h"
#include "fsrender/core/fsframehooks.h"
#include "fsrender/core/fsrenderlifecycle.h"
#include "fsrender/core/fsshaderutil.h"
#include "llviewertexture.h"
    // The whole source of a mode's encoder, empty when the file can't be read
    std::string program_source(U32 mode)
    {
            return body;
        }
        std::string source = "#version 430 core\n";
        source += llformat("#define FS_BC_ALPHA %u\n#define FS_BC_RG %u\n#define FS_BC_BC7 %u\n", mode == MODE_BC3 ? 1u : 0u,
                           mode == MODE_BC5 ? 1u : 0u, mode == MODE_BC7 ? 1u : 0u);
        return source + body;
    }

        for (U32 i = 0; setting() && i < MODE_COUNT; ++i)
        {
            const std::string source = program_source(i);
            if (!source.empty())
            {
                FSShaderUtil::submitComputeProgram(source, "FSRenderTextureCompress", MODE_NAMES[i]);
            }
        }
            const std::string source = program_source(i);
            if (source.empty())
        // alpha): anything taken for more than one use, or as other data (legacy normal, specular), stays as it is
        const bool as_orm = img->mFSRoles == LLImageGL::FS_ROLE_ORM;
        if (img->mFSRoles != LLImageGL::FS_ROLE_COLOR && !as_normal && !as_orm)
        static LLCachedControl<bool> orm_maps(gSavedSettings, "FSRenderTextureCompressMetallicRoughness", true);
        if (as_orm && !orm_maps)
        {
            return false;
        }
        else if (as_orm)
        {
            alpha = false;
        }
            FSComputePass pass(prog.mProgram);
            pass.texture(SOURCE_UNIT, img->getTexName());
            glUniform1i(prog.mSRGB, srgb ? 1 : 0);
            pass.image(0, scratch.mTexture, GL_WRITE_ONLY, wide ? GL_RGBA32UI : GL_RG32UI);
            S32 y = 0;
            for (S32 l = 0; l < levels; ++l)
                const S32 lw = llmax(w >> l, 1);
                const S32 lh = llmax(h >> l, 1);
                const S32 bw = blocks(lw);
                const S32 bh = blocks(lh);
                const S32 x0 = l == 0 ? 0 : bw0;
                const S32 y0 = l == 0 ? 0 : y;
                glUniform1i(prog.mLevel, l);
                glUniform2i(prog.mSize, lw, lh);
                glUniform2i(prog.mOffset, x0, y0);
                pass.dispatch((GLuint)((bw + 7) / 8), (GLuint)((bh + 7) / 8), 1);
                // the copy reads the scratch, the next level's dispatch stores into it again
                FSGPU::barrier(FSGPU::IMAGE_WRITE, FSGPU::TEXTURE_TRANSFER | FSGPU::IMAGE_WRITE);
                glCopyImageSubData(scratch.mTexture, GL_TEXTURE_2D, 0, x0, y0, 0, fresh, GL_TEXTURE_2D, l, 0, 0, 0, bw, bh, 1);
                if (l > 0)
                {
                    y += bh;
                }
            // no end(): each level's barrier is above, before its copy; the pass unbinds and restores as it goes out of scope
        // only when there is work: an idle frame spends no zone of the frame's budget on it
        LL_PROFILE_GPU_ZONE("texture compress");
            const FSTextureCompress::Stats st = FSTextureCompress::stats();
            LL_INFOS("FSTextureCompress") << "FSRenderTextureCompress: " << st.mHeld << " textures held compressed in "
                                          << (st.mHeldBytes >> 20) << " MB, " << (st.mSavedBytes >> 20)
                                          << " MB less than uncompressed (colour " << st.mColor << ", normal " << st.mNormal
                                          << ", metallic-roughness " << st.mOrm << "); all textures "
                                          << (LLImageGL::getTextureBytesAllocated() >> 20) << " MB; " << sDone
                                          << " encodes since login, " << sPending.size() << " queued" << LL_ENDL;
                                        &process, &process_active,
                                        { FSFrameHooks::readsWrites(FSFrameResource::TEXTURES, FSGPU::SAMPLED_READ,
                                                                    FSGPU::TEXTURE_TRANSFER) });

    // What is held compressed now, against what the same levels take uncompressed (RGB counted as the RGBA8 the
    // driver keeps). A walk of every image: worked out at most once a second.
    Stats stats()
    {
        static Stats cached;
        static F64 last = -1.0;
        const F64 now = LLTimer::getTotalSeconds();
        if (last >= 0.0 && now - last < 1.0)
        {
            cached.mQueued = (U32)sPending.size();
            cached.mEncodes = sDone;
            return cached;
        }
        last = now;
        Stats st;
        for (LLImageGL* img : LLImageGL::sImageList)
        {
            if (!img || !img->mFSCompressedFormat || img->getDiscardLevel() < 0)
            {
                continue;
            }
            const S32 w = img->getWidth(img->getDiscardLevel());
            const S32 h = img->getHeight(img->getDiscardLevel());
            const U64 held = (U64)LLImageGL::dataFormatBytes(img->mFSCompressedFormat, w, h) * 4 / 3;
            const U64 full = (U64)w * h * 4 * 4 / 3;
            ++st.mHeld;
            st.mHeldBytes += held;
            st.mSavedBytes += full > held ? full - held : 0;
            if (img->mFSCompressedRole == LLImageGL::FS_ROLE_NORMAL)
            {
                ++st.mNormal;
            }
            else if (img->mFSCompressedRole == LLImageGL::FS_ROLE_ORM)
            {
                ++st.mOrm;
            }
            else
            {
                ++st.mColor;
            }
        }
        st.mQueued = (U32)sPending.size();
        st.mEncodes = sDone;
        cached = st;
        return st;
    }

// LLViewerTexture::addFace: what the texture is used as, moved from llviewertexture.cpp
void LLViewerTexture::fsNoteTextureRole(U32 ch)
{
    // FSRenderTextureCompress: what it is used as
        // PBR faces bind their material's maps here too: base colour and emissive are colour, the GLTF normal a normal map,
        // the metallic-roughness map an ORM map.
        {
            role = LLImageGL::FS_ROLE_NORMAL;
        }
        else if (ch == LLRender::METALLIC_ROUGHNESS_MAP)
        {
            role = LLImageGL::FS_ROLE_ORM;
        }
        mGLTexturep->fsAddRole(role);
}
