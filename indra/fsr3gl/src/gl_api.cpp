// fsr3-opengl - GL function table loader.
#include "gl_api.h"

namespace fsr3gl { namespace gl {

bool Api::load(void* (*getProcAddress)(const char*), const char** missing)
{
    if (missing)
        *missing = nullptr;
    if (!getProcAddress)
        return false;

    bool ok = true;
#define FSR3GL_LOAD_REQUIRED(ret, name, params)                                            \
    name = reinterpret_cast<PFN_##name>(getProcAddress("gl" #name));                       \
    if (!name && ok) { ok = false; if (missing) *missing = "gl" #name; }
#define FSR3GL_LOAD_OPTIONAL(ret, name, params)                                            \
    name = reinterpret_cast<PFN_##name>(getProcAddress("gl" #name));

    FSR3GL_GL_REQUIRED_FUNCTIONS(FSR3GL_LOAD_REQUIRED)
    FSR3GL_GL_OPTIONAL_FUNCTIONS(FSR3GL_LOAD_OPTIONAL)

#undef FSR3GL_LOAD_REQUIRED
#undef FSR3GL_LOAD_OPTIONAL
    return ok;
}

} }
