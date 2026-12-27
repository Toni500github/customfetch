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

#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

#include "core_modules.hh"
#include "dylib.hpp"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "platform.hpp"
#include "switch_fnv1a.hpp"
#include "util/exec.hpp"
#include "util/files.hpp"
#include "util/paths.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"
#include "utils/dewm.hh"
#include "utils/term.hh"

#if CF_LINUX
#  include <sys/socket.h>
#  include <wayland-client.h>
#endif

static std::string get_term_name_env(bool get_default = false)
{
    if (const char* ssh_tty = getenv("SSH_TTY"))
        return ssh_tty;

    if (getenv("KITTY_PID") != nullptr || getenv("KITTY_INSTALLATION_DIR") != nullptr ||
        getenv("KITTY_PUBLIC_KEY") != nullptr || getenv("KITTY_WINDOW_ID") != nullptr)
        return "kitty";

    if (getenv("ALACRITTY_SOCKET") != nullptr || getenv("ALACRITTY_LOG") != nullptr ||
        getenv("ALACRITTY_WINDOW_ID") != nullptr)
        return "alacritty";

    if (getenv("TERMUX_VERSION") != nullptr || getenv("TERMUX_MAIN_PACKAGE_FORMAT") != nullptr)
        return "com.termux";

    if (getenv("KONSOLE_VERSION") != nullptr)
        return "konsole";

    if (getenv("GNOME_TERMINAL_SCREEN") != nullptr || getenv("GNOME_TERMINAL_SERVICE") != nullptr)
        return "gnome-terminal";

    if (get_default)
    {
        char* env = getenv("TERM_PROGRAM");
        if (env != nullptr)
            return env;

        env = getenv("TERM");
        if (env != nullptr)
            return env;
    }

    return UNKNOWN;
}

MODFUNC(user_name)
{
    return Ok(g_core_state.pwd->pw_name);
}

MODFUNC(user_shell_path)
{
    return Ok(g_core_state.pwd->pw_shell);
}

MODFUNC(user_shell_name)
{
    const std::string& path = TRY_GET(user_shell_path(cb_info));
    return Ok(path.substr(path.rfind('/') + 1));
}

MODFUNC(user_shell_version)
{
    const std::string& shell_name = TRY_GET(user_shell_name(cb_info));
    const std::string& script     = shell_name == "nu"
                                        ? "version | get version"
                                        : fmt::format("echo \"${}_VERSION\"", str_toupper(shell_name.data()));

    std::string ret = TRY_GET(read_version_exec({ shell_name, "-c", script }));
    strip(ret);
    if (ret.empty())
        return Err("{} printed no version", shell_name);
    return Ok(ret);
}

MODFUNC(get_terminal_pid)
{
    // Go up until somebody isn't on our TTY, that's the terminal. Shells, scripts, make etc. are all on ours
    int tty = 0;
    for (pid_t pid = getpid(), ppid = 0; pid > 0; pid = ppid)
    {
        // 123 (name) S ppid pgrp session tty ...
        // the name can have a ')' in it too, so look for the last one
        const std::string& stat     = read_by_syspath(fmt::format("/proc/{}/stat", pid).c_str());
        const char* const  name_end = std::strrchr(stat.c_str(), ')');
        int                pid_tty  = 0;
        // NOLINTNEXTLINE(bugprone-unchecked-string-to-number-conversion)
        if (!name_end || std::sscanf(name_end, ") %*c %d %*d %*d %d", &ppid, &pid_tty) != 2)
            return Err("can't read /proc/{}/stat", pid);

        const std::string_view name = std::string_view(stat.c_str(), name_end).substr(stat.find('(') + 1);
        debug("{} pid = {}, name = {}, tty = {}", __func__, pid, name, pid_tty);

        if (pid == getpid())
        {
            if (pid_tty == 0)
                return Err("customfetch isn't running in a terminal");
            tty = pid_tty;
        }
        // these may have opened a new TTY for us, so keep going from the one they're on
        else if (name == "sudo" || name == "su" || name == "script")
            tty = pid_tty;
        // without a terminal it's login, which may be on our TTY as well
        else if (pid_tty != tty || name == "login")
            return Ok(fmt::to_string(pid));
    }
    return Err("no parent process is a terminal");
}

