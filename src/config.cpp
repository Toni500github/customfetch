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

#include "config.hpp"

#include <cstdlib>
#include <filesystem>
#include <string>

#include "fmt/os.h"
#include "i18n.hpp"
#include "texts.hpp"
#include "util/paths.hpp"
#include "util/term.hpp"

Config::Config(const fs::path& config_file, const fs::path& config_dir)
{
    if (!fs::exists(config_dir))
    {
        warn(_("customfetch config folder was not found, Creating folders at {}!"), config_dir.string());
        fs::create_directories(config_dir);
    }

    if (!fs::exists(config_file))
    {
        warn(_("config file {} not found, generating new one"), config_file.string());
        GenerateConfig(config_file);
    }
}

void Config::LoadConfigFile(const fs::path& filename)
{
    try
    {
        m_tbl = toml::parse_file(filename.string());
    }
    catch (const toml::parse_error& err)
    {
        die(_("Parsing config file '{}' failed:\n"
              "{}\n"
              "\t(error occurred at line {} column {})"),
            filename.string(),
            err.description(),
            err.source().begin.line,
            err.source().begin.column);
    }

    layout              = GetValueArrayStr("config.layout", {});
    percentage_colors   = GetValueArrayStr("config.percentage-colors", { "green", "yellow", "red" });
    slow_query_warnings = GetValue<bool>("config.slow-query-warnings", false);
    sep_reset_after     = GetValue<bool>("config.sep-reset-after", false);
    use_si_unit         = GetValue<bool>("config.use-SI-byte-unit", false);
    wrap_lines          = GetValue<bool>("config.wrap-lines", false);
    logo_padding_left   = GetValue<int>("config.logo-padding-left", 0);
    layout_padding_top  = GetValue<int>("config.layout-padding-top", 0);
    logo_padding_top    = GetValue<int>("config.logo-padding-top", 0);
    offset              = GetValue<std::string>("config.offset", "5");
    sep_reset           = GetValue<std::string>("config.sep-reset", ":");
    ascii_logo_type     = GetValue<std::string>("config.ascii-logo-type", "");
    source_path         = GetValue<std::string>("config.source-path", "os");
    logo_position       = GetValue<std::string>("config.logo-position", "left");
    data_dir            = GetValue<std::string>("config.data-dir", get_data_dir("customfetch"));
    title_sep           = GetValue<std::string>("config.title-sep", "-");
    gui_bg_image        = GetValue<std::string>("gui.bg-image", "disable");
    gui_css_file        = GetValue<std::string>("gui.gtk-css", "disable");

    uptime_d_fmt = GetValue<std::string>("os.uptime.days", " days");
    uptime_h_fmt = GetValue<std::string>("os.uptime.hours", " hours");
    uptime_m_fmt = GetValue<std::string>("os.uptime.mins", " mins");
    uptime_s_fmt = GetValue<std::string>("os.uptime.secs", " secs");

    pkgs_managers = GetValueArrayStr("os.pkgs.pkg-managers", {});
    pacman_dirs   = GetValueArrayStr("os.pkgs.pacman-dirs", { "/var/lib/pacman/local" });
    dpkg_files    = GetValueArrayStr("os.pkgs.dpkg-files", { "/var/lib/dpkg/status" });
    flatpak_dirs  = GetValueArrayStr("os.pkgs.flatpak-dirs", { "/var/lib/flatpak/app", "~/.local/share/flatpak/app" });
    apk_files     = GetValueArrayStr("os.pkgs.apk-files", { "/var/lib/apk/db/installed" });

    // clang-format off
    colors.black       = GetValue<std::string>("config.black",   "\033[1;30m");
    colors.red         = GetValue<std::string>("config.red",     "\033[1;31m");
    colors.green       = GetValue<std::string>("config.green",   "\033[1;32m");
    colors.yellow      = GetValue<std::string>("config.yellow",  "\033[1;33m");
    colors.blue        = GetValue<std::string>("config.blue",    "\033[1;34m");
    colors.magenta     = GetValue<std::string>("config.magenta", "\033[1;35m");
    colors.cyan        = GetValue<std::string>("config.cyan",    "\033[1;36m");
    colors.white       = GetValue<std::string>("config.white",   "\033[1;37m");

    colors.gui_black   = GetValue<std::string>("gui.black",   "!#000005");
    colors.gui_red     = GetValue<std::string>("gui.red",     "!#ff2000");
    colors.gui_green   = GetValue<std::string>("gui.green",   "!#00ff00");
    colors.gui_blue    = GetValue<std::string>("gui.blue",    "!#00aaff");
    colors.gui_cyan    = GetValue<std::string>("gui.cyan",    "!#00ffff");
    colors.gui_yellow  = GetValue<std::string>("gui.yellow",  "!#ffff00");
    colors.gui_magenta = GetValue<std::string>("gui.magenta", "!#ff11cc");
    colors.gui_white   = GetValue<std::string>("gui.white",   "!#ffffff");
    // clang-format on

    if (percentage_colors.size() < 3)
    {
        warn(
            _("the config array percentage-colors doesn't have 3 colors for being used in percentage tag and modules.\n"
              "Backing up to green, yellow and red"));
        percentage_colors = { "green", "yellow", "red" };
    }

    for (const std::string& str : GetValueArrayStr("config.alias-colors", {}))
        AddAliasColors(str);

    const char* no_color = std::getenv("NO_COLOR");
    if (no_color != NULL && no_color[0] != '\0')
        args_disable_colors = true;
}

void Config::AddAliasColors(const std::string& str)
{
    const size_t pos = str.find('=');
    if (pos == std::string::npos)
        die(_("alias color '{}' does NOT have an equal sign '=' for separating color name and value\n"
              "For more check with --help"),
            str);

    const std::string& name  = str.substr(0, pos);
    const std::string& value = str.substr(pos + 1);

    colors_name.push_back(name);
    colors_value.push_back(value);
}

void Config::GenerateConfig(const fs::path& filename)
{
    if (fs::exists(filename))
    {
        if (!ask_user_yn(
                false, "WARNING: config file '{}' already exists. Do you want to overwrite it?", filename.string()))
            std::exit(1);
    }

    auto f = fmt::output_file(filename.c_str());
    f.print("{}", AUTOCONFIG);
}
