# fsr3-opengl (fsr3gl)

An OpenGL 4.5/4.6 port of **AMD FidelityFX Super Resolution 3.1** — the temporal upscaler and the
frame interpolation (optical flow + frame generation) passes — as a small static C++ library.
It was written for a Second Life viewer (Firestorm based), but has no viewer dependencies.

* All FSR math runs the **unmodified AMD shader code** from the FidelityFX SDK v1.1.4, compiled at
  runtime by the GL driver as GLSL compute shaders. Only the thin "callback" layer (resource
  declarations) and the host-side dispatch logic are re-implemented for GL.
* No GL symbol is linked: every entry point is loaded through a host callback, so a host can hand
  out proxies (e.g. a command-recording render thread).
* The per-frame path makes **no synchronous GL calls** (no `glGet*`, `glGetError`, queries,
  mapping or fences; no client memory of unknown size).
* Presentation / frame pacing is **not** part of the library; see
  [DESIGN_FRAME_PACING.md](DESIGN_FRAME_PACING.md).

Status, decisions and known risks: [NOTES.md](NOTES.md).

## Licence

* fsr3gl code: MIT ([LICENSE](LICENSE)).
* AMD FidelityFX SDK (shaders, and the host logic this port follows): MIT, Copyright (C) 2024
  Advanced Micro Devices, Inc. — see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). The SDK
  shader sources are embedded in the built library, so ship that notice with binaries.

## Building

Requirements: CMake ≥ 3.16, a C++17 compiler. The library has no other dependencies; the test
harness is Windows/WGL only.

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -T v143
cmake --build build --config Release -- /m:4
build\tests\Release\fsr3gl_test.exe          # needs a GL 4.6 GPU; writes PNGs to the working dir
build\tests\Release\fsr3gl_test.exe --perf   # also prints GPU timings (close other GPU users first)
```

CMake options: `FSR3GL_BUILD_TESTS` (ON). As a sub-project:

```cmake
set(FSR3GL_BUILD_TESTS OFF CACHE BOOL "" FORCE)
add_subdirectory(path/to/fsr3-opengl fsr3gl)
target_link_libraries(my_viewer PRIVATE fsr3gl)   # include <fsr3gl/fsr3gl.h>
```

Shader sources are embedded into the library at build time (`cmake/EmbedFiles.cmake`); nothing is
loaded from disk at runtime.

## API overview

Everything is in [`include/fsr3gl/fsr3gl.h`](include/fsr3gl/fsr3gl.h).

```cpp
#include <fsr3gl/fsr3gl.h>

// once (GL context current; synchronous GL calls allowed here)
fsr3gl::ContextDesc cd;
cd.maxRenderWidth  = 2560; cd.maxRenderHeight = 1440;   // largest render size you will ever use
cd.displayWidth    = 2560; cd.displayHeight   = 1440;   // output size
cd.flags = fsr3gl::CONTEXT_HDR_COLOR | fsr3gl::CONTEXT_DEPTH_INVERTED;  // match your pipeline
cd.outputFormat = GL_RGBA16F;
cd.getProcAddress = [](const char* n) -> void* { return my_get_proc_address(n); };
cd.textureUnitBase = 16;   // optional: keep the library off units the host caches
fsr3gl::Context* fsr = nullptr;
fsr3gl::createContext(cd, &fsr);

// render resolution for a quality mode, and the jitter for this frame
uint32_t rw, rh;
fsr3gl::getRenderResolution(fsr3gl::QualityMode::Quality, 2560, 1440, &rw, &rh);
int32_t phases = fsr3gl::getJitterPhaseCount(rw, 2560);
float jx, jy;
fsr3gl::getJitterOffset(frameIndex, phases, &jx, &jy);
// ... render the scene at rw x rh with the projection jittered by (jx, jy) pixels ...

// per frame
fsr3gl::UpscaleDesc ud;
ud.color = { colorTex, texW, texH };      // jittered HDR colour, RGBA16F
ud.depth = { depthTex, texW, texH };      // device depth
ud.motionVectors = { mvTex, texW, texH }; // RG16F, see below
ud.output = { outTex, 2560, 1440 };       // RGBA16F, written with imageStore
ud.renderWidth = rw; ud.renderHeight = rh;  // may change every frame (<= max)
ud.jitterX = jx; ud.jitterY = jy;
ud.cameraNear = nearPlane; ud.cameraFar = farPlane; ud.cameraFovAngleVertical = fovYRadians;
ud.frameTimeDeltaMs = dtMs;
ud.enableSharpening = true; ud.sharpness = 0.3f;
ud.reset = cameraCut;
fsr3gl::dispatchUpscale(fsr, ud);
// GL state: see "GL state the library touches" below.