MODFUNC(get_terminal_name)
{
    std::string term_name;
    if (!g_core_state.term_pid.empty())
    {
        std::ifstream f("/proc/" + g_core_state.term_pid + "/comm", std::ios::in);
        std::getline(f, term_name);
    }

    if (term_name.empty())
        term_name = get_term_name_env(true);
    if (term_name == UNKNOWN)
        return Err("no terminal process, and no terminal in the environment");

    return Ok(term_name);
}

MODFUNC(user_term_name_full)
{
    if (g_core_state.term_name.empty())
        return Err("no terminal found");

    return Ok(g_core_state.term_name);
}

MODFUNC(user_term_name)
{
    if (g_core_state.is_tty)
        return Ok(g_core_state.term_name);
    if (g_core_state.term_name.empty())
        return Err("no terminal found");

    std::string term_name = g_core_state.term_name;
    // st (suckless terminal)
    if (term_name == "exe")
        term_name = "st";
    else if (term_name == "Apple_Terminal")
        term_name = "Apple Terminal";
    // either gnome-console or "gnome-terminal-"
    // I hope this is not super stupid
    else if (term_name.starts_with("gnome-console"))
        term_name.erase("gnome-console"_len);
    else if (term_name.starts_with("gnome-terminal"))
        term_name.erase("gnome-terminal"_len);

    const Result<std::string>& osname = os_name(cb_info);
    // let's try to get the real terminal name
    // on NixOS, instead of returning the -wrapped name.
    // tested on gnome-console, kitty, st and alacritty
    // hope now NixOS users will know the terminal they got, along the version if possible
    std::array<char, PATH_MAX> buf;
    if (((osname.ok() && osname.get().find("NixOS") != std::string::npos) ||
         (term_name.ends_with("wrapped") && which("nix") != UNKNOWN)) &&
        realpath(("/proc/" + g_core_state.term_pid + "/exe").c_str(), buf.data()) &&
        strncmp(buf.data(), "/nix/store/", "/nix/store/"_len) == 0)
    {
        // /nix/store/sha256string-gnome-console-0.31.0/bin/.kgx-wrapped
        std::string tmp_name = buf.data();

        if (const size_t pos = tmp_name.find('-'); pos != std::string::npos)
            tmp_name.erase(0, pos + 1);  // gnome-console-0.31.0/bin/.kgx-wrapped

        if (const size_t pos = tmp_name.find('/'); pos != std::string::npos)
            tmp_name.erase(pos);  // gnome-console-0.31.0

        if (const size_t pos = tmp_name.rfind('-'); pos != std::string::npos)
            tmp_name.erase(pos);  // gnome-console  EZ

        term_name = tmp_name;
    }

    // sometimes may happen that the terminal name from /comm
    // at the end has some letfover characters from /cmdline
    if (!std::isalnum(term_name.back()))
    {
        size_t i = term_name.size();
        while (i > 0)
        {
            char ch = term_name[i - 1];
            // stop when we find an a num or alpha char
            // example  with "gnome-terminal-"
            if (std::isalnum(static_cast<unsigned char>(ch)))
                break;
            term_name.erase(--i, 1);
        }
    }

    return Ok(term_name);
}

MODFUNC(user_term_version)
{
    if (g_core_state.is_tty)
        return Err("no terminal version in a TTY");

    const std::string& term_name = TRY_GET(user_term_name(cb_info));
    if (term_name.empty())
        return Err("no terminal name to get the version of");

#if CF_MACOS
    // Terminal.app has no --version. It's $TERM_PROGRAM's version, so only if the name is from there too
    const char* program = getenv("TERM_PROGRAM");
    const char* version = getenv("TERM_PROGRAM_VERSION");
    if (program && version && g_core_state.term_name == program)
        return Ok(version);
#endif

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

        case "xterm"_fnv1a32: ret = get_term_version_exec(term_name, true); break;

        default: ret = get_term_version_exec(term_name);
    }

    debug("get_term_version ret = {}", ret);

    if (ret.empty())
        return Err("{} printed no version", term_name);

    // # KGX 45.0 using VTE 0.74.0 +BIDI +GNUTLS +ICU +SYSTEMD
    if (ret.starts_with("# GNOME") || ret.starts_with("# KGX "))
    {
        if (ret.starts_with("# GNOME Console "))
            ret.erase(0, "# GNOME Console "_len);
        else if (ret.starts_with("# GNOME Terminal "))
            ret.erase(0, "# GNOME Terminal "_len);
        else if (ret.starts_with("# KGX "))
            ret.erase(0, "# KGX "_len);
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
    // foot version: 1.27.0 +pgo
    if (ret.starts_with("version: "))
        ret.erase(0, "version: "_len);

    const size_t pos = ret.find_first_of(" \n");
    if (pos != std::string::npos)
        ret.erase(pos);
    strip(ret);

    debug("get_term_version ret after = {}", ret);
    if (ret.empty())
        return Err("no version in {}'s output", term_name);
    return Ok(ret);
}

