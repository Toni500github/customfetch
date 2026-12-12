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

#include "platform.hpp"
#if CF_LINUX || CF_MACOS

#  include <unistd.h>

#  include <fstream>

#  include "core_modules.hh"
#  include "fmt/format.h"
#  include "libcufetch/common.hh"
#  include "switch_fnv1a.hpp"
#  include "tiny-process-library/process.hpp"
#  include "util/exec.hpp"
#  include "util/paths.hpp"
#  include "util/shared_object.hpp"
#  include "util/strings.hpp"
#  include "utils/dewm.hh"
#  include "utils/term.hh"

#  if __has_include(<sys/socket.h>) && __has_include(<wayland-client.h>)
#    include <sys/socket.h>
#    include <wayland-client.h>
#  endif

using namespace TinyProcessLib;

static std::string get_term_name_env(bool get_default = false)
{
    if (getenv("SSH_TTY") != NULL)
        return getenv("SSH_TTY");

    if (getenv("KITTY_PID") != NULL || getenv("KITTY_INSTALLATION_DIR") != NULL || getenv("KITTY_PUBLIC_KEY") != NULL ||
        getenv("KITTY_WINDOW_ID") != NULL)
        return "kitty";

    if (getenv("ALACRITTY_SOCKET") != NULL || getenv("ALACRITTY_LOG") != NULL || getenv("ALACRITTY_WINDOW_ID") != NULL)
        return "alacritty";

    if (getenv("TERMUX_VERSION") != NULL || getenv("TERMUX_MAIN_PACKAGE_FORMAT") != NULL)
        return "com.termux";

    if (getenv("KONSOLE_VERSION") != NULL)
        return "konsole";

    if (getenv("GNOME_TERMINAL_SCREEN") != NULL || getenv("GNOME_TERMINAL_SERVICE") != NULL)
        return "gnome-terminal";

    if (get_default)
    {
        char* env = getenv("TERM_PROGRAM");
        if (env != NULL)
        {
            if (has_start(env, "Apple"))
                return "Apple Terminal";

            return env;
        }

        env = getenv("TERM");
        if (env != NULL)
            return env;
    }

    return UNKNOWN;
}

MODFUNC(user_name)
{
    return Ok(g_pwd->pw_name);
}

MODFUNC(user_shell_path)
{
    return Ok(g_pwd->pw_shell);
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
        Process("nu -c \"version | get version\"", "", [&](const char* bytes, size_t n) { ret.assign(bytes, n); });
    else
        Process(fmt::format("{} -c 'echo \"${}_VERSION\"'", shell_name, str_toupper(shell_name.data())),
                "",
                [&](const char* bytes, size_t n) { ret.assign(bytes, n); });

    strip(ret);
    return Ok(ret);
}

MODFUNC(get_terminal_pid)
{
    // customfetch -> shell -> terminal
    const pid_t   ppid = getppid();
    std::ifstream ppid_f(fmt::format("/proc/{}/status", ppid), std::ios::in);
    std::string   line, term_pid{ "0" };
    while (std::getline(ppid_f, line))
    {
        if (has_start(line, "PPid:"))
        {
            term_pid = line.substr("PPid:"_len);
            strip(term_pid);
            break;
        }
    }
    debug("term_pid = {}", term_pid);

    if (std::stoi(term_pid) < 1)
        return Err("the shell has no parent process");

    return Ok(term_pid);
}

MODFUNC(get_terminal_name)
{
    if (g_term_pid.empty())
        return Ok(get_term_name_env(true));

    std::ifstream f("/proc/" + g_term_pid + "/comm", std::ios::in);
    std::string   term_name;
    if (f.is_open())
        std::getline(f, term_name);
    else
        term_name = get_term_name_env(true);

    return Ok(term_name);
}

