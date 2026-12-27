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

#include <unistd.h>

#include <climits>
#include <cstdlib>
#include <string>

#include "core_modules.hh"
#include "fmt/format.h"
#include "tiny-process-library/process.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

using namespace TinyProcessLib;

MODFUNC(user_shell_path)
{
    char buf[PATH_MAX];
    if (!realpath(fmt::format("/proc/{}/exe", getppid()).c_str(), buf))
        return Err("the shell's executable couldn't be resolved");
    return Ok(buf);
}

MODFUNC(user_shell_name)
{
    const std::string& path = TRY_GET(user_shell_path(cb_info));
    return Ok(path.substr(path.rfind('/') + 1));
}

MODFUNC(user_shell_version)
{
    const std::string& shell_name = TRY_GET(user_shell_name(cb_info));
    std::string        ret;

    if (shell_name == "nu")
        Process("nu -c \"version | get version\"", "", [&](const char* bytes, size_t n) { ret.append(bytes, n); });
    else
        Process(fmt::format("{} -c 'echo \"${}_VERSION\"'", shell_name, str_toupper(shell_name.data())),
                "",
                [&](const char* bytes, size_t n) { ret.append(bytes, n); });

    strip(ret);
    if (ret.empty())
        return Err("{} printed no version", shell_name);
    return Ok(ret);
}

MODFUNC(user_name)
{
    return Ok(g_core_state.pwd->pw_name);
}

MODFUNC(user_term_name)
{
    return Ok("Termux");
}

MODFUNC(user_term_name_full)
{
    return user_term_name(cb_info);
}

MODFUNC(user_term_version)
{
    const char* version = getenv("TERMUX_VERSION");
    if (!version)
        return Err("no $TERMUX_VERSION");
    return Ok(version);
}

MODFUNC(user_wm_name)
{
    return Err("no WM on Android");
}

MODFUNC(user_wm_name_full)
{
    return Err("no WM on Android");
}

MODFUNC(user_wm_version)
{
    return Err("no WM on Android");
}

MODFUNC(user_de_name)
{
    return Err("no DE on Android");
}

MODFUNC(user_de_name_full)
{
    return Err("no DE on Android");
}

MODFUNC(user_de_version)
{
    return Err("no DE on Android");
}
