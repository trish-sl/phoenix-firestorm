/**
 * @file fsshaderutil.cpp
 * @brief Raw GL compute programs: reading their source and building them (see fsshaderutil.h).
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026, The Phoenix Firestorm Project, Inc.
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
 * The Phoenix Firestorm Project, Inc., 1831 Oakwood Drive, Fairmont, Minnesota 56031-3225 USA
 * http://www.firestormviewer.org
 * $/LicenseInfo$
 */

#include "llviewerprecompiledheaders.h"

#include "fsrender/core/fsshaderutil.h"

#include "lldir.h"
#include "llfile.h"

#include <sstream>

namespace FSShaderUtil
{
    std::string readShaderFile(const std::string& dir, const std::string& file, const char* feature)
    {
        const std::string& delim = gDirUtilp->getDirDelimiter();
        const std::string path = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "shaders",
                                                                "class1" + delim + dir + delim + file);
        llifstream in(path.c_str());
        if (!in.is_open())
        {
            LL_WARNS("ShaderLoading") << feature << ": can't open " << path << LL_ENDL;
            return std::string();
        }
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    GLuint buildComputeProgram(const std::string& source, const char* feature, const std::string& what,
                               const char* fallback)
    {
        const GLchar* text = source.c_str();
        GLuint shader = glCreateShader(GL_COMPUTE_SHADER);
        if (!shader)
        {
            return 0;
        }
        glShaderSource(shader, 1, &text, nullptr);
        glCompileShader(shader);
        GLint ok = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (ok != GL_TRUE)
        {
            GLchar log[2048] = {};
            glGetShaderInfoLog(shader, sizeof(log) - 1, nullptr, log);
            LL_WARNS("ShaderLoading") << feature << ": " << what << " failed to compile"
                                      << (fallback ? std::string(", ") + fallback : std::string()) << ": " << log << LL_ENDL;
            glDeleteShader(shader);
            return 0;
        }
        GLuint program = glCreateProgram();
        glAttachShader(program, shader);
        glLinkProgram(program);
        glDeleteShader(shader);     // goes with the program
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (ok != GL_TRUE)
        {
            GLchar log[2048] = {};
            glGetProgramInfoLog(program, sizeof(log) - 1, nullptr, log);
            LL_WARNS("ShaderLoading") << feature << ": " << what << " failed to link"
                                      << (fallback ? std::string(", ") + fallback : std::string()) << ": " << log << LL_ENDL;
            glDeleteProgram(program);
            return 0;
        }
        return program;
    }
}
