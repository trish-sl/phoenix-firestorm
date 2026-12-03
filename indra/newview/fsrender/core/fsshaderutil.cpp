/**
 * @file fsshaderutil.cpp
 * @brief Raw GL compute programs: reading their source and building them (see fsshaderutil.h).
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
#include "llviewerprecompiledheaders.h"

#include "fsrender/core/fsshaderutil.h"

#include "lldir.h"
#include "llfile.h"

#include <sstream>

        llifstream in(path.c_str());
        if (!in.is_open())
        {
        }
        std::stringstream text;
        text << in.rdbuf();
        const GLchar* text = source.c_str();
namespace FSShaderUtil
{
    std::string readShaderFile(const std::string& dir, const std::string& file, const char* feature)
                                                                "class1" + delim + dir + delim + file);
        {
            LL_WARNS("ShaderLoading") << feature << ": can't open " << path << LL_ENDL;
            return std::string();
        }
    }

    GLuint buildComputeProgram(const std::string& source, const char* feature, const std::string& what,
                               const char* fallback)
    {
        }
            LL_WARNS("ShaderLoading") << feature << ": " << what << " failed to compile"
                                      << (fallback ? std::string(", ") + fallback : std::string()) << ": " << log << LL_ENDL;
            glDeleteShader(shader);
            glDeleteProgram(program);
            return 0;
        }
            LL_WARNS("ShaderLoading") << feature << ": " << what << " failed to link"
                                      << (fallback ? std::string(", ") + fallback : std::string()) << ": " << log << LL_ENDL;
            glDeleteProgram(program);
            return 0;
        }
        return program;
    }
}
