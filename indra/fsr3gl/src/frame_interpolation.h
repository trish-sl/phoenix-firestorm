// fsr3-opengl - FSR 3.1 optical flow + frame interpolation.
// GL port of the dispatch/resource logic of ffx_opticalflow.cpp and ffx_frameinterpolation.cpp
// (FidelityFX SDK v1.1.4). Presentation/pacing is the host's job (see DESIGN_FRAME_PACING.md).
#pragma once

#include "context.h"

namespace fsr3gl { namespace detail {

// Mirrors OpticalflowConstants (ffx_opticalflow_private.h) == cbOF_t (std140).
struct OpticalFlowConstants
{
    int32_t  inputLumaResolution[2];
    uint32_t opticalFlowPyramidLevel;
    uint32_t opticalFlowPyramidLevelCount;
    int32_t  frameIndex;
    uint32_t backbufferTransferFunction;
    float    minMaxLuminance[2];
};
static_assert(sizeof(OpticalFlowConstants) == 32, "must match cbOF_t");

// Mirrors FrameInterpolationConstants (ffx_frameinterpolation_private.h) == cbFI_t (std140).
struct FrameInterpolationConstants
{
    int32_t  renderSize[2];
    int32_t  displaySize[2];
    float    displaySizeRcp[2];
    float    cameraNear;
    float    cameraFar;
    int32_t  upscalerTargetSize[2];
    int32_t  Mode;
    int32_t  Reset;
    float    deviceToViewDepth[4];
    float    deltaTime;
    int32_t  HUDLessAttachedFactor;
    int32_t  distortionFieldSize[2];
    float    opticalFlowScale[2];
    int32_t  opticalFlowBlockSize;
    uint32_t dispatchFlags;
    int32_t  maxRenderSize[2];
    int32_t  opticalFlowHalfResMode;
    int32_t  numInstances;
    int32_t  interpolationRectBase[2];
    int32_t  interpolationRectSize[2];
    float    debugBarColor[3];
    uint32_t backBufferTransferFunction;
    float    minMaxLuminance[2];
    float    fTanHalfFOV;
    float    _pad1;
    float    jitter[2];
    float    motionVectorScale[2];
};
static_assert(sizeof(FrameInterpolationConstants) == 176, "must match cbFI_t");

class FrameInterpolation
{
public:
    explicit FrameInterpolation(ContextImpl& ctx) : m_ctx(ctx) {}
    ~FrameInterpolation();

    Result createPrograms();
    Result createResources(uint32_t maxRenderW, uint32_t maxRenderH, uint32_t displayW, uint32_t displayH);
    void   destroyResources();

    Result prepare(const FrameGenPrepareDesc& desc);
    Result interpolate(const InterpolateDesc& desc);

private:
    static const int kOfLevels = 7;

    enum OfPass { OF_PREPARE_LUMA, OF_PYRAMID, OF_SCD_HISTOGRAM, OF_SCD_DIVERGENCE, OF_SEARCH, OF_FILTER, OF_SCALE, OF_PASS_COUNT };
    enum FiPass { FI_RECONSTRUCT_AND_DILATE, FI_SETUP, FI_RECONSTRUCT_PREV_DEPTH, FI_GAME_MV_FIELD, FI_OF_VECTOR_FIELD,
                  FI_DISOCCLUSION, FI_INTERPOLATION, FI_INPAINTING_PYRAMID_LEVEL, FI_INPAINTING,
                  FI_GAME_VECTOR_PYRAMID_LEVEL, FI_DEBUG_VIEW, FI_COPY, FI_PASS_COUNT };

    void runOpticalFlow(const InterpolateDesc& d, bool reset);
    void buildPyramid(FiPass program, const PassResources& base, uint32_t srcW, uint32_t srcH, BufferRange cbFi);
    void setupDepthConstants(float cameraNear, float cameraFar, float fovY, float metersFactor, uint32_t renderW, uint32_t renderH);

    ContextImpl& m_ctx;
    ProgramInfo m_of[OF_PASS_COUNT];
    ProgramInfo m_fi[FI_PASS_COUNT];

    // optical flow resources (display resolution)
    Tex2D m_ofInput[2][kOfLevels];      // R8UI luma pyramid, ping-pong per frame
    Tex2D m_ofFlow[2][kOfLevels];       // RG16I flow per level, ping-pong per level
    Tex2D m_ofScdHistogram, m_ofScdPreviousHistogram, m_ofScdTemp;
    Tex2D m_ofVector;                   // shared: RG16I, display / 8
    Tex2D m_ofScdOutput;                // shared: R32UI 3x1
    uint32_t m_ofSizes[kOfLevels][2] = {};
    OpticalFlowConstants m_ofConstants = {};
    bool m_ofFirstExecution = true;
    uint32_t m_ofResourceFrameIndex = 0;

    // frame interpolation resources
    Tex2D m_dilatedDepth[2], m_dilatedMotionVectors[2], m_reconstructedPrevDepth[2];   // by frameID & 1
    Tex2D m_reconstructedDepthInterpolated, m_gameMvX, m_gameMvY, m_ofMvX, m_ofMvY;
    Tex2D m_inpaintingPyramid, m_previousSource, m_disocclusionMask, m_defaultDistortion, m_nullUint;
    gl::GLuint m_counters = 0;
    FrameInterpolationConstants m_constants = {};
    uint32_t m_maxRender[2] = {};
    uint32_t m_display[2] = {};
    uint64_t m_previousFrameID = 0;
    uint64_t m_dispatchCount = 0;
    bool m_hasPrepared[2] = {};
    uint32_t m_preparedRender[2][2] = {};
};

} }
