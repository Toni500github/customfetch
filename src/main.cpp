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

#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "cli.hpp"
#include "config.hpp"
#include "core_modules.hh"
#include "die.hpp"
#include "display.hpp"
#include "dylib.hpp"
#include "fmt/base.h"
#include "util.hpp"
#include "util/paths.hpp"
#include "util/term.hpp"

int main(int argc, char* argv[])
{
    const Result<fs::path>& config_dir = get_config_dir();
    MUST_OK(config_dir, die("{}", _r.error_v()));

    g_config = std::make_unique<Config>(parse_config_path(argc, argv, config_dir.get()), config_dir.get());
    if (!parseargs(argc, argv))
        return 1;
    MUST_OK(g_config->LoadConfigFile(g_config->GetConfigPath()), die("{}", _r.error_v()));
    if (!g_config->args_custom_distro.empty() && g_config->display_distro && !fs::exists(display::detect_distro()))
        die("there's no logo for the distro '{}' in {}/ascii, see --list-logos",
            g_config->args_custom_distro,
            g_config->data_dir);

#ifndef DISABLE_PLUGINS
    std::vector<dylib::library> plugins;
    const fs::path              plugin_dir = g_config->GetConfigDirPath() / "plugins";
    fs::create_directories(plugin_dir);
    for (const auto& entry : fs::recursive_directory_iterator{ plugin_dir })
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

    g_is_live_mode = (g_config->loop_ms > 0);

    std::string path = g_config->display_distro ? display::detect_distro() : g_config->ascii_logo;

    debug("{} path = {}", __PRETTY_FUNCTION__, path);

    if (!path.empty() && !fs::exists(path))
    {
        path                     = fs::temp_directory_path() / "customfetch_ascii_logo-XXXXXX";
        display::g_ascii_logo_fd = mkstemp(path.data());
        if (display::g_ascii_logo_fd < 0)
            die("Failed to create temp path at {}: {}", path, strerror(errno));
        write(display::g_ascii_logo_fd, ascii_logo.data(), ascii_logo.size());
    }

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
        const std::chrono::milliseconds sleep_ms{ g_config->loop_ms };

        while (true)
        {
            if (kbhit())
            {
                char c;
                read(STDIN_FILENO, &c, 1);
                if (c == 'q' || c == 'Q')
                {
                    info("exiting...\n");
                    disable_raw_mode();
                    break;
                }
            }

            core_plugins_refresh();
            const Result<std::vector<std::string>>& rendered = display::render(source.get(), ctx);
            MUST_OK(rendered, die("{}", _r.error_v()));

            // Clearing would also erase the image render() drew, or its debug messages
            display::print(rendered.get(), !source.get().is_image && !g_debug_print);
            std::this_thread::sleep_for(sleep_ms);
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
