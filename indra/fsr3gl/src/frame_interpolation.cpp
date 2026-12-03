// fsr3-opengl - FSR 3.1 optical flow + frame interpolation.
//
// Port of the dispatch/resource logic in
//   third_party/FidelityFX-SDK/sdk/src/components/opticalflow/ffx_opticalflow.cpp
//   third_party/FidelityFX-SDK/sdk/src/components/frameinterpolation/ffx_frameinterpolation.cpp
// (AMD FidelityFX SDK v1.1.4, Copyright (C) 2024 Advanced Micro Devices, Inc., MIT licence)
// onto OpenGL 4.5+. Differences are marked "fsr3gl:". Swapchain/presentation code of the SDK is
// intentionally not ported: the host paces presents itself (DESIGN_FRAME_PACING.md).
#include "frame_interpolation.h"
#include "ffx_cpu_helpers.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

namespace fsr3gl { namespace detail {

using namespace gl;

namespace {

struct OfSpdConstants
{
    uint32_t mips;
    uint32_t numWorkGroups;
    uint32_t workGroupOffset[2];
    uint32_t numWorkGroupsOpticalFlowInputPyramid;
    uint32_t pad[3];
};

struct InpaintingPyramidConstants
{
    uint32_t mips;
    uint32_t numWorkGroups;
    uint32_t workGroupOffset[2];
};

const uint32_t kHistogramBins = 256;
const uint32_t kHistogramsPerDim = 3;
const uint32_t kHistogramShifts = 3;

// name -> view table (see upscaler.cpp)
struct ViewTable
{
    struct Entry { const char* name; View view; };
    Entry entries[48];
    int count = 0;
    void set(const char* name, const View& v)
    {
        for (int i = 0; i < count; ++i)
            if (std::strcmp(entries[i].name, name) == 0) { entries[i].view = v; return; }
        entries[count++] = Entry{ name, v };
    }
    View get(const std::string& name) const
    {
        for (int i = 0; i < count; ++i)
            if (name == entries[i].name)
                return entries[i].view;
        return View();
    }
};

uint32_t floatBits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

} // namespace

FrameInterpolation::~FrameInterpolation()
{
    destroyResources();
    for (ProgramInfo& p : m_of)
        m_ctx.shaders.destroy(&p);
    for (ProgramInfo& p : m_fi)
        m_ctx.shaders.destroy(&p);
}

Result FrameInterpolation::createPrograms()
{
    const uint32_t flags = m_ctx.desc.flags;
    const char* outFmt = glslImageFormat(m_ctx.desc.interpolationOutputFormat);
    if (!outFmt)
    {
        m_ctx.log.error("fsr3gl: unsupported interpolationOutputFormat 0x%x", m_ctx.desc.interpolationOutputFormat);
        return Result::InvalidArgument;
    }

    // --- optical flow ---------------------------------------------------------------------------
    struct OfDef { OfPass pass; const char* file; const char* label; int kind; };   // kind: 0 plain, 1 spd, 2 wave
    const OfDef ofDefs[] = {
        { OF_PREPARE_LUMA,   "opticalflow/prepare_luma.comp",                     "OF prepare luma",        0 },
        { OF_PYRAMID,        "opticalflow/luminance_pyramid.comp",                "OF input pyramid",       1 },
        { OF_SCD_HISTOGRAM,  "opticalflow/generate_scd_histogram.comp",           "OF SCD histogram",       0 },
        { OF_SCD_DIVERGENCE, "opticalflow/compute_scd_divergence.comp",           "OF SCD divergence",      0 },
        { OF_SEARCH,         "opticalflow/compute_optical_flow_advanced_v5.comp", "OF search",              2 },
        { OF_FILTER,         "opticalflow/filter_optical_flow_v5.comp",           "OF filter",              0 },
        { OF_SCALE,          "opticalflow/scale_optical_flow_advanced_v5.comp",   "OF scale",               0 },
    };
    const bool waveOk = m_ctx.caps.subgroupArithmetic && (m_ctx.caps.subgroupSize == 32 || m_ctx.caps.subgroupSize == 64);
    for (const OfDef& def : ofDefs)
    {
        ShaderBuildOptions o = m_ctx.baseOptions();
        o.includeDirs.push_back("opticalflow");
        o.defines.push_back("FFX_OPTICALFLOW_OPTION_HDR_COLOR_INPUT 0");
        if (def.kind == 1)
        {
            if (m_ctx.caps.subgroupQuad)
            {
                o.extensions.push_back("#extension GL_KHR_shader_subgroup_basic : require");
                o.extensions.push_back("#extension GL_KHR_shader_subgroup_quad : require");
            }
            else
            {
                o.defines.push_back("FFX_SPD_NO_WAVE_OPERATIONS 1");
            }
        }
        if (def.kind == 2 && waveOk)
        {
            o.defines.push_back("FFX_WAVE 1");
            o.extensions.push_back("#extension GL_KHR_shader_subgroup_basic : require");
            o.extensions.push_back("#extension GL_KHR_shader_subgroup_arithmetic : require");
            o.extensions.push_back("#extension GL_KHR_shader_subgroup_ballot : require");
            o.extensions.push_back("#extension GL_KHR_shader_subgroup_quad : require");
            o.extensions.push_back("#extension GL_KHR_shader_subgroup_shuffle : require");
        }
        if (!m_ctx.shaders.buildCompute(def.label, def.file, o, &m_of[def.pass]))
            return Result::ShaderCompileFailed;
    }

    // --- frame interpolation ----------------------------------------------------------------------
    struct FiDef { FiPass pass; const char* file; const char* label; int pyramid; };   // pyramid: -1 no, 0 colour, 1 game vectors
    const FiDef fiDefs[] = {
        { FI_RECONSTRUCT_AND_DILATE,   "frameinterpolation/reconstruct_and_dilate.comp",     "FI reconstruct and dilate",     -1 },
        { FI_SETUP,                    "frameinterpolation/setup.comp",                      "FI setup",                      -1 },
        { FI_RECONSTRUCT_PREV_DEPTH,   "frameinterpolation/reconstruct_previous_depth.comp", "FI reconstruct previous depth", -1 },
        { FI_GAME_MV_FIELD,            "frameinterpolation/game_motion_vector_field.comp",   "FI game motion vector field",   -1 },
        { FI_OF_VECTOR_FIELD,          "frameinterpolation/optical_flow_vector_field.comp",  "FI optical flow vector field",  -1 },
        { FI_DISOCCLUSION,             "frameinterpolation/disocclusion_mask.comp",          "FI disocclusion mask",          -1 },
        { FI_INTERPOLATION,            "frameinterpolation/interpolation.comp",              "FI interpolation",              -1 },
        { FI_INPAINTING_PYRAMID_LEVEL, "frameinterpolation/pyramid_level.comp",              "FI inpainting pyramid level",    0 },
        { FI_INPAINTING,               "frameinterpolation/inpainting.comp",                 "FI inpainting",                 -1 },
        { FI_GAME_VECTOR_PYRAMID_LEVEL,"frameinterpolation/pyramid_level.comp",              "FI game vector pyramid level",   1 },
        { FI_DEBUG_VIEW,               "frameinterpolation/debug_view.comp",                 "FI debug view",                 -1 },
    };
    for (const FiDef& def : fiDefs)
    {
        ShaderBuildOptions o = m_ctx.baseOptions();
        o.includeDirs.push_back("frameinterpolation");
        o.defines.push_back("FFX_FRAMEINTERPOLATION_OPTION_UPSAMPLE_SAMPLERS_USE_DATA_HALF 0");
        o.defines.push_back("FFX_FRAMEINTERPOLATION_OPTION_ACCUMULATE_SAMPLERS_USE_DATA_HALF 0");
        o.defines.push_back("FFX_FRAMEINTERPOLATION_OPTION_REPROJECT_SAMPLERS_USE_DATA_HALF 1");
        o.defines.push_back("FFX_FRAMEINTERPOLATION_OPTION_POSTPROCESSLOCKSTATUS_SAMPLERS_USE_DATA_HALF 0");
        o.defines.push_back("FFX_FRAMEINTERPOLATION_OPTION_UPSAMPLE_USE_LANCZOS_TYPE 2");
        o.defines.push_back(std::string("FFX_FRAMEINTERPOLATION_OPTION_LOW_RES_MOTION_VECTORS ") + ((flags & CONTEXT_DISPLAY_RES_MOTION_VECTORS) ? "0" : "1"));
        // fsr3gl: the SDK's GLSL callbacks lack MotionVectorJitterCancellation(), so the jittered
        // motion vector permutation cannot be compiled for GLSL; always 0 (see NOTES.md).
        o.defines.push_back("FFX_FRAMEINTERPOLATION_OPTION_JITTER_MOTION_VECTORS 0");
        o.defines.push_back(std::string("FFX_FRAMEINTERPOLATION_OPTION_INVERTED_DEPTH ") + ((flags & CONTEXT_DEPTH_INVERTED) ? "1" : "0"));
        o.defines.push_back(std::string("FSR3GL_FI_OUTPUT_FORMAT ") + outFmt);
        if (def.pyramid >= 0)
            o.defines.push_back(std::string("FSR3GL_PYRAMID_GAME_VECTOR_FIELD ") + (def.pyramid ? "1" : "0"));
        if (!m_ctx.shaders.buildCompute(def.label, def.file, o, &m_fi[def.pass]))
            return Result::ShaderCompileFailed;
    }
    {
        ShaderBuildOptions o = m_ctx.baseOptions();
        o.defines.push_back("FSR3GL_COPY_FORMAT rgba16f");
        if (!m_ctx.shaders.buildCompute("FI copy previous source", "common/copy.comp", o, &m_fi[FI_COPY]))
            return Result::ShaderCompileFailed;
    }
    return Result::Ok;
}

void FrameInterpolation::destroyResources()
{
    for (auto& set : m_ofInput) for (Tex2D& t : set) m_ctx.destroyTexture(&t);
    for (auto& set : m_ofFlow) for (Tex2D& t : set) m_ctx.destroyTexture(&t);
    Tex2D* singles[] = { &m_ofScdHistogram, &m_ofScdPreviousHistogram, &m_ofScdTemp, &m_ofVector, &m_ofScdOutput,
                         &m_dilatedDepth[0], &m_dilatedDepth[1], &m_dilatedMotionVectors[0], &m_dilatedMotionVectors[1],
                         &m_reconstructedPrevDepth[0], &m_reconstructedPrevDepth[1], &m_reconstructedDepthInterpolated,
                         &m_gameMvX, &m_gameMvY, &m_ofMvX, &m_ofMvY, &m_inpaintingPyramid, &m_previousSource,
                         &m_disocclusionMask, &m_defaultDistortion, &m_nullUint };
    for (Tex2D* t : singles)
        m_ctx.destroyTexture(t);
    if (m_counters)
    {
        m_ctx.gl.DeleteBuffers(1, &m_counters);
        m_counters = 0;
    }
}

Result FrameInterpolation::createResources(uint32_t maxRenderW, uint32_t maxRenderH, uint32_t displayW, uint32_t displayH)
{
    destroyResources();
    m_maxRender[0] = maxRenderW; m_maxRender[1] = maxRenderH;
    m_display[0] = displayW;     m_display[1] = displayH;
    ContextImpl& c = m_ctx;

    // --- optical flow (opticalflowCreate) -------------------------------------------------------
    const uint32_t blockSize = 8;
    m_ofSizes[0][0] = (displayW + blockSize - 1) / blockSize;
    m_ofSizes[0][1] = (displayH + blockSize - 1) / blockSize;
    for (int i = 1; i < kOfLevels; ++i)
    {
        m_ofSizes[i][0] = (m_ofSizes[i - 1][0] + 1) / 2;   // FFX_ALIGN_UP(x, 2) / 2
        m_ofSizes[i][1] = (m_ofSizes[i - 1][1] + 1) / 2;
    }
    for (int s = 0; s < 2; ++s)
        for (int i = 0; i < kOfLevels; ++i)
        {
            m_ofInput[s][i] = c.createTexture(std::max(1u, displayW >> i), std::max(1u, displayH >> i), 1, R8UI, "OPTICALFLOW_OpticalFlowInput");
            m_ofFlow[s][i] = c.createTexture(m_ofSizes[i][0], m_ofSizes[i][1], 1, RG16I, "OPTICALFLOW_OpticalFlow");
        }
    m_ofScdHistogram         = c.createTexture(kHistogramBins * kHistogramsPerDim * kHistogramsPerDim, 1, 1, R32UI, "OPTICALFLOW_OpticalFlowSCDHistogram");
    m_ofScdPreviousHistogram = c.createTexture(kHistogramBins * kHistogramsPerDim * kHistogramsPerDim, 1, 1, R32F, "OPTICALFLOW_OpticalFlowSCDPreviousHistogram");
    m_ofScdTemp              = c.createTexture(3, 1, 1, R32UI, "OPTICALFLOW_OpticalFlowSCDTemp");
    m_ofVector               = c.createTexture(m_ofSizes[0][0], m_ofSizes[0][1], 1, RG16I, "OPTICALFLOW_Result");
    m_ofScdOutput            = c.createTexture(3, 1, 1, R32UI, "OPTICALFLOW_SCDOutput");
    std::memset(&m_ofConstants, 0, sizeof(m_ofConstants));
    m_ofConstants.inputLumaResolution[0] = static_cast<int32_t>(displayW);
    m_ofConstants.inputLumaResolution[1] = static_cast<int32_t>(displayH);
    m_ofFirstExecution = true;
    m_ofResourceFrameIndex = 0;

    // --- frame interpolation (frameinterpolationCreate) --------------------------------------
    const uint32_t rw = maxRenderW, rh = maxRenderH;
    for (int i = 0; i < 2; ++i)
    {
        // fsr3gl: the FSR3 wrapper owns these "shared" resources (double-buffered by frameID);
        // here the frame interpolation context owns them.
        m_dilatedDepth[i]           = c.createTexture(rw, rh, 1, R32F,  "FI_DilatedDepth");
        m_dilatedMotionVectors[i]   = c.createTexture(rw, rh, 1, RG16F, "FI_DilatedMotionVectors");
        m_reconstructedPrevDepth[i] = c.createTexture(rw, rh, 1, R32UI, "FI_ReconstructedPrevNearestDepth");
    }
    m_reconstructedDepthInterpolated = c.createTexture(rw, rh, 1, R32UI, "FI_ReconstructedDepthInterpolatedFrame");
    m_gameMvX = c.createTexture(rw, rh, 1, R32UI, "FI_GameMotionVectorFieldX");
    m_gameMvY = c.createTexture(rw, rh, 1, R32UI, "FI_GameMotionVectorFieldY");
    m_ofMvX   = c.createTexture(rw, rh, 1, R32UI, "FI_OpticalFlowMotionVectorFieldX");
    m_ofMvY   = c.createTexture(rw, rh, 1, R32UI, "FI_OpticalFlowMotionVectorFieldY");
    m_inpaintingPyramid = c.createTexture(std::max(1u, displayW / 2), std::max(1u, displayH / 2), 0, RGBA16F, "FI_InpaintingPyramid");
    // fsr3gl: previous interpolation source is always RGBA16F (written by a copy shader).
    m_previousSource   = c.createTexture(displayW, displayH, 1, RGBA16F, "FI_PreviousInterpolationSource");
    m_disocclusionMask = c.createTexture(rw, rh, 1, RG8, "FI_DisocclusionMask");
    m_defaultDistortion = c.createTexture(1, 1, 1, RG8, "FI_DefaultDistortionField");
    m_nullUint = c.createTexture(1, 1, 1, R32UI, "fsr3gl null uint");
    c.zeroTexture(m_defaultDistortion);
    c.zeroTexture(m_nullUint);
    c.zeroTexture(m_previousSource);
    c.zeroTexture(m_inpaintingPyramid);
    for (int i = 0; i < 2; ++i)
    {
        c.zeroTexture(m_dilatedDepth[i]);
        c.zeroTexture(m_dilatedMotionVectors[i]);
        c.zeroTexture(m_reconstructedPrevDepth[i]);
    }

    c.gl.CreateBuffers(1, &m_counters);
    c.gl.NamedBufferStorage(m_counters, 16, nullptr, DYNAMIC_STORAGE_BIT);
    c.gl.ClearNamedBufferData(m_counters, R32UI, RED_INTEGER, UNSIGNED_INT, nullptr);
    c.label(BUFFER, m_counters, "FI_Counters");

    std::memset(&m_constants, 0, sizeof(m_constants));
    m_constants.maxRenderSize[0] = static_cast<int32_t>(rw);
    m_constants.maxRenderSize[1] = static_cast<int32_t>(rh);
    m_constants.displaySize[0] = static_cast<int32_t>(displayW);
    m_constants.displaySize[1] = static_cast<int32_t>(displayH);
    m_constants.displaySizeRcp[0] = 1.0f / displayW;
    m_constants.displaySizeRcp[1] = 1.0f / displayH;
    m_constants.interpolationRectSize[0] = static_cast<int32_t>(displayW);
    m_constants.interpolationRectSize[1] = static_cast<int32_t>(displayH);
    m_previousFrameID = 0;
    m_dispatchCount = 0;
    m_hasPrepared[0] = m_hasPrepared[1] = false;
    return Result::Ok;
}

void FrameInterpolation::setupDepthConstants(float cameraNear, float cameraFar, float fovY, float metersFactor, uint32_t renderW, uint32_t renderH)
{
    const bool bInverted = (m_ctx.desc.flags & CONTEXT_DEPTH_INVERTED) != 0;
    const bool bInfinite = (m_ctx.desc.flags & CONTEXT_DEPTH_INFINITE) != 0;
    float fMin = std::min(cameraNear, cameraFar);
    float fMax = std::max(cameraNear, cameraFar);
    if (bInfinite)
        fMax = FLT_MAX;
    if (bInverted)
        std::swap(fMin, fMax);
    const float fQ = fMax / (fMin - fMax);
    const float matrix_elem_c[2][2] = { { fQ, -1.0f - FLT_EPSILON }, { fQ, 0.0f + FLT_EPSILON } };
    const float matrix_elem_e[2][2] = { { fQ * fMin, -fMin - FLT_EPSILON }, { fQ * fMin, fMax } };
    const float meters = metersFactor > 0.0f ? metersFactor : 1.0f;
    m_constants.deviceToViewDepth[0] = -1.0f * matrix_elem_c[bInverted][bInfinite];
    m_constants.deviceToViewDepth[1] = matrix_elem_e[bInverted][bInfinite] * meters;
    const float aspect = static_cast<float>(renderW) / static_cast<float>(renderH);
    const float cotHalfFovY = std::cos(0.5f * fovY) / std::sin(0.5f * fovY);
    m_constants.deviceToViewDepth[2] = 1.0f / (cotHalfFovY / aspect);
    m_constants.deviceToViewDepth[3] = 1.0f / cotHalfFovY;
}

Result FrameInterpolation::prepare(const FrameGenPrepareDesc& d)
{
    if (!d.depth.name || !d.motionVectors.name)
        return Result::InvalidArgument;
    const uint32_t rw = d.renderWidth ? d.renderWidth : d.depth.width;
    const uint32_t rh = d.renderHeight ? d.renderHeight : d.depth.height;
    if (rw == 0 || rh == 0 || rw > m_maxRender[0] || rh > m_maxRender[1])
        return Result::OutOfRange;

    ContextImpl& c = m_ctx;
    c.pushGroup("FSR3 frame generation prepare");
    c.beginFrameConstants();
    c.gl.MemoryBarrier(SHADER_IMAGE_ACCESS_BARRIER_BIT | TEXTURE_FETCH_BARRIER_BIT | TEXTURE_UPDATE_BARRIER_BIT);

    const int slot = static_cast<int>(d.frameID & 1);
    m_constants.renderSize[0] = static_cast<int32_t>(rw);
    m_constants.renderSize[1] = static_cast<int32_t>(rh);
    m_constants.jitter[0] = d.jitterX;
    m_constants.jitter[1] = d.jitterY;
    // fsr3gl: motion vector scale is already in UV units (see README), not pixels.
    m_constants.motionVectorScale[0] = d.motionVectorScaleX;
    m_constants.motionVectorScale[1] = d.motionVectorScaleY;
    // fsr3gl: the SDK stages whatever depth constants the previous dispatch left; computing
    // them from this frame's camera is equivalent once running and correct on the first frame.
    setupDepthConstants(d.cameraNear, d.cameraFar, d.cameraFovAngleVertical, d.viewSpaceToMetersFactor, rw, rh);
    m_constants.cameraNear = d.cameraNear;
    m_constants.cameraFar = d.cameraFar;
    const BufferRange cb = c.uploadConstants(&m_constants, sizeof(m_constants));

    // Clear estimated depth.
    const bool inverted = (c.desc.flags & CONTEXT_DEPTH_INVERTED) != 0;
    if (inverted)
        c.zeroTexture(m_reconstructedPrevDepth[slot]);
    else
        c.clearTextureUint(m_reconstructedPrevDepth[slot], floatBits(1.0f));

    ViewTable srv, uav;
    srv.set("r_input_depth", View::external(d.depth.name));
    srv.set("r_input_motion_vectors", View::external(d.motionVectors.name));
    uav.set("rw_dilated_depth", View::of(m_dilatedDepth[slot]));
    uav.set("rw_dilated_motion_vectors", View::of(m_dilatedMotionVectors[slot]));
    uav.set("rw_reconstructed_depth_previous_frame", View::of(m_reconstructedPrevDepth[slot]));

    PassResources res;
    res.texture = [&](const std::string& n) { return srv.get(n); };
    res.image = [&](const std::string& n) { return uav.get(n); };
    res.uniformBlock = [&](const std::string&) { return cb; };

    const bool ok = c.dispatch(m_fi[FI_RECONSTRUCT_AND_DILATE], res, (rw + 7) / 8, (rh + 7) / 8);
    m_hasPrepared[slot] = true;
    m_preparedRender[slot][0] = rw;
    m_preparedRender[slot][1] = rh;

    c.gl.MemoryBarrier(TEXTURE_FETCH_BARRIER_BIT | SHADER_IMAGE_ACCESS_BARRIER_BIT);
    c.unbindAll();
    c.popGroup();
    return ok ? Result::Ok : Result::InvalidArgument;
}

void FrameInterpolation::runOpticalFlow(const InterpolateDesc& d, bool reset)
{
    ContextImpl& c = m_ctx;
    c.pushGroup("FSR3 optical flow");
    const uint32_t W = m_display[0], H = m_display[1];

    m_ofConstants.backbufferTransferFunction = static_cast<uint32_t>(d.transferFunction);
    m_ofConstants.minMaxLuminance[0] = d.minLuminance;
    m_ofConstants.minMaxLuminance[1] = d.maxLuminance;
    const bool resetAccumulation = reset || m_ofFirstExecution;
    m_ofFirstExecution = false;
    m_ofConstants.frameIndex = resetAccumulation ? 0 : m_ofConstants.frameIndex + 1;

    if (resetAccumulation)
    {
        c.zeroTexture(m_ofScdTemp);
        c.zeroTexture(m_ofScdOutput);
        c.zeroTexture(m_ofScdHistogram);
        c.zeroTexture(m_ofScdPreviousHistogram);
        for (auto& set : m_ofInput)
            for (Tex2D& t : set)
                c.zeroTexture(t);
    }

    uint32_t spdDispatch[2], workGroupOffset[2], numWorkGroupsAndMips[2];
    const uint32_t rectInfo[4] = { 0, 0, W, H };
    spdSetup(spdDispatch, workGroupOffset, numWorkGroupsAndMips, rectInfo, 4);
    OfSpdConstants spd = {};
    spd.numWorkGroups = numWorkGroupsAndMips[0];
    spd.mips = numWorkGroupsAndMips[1];
    spd.workGroupOffset[0] = workGroupOffset[0];
    spd.workGroupOffset[1] = workGroupOffset[1];
    spd.numWorkGroupsOpticalFlowInputPyramid = numWorkGroupsAndMips[0];

    BufferRange cbOf = c.uploadConstants(&m_ofConstants, sizeof(m_ofConstants));
    const BufferRange cbSpd = c.uploadConstants(&spd, sizeof(spd));

    const bool isOddFrame = (m_ofResourceFrameIndex & 1) != 0;
    const int inputSet = isOddFrame ? 1 : 0;
    const int prevInputSet = isOddFrame ? 0 : 1;

    ViewTable srv, uav;
    srv.set("r_input_color", View::external(d.currentColor.name));
    static const char* const inputLevelNames[kOfLevels] = { "rw_optical_flow_input", "rw_optical_flow_input_level_1", "rw_optical_flow_input_level_2",
        "rw_optical_flow_input_level_3", "rw_optical_flow_input_level_4", "rw_optical_flow_input_level_5", "rw_optical_flow_input_level_6" };
    for (int i = 0; i < kOfLevels; ++i)
        uav.set(inputLevelNames[i], View::of(m_ofInput[inputSet][i]));
    uav.set("rw_optical_flow_scd_histogram", View::of(m_ofScdHistogram));
    uav.set("rw_optical_flow_scd_previous_histogram", View::of(m_ofScdPreviousHistogram));
    uav.set("rw_optical_flow_scd_temp", View::of(m_ofScdTemp));
    uav.set("rw_optical_flow_scd_output", View::of(m_ofScdOutput));
    srv.set("r_optical_flow_input", View::of(m_ofInput[inputSet][0]));
    srv.set("r_optical_flow_previous_input", View::of(m_ofInput[prevInputSet][0]));

    PassResources res;
    res.texture = [&](const std::string& n) { return srv.get(n); };
    res.image = [&](const std::string& n) { return uav.get(n); };
    res.uniformBlock = [&](const std::string& n) -> BufferRange { return n == "cbOF_SPD_t" ? cbSpd : cbOf; };

    c.dispatch(m_of[OF_PREPARE_LUMA], res, ((W + 1) / 2 + 15) / 16, ((H + 1) / 2 + 15) / 16);
    c.dispatch(m_of[OF_PYRAMID], res, spdDispatch[0], spdDispatch[1]);
    {
        const uint32_t strataWidth = (W / 4) / kHistogramsPerDim;
        c.dispatch(m_of[OF_SCD_HISTOGRAM], res, (strataWidth + 31) / 32, 16, kHistogramsPerDim * kHistogramsPerDim);
        c.dispatch(m_of[OF_SCD_DIVERGENCE], res, kHistogramsPerDim * kHistogramsPerDim, kHistogramShifts);
    }

    for (int level = kOfLevels - 1; level >= 0; --level)
    {
        const bool isOddLevel = (level & 1) != 0;
        const int flowA = (isOddFrame != isOddLevel) ? 1 : 0;
        const int flowB = 1 - flowA;

        m_ofConstants.opticalFlowPyramidLevel = static_cast<uint32_t>(level);
        m_ofConstants.opticalFlowPyramidLevelCount = kOfLevels;
        cbOf = c.uploadConstants(&m_ofConstants, sizeof(m_ofConstants));

        srv.set("r_optical_flow_input", View::of(m_ofInput[inputSet][level]));
        srv.set("r_optical_flow_previous_input", View::of(m_ofInput[prevInputSet][level]));
        uav.set("rw_optical_flow", View::of(m_ofFlow[flowA][level]));
        srv.set("r_optical_flow_previous", View::of(m_ofFlow[flowB][level]));
        {
            const uint32_t lw = std::max(W >> level, 1u), lh = std::max(H >> level, 1u);
            const uint32_t threadPixels = 4, groupY = 16, groupSize = 64;
            c.dispatch(m_of[OF_SEARCH], res, ((lw + threadPixels - 1) / threadPixels * groupY + (groupSize - 1)) / groupSize, (lh + groupY - 1) / groupY);
        }

        srv.set("r_optical_flow_previous", View::of(m_ofFlow[flowA][level]));
        uav.set("rw_optical_flow", level == 0 ? View::of(m_ofVector) : View::of(m_ofFlow[flowB][level]));
        c.dispatch(m_of[OF_FILTER], res, (m_ofSizes[level][0] + 15) / 16, (m_ofSizes[level][1] + 3) / 4);

        if (level > 0)
        {
            srv.set("r_optical_flow", View::of(m_ofFlow[flowB][level]));
            uav.set("rw_optical_flow_next_level", View::of(m_ofFlow[flowB][level - 1]));
            c.dispatch(m_of[OF_SCALE], res, (m_ofSizes[level - 1][0] + 3) / 4, (m_ofSizes[level - 1][1] + 3) / 4, 1);
        }
    }
    m_ofResourceFrameIndex = (m_ofResourceFrameIndex + 1) % 16;
    c.popGroup();
}

void FrameInterpolation::buildPyramid(FiPass program, const PassResources& base, uint32_t srcW, uint32_t srcH, BufferRange cbFi)
{
    ContextImpl& c = m_ctx;
    const ProgramInfo& p = m_fi[program];

    uint32_t spdDispatch[2], workGroupOffset[2], numWorkGroupsAndMips[2];
    const uint32_t rectInfo[4] = { 0, 0, srcW, srcH };
    spdSetup(spdDispatch, workGroupOffset, numWorkGroupsAndMips, rectInfo);
    InpaintingPyramidConstants pc = {};
    pc.numWorkGroups = numWorkGroupsAndMips[0];
    pc.mips = numWorkGroupsAndMips[1];
    pc.workGroupOffset[0] = workGroupOffset[0];
    pc.workGroupOffset[1] = workGroupOffset[1];
    const BufferRange cbPyramid = c.uploadConstants(&pc, sizeof(pc));

    const uint32_t mips = std::min<uint32_t>(pc.mips, m_inpaintingPyramid.levels);
    uint32_t sw = srcW, sh = srcH;
    for (uint32_t level = 0; level < mips; ++level)
    {
        const uint32_t texW = std::max(1u, m_inpaintingPyramid.width >> level);
        const uint32_t texH = std::max(1u, m_inpaintingPyramid.height >> level);
        const uint32_t dw = std::min(texW, std::max(1u, (sw + 1) / 2));
        const uint32_t dh = std::min(texH, std::max(1u, (sh + 1) / 2));

        PassResources res = base;
        const PassResources* basePtr = &base;
        res.texture = [&, basePtr](const std::string& n) -> View {
            if (n == "fsr3gl_pyramid_source") return View::of(m_inpaintingPyramid);
            return basePtr->texture(n);
        };
        res.image = [&](const std::string& n) -> View {
            if (n == "rw_inpainting_pyramid_level") return View::of(m_inpaintingPyramid, static_cast<int32_t>(level));
            return View();
        };
        res.uniformBlock = [&](const std::string& n) -> BufferRange { return n == "cbInpaintingPyramid_t" ? cbPyramid : cbFi; };

        c.gl.ProgramUniform4i(p.program, 0, static_cast<GLint>(level), static_cast<GLint>(sw), static_cast<GLint>(sh), 0);
        c.gl.ProgramUniform2i(p.program, 1, static_cast<GLint>(dw), static_cast<GLint>(dh));
        c.dispatch(p, res, (dw + 7) / 8, (dh + 7) / 8);
        sw = dw;
        sh = dh;
    }
}

Result FrameInterpolation::interpolate(const InterpolateDesc& d)
{
    if (!d.currentColor.name || !d.output.name)
        return Result::InvalidArgument;
    const int slot = static_cast<int>(d.frameID & 1);
    if (!m_hasPrepared[slot])
        return Result::InvalidArgument;
    const uint32_t rw = d.renderWidth ? d.renderWidth : m_preparedRender[slot][0];
    const uint32_t rh = d.renderHeight ? d.renderHeight : m_preparedRender[slot][1];
    if (rw == 0 || rh == 0 || rw > m_maxRender[0] || rh > m_maxRender[1])
        return Result::OutOfRange;
    const uint32_t W = m_display[0], H = m_display[1];

    ContextImpl& c = m_ctx;
    c.pushGroup("FSR3 frame interpolation");
    c.beginFrameConstants();
    c.gl.MemoryBarrier(SHADER_IMAGE_ACCESS_BARRIER_BIT | TEXTURE_FETCH_BARRIER_BIT | TEXTURE_UPDATE_BARRIER_BIT | SHADER_STORAGE_BARRIER_BIT);

    // --- reset / frame id tracking (ffxFrameInterpolationDispatch) --------------------------------
    const bool bReset = (m_dispatchCount == 0) || d.reset;
    const bool bFrameIdDecreased = d.frameID < m_previousFrameID;
    const bool bFrameIdSkipped = (d.frameID - m_previousFrameID) > 1;
    const bool bDisjoint = m_dispatchCount != 0 && (bFrameIdDecreased || bFrameIdSkipped);
    m_previousFrameID = d.frameID;
    m_dispatchCount++;

    // --- optical flow on the current (HUD-less) frame -----------------------------------------
    runOpticalFlow(d, bReset);

    // --- constants -------------------------------------------------------------------------------
    m_constants.renderSize[0] = static_cast<int32_t>(rw);
    m_constants.renderSize[1] = static_cast<int32_t>(rh);
    m_constants.displaySize[0] = static_cast<int32_t>(W);
    m_constants.displaySize[1] = static_cast<int32_t>(H);
    m_constants.displaySizeRcp[0] = 1.0f / W;
    m_constants.displaySizeRcp[1] = 1.0f / H;
    m_constants.upscalerTargetSize[0] = static_cast<int32_t>(W);
    m_constants.upscalerTargetSize[1] = static_cast<int32_t>(H);
    m_constants.Mode = 0;
    m_constants.Reset = (bReset || bDisjoint) ? 1 : 0;
    m_constants.deltaTime = d.frameTimeDeltaMs;
    m_constants.HUDLessAttachedFactor = d.currentColorWithUi.name ? 1 : 0;
    m_constants.opticalFlowScale[0] = 1.0f / W;
    m_constants.opticalFlowScale[1] = 1.0f / H;
    m_constants.opticalFlowBlockSize = 8;
    m_constants.dispatchFlags = d.debugView ? 4u /* FFX_FRAMEINTERPOLATION_DISPATCH_DRAW_DEBUG_VIEW */ : 0u;
    m_constants.cameraNear = d.cameraNear;
    m_constants.cameraFar = d.cameraFar;
    m_constants.interpolationRectBase[0] = 0;
    m_constants.interpolationRectBase[1] = 0;
    m_constants.interpolationRectSize[0] = static_cast<int32_t>(W);
    m_constants.interpolationRectSize[1] = static_cast<int32_t>(H);
    m_constants.debugBarColor[0] = 0.0f; m_constants.debugBarColor[1] = 1.0f; m_constants.debugBarColor[2] = 1.0f;
    m_constants.backBufferTransferFunction = static_cast<uint32_t>(d.transferFunction);
    m_constants.minMaxLuminance[0] = d.minLuminance;
    m_constants.minMaxLuminance[1] = d.maxLuminance;
    const float aspectRatio = static_cast<float>(rw) / static_cast<float>(rh);
    const float cameraAngleHorizontal = std::atan(std::tan(d.cameraFovAngleVertical / 2) * aspectRatio) * 2;
    m_constants.fTanHalfFOV = std::tan(cameraAngleHorizontal * 0.5f);
    m_constants.distortionFieldSize[0] = 1;
    m_constants.distortionFieldSize[1] = 1;
    setupDepthConstants(d.cameraNear, d.cameraFar, d.cameraFovAngleVertical, d.viewSpaceToMetersFactor, rw, rh);
    const BufferRange cbFi = c.uploadConstants(&m_constants, sizeof(m_constants));

    // --- resources -------------------------------------------------------------------------------
    const View current = View::external(d.currentColor.name);
    const View present = d.currentColorWithUi.name ? View::external(d.currentColorWithUi.name) : current;
    const View output = View::external(d.output.name, c.desc.interpolationOutputFormat);

    ViewTable srv, uav;
    srv.set("r_current_interpolation_source", current);
    srv.set("r_present_backbuffer", present);
    srv.set("r_previous_interpolation_source", View::of(m_previousSource));
    srv.set("r_dilated_depth", View::of(m_dilatedDepth[slot]));
    srv.set("r_dilated_motion_vectors", View::of(m_dilatedMotionVectors[slot]));
    srv.set("r_reconstructed_depth_previous_frame", View::of(m_reconstructedPrevDepth[slot]));
    srv.set("r_reconstructed_depth_interpolated_frame", View::of(m_reconstructedDepthInterpolated));
    srv.set("r_disocclusion_mask", View::of(m_disocclusionMask));
    srv.set("r_game_motion_vector_field_x", View::of(m_gameMvX));
    srv.set("r_game_motion_vector_field_y", View::of(m_gameMvY));
    srv.set("r_optical_flow_motion_vector_field_x", View::of(m_ofMvX));
    srv.set("r_optical_flow_motion_vector_field_y", View::of(m_ofMvY));
    srv.set("r_optical_flow", View::of(m_ofVector));
    srv.set("r_optical_flow_confidence", View::of(m_nullUint));   // never registered by the SDK either
    srv.set("r_optical_flow_scd", View::of(m_ofScdOutput));
    srv.set("r_output", output);
    srv.set("r_inpainting_pyramid", View::of(m_inpaintingPyramid));
    srv.set("r_input_distortion_field", View::of(m_defaultDistortion));
    uav.set("rw_output", output);
    uav.set("rw_disocclusion_mask", View::of(m_disocclusionMask));
    uav.set("rw_game_motion_vector_field_x", View::of(m_gameMvX));
    uav.set("rw_game_motion_vector_field_y", View::of(m_gameMvY));
    uav.set("rw_optical_flow_motion_vector_field_x", View::of(m_ofMvX));
    uav.set("rw_optical_flow_motion_vector_field_y", View::of(m_ofMvY));
    uav.set("rw_reconstructed_depth_interpolated_frame", View::of(m_reconstructedDepthInterpolated));

    PassResources res;
    res.texture = [&](const std::string& n) { return srv.get(n); };
    res.image = [&](const std::string& n) { return uav.get(n); };
    res.uniformBlock = [&](const std::string&) { return cbFi; };
    res.storageBlock = [&](const std::string&) -> BufferRange { BufferRange r; r.buffer = m_counters; r.offset = 0; r.size = 16; return r; };

    const uint32_t displayX = (W + 7) / 8, displayY = (H + 7) / 8;
    const uint32_t renderX = (rw + 7) / 8, renderY = (rh + 7) / 8;
    const uint32_t ofX = static_cast<uint32_t>(W / 8.0f + 7) / 8, ofY = static_cast<uint32_t>(H / 8.0f + 7) / 8;

    bool ok = true;
    ok &= c.dispatch(m_fi[FI_SETUP], res, renderX, renderY);
    if (!m_constants.Reset)
    {
        if (c.desc.flags & CONTEXT_DEPTH_INVERTED)
            c.zeroTexture(m_reconstructedDepthInterpolated);
        else
            c.clearTextureUint(m_reconstructedDepthInterpolated, floatBits(1.0f));
        ok &= c.dispatch(m_fi[FI_RECONSTRUCT_PREV_DEPTH], res, renderX, renderY);
        ok &= c.dispatch(m_fi[FI_GAME_MV_FIELD], res, renderX, renderY);
        buildPyramid(FI_GAME_VECTOR_PYRAMID_LEVEL, res, rw, rh, cbFi);
        ok &= c.dispatch(m_fi[FI_OF_VECTOR_FIELD], res, ofX, ofY);
        ok &= c.dispatch(m_fi[FI_DISOCCLUSION], res, renderX, renderY);
    }
    ok &= c.dispatch(m_fi[FI_INTERPOLATION], res, displayX, displayY);
    buildPyramid(FI_INPAINTING_PYRAMID_LEVEL, res, W, H, cbFi);
    ok &= c.dispatch(m_fi[FI_INPAINTING], res, displayX, displayY);
    if (d.debugView)
    {
        buildPyramid(FI_GAME_VECTOR_PYRAMID_LEVEL, res, rw, rh, cbFi);
        ok &= c.dispatch(m_fi[FI_DEBUG_VIEW], res, displayX, displayY);
    }

    // Store the current (HUD-less) frame as the next previous interpolation source.
    {
        const ProgramInfo& p = m_fi[FI_COPY];
        c.gl.ProgramUniform2i(p.program, 0, static_cast<GLint>(W), static_cast<GLint>(H));
        PassResources copyRes;
        copyRes.texture = [&](const std::string&) { return current; };
        copyRes.image = [&](const std::string&) { return View::of(m_previousSource); };
        ok &= c.dispatch(p, copyRes, displayX, displayY);
    }

    c.gl.MemoryBarrier(TEXTURE_FETCH_BARRIER_BIT | SHADER_IMAGE_ACCESS_BARRIER_BIT | FRAMEBUFFER_BARRIER_BIT |
                       TEXTURE_UPDATE_BARRIER_BIT | PIXEL_BUFFER_BARRIER_BIT);
    c.unbindAll();
    c.popGroup();
    return ok ? Result::Ok : Result::InvalidArgument;
}

} }
