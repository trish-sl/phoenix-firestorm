// fsr3-opengl - FSR 3.1 upscaler host logic.
//
// This is a port of the dispatch/resource logic in
//   third_party/FidelityFX-SDK/sdk/src/components/fsr3upscaler/ffx_fsr3upscaler.cpp
// (AMD FidelityFX SDK v1.1.4, Copyright (C) 2024 Advanced Micro Devices, Inc., MIT licence)
// onto plain OpenGL 4.5+ calls. Constant computation, resource formats, ping-pong/aliasing and the
// pass order follow the SDK; differences are commented with "fsr3gl:".
#include "upscaler.h"
#include "ffx_cpu_helpers.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>

namespace fsr3gl { namespace detail {

using namespace gl;

namespace {

const float kPi = 3.141592653589793f;

float lanczos2(float value)
{
    return std::fabs(value) < FLT_EPSILON ? 1.f
        : (std::sin(kPi * value) / (kPi * value)) * (std::sin(0.5f * kPi * value) / (0.5f * kPi * value));
}

struct SpdConstants
{
    uint32_t mips;
    uint32_t numWorkGroups;
    uint32_t workGroupOffset[2];
    uint32_t renderSize[2];
};

struct RcasConstants
{
    uint32_t rcasConfig[4];
};

// Small name -> view table rebuilt every dispatch.
struct ViewTable
{
    struct Entry { const char* name; View view; };
    Entry entries[40];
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

} // namespace

Upscaler::~Upscaler()
{
    destroyResources();
    for (ProgramInfo& p : m_programs)
        m_ctx.shaders.destroy(&p);
}

Result Upscaler::createPrograms()
{
    const uint32_t flags = m_ctx.desc.flags;
    const char* outFmt = glslImageFormat(m_ctx.desc.outputFormat);
    if (!outFmt)
    {
        m_ctx.log.error("fsr3gl: unsupported outputFormat 0x%x", m_ctx.desc.outputFormat);
        return Result::InvalidArgument;
    }

    struct PassDef { Pass pass; const char* file; const char* label; bool spd; bool sharpen; };
    const PassDef defs[] = {
        { PASS_PREPARE_INPUTS,         "upscaler/prepare_inputs.comp",         "FSR3 prepare inputs",         false, false },
        { PASS_LUMA_PYRAMID,           "upscaler/luma_pyramid.comp",           "FSR3 luma pyramid",           true,  false },
        { PASS_SHADING_CHANGE_PYRAMID, "upscaler/shading_change_pyramid.comp", "FSR3 shading change pyramid", true,  false },
        { PASS_SHADING_CHANGE,         "upscaler/shading_change.comp",         "FSR3 shading change",         false, false },
        { PASS_PREPARE_REACTIVITY,     "upscaler/prepare_reactivity.comp",     "FSR3 prepare reactivity",     false, false },
        { PASS_LUMA_INSTABILITY,       "upscaler/luma_instability.comp",       "FSR3 luma instability",       false, false },
        { PASS_ACCUMULATE,             "upscaler/accumulate.comp",             "FSR3 accumulate",             false, false },
        { PASS_ACCUMULATE_SHARPEN,     "upscaler/accumulate.comp",             "FSR3 accumulate (sharpen)",   false, true  },
        { PASS_RCAS,                   "upscaler/rcas.comp",                   "FSR3 RCAS",                   false, false },
        { PASS_DEBUG_VIEW,             "upscaler/debug_view.comp",             "FSR3 debug view",             false, false },
    };

    for (const PassDef& def : defs)
    {
        ShaderBuildOptions o = m_ctx.baseOptions();
        o.includeDirs.push_back("fsr3upscaler");
        // Base arguments from CMakeCompileFSR3UpscalerShaders.txt
        o.defines.push_back("FFX_FSR3UPSCALER_OPTION_UPSAMPLE_SAMPLERS_USE_DATA_HALF 0");
        o.defines.push_back("FFX_FSR3UPSCALER_OPTION_ACCUMULATE_SAMPLERS_USE_DATA_HALF 0");
        o.defines.push_back("FFX_FSR3UPSCALER_OPTION_REPROJECT_SAMPLERS_USE_DATA_HALF 1");
        o.defines.push_back("FFX_FSR3UPSCALER_OPTION_POSTPROCESSLOCKSTATUS_SAMPLERS_USE_DATA_HALF 0");
        o.defines.push_back("FFX_FSR3UPSCALER_OPTION_UPSAMPLE_USE_LANCZOS_TYPE 2");
        // Permutations (getPipelinePermutationFlags). fsr3gl: reference Lanczos (no LUT) like the
        // SDK does on non-RDNA hardware; FP16 never (FFX_HALF 0).
        o.defines.push_back("FFX_FSR3UPSCALER_OPTION_REPROJECT_USE_LANCZOS_TYPE 0");
        o.defines.push_back(std::string("FFX_FSR3UPSCALER_OPTION_HDR_COLOR_INPUT ") + ((flags & CONTEXT_HDR_COLOR) ? "1" : "0"));
        o.defines.push_back(std::string("FFX_FSR3UPSCALER_OPTION_LOW_RESOLUTION_MOTION_VECTORS ") + ((flags & CONTEXT_DISPLAY_RES_MOTION_VECTORS) ? "0" : "1"));
        o.defines.push_back(std::string("FFX_FSR3UPSCALER_OPTION_JITTERED_MOTION_VECTORS ") + ((flags & CONTEXT_MOTION_VECTORS_JITTERED) ? "1" : "0"));
        o.defines.push_back(std::string("FFX_FSR3UPSCALER_OPTION_INVERTED_DEPTH ") + ((flags & CONTEXT_DEPTH_INVERTED) ? "1" : "0"));
        o.defines.push_back(std::string("FFX_FSR3UPSCALER_OPTION_APPLY_SHARPENING ") + (def.sharpen ? "1" : "0"));
        o.defines.push_back(std::string("FSR3GL_OUTPUT_FORMAT ") + outFmt);
        if (def.spd)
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
        if (!m_ctx.shaders.buildCompute(def.label, def.file, o, &m_programs[def.pass]))
            return Result::ShaderCompileFailed;
    }
    return Result::Ok;
}

void Upscaler::destroyResources()
{
    for (Tex2D& t : m_tex)
        m_ctx.destroyTexture(&t);
    if (m_atomicBuffer)
    {
        m_ctx.gl.DeleteBuffers(1, &m_atomicBuffer);
        m_atomicBuffer = 0;
    }
}

Result Upscaler::createResources(uint32_t maxRenderW, uint32_t maxRenderH, uint32_t displayW, uint32_t displayH)
{
    destroyResources();
    m_maxRender[0] = maxRenderW; m_maxRender[1] = maxRenderH;
    m_display[0] = displayW;     m_display[1] = displayH;

    const uint32_t rw = maxRenderW, rh = maxRenderH;
    const uint32_t hw = std::max(1u, rw / 2), hh = std::max(1u, rh / 2);
    const uint32_t dw = displayW, dh = displayH;

    // Same formats/sizes as internalSurfaceDesc in ffx_fsr3upscaler.cpp.
    m_tex[ACCUMULATION_1]        = m_ctx.createTexture(rw, rh, 1, R8,      "FSR3UPSCALER_Accumulation1");
    m_tex[ACCUMULATION_2]        = m_ctx.createTexture(rw, rh, 1, R8,      "FSR3UPSCALER_Accumulation2");
    m_tex[LUMA_1]                = m_ctx.createTexture(rw, rh, 1, R16F,    "FSR3UPSCALER_Luma1");
    m_tex[LUMA_2]                = m_ctx.createTexture(rw, rh, 1, R16F,    "FSR3UPSCALER_Luma2");
    m_tex[INTERMEDIATE_FP16X1]   = m_ctx.createTexture(rw, rh, 1, R16F,    "FSR3UPSCALER_IntermediateFp16x1");
    m_tex[SHADING_CHANGE]        = m_ctx.createTexture(hw, hh, 1, R8,      "FSR3UPSCALER_ShadingChange");
    m_tex[NEW_LOCKS]             = m_ctx.createTexture(dw, dh, 1, R8,      "FSR3UPSCALER_NewLocks");
    m_tex[UPSCALED_1]            = m_ctx.createTexture(dw, dh, 1, RGBA16F, "FSR3UPSCALER_InternalUpscaled1");
    m_tex[UPSCALED_2]            = m_ctx.createTexture(dw, dh, 1, RGBA16F, "FSR3UPSCALER_InternalUpscaled2");
    m_tex[SPD_MIPS]              = m_ctx.createTexture(hw, hh, 0, RG16F,   "FSR3UPSCALER_SpdMips");
    m_tex[FARTHEST_DEPTH_MIP1]   = m_ctx.createTexture(hw, hh, 1, R16F,    "FSR3UPSCALER_FarthestDepthMip1");
    m_tex[LUMA_HISTORY_1]        = m_ctx.createTexture(rw, rh, 1, RGBA16F, "FSR3UPSCALER_LumaHistory1");
    m_tex[LUMA_HISTORY_2]        = m_ctx.createTexture(rw, rh, 1, RGBA16F, "FSR3UPSCALER_LumaHistory2");
    m_tex[DILATED_REACTIVE_MASKS]= m_ctx.createTexture(rw, rh, 1, RGBA8,   "FSR3UPSCALER_DilatedReactiveMasks");
    m_tex[LANCZOS_LUT]           = m_ctx.createTexture(128, 1, 1, R16_SNORM, "FSR3UPSCALER_LanczosLutData");
    // fsr3gl: the SDK uses a 1x1 default reactivity mask; shaders texelFetch() it at pixel
    // coordinates, which is undefined outside the texture in GL (D3D returns 0), so it is
    // max-render-sized and zero-filled here.
    m_tex[DEFAULT_REACTIVITY]    = m_ctx.createTexture(rw, rh, 1, R8,      "FSR3UPSCALER_DefaultReactivityMask");
    m_tex[DEFAULT_EXPOSURE]      = m_ctx.createTexture(1, 1, 1, RG32F,     "FSR3UPSCALER_DefaultExposure");
    m_tex[FRAME_INFO]            = m_ctx.createTexture(1, 1, 1, RGBA32F,   "FSR3UPSCALER_FrameInfo");
    // Shared resources (the SDK lets the FSR3 wrapper create these for frame interpolation).
    m_tex[DILATED_DEPTH]         = m_ctx.createTexture(rw, rh, 1, R32F,    "FSR3UPSCALER_DilatedDepth");
    m_tex[DILATED_MV]            = m_ctx.createTexture(rw, rh, 1, RG16F,   "FSR3UPSCALER_DilatedVelocity");
    m_tex[RECONSTRUCTED_PREV_DEPTH] = m_ctx.createTexture(rw, rh, 1, R32UI, "FSR3UPSCALER_ReconstructedPrevNearestDepth");

    // Lanczos LUT data (same generation as the SDK).
    int16_t lut[128];
    for (uint32_t i = 0; i < 128; ++i)
    {
        const float x = 2.0f * i / float(128 - 1);
        lut[i] = int16_t(std::round(lanczos2(x) * 32767.0f));
    }
    m_ctx.gl.TextureSubImage2D(m_tex[LANCZOS_LUT].tex, 0, 0, 0, 128, 1, RED, SHORT, lut);
    const float defaultExposure[2] = { 0.0f, 0.0f };
    m_ctx.gl.TextureSubImage2D(m_tex[DEFAULT_EXPOSURE].tex, 0, 0, 0, 1, 1, RG, FLOAT, defaultExposure);
    m_ctx.zeroTexture(m_tex[DEFAULT_REACTIVITY]);

    // SPD atomic counters: SSBO (fsr3gl, see callbacks).
    m_atomicStride = std::max<size_t>(16, static_cast<size_t>(m_ctx.caps.ssboAlignment));
    m_ctx.gl.CreateBuffers(1, &m_atomicBuffer);
    m_ctx.gl.NamedBufferStorage(m_atomicBuffer, static_cast<GLsizeiptr>(m_atomicStride * 2), nullptr, DYNAMIC_STORAGE_BIT);
    m_ctx.gl.ClearNamedBufferData(m_atomicBuffer, R32UI, RED_INTEGER, UNSIGNED_INT, nullptr);
    m_ctx.label(BUFFER, m_atomicBuffer, "FSR3UPSCALER_SpdAtomicCounter");

    // Reset temporal state (createResources is also the resize path).
    std::memset(&m_constants, 0, sizeof(m_constants));
    m_constants.maxUpscaleSize[0] = static_cast<int32_t>(dw);
    m_constants.maxUpscaleSize[1] = static_cast<int32_t>(dh);
    m_constants.velocityFactor = 1.0f;
    m_constants.reactivenessScale = 1.0f;
    m_constants.shadingChangeScale = 1.0f;
    m_constants.accumulationAddedPerFrame = 1.0f / 3.0f;
    m_constants.minDisocclusionAccumulation = -1.0f / 3.0f;
    m_firstExecution = true;
    m_resourceFrameIndex = 0;
    m_previousJitterOffset[0] = m_previousJitterOffset[1] = 0.0f;
    m_preExposure = m_previousFramePreExposure = 0.0f;
    return Result::Ok;
}

Result Upscaler::setTunable(Tunable key, float value)
{
    auto saturate = [](float v) { return std::min(1.0f, std::max(0.0f, v)); };
    switch (key)
    {
    case Tunable::VelocityFactor:              m_constants.velocityFactor = saturate(value); break;
    case Tunable::ReactivenessScale:           m_constants.reactivenessScale = std::max(0.0f, value); break;
    case Tunable::ShadingChangeScale:          m_constants.shadingChangeScale = std::max(0.0f, value); break;
    case Tunable::AccumulationAddedPerFrame:   m_constants.accumulationAddedPerFrame = saturate(value); break;
    case Tunable::MinDisocclusionAccumulation: m_constants.minDisocclusionAccumulation = std::min(1.0f, std::max(-1.0f, value)); break;
    default: return Result::InvalidArgument;
    }
    return Result::Ok;
}

void Upscaler::setupDeviceDepthToViewSpaceDepthParams(const UpscaleDesc& d)
{
    const bool bInverted = (m_ctx.desc.flags & CONTEXT_DEPTH_INVERTED) != 0;
    const bool bInfinite = (m_ctx.desc.flags & CONTEXT_DEPTH_INFINITE) != 0;

    // The SDK expects cameraNear > cameraFar for inverted depth; fsr3gl takes near/far as plane
    // distances and lets the flags decide (exactly what the SDK's min/max + swap does).
    float fMin = std::min(d.cameraNear, d.cameraFar);
    float fMax = std::max(d.cameraNear, d.cameraFar);
    if (bInfinite)
        fMax = FLT_MAX;
    if (bInverted)
        std::swap(fMin, fMax);

    const float fQ = fMax / (fMin - fMax);
    const float dd = -1.0f;
    const float matrix_elem_c[2][2] = { { fQ, -1.0f - FLT_EPSILON }, { fQ, 0.0f + FLT_EPSILON } };
    const float matrix_elem_e[2][2] = { { fQ * fMin, -fMin - FLT_EPSILON }, { fQ * fMin, fMax } };

    m_constants.deviceToViewDepth[0] = dd * matrix_elem_c[bInverted][bInfinite];
    m_constants.deviceToViewDepth[1] = matrix_elem_e[bInverted][bInfinite];

    const float aspect = static_cast<float>(m_constants.renderSize[0]) / static_cast<float>(m_constants.renderSize[1]);
    const float cotHalfFovY = std::cos(0.5f * d.cameraFovAngleVertical) / std::sin(0.5f * d.cameraFovAngleVertical);
    const float a = cotHalfFovY / aspect;
    const float b = cotHalfFovY;
    m_constants.deviceToViewDepth[2] = 1.0f / a;
    m_constants.deviceToViewDepth[3] = 1.0f / b;
}

Result Upscaler::dispatch(const UpscaleDesc& d)
{
    const uint32_t flags = m_ctx.desc.flags;
    if (!d.color.name || !d.depth.name || !d.motionVectors.name || !d.output.name)
        return Result::InvalidArgument;

    const uint32_t renderW = d.renderWidth ? d.renderWidth : d.color.width;
    const uint32_t renderH = d.renderHeight ? d.renderHeight : d.color.height;
    const uint32_t upW = d.upscaleWidth ? d.upscaleWidth : m_display[0];
    const uint32_t upH = d.upscaleHeight ? d.upscaleHeight : m_display[1];
    if (renderW == 0 || renderH == 0 || renderW > m_maxRender[0] || renderH > m_maxRender[1] ||
        upW > m_display[0] || upH > m_display[1])
        return Result::OutOfRange;

    ContextImpl& ctx = m_ctx;
    ctx.pushGroup("FSR3 upscale");
    ctx.beginFrameConstants();
    // Make host writes (render targets, image stores, uploads) visible to our passes.
    ctx.gl.MemoryBarrier(SHADER_IMAGE_ACCESS_BARRIER_BIT | TEXTURE_FETCH_BARRIER_BIT | TEXTURE_UPDATE_BARRIER_BIT | SHADER_STORAGE_BARRIER_BIT);

    if (m_firstExecution)
    {
        ctx.zeroTexture(m_tex[ACCUMULATION_1]);
        ctx.zeroTexture(m_tex[ACCUMULATION_2]);
        ctx.zeroTexture(m_tex[LUMA_1]);
        ctx.zeroTexture(m_tex[LUMA_2]);
    }

    const bool isOddFrame = (m_resourceFrameIndex & 1) != 0;
    const Owned accumulationSrv  = isOddFrame ? ACCUMULATION_2 : ACCUMULATION_1;
    const Owned accumulationUav  = isOddFrame ? ACCUMULATION_1 : ACCUMULATION_2;
    const Owned upscaledSrv      = isOddFrame ? UPSCALED_2 : UPSCALED_1;
    const Owned upscaledUav      = isOddFrame ? UPSCALED_1 : UPSCALED_2;
    const Owned lumaHistorySrv   = isOddFrame ? LUMA_HISTORY_2 : LUMA_HISTORY_1;
    const Owned lumaHistoryUav   = isOddFrame ? LUMA_HISTORY_1 : LUMA_HISTORY_2;
    const Owned currentLuma      = isOddFrame ? LUMA_2 : LUMA_1;
    const Owned previousLuma     = isOddFrame ? LUMA_1 : LUMA_2;

    const bool resetAccumulation = d.reset || m_firstExecution;
    m_firstExecution = false;

    // --- resource tables (srvResources / uavResources in the SDK) -----------------------------
    ViewTable srv, uav;
    srv.set("r_input_color_jittered", View::external(d.color.name));
    srv.set("r_input_depth", View::external(d.depth.name));
    srv.set("r_input_motion_vectors", View::external(d.motionVectors.name));
    srv.set("r_dilated_motion_vectors", View::of(m_tex[DILATED_MV]));
    srv.set("r_dilated_depth", View::of(m_tex[DILATED_DEPTH]));
    srv.set("r_reconstructed_previous_nearest_depth", View::of(m_tex[RECONSTRUCTED_PREV_DEPTH]));
    uav.set("rw_dilated_motion_vectors", View::of(m_tex[DILATED_MV]));
    uav.set("rw_dilated_depth", View::of(m_tex[DILATED_DEPTH]));
    uav.set("rw_reconstructed_previous_nearest_depth", View::of(m_tex[RECONSTRUCTED_PREV_DEPTH]));

    if (flags & CONTEXT_AUTO_EXPOSURE)
        srv.set("r_input_exposure", View::of(m_tex[FRAME_INFO]));
    else if (d.exposure.name)
        srv.set("r_input_exposure", View::external(d.exposure.name));
    else
        srv.set("r_input_exposure", View::of(m_tex[DEFAULT_EXPOSURE]));

    srv.set("r_reactive_mask", d.reactive.name ? View::external(d.reactive.name) : View::of(m_tex[DEFAULT_REACTIVITY]));
    srv.set("r_transparency_and_composition_mask",
            d.transparencyAndComposition.name ? View::external(d.transparencyAndComposition.name) : View::of(m_tex[DEFAULT_REACTIVITY]));

    uav.set("rw_upscaled_output", View::external(d.output.name, m_ctx.desc.outputFormat));
    srv.set("r_accumulation", View::of(m_tex[accumulationSrv]));
    srv.set("r_internal_upscaled_color", View::of(m_tex[upscaledSrv]));
    uav.set("rw_accumulation", View::of(m_tex[accumulationUav]));
    uav.set("rw_internal_upscaled_color", View::of(m_tex[upscaledUav]));
    srv.set("r_rcas_input", View::of(m_tex[upscaledUav]));

    srv.set("r_current_luma", View::of(m_tex[currentLuma]));
    uav.set("rw_current_luma", View::of(m_tex[currentLuma]));
    srv.set("r_previous_luma", View::of(m_tex[previousLuma]));

    uav.set("rw_luma_history", View::of(m_tex[lumaHistoryUav]));
    srv.set("r_luma_history", View::of(m_tex[lumaHistorySrv]));

    srv.set("r_farthest_depth", View::of(m_tex[INTERMEDIATE_FP16X1]));
    uav.set("rw_farthest_depth", View::of(m_tex[INTERMEDIATE_FP16X1]));
    srv.set("r_luma_instability", View::of(m_tex[INTERMEDIATE_FP16X1]));
    uav.set("rw_luma_instability", View::of(m_tex[INTERMEDIATE_FP16X1]));

    srv.set("r_frame_info", View::of(m_tex[FRAME_INFO]));
    uav.set("rw_frame_info", View::of(m_tex[FRAME_INFO]));
    srv.set("r_lanczos_lut", View::of(m_tex[LANCZOS_LUT]));
    srv.set("r_spd_mips", View::of(m_tex[SPD_MIPS]));
    static const char* const spdMipNames[6] = { "rw_spd_mip0", "rw_spd_mip1", "rw_spd_mip2", "rw_spd_mip3", "rw_spd_mip4", "rw_spd_mip5" };
    for (int i = 0; i < 6; ++i)
    {
        // fsr3gl: clamp to the existing levels (tiny render sizes have fewer than 6 SPD mips;
        // levels that do not exist are never written by the shader).
        const int32_t level = std::min<int32_t>(i, static_cast<int32_t>(m_tex[SPD_MIPS].levels) - 1);
        uav.set(spdMipNames[i], View::of(m_tex[SPD_MIPS], level));
    }
    srv.set("r_dilated_reactive_masks", View::of(m_tex[DILATED_REACTIVE_MASKS]));
    uav.set("rw_dilated_reactive_masks", View::of(m_tex[DILATED_REACTIVE_MASKS]));
    srv.set("r_new_locks", View::of(m_tex[NEW_LOCKS]));
    uav.set("rw_new_locks", View::of(m_tex[NEW_LOCKS]));
    srv.set("r_farthest_depth_mip1", View::of(m_tex[FARTHEST_DEPTH_MIP1]));
    uav.set("rw_farthest_depth_mip1", View::of(m_tex[FARTHEST_DEPTH_MIP1]));
    srv.set("r_shading_change", View::of(m_tex[SHADING_CHANGE]));
    uav.set("rw_shading_change", View::of(m_tex[SHADING_CHANGE]));

    // --- constants (fsr3upscalerDispatch) ------------------------------------------------------
    m_constants.previousFrameJitterOffset[0] = m_constants.jitterOffset[0];
    m_constants.previousFrameJitterOffset[1] = m_constants.jitterOffset[1];
    m_constants.jitterOffset[0] = d.jitterX;
    m_constants.jitterOffset[1] = d.jitterY;

    m_constants.previousFrameRenderSize[0] = m_constants.renderSize[0];
    m_constants.previousFrameRenderSize[1] = m_constants.renderSize[1];
    m_constants.renderSize[0] = static_cast<int32_t>(renderW);
    m_constants.renderSize[1] = static_cast<int32_t>(renderH);
    m_constants.maxRenderSize[0] = static_cast<int32_t>(m_maxRender[0]);
    m_constants.maxRenderSize[1] = static_cast<int32_t>(m_maxRender[1]);

    const float aspectRatio = static_cast<float>(renderW) / static_cast<float>(renderH);
    const float cameraAngleHorizontal = std::atan(std::tan(d.cameraFovAngleVertical / 2) * aspectRatio) * 2;
    m_constants.tanHalfFOV = std::tan(cameraAngleHorizontal * 0.5f);
    m_constants.viewSpaceToMetersFactor = (d.viewSpaceToMetersFactor > 0.0f) ? d.viewSpaceToMetersFactor : 1.0f;

    setupDeviceDepthToViewSpaceDepthParams(d);

    m_constants.previousFrameUpscaleSize[0] = m_constants.upscaleSize[0];
    m_constants.previousFrameUpscaleSize[1] = m_constants.upscaleSize[1];
    m_constants.upscaleSize[0] = static_cast<int32_t>(upW);
    m_constants.upscaleSize[1] = static_cast<int32_t>(upH);

    m_constants.downscaleFactor[0] = float(m_constants.renderSize[0]) / m_constants.upscaleSize[0];
    m_constants.downscaleFactor[1] = float(m_constants.renderSize[1]) / m_constants.upscaleSize[1];

    m_constants.deltaPreExposure = 1.0f;
    m_previousFramePreExposure = m_preExposure;
    m_preExposure = (d.preExposure != 0.0f) ? d.preExposure : 1.0f;
    if (m_previousFramePreExposure > 0.0f)
        m_constants.deltaPreExposure = m_preExposure / m_previousFramePreExposure;

    // fsr3gl: the SDK takes motionVectorScale in pixels and divides by the target size; fsr3gl's
    // UpscaleDesc::motionVectorScale already yields UV units, so it is used directly.
    const int32_t* motionVectorsTargetSize = (flags & CONTEXT_DISPLAY_RES_MOTION_VECTORS) ? m_constants.upscaleSize : m_constants.renderSize;
    m_constants.motionVectorScale[0] = d.motionVectorScaleX;
    m_constants.motionVectorScale[1] = d.motionVectorScaleY;

    if (flags & CONTEXT_MOTION_VECTORS_JITTERED)
    {
        m_constants.motionVectorJitterCancellation[0] = (m_previousJitterOffset[0] - m_constants.jitterOffset[0]) / motionVectorsTargetSize[0];
        m_constants.motionVectorJitterCancellation[1] = (m_previousJitterOffset[1] - m_constants.jitterOffset[1]) / motionVectorsTargetSize[1];
        m_previousJitterOffset[0] = m_constants.jitterOffset[0];
        m_previousJitterOffset[1] = m_constants.jitterOffset[1];
    }

    const int32_t jitterPhaseCount = getJitterPhaseCount(renderW, static_cast<uint32_t>(m_constants.upscaleSize[0]));
    if (resetAccumulation || m_constants.jitterPhaseCount == 0)
    {
        m_constants.jitterPhaseCount = static_cast<float>(jitterPhaseCount);
    }
    else
    {
        const int32_t delta = static_cast<int32_t>(jitterPhaseCount - m_constants.jitterPhaseCount);
        if (delta > 0)
            m_constants.jitterPhaseCount++;
        else if (delta < 0)
            m_constants.jitterPhaseCount--;
    }

    m_constants.deltaTime = std::max(0.0f, std::min(1.0f, d.frameTimeDeltaMs / 1000.0f));
    m_constants.frameIndex = resetAccumulation ? 0.0f : m_constants.frameIndex + 1.0f;

    const uint32_t tg = 8;
    const uint32_t dispatchSrcX = (renderW + tg - 1) / tg;
    const uint32_t dispatchSrcY = (renderH + tg - 1) / tg;
    const uint32_t dispatchDstX = (upW + tg - 1) / tg;
    const uint32_t dispatchDstY = (upH + tg - 1) / tg;
    const uint32_t dispatchShadingChangeX = (uint32_t(renderW * 0.5f) + tg - 1) / tg;
    const uint32_t dispatchShadingChangeY = (uint32_t(renderH * 0.5f) + tg - 1) / tg;

    // --- clears ------------------------------------------------------------------------------
    if (resetAccumulation)
    {
        ctx.zeroTexture(m_tex[accumulationSrv]);
        ctx.zeroTexture(m_tex[SPD_MIPS]);
        const float frameInfoReset[4] = { -1.f, 1.f, 0.f, 0.f };
        ctx.clearTextureFloat(m_tex[FRAME_INFO], frameInfoReset);
    }
    {
        const bool inverted = (flags & CONTEXT_DEPTH_INVERTED) != 0;
        if (inverted)
        {
            ctx.zeroTexture(m_tex[RECONSTRUCTED_PREV_DEPTH]);
        }
        else
        {
            const float one = 1.0f;
            uint32_t bits;
            std::memcpy(&bits, &one, sizeof(bits));
            ctx.clearTextureUint(m_tex[RECONSTRUCTED_PREV_DEPTH], bits);
        }
    }
    ctx.gl.ClearNamedBufferData(m_atomicBuffer, R32UI, RED_INTEGER, UNSIGNED_INT, nullptr);
    // SPD mips must be cleared every frame (see the SDK comment: reading never-written pixels).
    ctx.zeroTexture(m_tex[SPD_MIPS]);
    // fsr3gl: GL has no "discard" for the aliasable resources; nothing to do.
    ctx.gl.MemoryBarrier(SHADER_IMAGE_ACCESS_BARRIER_BIT | TEXTURE_FETCH_BARRIER_BIT | SHADER_STORAGE_BARRIER_BIT);

    // --- SPD / RCAS constants ------------------------------------------------------------------
    uint32_t spdDispatch[2], workGroupOffset[2], numWorkGroupsAndMips[2];
    const uint32_t rectInfo[4] = { 0, 0, renderW, renderH };
    spdSetup(spdDispatch, workGroupOffset, numWorkGroupsAndMips, rectInfo);

    SpdConstants spd;
    spd.numWorkGroups = numWorkGroupsAndMips[0];
    spd.mips = numWorkGroupsAndMips[1];
    spd.workGroupOffset[0] = workGroupOffset[0];
    spd.workGroupOffset[1] = workGroupOffset[1];
    spd.renderSize[0] = renderW;
    spd.renderSize[1] = renderH;

    RcasConstants rcas = {};
    const float sharpenessRemapped = (-2.0f * d.sharpness) + 2.0f;
    rcasCon(rcas.rcasConfig, sharpenessRemapped);

    const BufferRange cbMain = ctx.uploadConstants(&m_constants, sizeof(m_constants));
    const BufferRange cbSpd  = ctx.uploadConstants(&spd, sizeof(spd));
    const BufferRange cbRcas = ctx.uploadConstants(&rcas, sizeof(rcas));

    int pyramidIndex = 0;
    PassResources res;
    res.texture = [&](const std::string& n) { return srv.get(n); };
    res.image = [&](const std::string& n) { return uav.get(n); };
    res.uniformBlock = [&](const std::string& n) -> BufferRange {
        if (n == "cbFSR3UPSCALER_t") return cbMain;
        if (n == "cbSPD_t") return cbSpd;
        if (n == "cbRCAS_t") return cbRcas;
        return BufferRange();
    };
    res.storageBlock = [&](const std::string&) -> BufferRange {
        BufferRange r;
        r.buffer = m_atomicBuffer;
        r.offset = static_cast<GLintptr>(m_atomicStride * pyramidIndex);
        r.size = 16;
        return r;
    };

    bool ok = true;
    ok &= ctx.dispatch(m_programs[PASS_PREPARE_INPUTS], res, dispatchSrcX, dispatchSrcY);
    pyramidIndex = 0;
    ok &= ctx.dispatch(m_programs[PASS_LUMA_PYRAMID], res, spdDispatch[0], spdDispatch[1]);
    pyramidIndex = 1;
    ok &= ctx.dispatch(m_programs[PASS_SHADING_CHANGE_PYRAMID], res, spdDispatch[0], spdDispatch[1]);
    ok &= ctx.dispatch(m_programs[PASS_SHADING_CHANGE], res, dispatchShadingChangeX, dispatchShadingChangeY);
    ok &= ctx.dispatch(m_programs[PASS_PREPARE_REACTIVITY], res, dispatchSrcX, dispatchSrcY);
    ok &= ctx.dispatch(m_programs[PASS_LUMA_INSTABILITY], res, dispatchSrcX, dispatchSrcY);
    ok &= ctx.dispatch(m_programs[d.enableSharpening ? PASS_ACCUMULATE_SHARPEN : PASS_ACCUMULATE], res, dispatchDstX, dispatchDstY);
    if (d.enableSharpening)
    {
        const uint32_t tgRcas = 16;
        ok &= ctx.dispatch(m_programs[PASS_RCAS], res, (upW + tgRcas - 1) / tgRcas, (upH + tgRcas - 1) / tgRcas);
    }
    if (d.debugView)
        ok &= ctx.dispatch(m_programs[PASS_DEBUG_VIEW], res, dispatchDstX, dispatchDstY);

    m_resourceFrameIndex = (m_resourceFrameIndex + 1) % 16;

    // Output is consumed by the host as texture / framebuffer attachment / copy source.
    ctx.gl.MemoryBarrier(TEXTURE_FETCH_BARRIER_BIT | SHADER_IMAGE_ACCESS_BARRIER_BIT | FRAMEBUFFER_BARRIER_BIT |
                         TEXTURE_UPDATE_BARRIER_BIT | PIXEL_BUFFER_BARRIER_BIT);
    ctx.unbindAll();
    ctx.popGroup();
    return ok ? Result::Ok : Result::InvalidArgument;
}

} }
