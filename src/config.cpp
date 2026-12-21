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

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "fmt/os.h"
#include "texts.hpp"
#include "util/paths.hpp"
#include "util/strings.hpp"
#include "util/term.hpp"

Config::Config(const fs::path& config_file, const fs::path& config_dir)
    : m_config_path(config_file), m_config_dir_path(config_dir)
{
    if (!fs::exists(config_dir))
    {
        warn("customfetch config folder was not found, Creating folders at {}!", config_dir.string());
        fs::create_directories(config_dir);
    }

    if (!fs::exists(config_file))
    {
        warn("config file {} not found, generating new one", config_file.string());
        GenerateConfig(config_file);
    }
}

Result<> Config::LoadConfigFile(const fs::path& filename)
{
    try
    {
        m_tbl = toml::parse_file(filename.string());
    }
    catch (const toml::parse_error& err)
    {
        return Err(
            "Parsing config file '{}' failed:\n"
            "{}\n"
            "\t(error occurred at line {} column {})",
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
    sep_reset           = GetValue<std::string>("config.sep-reset", ":");
    ascii_logo_type     = GetValue<std::string>("config.ascii-logo-type", "");
    source_path         = GetValue<std::string>("config.source-path", "os");
    logo_position       = GetValue<std::string>("config.logo-position", "left");
    data_dir            = GetValue<std::string>("config.data-dir", get_data_dir("customfetch"));
    title_sep           = GetValue<std::string>("config.title-sep", "-");

    uptime_d_fmt = GetValue<std::string>("os.uptime.days", " days");
    uptime_h_fmt = GetValue<std::string>("os.uptime.hours", " hours");
    uptime_m_fmt = GetValue<std::string>("os.uptime.mins", " mins");
    uptime_s_fmt = GetValue<std::string>("os.uptime.secs", " secs");

    pkgs_managers = GetValueArrayStr("os.pkgs.pkg-managers", {});
    pacman_dirs   = GetValueArrayStr("os.pkgs.pacman-dirs", { "/var/lib/pacman/local" });
    dpkg_files    = GetValueArrayStr("os.pkgs.dpkg-files", { "/var/lib/dpkg/status" });
    flatpak_dirs  = GetValueArrayStr("os.pkgs.flatpak-dirs", { "/var/lib/flatpak/app", "~/.local/share/flatpak/app" });
    apk_files     = GetValueArrayStr("os.pkgs.apk-files", { "/var/lib/apk/db/installed" });

    // A number of spaces, or a percentage as a string
    const auto offset_str = GetValue<std::string>("config.offset", fmt::to_string(GetValue<int>("config.offset", 5)));
    offset_perc.reset();
    if (offset_str.ends_with('%'))
    {
        const std::string perc = offset_str.substr(0, offset_str.size() - 1);
        char*             end  = nullptr;
        const float       f    = std::strtof(perc.c_str(), &end);
        if (perc.empty() || end != perc.c_str() + perc.size() || !(f >= 0 && f <= 100))
            return Err("offset: '{}' isn't a percentage from 0 to 100 like \"20%\"", offset_str);
        offset_perc = f;
    }
    else if (const auto [ptr, ec] = std::from_chars(offset_str.data(), offset_str.data() + offset_str.size(), offset);
             ec != std::errc{} || ptr != offset_str.data() + offset_str.size())
    {
        return Err("offset: '{}' isn't a number of spaces from 0 to 65535, or a percentage like \"20%\"", offset_str);
    }

    if (percentage_colors.size() < 3)
    {
        warn(
            "the config array percentage-colors doesn't have 3 colors for being used in percentage tag and modules.\n"
            "Backing up to green, yellow and red");
        percentage_colors = { "green", "yellow", "red" };
    }

    table_t color_values = {
        { "black", "\033[1;30m" }, { "red", "\033[1;31m" },     { "green", "\033[1;32m" }, { "yellow", "\033[1;33m" },
        { "blue", "\033[1;34m" },  { "magenta", "\033[1;35m" }, { "cyan", "\033[1;36m" },  { "white", "\033[1;37m" },
    };
    if (const toml::table* tbl = m_tbl["colors"].as_table())
    {
        for (const auto& [key, node] : *tbl)
        {
            if (const std::optional<std::string> value = node.value<std::string>())
                color_values.insert_or_assign(std::string(key.str()), *value);
            else
                warn("color '{}' in [colors] isn't a string, ignoring it", key.str());
        }
    }
    for (const auto& [key, o] : m_overrides)
    {
        if (key.starts_with("colors.") && o.value_type == ValueType::String)
            color_values.insert_or_assign(key.substr("colors."_len), o.string_value);
    }

    std::erase_if(color_values, [](const auto& entry) {
        const std::string& name = entry.first;
        if (valid_palette_name(name) && name != "0" && name != "1" &&
            !(name.starts_with("auto") && std::ranges::all_of(name.substr(4), ::isdigit)))
            return false;
        warn("'{}' can't be a color name, ignoring it", name);
        return true;
    });

    colors.clear();
    for (const auto& [name, value] : color_values)
        MUST_OK(resolve_color_name(name, color_values, colors), warn("color '{}' ignored: {}", name, _r.error_v()));

    const char* no_color = std::getenv("NO_COLOR");
    if (no_color != nullptr && no_color[0] != '\0')
        args_disable_colors = true;

    return Ok();
}

bool Config::GenerateConfig(const fs::path& filename)
{
    if (fs::exists(filename) &&
        !ask_user_yn(
            false, "WARNING: config file '{}' already exists. Do you want to overwrite it?", filename.string()))
        return false;

    auto f = fmt::output_file(filename.c_str());
    f.print("{}", AUTOCONFIG);
    return true;
}
