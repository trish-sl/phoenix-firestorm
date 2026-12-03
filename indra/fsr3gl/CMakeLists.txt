cmake_minimum_required(VERSION 3.16)

project(fsr3gl VERSION 0.1.0 LANGUAGES CXX)

# Standalone OpenGL 4.6 port of AMD FidelityFX Super Resolution 3.1 (upscaler + frame interpolation passes).
# Builds a static library `fsr3gl`. No GL library is linked: all GL entry points come from a
# host-supplied loader callback.

option(FSR3GL_BUILD_TESTS "Build the fsr3gl test harness (needs a GL 4.6 capable GPU to run)" ON)

set(FSR3GL_FFX_SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/FidelityFX-SDK" CACHE PATH
    "Pinned FidelityFX SDK subset (v1.1.4)")
set(FSR3GL_FFX_GPU_DIR "${FSR3GL_FFX_SDK_DIR}/sdk/include/FidelityFX/gpu")
set(FSR3GL_SHADER_DIR  "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders")

# ---------------------------------------------------------------------------------------------
# Shader sources embedded into the library (compiled by the GL driver at context creation).
# Keys are the include paths used by the shaders.
# ---------------------------------------------------------------------------------------------
set(FSR3GL_SDK_SHADER_FILES
    ffx_common_types.h
    ffx_core.h
    ffx_core_glsl.h
    ffx_core_gpu_common.h
    ffx_core_gpu_common_half.h
    ffx_core_portability.h
    fsr1/ffx_fsr1.h
    spd/ffx_spd.h
    fsr3upscaler/ffx_fsr3upscaler_accumulate.h
    fsr3upscaler/ffx_fsr3upscaler_common.h
    fsr3upscaler/ffx_fsr3upscaler_debug_view.h
    fsr3upscaler/ffx_fsr3upscaler_luma_instability.h
    fsr3upscaler/ffx_fsr3upscaler_luma_pyramid.h
    fsr3upscaler/ffx_fsr3upscaler_prepare_inputs.h
    fsr3upscaler/ffx_fsr3upscaler_prepare_reactivity.h
    fsr3upscaler/ffx_fsr3upscaler_rcas.h
    fsr3upscaler/ffx_fsr3upscaler_reproject.h
    fsr3upscaler/ffx_fsr3upscaler_resources.h
    fsr3upscaler/ffx_fsr3upscaler_sample.h
    fsr3upscaler/ffx_fsr3upscaler_shading_change.h
    fsr3upscaler/ffx_fsr3upscaler_shading_change_pyramid.h
    fsr3upscaler/ffx_fsr3upscaler_upsample.h
    opticalflow/ffx_opticalflow_common.h
    opticalflow/ffx_opticalflow_compute_luminance_pyramid.h
    opticalflow/ffx_opticalflow_compute_optical_flow_v5.h
    opticalflow/ffx_opticalflow_compute_scd_divergence.h
    opticalflow/ffx_opticalflow_filter_optical_flow_v5.h
    opticalflow/ffx_opticalflow_generate_scd_histogram.h
    opticalflow/ffx_opticalflow_prepare_luma.h
    opticalflow/ffx_opticalflow_resources.h
    opticalflow/ffx_opticalflow_scale_optical_flow_advanced_v5.h
    frameinterpolation/ffx_frameinterpolation.h
    frameinterpolation/ffx_frameinterpolation_common.h
    frameinterpolation/ffx_frameinterpolation_compute_game_vector_field_inpainting_pyramid.h
    frameinterpolation/ffx_frameinterpolation_compute_inpainting_pyramid.h
    frameinterpolation/ffx_frameinterpolation_debug_view.h
    frameinterpolation/ffx_frameinterpolation_disocclusion_mask.h
    frameinterpolation/ffx_frameinterpolation_game_motion_vector_field.h
    frameinterpolation/ffx_frameinterpolation_inpainting.h
    frameinterpolation/ffx_frameinterpolation_optical_flow_vector_field.h
    frameinterpolation/ffx_frameinterpolation_reconstruct_dilated_velocity_and_previous_depth.h
    frameinterpolation/ffx_frameinterpolation_reconstruct_previous_depth.h
    frameinterpolation/ffx_frameinterpolation_resources.h
    frameinterpolation/ffx_frameinterpolation_setup.h
)

