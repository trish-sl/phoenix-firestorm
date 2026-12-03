# Third-party notices

fsr3gl contains, and embeds into the built library, code from the following project.

## AMD FidelityFX SDK

* Source: https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK
* Version: tag `v1.1.4`, commit `c6efa6bf7f2027b3ec94f28578bb5965eabb9e55`
* Location in this repository: `third_party/FidelityFX-SDK/` (unmodified subset, see
  `third_party/FidelityFX-SDK/PINNED_VERSION.txt`)

Used as follows:

| Use | Files |
|---|---|
| GPU shader code, embedded verbatim and compiled at runtime | `sdk/include/FidelityFX/gpu/ffx_*.h`, `fsr3upscaler/*`, `spd/ffx_spd.h`, `fsr1/ffx_fsr1.h`, `opticalflow/*`, `frameinterpolation/*` (list in `CMakeLists.txt`, `FSR3GL_SDK_SHADER_FILES`) |
| CPU helpers compiled from the SDK headers (`ffxSpdSetup`, `FsrRcasCon`) | `src/ffx_cpu_helpers.cpp` |
| Derived works (modified copies, each file says so in its header) | `src/shaders/*/fsr3gl_*_callbacks.glsl` (generated from the SDK `*_callbacks_glsl.h` by `tools/make_gl_callbacks.py`), `src/shaders/{upscaler,opticalflow,frameinterpolation}/*.comp` (from the SDK's Vulkan `*_pass.glsl` entry points) |
| Host logic ported to OpenGL (structure, constants, resource formats, pass order) | `src/upscaler.cpp` (from `ffx_fsr3upscaler.cpp`), `src/frame_interpolation.cpp` (from `ffx_opticalflow.cpp`, `ffx_frameinterpolation.cpp`), helpers in `src/fsr3gl.cpp` (quality ratios, jitter sequence) |

Runtime source fix-ups applied to unmodified SDK headers while assembling shaders are listed in
`src/shader_library.cpp` (`kFixups`, `kRenames`).

Licence (MIT), from `third_party/FidelityFX-SDK/LICENSE.txt`:

```
This file is part of the FidelityFX SDK.

Copyright (C) 2024 Advanced Micro Devices, Inc.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files(the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions :

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

Because the shader sources are compiled into `fsr3gl.lib`, any binary that links fsr3gl
(e.g. the viewer) includes AMD's code and must reproduce this notice (for example in the viewer's
third-party licence list / about box).

The documentation copied under `third_party/FidelityFX-SDK/docs/techniques/` refers to images
that are not included in this subset.