std::string get_wm_name(std::string& wm_path_exec)
{
    std::string path, proc_name, wm_name;

#if !CF_MACOS
    const uid_t uid = getuid();
    for (auto const& dir_entry : fs::directory_iterator{ "/proc/" })
    {
        if (!std::isdigit((dir_entry.path().string().at(6))))  // /proc/5
            continue;

        path = dir_entry.path() / "loginuid";
        std::ifstream f_uid(path, std::ios::binary);
        std::string   s_uid;
        std::getline(f_uid, s_uid);
        if (s_uid.empty() || std::strtoul(s_uid.c_str(), nullptr, 10) != uid)
            continue;

        path = dir_entry.path() / "cmdline";
        std::ifstream f_cmdline(path, std::ios::binary);
        std::getline(f_cmdline, proc_name);

        if (const size_t pos = proc_name.find('\0'); pos != std::string::npos)
            proc_name.erase(pos);

        if (const size_t pos = proc_name.rfind('/'); pos != std::string::npos)
            proc_name.erase(0, pos + 1);

        debug("WM proc_name = {}", proc_name);

        wm_name = prettify_wm_name(proc_name);
        if (wm_name.empty())
            continue;
        g_core_state.wm_process = proc_name;

        std::array<char, PATH_MAX> buf;
        if (realpath((dir_entry.path().string() + "/exe").c_str(), buf.data()))
            wm_path_exec = buf.data();
        else
            wm_path_exec.clear();

        break;
    }
#endif

    debug("wm_name = {}", wm_name);
    return wm_name;
}

static std::string get_wm_wayland_name(std::string& wm_path_exec)
{
#if CF_LINUX
    try
    {
        // By its soname, since the plain .so is only in the development packages
        dylib::library lib("libwayland-client.so.0");

        auto wl_display_connect    = lib.get_function<decltype(::wl_display_connect)>("wl_display_connect");
        auto wl_display_disconnect = lib.get_function<decltype(::wl_display_disconnect)>("wl_display_disconnect");
        auto wl_display_get_fd     = lib.get_function<decltype(::wl_display_get_fd)>("wl_display_get_fd");

        std::string ret;

        struct wl_display* display = wl_display_connect(nullptr);
        if (!display)
            return get_wm_name(wm_path_exec);

        struct ucred ucred;
        socklen_t    len = sizeof(struct ucred);
        if (getsockopt(wl_display_get_fd(display), SOL_SOCKET, SO_PEERCRED, &ucred, &len) == -1)
        {
            wl_display_disconnect(display);
            return "";
        }

        std::ifstream f(fmt::format("/proc/{}/comm", ucred.pid), std::ios::in);
        f >> ret;
        wl_display_disconnect(display);

        std::array<char, PATH_MAX> buf;
        if (realpath(fmt::format("/proc/{}/exe", ucred.pid).c_str(), buf.data()))
            wm_path_exec = buf.data();

        g_core_state.wm_process = ret;

        ret = prettify_wm_name(ret);
        // e.g. ".kwin_wayland_w" on NixOS
        return ret.empty() ? get_wm_name(wm_path_exec) : ret;
    }
    catch (const dylib::exception& e)
    {
        debug("{}", e.what());
        return get_wm_name(wm_path_exec);
    }
#else
    return get_wm_name(wm_path_exec);
#endif
}

MODFUNC(user_wm_name)
{
    if (!g_core_state.wm_name)
    {
        if (g_core_state.is_tty)
            return Err("no WM in a TTY");

        const char* env = std::getenv("WAYLAND_DISPLAY");
        if (env != nullptr && env[0] != '\0')
            g_core_state.wm_name = get_wm_wayland_name(g_core_state.wm_path_exec);
        else
            g_core_state.wm_name = get_wm_name(g_core_state.wm_path_exec);
    }

    if (g_core_state.wm_name->empty())
        return Err("no known WM found");

    return Ok(*g_core_state.wm_name);
}

