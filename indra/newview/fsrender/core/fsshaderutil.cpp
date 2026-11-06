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

#include "fsrender/core/fsrenderlifecycle.h"
#include "fsdiskthread.h"
#include "hbxxh.h"
#include "lldir.h"
#include "llfile.h"
#include "llviewershadermgr.h"

#include <map>
#include <mutex>
#include <set>
#include <sstream>

namespace
{
    // The text of every file read, by path. The features build their programs on first use, which after a shader
    // reload is in a world frame: reading the files then held that frame for the disk. A reload empties this (the
    // files may have been edited) and reads every file read before again on the disk thread, so the first use after
    // it finds them here.
    std::mutex sTextMutex;
    std::map<std::string, std::string> sTexts;
    std::set<std::string> sPaths;   // every path read, main thread only

    bool read_file(const std::string& path, std::string& out)
    {
        llifstream in(path.c_str());
        if (!in.is_open())
        {
            return false;
        }
        std::stringstream text;
        text << in.rdbuf();
        out = text.str();
        return true;
    }

    void shaders_loaded()
    {
        {
            std::lock_guard<std::mutex> lock(sTextMutex);
            sTexts.clear();
        }
        if (sPaths.empty() || !FSDiskThread::isEnabled())
        {
            return;
        }
        std::vector<std::string> paths(sPaths.begin(), sPaths.end());
        FSDiskThread::post([paths]()
        {
            for (const std::string& path : paths)
            {
                std::string text;
                if (read_file(path, text))
                {
                    std::lock_guard<std::mutex> lock(sTextMutex);
                    sTexts.emplace(path, std::move(text)); // a read on the main thread meanwhile is kept
                }
            }
        });
    }

        LLViewerShaderMgr* mgr = LLViewerShaderMgr::instance();
        const GLchar* text = source.c_str();
}

namespace FSShaderUtil
{
    std::string readShaderFile(const std::string& dir, const std::string& file, const char* feature)
                                                                "class1" + delim + dir + delim + file);
        {
            std::lock_guard<std::mutex> lock(sTextMutex);
            auto found = sTexts.find(path);
            if (found != sTexts.end())
            {
                return found->second;
            }
        }
        std::string text;
        if (!read_file(path, text))
        {
            LL_WARNS("ShaderLoading") << feature << ": can't open " << path << LL_ENDL;
            return std::string();
        }
        sPaths.insert(path);
        std::lock_guard<std::mutex> lock(sTextMutex);
        sTexts[path] = text;
        return text;
    }

    GLuint buildComputeProgram(const std::string& source, const char* feature, const std::string& what,
                               const char* fallback)
    {
        LLGLSLShader cached;
        {
        }
        {
        }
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
        {
            mgr->saveCachedProgramBinary(&cached);
            cached.mProgramObject = 0; // the caller owns it
        }
        return program;
    }
}
