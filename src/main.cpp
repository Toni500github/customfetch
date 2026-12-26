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

#include <csignal>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "cli.hpp"
#include "config.hpp"
#include "core_modules.hh"
#include "die.hpp"
#include "display.hpp"
#include "dylib.hpp"
#include "fmt/base.h"
#include "libcufetch/common.hh"
#include "libcufetch/cufetch.hh"
#include "libcufetch/parse.hh"
#include "toml_api.hpp"
#include "util.hpp"
#include "util/paths.hpp"
#include "util/result.hpp"
#include "util/term.hpp"

// Set by Ctrl+C or SIGTERM, to end the live mode
static volatile std::sig_atomic_t g_quit = 0;

// The first signal lets the frame end. The second one quits right away, for a $(command) that hangs
static void on_quit_signal(int sig)
{
    if (g_quit == 0)
    {
        g_quit = 1;
        return;
    }

    // enable_cursor() isn't async-signal-safe
    static constexpr std::string_view show_cursor = "\x1B[?25h\x1B[?7h";
    write(STDOUT_FILENO, show_cursor.data(), show_cursor.size());
    disable_raw_mode();
    std::signal(sig, SIG_DFL);
    raise(sig);
}

static int customfetch_main(int argc, char* argv[])  // NOLINT(modernize-avoid-c-arrays)
{
    const Result<fs::path>& config_dir = get_config_dir();
    MUST_OK(config_dir, die("{}", _r.error_v()));

    g_config = std::make_unique<Config>(parse_config_path(argc, argv, config_dir.get()), config_dir.get());
    if (!parseargs(argc, argv))
        return 1;
    MUST_OK(g_config->LoadConfigFile(g_config->GetConfigPath()), die("{}", _r.error_v()));

    std::error_code ec;
    if (!g_config->args_custom_distro.empty() && g_config->display_distro && !fs::exists(display::detect_distro(), ec))
        die("there's no logo for the distro '{}' in {}/ascii, see --list-logos",
            g_config->args_custom_distro,
            g_config->data_dir);

#ifndef DISABLE_PLUGINS
    std::vector<dylib::library> plugins;
    const fs::path              plugin_dir = g_config->GetConfigDirPath() / "plugins";
    fs::create_directories(plugin_dir, ec);
    for (const auto& entry : fs::recursive_directory_iterator{ plugin_dir, ec })
    {
        if (!entry.is_regular_file() || entry.path().extension() != dylib::decorations::os_default().suffix)
            continue;

        debug("loading plugin at {}!", entry.path().string());

        try
        {
            dylib::library plugin(fs::absolute(entry.path()));
            plugin.get_function<void(void*, const TomlAPI&)>("start")(plugin.native_handle(), *g_config);
            plugins.push_back(std::move(plugin));
        }
        catch (const dylib::exception& e)
        {
            warn("Failed to load plugin at '{}': {}", entry.path().string(), e.what());
        }
    }
#endif

    // The "conflicting" modules won't be overwritten by the main ones.
    // First the external modules, then the core ones.
    MUST_OK(core_plugins_start(), die("{}", _r.error_v()));

    if (g_config->args_list_modules)
    {
        modules_list();
        return 0;
    }
    else if (g_config->args_list_logos)
    {
        list_logos(g_config->data_dir + "/ascii");
        return 0;
    }

    const std::vector<module_t>& modules = cf_get_modules();
    module_map_t                 module_map;

    debug("modules count: {}", modules.size());
    for (const module_t& module : modules)
    {
        debug("adding module {} (has handler: {})", module.name, module.handler != nullptr);
        if (!module.handler)
            continue;

        module_map.emplace(module.name, module);
    }

    g_is_live_mode = (g_config->live_mode_ms > 0);

    const std::string path = g_config->display_distro ? display::detect_distro() : g_config->ascii_logo;

    debug("{} path = {}", __PRETTY_FUNCTION__, path);

    if (!g_config->wrap_lines)
    {
        // https://en.cppreference.com/w/c/program/exit
        std::atexit(enable_cursor);

        // hide cursor and disable line wrapping
        fmt::print("\x1B[?25l\x1B[?7l");
    }

    const Result<display::source_t> source = display::load(path, module_map);
    MUST_OK(source, die("{}", _r.error_v()));

    render_context_t ctx{ .modules     = module_map,
                          .no_colors   = g_config->args_disable_colors,
                          .no_commands = g_config->args_disallow_commands };

    if (g_is_live_mode)
    {
        enable_raw_mode();
        std::signal(SIGINT, on_quit_signal);
        std::signal(SIGTERM, on_quit_signal);
        const timespec interval{ .tv_sec  = static_cast<time_t>(g_config->live_mode_ms / 1000),
                                 .tv_nsec = static_cast<long>(g_config->live_mode_ms % 1000) * 1'000'000L };

        while (g_quit == 0)
        {
            core_plugins_refresh();
            const Result<std::vector<std::string>>& rendered = display::render(source.get(), ctx);
            // Ctrl+C ends the image viewer too, which is an error
            if (g_quit != 0)
                break;
            MUST_OK(rendered, die("{}", _r.error_v()));

            // Clearing would also erase the image render() drew, or its debug messages
            display::print(rendered.get(), !source.get().is_image && !g_debug_print);
            // A signal interrupts it, unlike std::this_thread::sleep_for()
            if (g_quit == 0)
                nanosleep(&interval, nullptr);
        }
    }
    else
    {
        const Result<std::vector<std::string>>& rendered = display::render(source.get(), ctx);
        MUST_OK(rendered, die("{}", _r.error_v()));
        display::print(rendered.get());
    }

    // enable both of them again
    if (!g_config->wrap_lines)
        enable_cursor();

    core_plugins_finish();
#ifndef DISABLE_PLUGINS
    for (const dylib::library& plugin : plugins)
    {
        try
        {
            plugin.get_function<void(void*)>("finish")(plugin.native_handle());
        }
        catch (const dylib::exception& e)
        {
            debug("{}", e.what());
        }
    }
    plugins.clear();
#endif

    return 0;
}

int main(int argc, char* argv[])
{
    try
    {
        return customfetch_main(argc, argv);
    }
    catch (const std::exception& e)
    {
        die("{}", e.what());
    }
}
