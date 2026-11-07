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
                                        &process, &process_active,
                                        { FSFrameHooks::readsWrites(FSFrameResource::TEXTURES, FSGPU::SAMPLED_READ,
                                                                    FSGPU::TEXTURE_TRANSFER) });

// LLViewerTexture::addFace: what the texture is used as, moved from llviewertexture.cpp
void LLViewerTexture::fsNoteTextureRole(U32 ch)
{
    // FSRenderTextureCompress: what it is used as
}