MODFUNC(user_term_name)
{
    if (g_is_tty)
        return Ok(g_term_name);

    // st (suckless terminal)
    if (g_term_name == "exe")
        g_term_name = "st";
    // either gnome-console or "gnome-terminal-"
    // I hope this is not super stupid
    else if (has_start(g_term_name, "gnome-console"))
        g_term_name.erase("gnome-console"_len + 1);
    else if (has_start(g_term_name, "gnome-terminal"))
        g_term_name.erase("gnome-terminal"_len + 1);

    const std::string& osname = TRY_GET(os_name(cb_info));
    // let's try to get the real terminal name
    // on NixOS, instead of returning the -wrapped name.
    // tested on gnome-console, kitty, st and alacritty
    // hope now NixOS users will know the terminal they got, along the version if possible
    if (osname.find("NixOS") != osname.npos || (has_ending(g_term_name, "wrapped") && which("nix") != UNKNOWN))
    {
        // /nix/store/sha256string-gnome-console-0.31.0/bin/.kgx-wrapped
        char        buf[PATH_MAX];
        std::string tmp_name = realpath(("/proc/" + g_term_pid + "/exe").c_str(), buf);

        size_t pos;
        if ((pos = tmp_name.find('-')) != std::string::npos)
            tmp_name.erase(0, pos + 1);  // gnome-console-0.31.0/bin/.kgx-wrapped

        if ((pos = tmp_name.find('/')) != std::string::npos)
            tmp_name.erase(pos);  // gnome-console-0.31.0

        if ((pos = tmp_name.rfind('-')) != std::string::npos)
            tmp_name.erase(pos);  // gnome-console  EZ

        g_term_name = tmp_name;
    }

    // sometimes may happen that the terminal name from /comm
    // at the end has some letfover characters from /cmdline
    if (!std::isalnum(g_term_name.back()))
    {
        size_t i = g_term_name.size();
        while (i > 0)
        {
            char ch = g_term_name[i - 1];
            // stop when we find an a num or alpha char
            // example  with "gnome-terminal-"
            if (std::isalnum(static_cast<unsigned char>(ch)))
                break;
            g_term_name.erase(--i, 1);
        }
    }

    return Ok(g_term_name);
}

MODFUNC(user_term_version)
{
    if (g_is_tty)
        return Ok("");

    const std::string& term_name = TRY_GET(user_term_name(cb_info));
    if (term_name.empty())
        return Ok(UNKNOWN);

    bool        remove_term_name = true;
    std::string ret;

    switch (fnv1a32::hash(str_tolower(term_name.data())))
    {
        case "st"_fnv1a32:
            if (fast_detect_st_ver(ret))
                remove_term_name = false;
            break;

        case "konsole"_fnv1a32:
            if (fast_detect_konsole_ver(ret))
                remove_term_name = false;
            break;

        case "xterm"_fnv1a32: get_term_version_exec(term_name, ret, true); break;

        default: get_term_version_exec(term_name, ret);
    }

    debug("get_term_version ret = {}", ret);

    if (ret.empty())
        return Ok(UNKNOWN);

    if (has_start(ret, "# GNOME"))
    {
        if (has_start(ret, "# GNOME Console "))
            ret.erase(0, "# GNOME Console"_len);
        else if (has_start(ret, "# GNOME Terminal "))
            ret.erase(0, "# GNOME Terminal "_len);
        debug("gnome ret = {}", ret);
        remove_term_name = false;
    }
    // Xterm(388)
    else if (term_name == "xterm")
    {
        ret.erase(0, term_name.length() + 1);  // 388)
        ret.pop_back();                        // 388
        return Ok(ret);
    }

    if (remove_term_name)
        ret.erase(0, term_name.length() + 1);

    const size_t pos = ret.find(' ');
    if (pos != std::string::npos)
        ret.erase(pos);
    strip(ret);

    debug("get_term_version ret after = {}", ret);
    return Ok(ret);
}

std::string get_wm_name(std::string& wm_path_exec)
{
    std::string path, proc_name, wm_name;
    const uid_t uid = getuid();

#  if !CF_MACOS
    for (auto const& dir_entry : fs::directory_iterator{ "/proc/" })
    {
        if (!std::isdigit((dir_entry.path().string().at(6))))  // /proc/5
            continue;

        path = dir_entry.path() / "loginuid";
        std::ifstream f_uid(path, std::ios::binary);
        std::string   s_uid;
        std::getline(f_uid, s_uid);
        if (std::stoul(s_uid) != uid)
            continue;

        path = dir_entry.path() / "cmdline";
        std::ifstream f_cmdline(path, std::ios::binary);
        std::getline(f_cmdline, proc_name);

        size_t pos = 0;
        if ((pos = proc_name.find('\0')) != std::string::npos)
            proc_name.erase(pos);

        if ((pos = proc_name.rfind('/')) != std::string::npos)
            proc_name.erase(0, pos + 1);

        debug("WM proc_name = {}", proc_name);

        if ((wm_name = prettify_wm_name(proc_name)).empty())
            continue;

        char buf[PATH_MAX];
        if (realpath((dir_entry.path().string() + "/exe").c_str(), buf))
            wm_path_exec = buf;
        else
            wm_path_exec = UNKNOWN;

        break;
    }
#  endif

    debug("wm_name = {}", wm_name);
    return wm_name;
}

