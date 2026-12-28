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

#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <string_view>

#include "util/strings.hpp"

// A base dir like XDG_CONFIG_HOME, used when absolute even if customfetch has yet to create it
static Result<fs::path> get_known_dir(const char* xdg, const char* backup)
{
    const char* dir = std::getenv(xdg);
    if (dir != nullptr && fs::path(dir).is_absolute())
        return Ok(fs::path(dir));

    return Ok(TRY_GET(get_home_dir()) / backup);
}

std::string expand_var(std::string ret)
{
    if (ret.empty())
        return ret;

    if (ret.front() == '~' && (ret.size() == 1 || ret[1] == '/'))
    {
        const Result<fs::path>& home = get_home_dir();
        if (home.ok())
            ret.replace(0, 1, home.get().string());
    }

    if (ret.find('$') == std::string::npos)
        return ret;

    const auto is_name_char = [](const char c) { return std::isalnum(static_cast<unsigned char>(c)) || c == '_'; };

    std::string out;
    out.reserve(ret.size());
    for (size_t i = 0; i < ret.size(); ++i)
    {
        if (ret[i] != '$' || i + 1 == ret.size())
        {
            out += ret[i];
            continue;
        }

        // ${NAME} or $NAME, where NAME doesn't start with a digit
        const size_t dollar = i;
        std::string  name;
        if (ret[i + 1] == '{')
        {
            const size_t close = ret.find('}', i + 2);
            if (close == std::string::npos)
            {
                // No closing brace, so the '$' is literal and the rest is read again
                out += '$';
                continue;
            }
            name = ret.substr(i + 2, close - i - 2);
            i    = close;
        }
        else
        {
            size_t end = i + 1;
            while (end < ret.size() && is_name_char(ret[end]))
                ++end;
            name = ret.substr(i + 1, end - i - 1);
            i    = end - 1;
        }

        const char* value =
            (name.empty() || std::isdigit(static_cast<unsigned char>(name[0]))) ? nullptr : std::getenv(name.c_str());

        // Unset variables stay as they are, so a literal '$' survives
        if (value)
            out += value;
        else
            out.append(ret, dollar, i + 1 - dollar);
    }

    return out;
}

std::string get_relative_path(const std::string_view relative_path, const char* env, const long long mode)
{
    const char* c_env = std::getenv(env);
    // The XDG spec's default. A TTY or an SSH session may not set it
    if ((!c_env || !*c_env) && std::strcmp(env, "XDG_DATA_DIRS") == 0)
        c_env = "/usr/local/share:/usr/share";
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
        full_path += relative_path;
        if ((stat(full_path.c_str(), &sb) == 0) && sb.st_mode & mode)
            return full_path;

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

Result<fs::path> get_home_dir()
{
    if (const char* home = std::getenv("HOME"))
        return Ok(fs::path(home));

    // getpwuid() would overwrite the entry that the modules read on other threads
    struct passwd          pw;
    struct passwd*         found = nullptr;
    std::array<char, 4096> buf;
    if (getpwuid_r(getuid(), &pw, buf.data(), buf.size(), &found) == 0 && found && found->pw_dir)
        return Ok(fs::path(found->pw_dir));

    return Err("Failed to find the home directory, set $HOME to it");
}

Result<fs::path> get_home_config_dir()
{
    return get_known_dir("XDG_CONFIG_HOME", ".config");
}

Result<fs::path> get_home_cache_dir()
{
    return get_known_dir("XDG_CACHE_HOME", ".cache");
}

Result<fs::path> get_config_dir()
{
    return Ok(TRY_GET(get_home_config_dir()) / "customfetch");
}

Result<fs::path> get_cache_dir()
{
    return Ok(TRY_GET(get_home_cache_dir()) / "customfetch");
}
