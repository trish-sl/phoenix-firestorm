#!/usr/bin/env sh
# Re-copies the pinned FidelityFX SDK subset from a local checkout of the SDK.
#   usage: third_party/update_fidelityfx_sdk.sh /path/to/FidelityFX-SDK
# Afterwards update PINNED_VERSION.txt (tag + commit) and port shader/host changes (see that file).
set -e
SRC="$1"
DST="$(cd "$(dirname "$0")" && pwd)/FidelityFX-SDK"
[ -d "$SRC/sdk" ] || { echo "not an SDK checkout: $SRC"; exit 1; }
rm -rf "$DST/sdk" "$DST/docs"
cd "$SRC"
for p in LICENSE.txt sdk/LICENSE.txt \
  sdk/include/FidelityFX/gpu/ffx_common_types.h sdk/include/FidelityFX/gpu/ffx_core.h sdk/include/FidelityFX/gpu/ffx_core_cpu.h \
  sdk/include/FidelityFX/gpu/ffx_core_glsl.h sdk/include/FidelityFX/gpu/ffx_core_hlsl.h sdk/include/FidelityFX/gpu/ffx_core_gpu_common.h \
  sdk/include/FidelityFX/gpu/ffx_core_gpu_common_half.h sdk/include/FidelityFX/gpu/ffx_core_portability.h \
  sdk/include/FidelityFX/gpu/fsr3upscaler sdk/include/FidelityFX/gpu/spd sdk/include/FidelityFX/gpu/fsr1 \
  sdk/include/FidelityFX/gpu/opticalflow sdk/include/FidelityFX/gpu/frameinterpolation sdk/include/FidelityFX/gpu/fsr3 \
  sdk/include/FidelityFX/host/ffx_types.h sdk/include/FidelityFX/host/ffx_error.h sdk/include/FidelityFX/host/ffx_util.h \
  sdk/include/FidelityFX/host/ffx_interface.h sdk/include/FidelityFX/host/ffx_assert.h sdk/include/FidelityFX/host/ffx_message.h \
  sdk/include/FidelityFX/host/ffx_fsr3upscaler.h sdk/include/FidelityFX/host/ffx_opticalflow.h \
  sdk/include/FidelityFX/host/ffx_frameinterpolation.h sdk/include/FidelityFX/host/ffx_fsr3.h \
  sdk/src/components/fsr3upscaler sdk/src/components/opticalflow sdk/src/components/frameinterpolation sdk/src/components/fsr3 \
  sdk/src/backends/vk/shaders/fsr3upscaler sdk/src/backends/vk/shaders/opticalflow sdk/src/backends/vk/shaders/frameinterpolation \
  docs/techniques/super-resolution-upscaler.md docs/techniques/frame-interpolation.md docs/techniques/optical-flow.md \
  docs/techniques/super-resolution-interpolation.md; do
  mkdir -p "$DST/$(dirname "$p")"
  cp -r "$p" "$DST/$p"
done
echo "copied; now update $DST/PINNED_VERSION.txt"