file(GLOB_RECURSE FSR3GL_OWN_SHADER_FILES RELATIVE "${FSR3GL_SHADER_DIR}" CONFIGURE_DEPENDS
    "${FSR3GL_SHADER_DIR}/*.glsl" "${FSR3GL_SHADER_DIR}/*.comp")

set(FSR3GL_OWN_SHADER_FILES_ABS ${FSR3GL_OWN_SHADER_FILES})
list(TRANSFORM FSR3GL_OWN_SHADER_FILES_ABS PREPEND "${FSR3GL_SHADER_DIR}/")

set(_manifest "${CMAKE_CURRENT_BINARY_DIR}/fsr3gl_shader_manifest.txt")
set(_manifest_content "")
set(_shader_deps "")
foreach(_f IN LISTS FSR3GL_SDK_SHADER_FILES)
    string(APPEND _manifest_content "${_f}|${FSR3GL_FFX_GPU_DIR}/${_f}\n")
    list(APPEND _shader_deps "${FSR3GL_FFX_GPU_DIR}/${_f}")
endforeach()
foreach(_f IN LISTS FSR3GL_OWN_SHADER_FILES)
    string(APPEND _manifest_content "${_f}|${FSR3GL_SHADER_DIR}/${_f}\n")
    list(APPEND _shader_deps "${FSR3GL_SHADER_DIR}/${_f}")
endforeach()
file(CONFIGURE OUTPUT "${_manifest}" CONTENT "${_manifest_content}")

set(_embedded_cpp "${CMAKE_CURRENT_BINARY_DIR}/fsr3gl_embedded_shaders.cpp")
add_custom_command(
    OUTPUT "${_embedded_cpp}"
    COMMAND "${CMAKE_COMMAND}" -DOUTPUT=${_embedded_cpp} -DMANIFEST=${_manifest}
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedFiles.cmake"
    DEPENDS ${_shader_deps} "${_manifest}" "${CMAKE_CURRENT_SOURCE_DIR}/cmake/EmbedFiles.cmake"
    COMMENT "Embedding fsr3gl shader sources"
    VERBATIM)

# ---------------------------------------------------------------------------------------------
# Library
# ---------------------------------------------------------------------------------------------
add_library(fsr3gl STATIC
    include/fsr3gl/fsr3gl.h
    src/gl_api.h
    src/gl_api.cpp
    src/embedded_files.h
    src/shader_library.h
    src/shader_library.cpp
    src/context.h
    src/context.cpp
    src/upscaler.h
    src/upscaler.cpp
    src/frame_interpolation.h
    src/frame_interpolation.cpp
    src/ffx_cpu_helpers.h
    src/ffx_cpu_helpers.cpp
    src/fsr3gl.cpp
    "${_embedded_cpp}"
    ${FSR3GL_OWN_SHADER_FILES_ABS}
)
target_include_directories(fsr3gl
    PUBLIC  "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src"
            "${FSR3GL_FFX_SDK_DIR}/sdk/include")
target_compile_features(fsr3gl PUBLIC cxx_std_17)
if(MSVC)
    target_compile_options(fsr3gl PRIVATE /W4 /permissive- /wd4201)
    target_compile_definitions(fsr3gl PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
else()
    target_compile_options(fsr3gl PRIVATE -Wall -Wextra)
endif()

source_group("Generated" FILES "${_embedded_cpp}")
source_group(TREE "${FSR3GL_SHADER_DIR}" PREFIX "Shaders" FILES ${FSR3GL_OWN_SHADER_FILES_ABS})
set_source_files_properties(${FSR3GL_OWN_SHADER_FILES_ABS} PROPERTIES HEADER_FILE_ONLY TRUE)

if(FSR3GL_BUILD_TESTS)
    add_subdirectory(tests)
endif()
