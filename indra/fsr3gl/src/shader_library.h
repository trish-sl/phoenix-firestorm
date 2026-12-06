// fsr3-opengl - shader source assembly (embedded files + #include resolution), compilation and
// program introspection. Only used at context creation (synchronous GL calls are fine there).
#pragma once

#include "gl_api.h"

#include <string>
#include <vector>

namespace fsr3gl { namespace detail {

class Logger;

// What a linked compute program expects to be bound, read back from the program (not from our
// own tables) so the shader files stay the single source of truth for binding numbers.
struct ProgramInfo
{
    struct Binding
    {
        std::string name;    // GLSL uniform / block name
        gl::GLenum  type;    // GL_SAMPLER_2D, GL_IMAGE_2D, ... (0 for blocks)
        gl::GLuint  unit;    // texture unit, image unit or buffer binding point
    };

    gl::GLuint program = 0;
    std::string label;
    std::vector<Binding> samplers;   // combined samplers -> texture units
    std::vector<Binding> images;     // images -> image units
    std::vector<Binding> uniformBlocks;
    std::vector<Binding> storageBlocks;
};

struct ShaderBuildOptions
{
    std::vector<std::string> defines;      // "NAME VALUE" or "NAME"
    std::vector<std::string> extensions;   // full "#extension ..." lines
    std::vector<std::string> includeDirs;  // extra include search directories (embedded keys)
};

class ShaderLibrary
{
public:
    ShaderLibrary(const gl::Api& api, Logger& log) : m_gl(api), m_log(log) {}

    // Builds the complete GLSL source for an embedded entry file (e.g. "upscaler/accumulate.comp").
    bool assemble(const std::string& entryKey, const ShaderBuildOptions& options,
                  std::string* source, std::vector<std::string>* sourceStrings) const;

    // Compiles + links + introspects. Returns false and logs the driver output on failure.
    bool buildCompute(const std::string& label, const std::string& entryKey,
                      const ShaderBuildOptions& options, ProgramInfo* out) const;

    void destroy(ProgramInfo* program) const;

    // 460 on GL 4.6 contexts, 450 on GL 4.5 (all shaders are written to work with both).
    void setGlslVersion(int version) { m_glslVersion = version; }

private:
    bool appendFile(const std::string& key, const ShaderBuildOptions& options, std::string* out,
                    std::vector<std::string>* sourceStrings, int depth) const;
    void introspect(ProgramInfo* info) const;

    const gl::Api& m_gl;
    Logger&        m_log;
    int            m_glslVersion = 460;
};

} }