fsr3gl::destroyContext(fsr);
```

Other entry points: `resizeContext` (display size or maximum render size changed; recreates
resources, resets history), `setTunable` (FSR 3.1 configure keys), `getUpscaleRatio`.
Quality ratios: NativeAA 1.0, Quality 1.5, Balanced 1.7, Performance 2.0, UltraPerformance 3.0.
Any render size up to the maximum can be dispatched any frame (dynamic resolution); the jitter
phase count adapts gradually like the SDK does.

### Frame interpolation

Create the context with `CONTEXT_ENABLE_FRAME_INTERPOLATION`, then per *real* frame N:

```cpp
fsr3gl::FrameGenPrepareDesc pd;          // after rendering N (can be right after dispatchUpscale)
pd.depth = ud.depth; pd.motionVectors = ud.motionVectors;
pd.renderWidth = rw; pd.renderHeight = rh; pd.jitterX = jx; pd.jitterY = jy;
pd.cameraNear = ...; pd.cameraFar = ...; pd.cameraFovAngleVertical = ...;
pd.frameID = N;                          // +1 per real frame
fsr3gl::dispatchFrameGenPrepare(fsr, pd);

fsr3gl::InterpolateDesc id;              // when frame N's display-res colour (without UI) is final
id.currentColor = { hudlessTex, 2560, 1440 };
id.currentColorWithUi = { finalTex, 2560, 1440 };   // optional, see DESIGN_FRAME_PACING.md
id.output = { interpTex, 2560, 1440 };   // receives the frame halfway between N-1 and N
id.renderWidth = rw; id.renderHeight = rh; id.frameID = N;
id.cameraNear = ...; id.cameraFar = ...; id.cameraFovAngleVertical = ...;
id.transferFunction = fsr3gl::TransferFunction::SRGB;   // display-referred [0,1] input
fsr3gl::dispatchInterpolation(fsr, id);
// present interpTex, then finalTex half a frame later (host pacing).
```

The library keeps the previous frame's colour internally; the first call after creation/reset
(or a frameID gap) produces a non-interpolated frame.

## Input conventions

The library works in **GL texture space**: texel (0,0) is the first texel in memory, i.e. the
bottom-left of an image rendered with the default GL conventions. Everything (colour, depth,
motion vectors, masks, output) must use the same orientation; nothing is flipped internally.

### Motion vectors
* `RG16F` or `RG32F`, render resolution (or display resolution with
  `CONTEXT_DISPLAY_RES_MOTION_VECTORS`).
* Value = `(previousUV - currentUV) * (1 / motionVectorScale)`, in GL UV units (0..1 across the
  texture, +y up). In other words, with `motionVectorScale = {1,1}` a texel stores
  `uvInPreviousFrame - uvInCurrentFrame` for the surface it shows. If your buffer stores
  `current - previous`, pass `{-1,-1}`; if it stores NDC deltas (`prevNdc - currNdc`), pass
  `{0.5, 0.5}`; pixel deltas: `{1/width, 1/height}`.
* Motion vectors must **not** contain the jitter (computed from unjittered current/previous
  positions), unless `CONTEXT_MOTION_VECTORS_JITTERED` is set, in which case the library cancels
  the jitter delta (upscaler only; see NOTES.md for frame interpolation).
* Pixels without a vector (sky) must contain the camera-motion vector, not 0, or they will be
  treated as static.

### Jitter
* `jitterX/Y` are in **render pixels**, in [-0.5, 0.5], as returned by `getJitterOffset()`
  (Halton 2,3; never (0,0)).
* Apply it as a post-projection translation of `(+2*jitterX/renderWidth, +2*jitterY/renderHeight)`
  in NDC, i.e. `P' = T * P` with `T = translate(2*jx/w, 2*jy/h, 0)` — note the **positive y**,
  unlike the D3D sample code (`-2*jy/h`), because in GL both NDC y and texture y point up.
  For a standard GL perspective matrix (column-major, `P[2][3] = -1`) `T * P` is the same as
  `P[2][0] -= 2*jx/w; P[2][1] -= 2*jy/h` (the minus comes from `w_clip = -z_eye`).
* A texel at `(x,y)` then shows the scene at `(x + 0.5 - jitterX, y + 0.5 - jitterY)`.

### Depth
* Window-space depth in [0,1] (what the depth buffer contains with `glDepthRange(0,1)`), any
  format the texture unit can sample (`GL_DEPTH_COMPONENT32F/24`, `R32F`, ...). The library binds
  its own sampler object, so a depth texture's compare mode does not matter; for
  `DEPTH24_STENCIL8` keep `GL_DEPTH_STENCIL_TEXTURE_MODE = GL_DEPTH_COMPONENT` (the default).
* Standard GL depth (near = 0, far = 1, `[-1,1]` clip range) gives the same window depth as a
  D3D projection, so no flag is needed.
* Reverse-Z (`CONTEXT_DEPTH_INVERTED`): near = 1, far = 0. For correct view-space depth this
  assumes the `[0,1]` clip convention (`glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE)`), which is
  how reverse-Z is normally done in GL. Reverse-Z with the `[-1,1]` clip range still works
  (ordering is right) but view-space distances are slightly off (disocclusion tuning only).
* `CONTEXT_DEPTH_INFINITE` for an infinite far plane (`cameraFar` is then ignored).
* `cameraNear`/`cameraFar` are plane distances (positive), regardless of the inversion flag.

### Colour, exposure, masks
* `color`: jittered scene colour. With `CONTEXT_HDR_COLOR` it is linear HDR (RGBA16F/R11G11B10F);
  without it, values are expected in [0,1].
