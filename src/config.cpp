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
    slow_query_warnings = GetValueBool("config.slow-query-warnings", false);
    sep_reset_after     = GetValueBool("config.sep-reset-after", false);
    use_si_unit         = GetValueBool("config.use-SI-byte-unit", false);
    wrap_lines          = GetValueBool("config.wrap-lines", false);
    logo_padding_left   = GetValueInt("config.logo-padding-left", 0);
    layout_padding_top  = GetValueInt("config.layout-padding-top", 0);
    logo_padding_top    = GetValueInt("config.logo-padding-top", 0);
    offset              = expand_var(GetValueStr("config.offset", "5"));
    sep_reset           = expand_var(GetValueStr("config.sep-reset", ":"));
    ascii_logo_type     = expand_var(GetValueStr("config.ascii-logo-type", ""));
    source_path         = expand_var(GetValueStr("config.source-path", "os"));
    logo_position       = expand_var(GetValueStr("config.logo-position", "left"));
    data_dir            = expand_var(GetValueStr("config.data-dir", get_data_dir("customfetch")));
    title_sep           = expand_var(GetValueStr("config.title-sep", "-"));
    gui_bg_image        = expand_var(GetValueStr("gui.bg-image", "disable"));
    gui_css_file        = expand_var(GetValueStr("gui.gtk-css", "disable"));

    uptime_d_fmt = expand_var(GetValueStr("os.uptime.days", " days"));
    uptime_h_fmt = expand_var(GetValueStr("os.uptime.hours", " hours"));
    uptime_m_fmt = expand_var(GetValueStr("os.uptime.mins", " mins"));
    uptime_s_fmt = expand_var(GetValueStr("os.uptime.secs", " secs"));

    pkgs_managers = GetValueArrayStr("os.pkgs.pkg-managers", {});
    pacman_dirs   = GetValueArrayStr("os.pkgs.pacman-dirs", { "/var/lib/pacman/local" });
    dpkg_files    = GetValueArrayStr("os.pkgs.dpkg-files", { "/var/lib/dpkg/status" });
    flatpak_dirs  = GetValueArrayStr("os.pkgs.flatpak-dirs", { "/var/lib/flatpak/app", "~/.local/share/flatpak/app" });
    apk_files     = GetValueArrayStr("os.pkgs.apk-files", { "/var/lib/apk/db/installed" });

    // clang-format off
    colors.black       = GetValueStr("config.black",   "\033[1;30m");
    colors.red         = GetValueStr("config.red",     "\033[1;31m");
    colors.green       = GetValueStr("config.green",   "\033[1;32m");
    colors.yellow      = GetValueStr("config.yellow",  "\033[1;33m");
    colors.blue        = GetValueStr("config.blue",    "\033[1;34m");
    colors.magenta     = GetValueStr("config.magenta", "\033[1;35m");
    colors.cyan        = GetValueStr("config.cyan",    "\033[1;36m");
    colors.white       = GetValueStr("config.white",   "\033[1;37m");

    colors.gui_black   = GetValueStr("gui.black",   "!#000005");
    colors.gui_red     = GetValueStr("gui.red",     "!#ff2000");
    colors.gui_green   = GetValueStr("gui.green",   "!#00ff00");
    colors.gui_blue    = GetValueStr("gui.blue",    "!#00aaff");
    colors.gui_cyan    = GetValueStr("gui.cyan",    "!#00ffff");
    colors.gui_yellow  = GetValueStr("gui.yellow",  "!#ffff00");
    colors.gui_magenta = GetValueStr("gui.magenta", "!#ff11cc");
    colors.gui_white   = GetValueStr("gui.white",   "!#ffffff");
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

static bool is_str_digital(const std::string& str)
{
    for (size_t i = 0; i < str.size(); ++i)
        if (!(str[i] >= '0' && str[i] <= '9'))
            return false;

    return true;
}

void Config::OverrideOption(const std::string& opt)
{
    const size_t pos = opt.find('=');
    if (pos == std::string::npos)
        die(_("override option '{}' does NOT have an equal sign '=' for separating config name and value\n"
              "For more check with --help"),
            opt);

    std::string        name{ opt.substr(0, pos) };
    const std::string& value = opt.substr(pos + 1);

    // usually the user finds incovinient to write "config.foo"
    // for general config options
    if (name.find('.') == name.npos)
        name.insert(0, "config.");

    if (value == "true")
        m_overrides[name] = { ValueType::Bool, "", true, 0 };
    else if (value == "false")
        m_overrides[name] = { ValueType::Bool, "", false, 0 };
    else if ((value[0] == '"' && value.back() == '"') || (value[0] == '\'' && value.back() == '\''))
        m_overrides[name] = { ValueType::String, value.substr(1, value.size() - 2), false, 0 };
    else if (is_str_digital(value))
        m_overrides[name] = { ValueType::Int, "", false, std::stoi(value) };
    else
        die(_("looks like override value '{}' from '{}' is neither a bool, int or string value"), value, name);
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
