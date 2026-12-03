// fsr3-opengl - shader source assembly, compilation and introspection.
#include "shader_library.h"
#include "context.h"
#include "embedded_files.h"

#include <cstring>
#include <map>

namespace fsr3gl { namespace detail {

namespace {

const EmbeddedFile* findEmbedded(const std::string& key)
{
    size_t count = 0;
    const EmbeddedFile* files = embeddedFiles(&count);
    for (size_t i = 0; i < count; ++i)
        if (key == files[i].key)
            return &files[i];
    return nullptr;
}

std::string dirName(const std::string& key)
{
    const size_t slash = key.find_last_of('/');
    return slash == std::string::npos ? std::string() : key.substr(0, slash + 1);
}

// Collapses "a/b/../c" so includes such as "../foo.h" resolve against embedded keys.
std::string normalise(const std::string& path)
{
    std::vector<std::string> parts;
    size_t start = 0;
    while (start <= path.size())
    {
        size_t end = path.find('/', start);
        if (end == std::string::npos)
            end = path.size();
        const std::string part = path.substr(start, end - start);
        if (part == "..")
        {
            if (!parts.empty())
                parts.pop_back();
        }
        else if (!part.empty() && part != ".")
        {
            parts.push_back(part);
        }
        start = end + 1;
    }
    std::string out;
    for (size_t i = 0; i < parts.size(); ++i)
    {
        if (i)
            out += '/';
        out += parts[i];
    }
    return out;
}

// Runtime fix-ups applied to unmodified SDK headers while assembling (keeps third_party pristine).
struct SourceFixup
{
    const char* key;      // embedded file
    const char* line;     // exact (trimmed) line to replace
    const char* replace;  // replacement text (may contain several lines)
    const char* reason;
};
const SourceFixup kFixups[] = {
    // GLSL (unlike C and glslang in Vulkan mode) treats an undefined identifier in #if as an
    // error on strict drivers; ffx_spd.h tests "#if FFX_HALF" right after this #undef.
    { "opticalflow/ffx_opticalflow_compute_luminance_pyramid.h", "#undef FFX_HALF", "#undef FFX_HALF\n#define FFX_HALF 0",
      "undefined macro in #if" },
};

// Identifiers the SDK uses that are reserved words in desktop GLSL (glslang accepts them for
// Vulkan, NVIDIA's GL compiler does not). Renamed as whole tokens in the listed file.
struct TokenRename
{
    const char* key;
    const char* token;
    const char* replacement;
};
const TokenRename kRenames[] = {
    // "packed" is a GLSL layout qualifier keyword; used as a parameter name in UnpackVectorFieldEntries().
    { "frameinterpolation/ffx_frameinterpolation_common.h", "packed", "fsr3gl_packed" },
};

bool isIdentChar(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

void renameToken(std::string* line, const char* token, const char* replacement)
{
    const size_t n = std::strlen(token);
    size_t pos = 0;
    while ((pos = line->find(token, pos)) != std::string::npos)
    {
        const bool startOk = pos == 0 || !isIdentChar((*line)[pos - 1]);
        const bool endOk = pos + n >= line->size() || !isIdentChar((*line)[pos + n]);
        if (startOk && endOk)
        {
            line->replace(pos, n, replacement);
            pos += std::strlen(replacement);
        }
        else
        {
            pos += n;
        }
    }
}

std::string trimmed(const std::string& s)
{
    size_t a = s.find_first_not_of(" \t");
    size_t b = s.find_last_not_of(" \t");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

bool startsWithDirective(const char* line, const char* directive)
{
    while (*line == ' ' || *line == '\t')
        ++line;
    if (*line != '#')
        return false;
    ++line;
    while (*line == ' ' || *line == '\t')
        ++line;
    const size_t n = std::strlen(directive);
    return std::strncmp(line, directive, n) == 0 && (line[n] == ' ' || line[n] == '\t' || line[n] == '\0' || line[n] == '"' || line[n] == '<');
}

} // namespace

bool ShaderLibrary::appendFile(const std::string& key, const ShaderBuildOptions& options, std::string* out,
                               std::vector<std::string>* sourceStrings, int depth) const
{
    if (depth > 32)
    {
        m_log.error("shader include depth exceeded at '%s'", key.c_str());
        return false;
    }
    const EmbeddedFile* file = findEmbedded(key);
    if (!file)
    {
        m_log.error("embedded shader file '%s' not found", key.c_str());
        return false;
    }

    const int stringIndex = static_cast<int>(sourceStrings->size());
    sourceStrings->push_back(key);
    *out += "#line 1 " + std::to_string(stringIndex) + "\n";

    const std::string dir = dirName(key);
    const char* p   = file->data;
    const char* end = file->data + file->size;
    int lineNo = 0;
    std::string line;
    while (p < end)
    {
        const char* nl = static_cast<const char*>(std::memchr(p, '\n', static_cast<size_t>(end - p)));
        const char* lineEnd = nl ? nl : end;
        line.assign(p, lineEnd);
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        p = nl ? nl + 1 : end;
        ++lineNo;

        if (startsWithDirective(line.c_str(), "include"))
        {
            const size_t q0 = line.find('"');
            const size_t q1 = q0 == std::string::npos ? std::string::npos : line.find('"', q0 + 1);
            if (q1 == std::string::npos)
            {
                m_log.error("malformed #include in '%s' line %d", key.c_str(), lineNo);
                return false;
            }
            const std::string name = line.substr(q0 + 1, q1 - q0 - 1);

            std::vector<std::string> candidates;
            candidates.push_back(normalise(dir + name));
            candidates.push_back(normalise(name));
            for (const std::string& inc : options.includeDirs)
                candidates.push_back(normalise(inc + "/" + name));

            std::string resolved;
            for (const std::string& c : candidates)
                if (findEmbedded(c)) { resolved = c; break; }

            if (resolved.empty())
            {
                // Typically an include inside an inactive #if branch (HLSL / CPU headers). Keep a
                // marker; if the branch is active the compiler reports the missing symbols.
                *out += "// fsr3gl: include not embedded: " + name + "\n";
                continue;
            }
            if (!appendFile(resolved, options, out, sourceStrings, depth + 1))
                return false;
            *out += "#line " + std::to_string(lineNo + 1) + " " + std::to_string(stringIndex) + "\n";
            continue;
        }

        // #version / #extension are emitted once at the very top by the library (GL requires
        // #version first, and several drivers reject #extension after code).
        if (startsWithDirective(line.c_str(), "version") || startsWithDirective(line.c_str(), "extension"))
        {
            *out += "// fsr3gl: " + line + "\n";
            continue;
        }

        bool fixed = false;
        for (const SourceFixup& f : kFixups)
        {
            if (key == f.key && trimmed(line) == f.line)
            {
                *out += std::string(f.replace) + "\n";
                *out += "#line " + std::to_string(lineNo + 1) + " " + std::to_string(stringIndex) + "\n";
                fixed = true;
                break;
            }
        }
        if (fixed)
            continue;
        for (const TokenRename& r : kRenames)
            if (key == r.key)
                renameToken(&line, r.token, r.replacement);

        *out += line;
        *out += '\n';
    }
    return true;
}

bool ShaderLibrary::assemble(const std::string& entryKey, const ShaderBuildOptions& options,
                             std::string* source, std::vector<std::string>* sourceStrings) const
{
    source->clear();
    sourceStrings->clear();

    std::string prelude = "#version " + std::to_string(m_glslVersion) + " core\n";
    for (const std::string& ext : options.extensions)
        prelude += ext + "\n";
    for (const std::string& def : options.defines)
        prelude += "#define " + def + "\n";

    *source = prelude;
    return appendFile(entryKey, options, source, sourceStrings, 0);
}

void ShaderLibrary::introspect(ProgramInfo* info) const
{
    using namespace gl;
    const GLuint prog = info->program;
    char name[256];

    GLint count = 0;
    m_gl.GetProgramInterfaceiv(prog, UNIFORM, ACTIVE_RESOURCES, &count);
    for (GLint i = 0; i < count; ++i)
    {
        const GLenum props[2] = { TYPE, LOCATION };
        GLint values[2] = { 0, -1 };
        m_gl.GetProgramResourceiv(prog, UNIFORM, static_cast<GLuint>(i), 2, props, 2, nullptr, values);
        const GLenum type = static_cast<GLenum>(values[0]);
        const bool isSampler = type == SAMPLER_2D || type == INT_SAMPLER_2D || type == UNSIGNED_INT_SAMPLER_2D;
        const bool isImage   = type == IMAGE_2D || type == INT_IMAGE_2D || type == UNSIGNED_INT_IMAGE_2D;
        if (!isSampler && !isImage)
            continue;
        GLsizei len = 0;
        m_gl.GetProgramResourceName(prog, UNIFORM, static_cast<GLuint>(i), sizeof(name), &len, name);
        GLint unit = 0;
        if (values[1] >= 0)
            m_gl.GetUniformiv(prog, values[1], &unit);
        ProgramInfo::Binding b{ std::string(name, static_cast<size_t>(len)), type, static_cast<GLuint>(unit) };
        (isSampler ? info->samplers : info->images).push_back(b);
    }

    const GLenum blockInterfaces[2] = { UNIFORM_BLOCK, SHADER_STORAGE_BLOCK };
    for (int k = 0; k < 2; ++k)
    {
        count = 0;
        m_gl.GetProgramInterfaceiv(prog, blockInterfaces[k], ACTIVE_RESOURCES, &count);
        for (GLint i = 0; i < count; ++i)
        {
            const GLenum prop = BUFFER_BINDING;
            GLint binding = 0;
            m_gl.GetProgramResourceiv(prog, blockInterfaces[k], static_cast<GLuint>(i), 1, &prop, 1, nullptr, &binding);
            GLsizei len = 0;
            m_gl.GetProgramResourceName(prog, blockInterfaces[k], static_cast<GLuint>(i), sizeof(name), &len, name);
            ProgramInfo::Binding b{ std::string(name, static_cast<size_t>(len)), 0, static_cast<GLuint>(binding) };
            (k == 0 ? info->uniformBlocks : info->storageBlocks).push_back(b);
        }
    }
}

bool ShaderLibrary::buildCompute(const std::string& label, const std::string& entryKey,
                                 const ShaderBuildOptions& options, ProgramInfo* out) const
{
    using namespace gl;
    std::string source;
    std::vector<std::string> strings;
    if (!assemble(entryKey, options, &source, &strings))
        return false;

    const GLuint shader = m_gl.CreateShader(COMPUTE_SHADER);
    const GLchar* src = source.c_str();
    const GLint srcLen = static_cast<GLint>(source.size());
    m_gl.ShaderSource(shader, 1, &src, &srcLen);
    m_gl.CompileShader(shader);

    GLint ok = 0;
    m_gl.GetShaderiv(shader, COMPILE_STATUS, &ok);
    if (!ok)
    {
        GLint logLen = 0;
        m_gl.GetShaderiv(shader, INFO_LOG_LENGTH, &logLen);
        std::string log(static_cast<size_t>(logLen > 1 ? logLen : 1), '\0');
        m_gl.GetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, &log[0]);
        std::string map;
        for (size_t i = 0; i < strings.size(); ++i)
            map += "  source string " + std::to_string(i) + " = " + strings[i] + "\n";
        m_log.error("compiling '%s' (%s) failed:\n%s\nsource strings:\n%s", label.c_str(), entryKey.c_str(), log.c_str(), map.c_str());
        m_gl.DeleteShader(shader);
        return false;
    }

    const GLuint program = m_gl.CreateProgram();
    m_gl.AttachShader(program, shader);
    m_gl.LinkProgram(program);
    m_gl.DetachShader(program, shader);
    m_gl.DeleteShader(shader);

    m_gl.GetProgramiv(program, LINK_STATUS, &ok);
    if (!ok)
    {
        GLint logLen = 0;
        m_gl.GetProgramiv(program, INFO_LOG_LENGTH, &logLen);
        std::string log(static_cast<size_t>(logLen > 1 ? logLen : 1), '\0');
        m_gl.GetProgramInfoLog(program, static_cast<GLsizei>(log.size()), nullptr, &log[0]);
        m_log.error("linking '%s' failed:\n%s", label.c_str(), log.c_str());
        m_gl.DeleteProgram(program);
        return false;
    }

    *out = ProgramInfo();
    out->program = program;
    out->label = label;
    introspect(out);
    if (m_gl.ObjectLabel)
        m_gl.ObjectLabel(PROGRAM, program, static_cast<GLsizei>(label.size()), label.c_str());
    return true;
}

void ShaderLibrary::destroy(ProgramInfo* program) const
{
    if (program->program)
        m_gl.DeleteProgram(program->program);
    *program = ProgramInfo();
}

} }