MODFUNC(user_wm_name_full)
{
    TRY(user_wm_name(cb_info));  // populate g_core_state.wm_process if haven't already
    return Ok(g_core_state.wm_process);
}

MODFUNC(user_wm_version)
{
    if (g_core_state.is_tty)
        return Err("no WM in a TTY");
    const std::string wm_name =
        TRY_GET(user_wm_name(cb_info));  // populate g_core_state.wm_path_exec if haven't already
    std::string wm_version;
    if (wm_name == "Xfwm4" && get_fast_xfwm4_version(wm_version, g_core_state.wm_path_exec))
        return Ok(wm_version);

    if (wm_name == "dwm")
        wm_version = TRY_GET(read_version_exec({ g_core_state.wm_path_exec, "-v" }, true));
    else
        wm_version = TRY_GET(read_version_exec({ g_core_state.wm_path_exec, "--version" }));

    if (wm_name == "Xfwm4")
        wm_version.erase(0, "\tThis is xfwm4 version "_len);  // saying only "xfwm4 4.18.2 etc." no?
    else
        wm_version.erase(0, wm_name.length() + 1);

    const size_t pos = wm_version.find_first_of(" \n");
    if (pos != std::string::npos)
        wm_version.erase(pos);

    if (wm_version.empty())
        return Err("{} printed no version", g_core_state.wm_path_exec);

    return Ok(wm_version);
}

MODFUNC(user_de_name)
{
    if (g_core_state.is_tty)
        return Err("no DE in a TTY");

    g_core_state.de_name = parse_de_env();
    // It can be a list, which some distros start with their own name: "ubuntu:GNOME"
    if (const size_t pos = g_core_state.de_name.find(':'); pos != std::string::npos)
    {
        const Result<std::string>& distro = os_name_id(cb_info);
        if (distro.ok() && str_tolower(g_core_state.de_name.substr(0, pos)) == distro.get())
            g_core_state.de_name.erase(0, pos + 1);
        g_core_state.de_name.erase(std::min(g_core_state.de_name.find(':'), g_core_state.de_name.size()));
    }
    debug("get_de_name = {}", g_core_state.de_name);
    if (g_core_state.de_name.starts_with("X-"))
        g_core_state.de_name.erase(0, 2);

    // Finding the WM is slow, so only if the DE has a WM's name
    if (!prettify_wm_name(g_core_state.de_name).empty())
    {
        const Result<std::string>& wm_name = user_wm_name(cb_info);
        if (wm_name.ok() && wm_name.get() == g_core_state.de_name)
        {
            g_core_state.de_name.clear();
            return Err("no DE apart from the WM");
        }
    }

    if (g_core_state.de_name.empty())
        return Err("no DE in XDG_CURRENT_DESKTOP or the other session variables");

    return Ok(g_core_state.de_name);
}

MODFUNC(user_de_name_full)
{
    TRY(user_de_name(cb_info));  // fails when the DE is only the WM
    return Ok(parse_de_env());
}

MODFUNC(user_de_version)
{
    const std::string& de_name = g_core_state.de_name.empty() ? TRY_GET(user_de_name(cb_info)) : g_core_state.de_name;

    std::string ret;
    switch (fnv1a32::hash(str_tolower(de_name)))
    {
        case "mate"_fnv1a32:     ret = get_mate_version(); break;
        case "cinnamon"_fnv1a32: ret = get_cinnamon_version(); break;

        case "kde"_fnv1a32: ret = get_kwin_version(); break;

        case "xfce"_fnv1a32:
        case "xfce4"_fnv1a32: ret = get_xfce4_version(); break;

        case "gnome"_fnv1a32:
        case "gnome-shell"_fnv1a32:
            ret = TRY_GET(read_version_exec({ "gnome-shell", "--version" }));
            ret.erase(0, ret.rfind(' ') + 1);
            break;

        default: ret = TRY_GET(read_version_exec({ de_name, "--version" })); ret.erase(0, ret.rfind(' ') + 1);
    }

    if (ret.empty() || ret == UNKNOWN)
        return Err("no version found for the DE {}", de_name);
    return Ok(ret);
}