* Exposure: either `CONTEXT_AUTO_EXPOSURE`, or a 1x1 texture whose `.r` is the exposure
  multiplier FSR should apply internally (as the SDK), or nothing (= 1.0). `preExposure` is the
  value the colour was already multiplied by (it may change per frame).
* `reactive` (R8/R16F, [0,1]): how much to trust the current frame (alpha-blended particles,
  animated textures) — FSR's reactive mask. `transparencyAndComposition`: FSR's T&C mask.
  Both optional, render resolution.
* `output` must have the internal format given in `ContextDesc::outputFormat` (it is bound as an
  image). Supported: `RGBA16F` (default), `RGBA32F`, `RGBA8`, `RGB10_A2`, `R11F_G11F_B10F`,
  `RGBA16`. For frame interpolation, use an RGBA format with real alpha (`RGBA16F`/`RGBA8`):
  the inpainting pyramid uses the output's alpha as weights.
* Only mip level 0 of every input is read; inputs may be larger than the render size (the
  render size is passed explicitly).

## GL requirements

* **OpenGL 4.5** core (DSA, `glClearTexImage`, `glBindTextureUnit`, compute, image load/store,
  SSBOs). Shaders are compiled as GLSL 460 on 4.6 contexts and 450 on 4.5.
* At least **8 image units** starting at `imageUnitBase` and **8 compute image uniforms**
  (the GL minimum; NVIDIA exposes exactly 8), 16 compute texture units starting at
  `textureUnitBase`.
* No extension is required. Optional, detected at `createContext`:
  * `GL_KHR_shader_subgroup` with quad ops in compute — used by the SPD downsamplers (luma
    pyramids, optical flow input pyramid). Fallback: shared-memory reduction
    (`FFX_SPD_NO_WAVE_OPERATIONS`).
  * `GL_KHR_shader_subgroup` arithmetic + ballot + shuffle + quad in compute **and** a subgroup
    size of 32 or 64 — used by the optical flow block search. Fallback: shared-memory reductions
    (Intel's 8/16-wide subgroups always take the fallback, the SDK code assumes 32/64).
  * `GL_KHR_debug` (`glObjectLabel`, `glPushDebugGroup`) with `CONTEXT_DEBUG_GROUPS`.
  * `CONTEXT_DISABLE_SUBGROUP_OPS` forces both fallbacks (useful to work around driver bugs).
* FP16 (`FFX_HALF`) is not used: GL has no portable 16-bit arithmetic types (the SDK's GLSL path
  needs `GL_EXT_shader_explicit_arithmetic_types`, which is Vulkan-only). Everything runs in FP32.

## GL state the library touches

Every `dispatch*()` call (and `createContext`/`resizeContext`) may change, and on return leaves:

| State | After the call |
|---|---|
| Current program (`glUseProgram`) | **0** |
| Texture units `[textureUnitBase, textureUnitBase+16)` (only the ones used) | all texture targets **unbound** (`glBindTextureUnit(unit, 0)`), sampler object **0** |
| Image units `[imageUnitBase, imageUnitBase+8)` (only the ones used) | **unbound** (texture 0) |
| Indexed `GL_UNIFORM_BUFFER` bindings `[uniformBufferBindingBase, +2)` | **0**; the generic `GL_UNIFORM_BUFFER` binding is also **0** |
| Indexed `GL_SHADER_STORAGE_BUFFER` binding `storageBufferBindingBase` | **0**; generic `GL_SHADER_STORAGE_BUFFER` binding **0** |
| Program uniforms of the library's own programs | changed (no effect on host programs) |
| `glMemoryBarrier` | issued at the start (host writes -> library) and at the end (library writes -> any later use: texture fetch, image access, framebuffer, texture update, pixel buffer) |

Not touched: `GL_ACTIVE_TEXTURE` (all binds are DSA), framebuffers, viewport, blend/depth/raster
state, VAOs, pixel store state, the bound textures of units outside the ranges above.

The library does not query and restore the previous bindings (that would need `glGet*` in the
frame path). A host that caches GL state (the viewer's `LLTexUnit`/`LLGLSLShader` caches) must
mark the listed state dirty after each call, or pick unit/binding ranges it never caches.

## Synchronisation

GL orders commands, so there is nothing to wait on: render inputs, call `dispatchUpscale`, use the
output. The library inserts the memory barriers needed for its own image/SSBO writes and makes its
output visible to texture fetches, framebuffer reads/blits and copies. If the host writes inputs
with image stores/SSBOs, those are covered by the barrier at the start of each dispatch.

## Repository layout

```
include/fsr3gl/fsr3gl.h        public API
src/                           host logic (context, upscaler, frame interpolation, shader assembly)
src/shaders/                   GL pass entry points + GL callback headers (generated, see tools/)
tools/make_gl_callbacks.py     regenerates src/shaders/*/fsr3gl_*_callbacks.glsl from the SDK
third_party/FidelityFX-SDK/    pinned, unmodified SDK subset (v1.1.4), see PINNED_VERSION.txt
tests/                         WGL test harness
```
