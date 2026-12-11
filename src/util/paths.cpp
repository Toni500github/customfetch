/*
 * Copyright 2025 Toni500git
 *
 * Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
 * following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
 * disclaimer.
 *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the
 * following disclaimer in the documentation and/or other materials provided with the distribution.
 *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote
 * products derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS “AS IS” AND ANY EXPRESS OR IMPLIED WARRANTIES,
 * INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
 * SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
 * SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
 * OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 */

#include "util/paths.hpp"

#include <sys/stat.h>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

#include "i18n.hpp"
#include "util/strings.hpp"

std::string expand_var(std::string ret, bool dont)
{
    if (ret.empty() || dont)
        return ret;

    const char* env;
    if (ret.front() == '~')
    {
        env = std::getenv("HOME");
        if (env == nullptr)
            die(_("FATAL: $HOME enviroment variable is not set (how?)"));

        ret.replace(0, 1, env);  // replace ~ with the $HOME value
    }
    else if (ret.front() == '$')
    {
        ret.erase(0, 1);

        std::string   temp;
        const size_t& pos = ret.find('/');
        if (pos != std::string::npos)
        {
            temp = ret.substr(pos);
            ret.erase(pos);
        }

        env = std::getenv(ret.c_str());
        if (env == nullptr)
            die(_("No such enviroment variable: {}"), ret);

        ret = env;
        ret += temp;
    }

    return ret;
}

std::string get_relative_path(const std::string_view relative_path, const std::string_view env, const long long mode)
{
    const char* c_env = std::getenv(env.data());
    if (!c_env)
        return UNKNOWN;

    struct stat sb;
    std::string full_path;
    full_path.reserve(1024);

    for (const std::string& dir : split(c_env, ':'))
    {
        // -300ns for not creating a string. stonks
        full_path += dir;
        full_path += '/';
        full_path += relative_path.data();
        if ((stat(full_path.c_str(), &sb) == 0) && sb.st_mode & mode)
            return full_path.c_str();

        full_path.clear();
    }

    return UNKNOWN;  // not found
}

std::string which(const std::string_view command)
{
    return get_relative_path(command, "PATH", S_IXUSR);
}

std::string get_data_path(const std::string_view file)
{
    return get_relative_path(file, "XDG_DATA_DIRS", S_IFREG);
}

std::string get_data_dir(const std::string_view dir)
{
    return get_relative_path(dir, "XDG_DATA_DIRS", S_IFDIR);
}

fs::path get_home_config_dir()
{
    const char* dir = std::getenv("XDG_CONFIG_HOME");
    if (dir != NULL && dir[0] != '\0' && fs::exists(dir))
    {
        return fs::path(dir);
    }
    else
    {
        const char* home = std::getenv("HOME");
        if (home == nullptr)
            die(_("Failed to find $HOME, set it to your home directory!"));

        return fs::path(home) / ".config";
    }
}

fs::path get_config_dir()
{
    return get_home_config_dir() / "customfetch";
}

fs::path get_home_cache_dir()
{
    const char* dir = std::getenv("XDG_CACHE_HOME");
    if (dir != NULL && dir[0] != '\0' && fs::exists(dir))
    {
        return fs::path(dir);
    }
    else
    {
        const char* home = std::getenv("HOME");
        if (home == nullptr)
            die(_("Failed to find $HOME, set it to your home directory!"));

        return fs::path(home) / ".cache";
    }
}

fs::path get_cache_dir()
{
    return get_home_cache_dir() / "customfetch";
}