static std::string get_wm_wayland_name(std::string& wm_path_exec)
{
#  if __has_include(<sys/socket.h>) && __has_include(<wayland-client.h>)
    void* handle = LOAD_LIBRARY("libwayland-client.so");
    if (!handle)
        return get_wm_name(wm_path_exec);

    LOAD_LIB_SYMBOL(handle, wl_display*, wl_display_connect, const char* name)
    LOAD_LIB_SYMBOL(handle, void, wl_display_disconnect, wl_display* display)
    LOAD_LIB_SYMBOL(handle, int, wl_display_get_fd, wl_display* display)

    std::string ret;

    struct wl_display* display = wl_display_connect(NULL);

    struct ucred ucred;
    socklen_t    len = sizeof(struct ucred);
    if (getsockopt(wl_display_get_fd(display), SOL_SOCKET, SO_PEERCRED, &ucred, &len) == -1)
        return "";

    std::ifstream f(fmt::format("/proc/{}/comm", ucred.pid), std::ios::in);
    f >> ret;
    wl_display_disconnect(display);

    char buf[PATH_MAX];
    wm_path_exec = realpath(fmt::format("/proc/{}/exe", ucred.pid).c_str(), buf);

    UNLOAD_LIBRARY(handle)

    return prettify_wm_name(ret);
#  else
    return get_wm_name(wm_path_exec);
#  endif
}

MODFUNC(user_wm_name)
{
    if (!g_wm_name)
    {
        if (g_is_tty)
            return Err("no WM in a TTY");

        const char* env = std::getenv("WAYLAND_DISPLAY");
        if (env != nullptr && env[0] != '\0')
            g_wm_name = get_wm_wayland_name(g_wm_path_exec);
        else
            g_wm_name = get_wm_name(g_wm_path_exec);

        if (g_de_name == *g_wm_name)
            g_de_name.clear();
    }

    if (g_wm_name->empty())
        return Err("no known WM found");

    return Ok(*g_wm_name);
}

MODFUNC(user_wm_version)
{
    if (g_is_tty)
        return Err("no WM in a TTY");
    TRY(user_wm_name(cb_info));  // populate g_wm_path_exec if haven't already
    std::string        wm_version;
    const std::string& wm_name = *g_wm_name;
    if (wm_name == "Xfwm4" && get_fast_xfwm4_version(wm_version, g_wm_path_exec))
        return Ok(wm_version);

    if (wm_name == "dwm")
        read_exec({ g_wm_path_exec.c_str(), "-v" }, wm_version, true);
    else
        read_exec({ g_wm_path_exec.c_str(), "--version" }, wm_version);

    if (wm_name == "Xfwm4")
        wm_version.erase(0, "\tThis is xfwm4 version "_len);  // saying only "xfwm4 4.18.2 etc." no?
    else
        wm_version.erase(0, wm_name.length() + 1);

    const size_t pos = wm_version.find(' ');
    if (pos != std::string::npos)
        wm_version.erase(pos);

    if (wm_version.empty())
        return Err("{} printed no version", g_wm_path_exec);

    const std::string& pretty = prettify_wm_name(wm_version);
    if (pretty.empty())
        return Err("prettify_wm_name() rejected the WM version {}", wm_version);

    return Ok(pretty);
}

MODFUNC(user_de_name)
{
    if (g_is_tty || (!g_de_name.empty() && g_wm_name && g_de_name == *g_wm_name))
    {
        g_de_name.clear();
        return Err("no DE apart from the WM");
    }

    g_de_name = parse_de_env();
    debug("get_de_name = {}", g_de_name);
    if (has_start(g_de_name, "X-"))
        g_de_name.erase(0, 2);

    if (g_wm_name && g_de_name == *g_wm_name)
        g_de_name.clear();

    if (g_de_name.empty())
        return Err("no DE in XDG_CURRENT_DESKTOP or the other session variables");

    return Ok(g_de_name);
}

MODFUNC(user_de_version)
{
    if (g_is_tty || g_de_name == UNKNOWN || g_de_name.empty())
        return Ok(UNKNOWN);

    switch (fnv1a32::hash(str_tolower(g_de_name)))
    {
        case "mate"_fnv1a32:     return Ok(get_mate_version());
        case "cinnamon"_fnv1a32: return Ok(get_cinnamon_version());

        case "kde"_fnv1a32: return Ok(get_kwin_version());

        case "xfce"_fnv1a32:
        case "xfce4"_fnv1a32: return Ok(get_xfce4_version());

        case "gnome"_fnv1a32:
        case "gnome-shell"_fnv1a32:
        {
            std::string ret;
            read_exec({ "gnome-shell", "--version" }, ret);
            ret.erase(0, ret.rfind(' '));
            return Ok(ret);
        }
        default:
        {
            std::string ret;
            read_exec({ g_de_name.data(), "--version" }, ret);
            ret.erase(0, ret.rfind(' '));
            return Ok(ret);
        }
    }
}

#endif
