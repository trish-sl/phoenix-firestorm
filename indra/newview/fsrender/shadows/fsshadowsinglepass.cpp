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
// masked (unless FSPerfShadowSinglePassAlpha), alpha blended, grass (likewise), avatar, terrain and tree casters keep their
// per cascade passes. Probe captures and projector shadows are untouched.
// With FSPerfShadowSinglePassAlpha the last per cascade alpha tested casters are recorded too: grass (the tree
// program, with the minimum alpha the grass pass gives it rather than each batch's cutoff) and GLTF alpha
// masked materials, rigged or not (a single pass copy of gDeferredShadowGLTFAlphaMaskProgram; the material's
// bind sets the cutoff, the base colour texture and its transform for each batch, as pushGLTFBatch does).
// renderShadow only records them inside its FSRenderShadowAlphaCascades test, so they keep the cascades
// they were drawn into, and rigged ones are tested against FSRenderAvatarShadowCascades per cascade as they
// are recorded, as the other rigged kinds are. Neither is ever static cached: the cache holds only opaque
// non-rigged casters, so every recording cascade, cached or not, draws all of them.
#include "fsrender/shadows/fsshadowsinglepass.h"
#include "fsrender/core/fsdrawutil.h" // render-architecture: fsDrawScreenTriangle
#include "fsrender/gpudriven/fsgpudrivendraws.h"
#include "fsrender/gpudriven/fsgpudrivenshadowalpha.h"
LLGLSLShader gFSShadowSPGLTFAlphaMaskProgram;
LLGLSLShader gFSShadowSPSkinnedGLTFAlphaMaskProgram;

    // cascades in a four bit cascade mask
    U32 fs_popcount4(U32 mask)
    {
        return (mask & 1u) + ((mask >> 1) & 1u) + ((mask >> 2) & 1u) + ((mask >> 3) & 1u);
    }
    gFSShadowSPGLTFAlphaMaskProgram.unload();
    gFSShadowSPSkinnedGLTFAlphaMaskProgram.unload();

    // gDeferredShadowGLTFAlphaMaskProgram (FSPerfShadowSinglePassAlpha). Built whenever the others are, so the
    // setting takes effect without a shader reload; a failure only keeps those casters on their own passes.
    begin_program(gFSShadowSPGLTFAlphaMaskProgram, "FS Single Pass GLTF Shadow Alpha Mask Shader", shader_level);
    gFSShadowSPGLTFAlphaMaskProgram.mShaderFiles.push_back(std::make_pair("deferred/pbrShadowAlphaMaskV.glsl", GL_VERTEX_SHADER));
    gFSShadowSPGLTFAlphaMaskProgram.mShaderFiles.push_back(std::make_pair("deferred/pbrShadowAlphaMaskF.glsl", GL_FRAGMENT_SHADER));
    add_common_permutations(gFSShadowSPGLTFAlphaMaskProgram);
    gFSShadowSPGLTFAlphaMaskProgram.addPermutation("FS_SHADOW_SINGLE_PASS", define);
    bool gltf_success = make_rigged_variant(gFSShadowSPGLTFAlphaMaskProgram, gFSShadowSPSkinnedGLTFAlphaMaskProgram);
    gltf_success = gltf_success && gFSShadowSPGLTFAlphaMaskProgram.createShader();
    if (!gltf_success)
    {
        LL_WARNS("ShaderLoading") << "FSPerfShadowSinglePassAlpha: the single pass GLTF alpha mask shadow program failed to build, "
                                  << "GLTF alpha masked casters keep their per cascade passes" << LL_ENDL;
        gFSShadowSPGLTFAlphaMaskProgram.unload();
        gFSShadowSPSkinnedGLTFAlphaMaskProgram.unload();
    }
    static const U32 grass[] = { LLRenderPass::PASS_GRASS };
    static const U32 gltf_mask[] = { LLRenderPass::PASS_GLTF_PBR_ALPHA_MASK };
            case FS_SHADOW_SP_GRASS:            types = grass;           type_count = LL_ARRAY_SIZE(grass);           break;
            case FS_SHADOW_SP_GLTF_MASK:        types = gltf_mask;       type_count = LL_ARRAY_SIZE(gltf_mask);       break;
    if (kind == FS_SHADOW_SP_GRASS || kind == FS_SHADOW_SP_GLTF_MASK)
    {   // FSPerfShadowSinglePassAlpha: otherwise drawn per cascade. Grass has no rigged pass.
        static LLCachedControl<bool> single_pass_alpha(gSavedSettings, "FSPerfShadowSinglePassAlpha", false);
        if (!single_pass_alpha || (kind == FS_SHADOW_SP_GRASS && rigged) ||
            (kind == FS_SHADOW_SP_GLTF_MASK && !gFSShadowSPGLTFAlphaMaskProgram.isComplete()))
        {
            return false;
        }
    }
            if (rigged && fsShadowSkipsAvatar(params->mAvatar)) // FSRenderAvatarShadowCascades
            {
                continue;
            }
    // for the stats line: cascade batches (one per cascade bit, as the per cascade passes would draw them) of the
    // rigged kinds, and of the alpha tested kinds with grass and GLTF alpha masked apart
    U32 rigged_batches = 0;
    U32 alpha_batches = 0;
    U32 grass_batches = 0;
    U32 gltf_mask_batches = 0;
            if (batch_stats && !list.empty())
            {
                U32 cascade_batches = 0;
                for (const FSShadowSPEntry& entry : list)
                {
                    cascade_batches += fs_popcount4(entry.mMask);
                }
                rigged_batches += r == 1 ? cascade_batches : 0;
                alpha_batches += kind > FS_SHADOW_SP_GLTF_DOUBLE_SIDED ? cascade_batches : 0;
                grass_batches += kind == FS_SHADOW_SP_GRASS ? cascade_batches : 0;
                gltf_mask_batches += kind == FS_SHADOW_SP_GLTF_MASK ? cascade_batches : 0;
            }
                // GLTF alpha masked: the material, whose bind sets the texture, transform and cutoff
                item.mKeys[2] = opaque ? 0 : kind == FS_SHADOW_SP_GLTF_MASK ? (uintptr_t)params->mGLTFMaterial.get() :
                                (uintptr_t)params->mTexture.get();

    gGL.matrixMode(LLRender::MM_PROJECTION);
    gGL.pushMatrix();
    gGL.matrixMode(LLRender::MM_MODELVIEW);
    gGL.pushMatrix();
                {   // grass with the minimum alpha the grass pass sets, the rest with each batch's (GLTF: its material's)
                                              kind == FS_SHADOW_SP_FULLBRIGHT_MASK ? FS_GDD_SA_FULLBRIGHT_MASK :
                                              kind == FS_SHADOW_SP_GLTF_MASK ? FS_GDD_SA_GLTF_MASK : FS_GDD_SA_TREE,
                                              list, kind == FS_SHADOW_SP_GRASS ? FS_ALPHA_BLEND_CUTOFF : -1.f);
                const bool gltf_mask = kind == FS_SHADOW_SP_GLTF_MASK;
                                        gltf_mask ? gFSShadowSPGLTFAlphaMaskProgram :
                LLFetchedGLTFMaterial* last_mat = nullptr;  // GLTF alpha masked, as pushGLTFBatches
                LLViewerTexture* last_tex = nullptr;
                    else if (gltf_mask)
                    {   // the material's bind sets the cutoff, the base colour texture and its transform; double
                        // sided materials without face culling
                        LLRenderPass::pushGLTFBatch(params, last_mat, last_tex);
                    }
                        if (kind != FS_SHADOW_SP_GRASS)
                        {   // grass keeps the program's minimum alpha, as renderObjects(PASS_GRASS) draws it
                            shader->setMinimumAlpha(params.mAlphaMaskCutoff);
                        }
            fsDrawScreenTriangle(mScreenTriangleVB);
        static U64 total_rigged = 0;
        static U64 total_alpha = 0;
        static U64 total_grass = 0;
        static U64 total_gltf_mask = 0;
        total_rigged += rigged_batches;
        total_alpha += alpha_batches;
        total_grass += grass_batches;
        total_gltf_mask += gltf_mask_batches;
                                        << (updates ? total_draws / updates : 0) << " draws per update); per cascade batches taken: "
                                        << total_rigged << " rigged, " << total_alpha << " alpha tested (" << total_grass
                                        << " grass, " << total_gltf_mask << " GLTF alpha masked)" << LL_ENDL;
            total_rigged = 0;
            total_alpha = 0;
            total_grass = 0;
            total_gltf_mask = 0;
