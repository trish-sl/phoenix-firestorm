// fsr3-opengl - public API entry points.
#include "fsr3gl/fsr3gl.h"
#include "context.h"
#include "upscaler.h"
#include "frame_interpolation.h"

#include <cmath>
#include <new>

namespace fsr3gl {

const char* resultToString(Result r)
{
    switch (r)
    {
    case Result::Ok:                  return "Ok";
    case Result::InvalidArgument:     return "InvalidArgument";
    case Result::MissingGLFunction:   return "MissingGLFunction";
    case Result::UnsupportedGL:       return "UnsupportedGL";
    case Result::ShaderCompileFailed: return "ShaderCompileFailed";
    case Result::OutOfRange:          return "OutOfRange";
    case Result::NotCreated:          return "NotCreated";
    }
    return "Unknown";
}

Result createContext(const ContextDesc& desc, Context** outContext)
{
    if (!outContext)
        return Result::InvalidArgument;
    *outContext = nullptr;
    if (!desc.getProcAddress || desc.maxRenderWidth == 0 || desc.maxRenderHeight == 0 ||
        desc.displayWidth == 0 || desc.displayHeight == 0)
        return Result::InvalidArgument;

    Context* ctx = new (std::nothrow) Context();
    if (!ctx)
        return Result::InvalidArgument;
    detail::ContextImpl& impl = ctx->impl;

    Result r = impl.init(desc);
    if (r == Result::Ok)
    {
        impl.upscaler.reset(new detail::Upscaler(impl));
        r = impl.upscaler->createPrograms();
        if (r == Result::Ok)
            r = impl.upscaler->createResources(desc.maxRenderWidth, desc.maxRenderHeight, desc.displayWidth, desc.displayHeight);
    }
    if (r == Result::Ok && (desc.flags & CONTEXT_ENABLE_FRAME_INTERPOLATION))
    {
        impl.frameInterpolation.reset(new detail::FrameInterpolation(impl));
        r = impl.frameInterpolation->createPrograms();
        if (r == Result::Ok)
            r = impl.frameInterpolation->createResources(desc.maxRenderWidth, desc.maxRenderHeight, desc.displayWidth, desc.displayHeight);
    }
    if (impl.gl.UseProgram)
        impl.unbindAll();
    if (r != Result::Ok)
    {
        delete ctx;
        return r;
    }
    *outContext = ctx;
    return Result::Ok;
}

void destroyContext(Context* context)
{
    delete context;
}

Result resizeContext(Context* context, uint32_t maxRenderWidth, uint32_t maxRenderHeight,
                     uint32_t displayWidth, uint32_t displayHeight)
{
    if (!context || maxRenderWidth == 0 || maxRenderHeight == 0 || displayWidth == 0 || displayHeight == 0)
        return Result::InvalidArgument;
    detail::ContextImpl& impl = context->impl;
    impl.desc.maxRenderWidth = maxRenderWidth;
    impl.desc.maxRenderHeight = maxRenderHeight;
    impl.desc.displayWidth = displayWidth;
    impl.desc.displayHeight = displayHeight;
    Result r = impl.upscaler->createResources(maxRenderWidth, maxRenderHeight, displayWidth, displayHeight);
    if (r == Result::Ok && impl.frameInterpolation)
        r = impl.frameInterpolation->createResources(maxRenderWidth, maxRenderHeight, displayWidth, displayHeight);
    impl.unbindAll();
    return r;
}

Result dispatchUpscale(Context* context, const UpscaleDesc& desc)
{
    if (!context)
        return Result::InvalidArgument;
    return context->impl.upscaler->dispatch(desc);
}

Result setTunable(Context* context, Tunable key, float value)
{
    if (!context)
        return Result::InvalidArgument;
    return context->impl.upscaler->setTunable(key, value);
}

Result dispatchFrameGenPrepare(Context* context, const FrameGenPrepareDesc& desc)
{
    if (!context)
        return Result::InvalidArgument;
    if (!context->impl.frameInterpolation)
        return Result::NotCreated;
    return context->impl.frameInterpolation->prepare(desc);
}

Result dispatchInterpolation(Context* context, const InterpolateDesc& desc)
{
    if (!context)
        return Result::InvalidArgument;
    if (!context->impl.frameInterpolation)
        return Result::NotCreated;
    return context->impl.frameInterpolation->interpolate(desc);
}

// --- helpers (ffxFsr3Upscaler* equivalents) ------------------------------------------------------
float getUpscaleRatio(QualityMode mode)
{
    switch (mode)
    {
    case QualityMode::NativeAA:         return 1.0f;
    case QualityMode::Quality:          return 1.5f;
    case QualityMode::Balanced:         return 1.7f;
    case QualityMode::Performance:      return 2.0f;
    case QualityMode::UltraPerformance: return 3.0f;
    }
    return 1.0f;
}

void getRenderResolution(QualityMode mode, uint32_t displayWidth, uint32_t displayHeight,
                         uint32_t* renderWidth, uint32_t* renderHeight)
{
    const float ratio = getUpscaleRatio(mode);
    if (renderWidth)
        *renderWidth = static_cast<uint32_t>(static_cast<float>(displayWidth) / ratio);
    if (renderHeight)
        *renderHeight = static_cast<uint32_t>(static_cast<float>(displayHeight) / ratio);
}

int32_t getJitterPhaseCount(uint32_t renderWidth, uint32_t displayWidth)
{
    if (renderWidth == 0)
        return 8;
    const float basePhaseCount = 8.0f;
    return static_cast<int32_t>(basePhaseCount * std::pow(static_cast<float>(displayWidth) / static_cast<float>(renderWidth), 2.0f));
}

static float halton(int32_t index, int32_t base)
{
    float f = 1.0f, result = 0.0f;
    for (int32_t current = index; current > 0;)
    {
        f /= static_cast<float>(base);
        result = result + f * static_cast<float>(current % base);
        current = static_cast<int32_t>(std::floor(static_cast<float>(current) / static_cast<float>(base)));
    }
    return result;
}

void getJitterOffset(int32_t frameIndex, int32_t phaseCount, float* jitterX, float* jitterY)
{
    if (phaseCount <= 0)
        phaseCount = 1;
    int32_t i = frameIndex % phaseCount;
    if (i < 0)
        i += phaseCount;
    if (jitterX) *jitterX = halton(i + 1, 2) - 0.5f;
    if (jitterY) *jitterY = halton(i + 1, 3) - 0.5f;
}

} // namespace fsr3gl
