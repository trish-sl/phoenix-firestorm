// fsr3-opengl - access to shader sources embedded at build time (cmake/EmbedFiles.cmake).
#pragma once

#include <cstddef>

namespace fsr3gl { namespace detail {

struct EmbeddedFile
{
    const char* key;    // include path, e.g. "fsr3upscaler/ffx_fsr3upscaler_common.h"
    const char* data;   // file bytes, NUL terminated
    size_t      size;   // byte count without the terminator
};

const EmbeddedFile* embeddedFiles(size_t* count);

} }
