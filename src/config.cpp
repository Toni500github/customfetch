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
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "fmt/os.h"
#include "texts.hpp"
#include "util/paths.hpp"
#include "util/strings.hpp"
#include "util/term.hpp"

// The [config] keys, to warn about the others
static constexpr auto config_keys = std::to_array<std::string_view>({
    "layout",
    "ascii-logo",
    "image-logo",
    "image-backend",
    "data-dir",
    "ascii-logo-variant",
    "logo-position",
    "offset",
    "logo-padding-left",
    "logo-padding-top",
    "layout-padding-top",
    "wrap-lines",
    "byte-units",
    "percentage-colors",
});

// The values of the options that take one of a few, in their enum's order where they have one
static constexpr auto logo_position_names = std::to_array<std::string_view>({ "left", "top", "bottom" });
static constexpr auto image_backend_names = std::to_array<std::string_view>({ "", "kitty", "viu" });
static constexpr auto byte_unit_names     = std::to_array<std::string_view>({ "iec", "si" });
static constexpr auto pkg_manager_names   = std::to_array<std::string_view>({ "pacman", "dpkg", "flatpak", "apk" });

// How the errors name an option: one of [config] as --override takes it, the others by their whole key
static std::string_view option_name(const std::string_view key)
{
    return key.starts_with("config.") ? key.substr("config."_len) : key;
}

// The value of an option, or `fallback` if it isn't set. An error if it has another type
template <typename T>
static Result<T> get_option(const Config&          config,
                            const std::string_view key,
                            const T&               fallback,
                            const bool             dont_expand_var = false)
{
    const std::string_view name = option_name(key);
    const toml::node*      node = config.GetTbl().at_path(key).node();

    if constexpr (std::is_same_v<T, std::uint16_t>)
    {
        if (!node)
            return Ok(fallback);
        const std::int64_t value = node->value_exact<std::int64_t>().value_or(-1);
        if (!std::in_range<std::uint16_t>(value))
            return Err("{}: must be a whole number from 0 to 65535", name);
        return Ok(static_cast<std::uint16_t>(value));
    }
    else if constexpr (std::is_same_v<T, std::vector<std::string>>)
    {
        const toml::array* array = node ? node->as_array() : nullptr;
        if (node && (!array || (!array->empty() && !array->is_homogeneous(toml::node_type::string))))
            return Err("{}: must be an array of strings", name);
        return Ok(config.GetValueArrayStr(key, fallback));
    }
    else
    {
        const override_config_value_t* o = config.GetOverride(std::string(key));
        if (node && !node->is<T>() && !(std::is_same_v<T, std::string> && o && o->raw))
            return Err("{}: must be {}", name, std::is_same_v<T, bool> ? "true or false" : "a string");
        return Ok(config.GetValue<T>(key, fallback, dont_expand_var));
    }
}

// The index of `value` in `values`, else an error that lists them
static Result<size_t> option_choice(const std::string_view                  key,
                                    const std::string_view                  value,
                                    const std::span<const std::string_view> values)
{
    if (const auto it = std::ranges::find(values, value); it != values.end())
        return Ok(static_cast<size_t>(it - values.begin()));

    std::string list;
    for (size_t i = 0; i < values.size(); ++i)
        list += fmt::format("{}\"{}\"", i == 0 ? "" : (i + 1 == values.size() ? " or " : ", "), values[i]);
    return Err("{}: '{}' isn't {}", option_name(key), value, list);
}

// The enum value an option names, `names[idx(e)]` being e's, or `fallback` if it isn't set
template <typename Enum>
static Result<Enum> get_choice(const Config&                                         config,
                               const std::string_view                                key,
                               const std::array<std::string_view, idx(Enum::COUNT)>& names,
                               const Enum                                            fallback)
{
    const std::string value = TRY_GET(get_option(config, key, std::string(names[idx(fallback)])));
    return Ok(toe<Enum>(TRY_GET(option_choice(key, value, names))));
}

// An [os.uptime] unit, its singular then its plural, or `fallback` if it isn't set
static Result<std::array<std::string, 2>> get_uptime_unit(const Config&                     config,
                                                          const std::string_view            key,
                                                          const std::array<std::string, 2>& fallback)
{
    const std::vector<std::string> names =
        TRY_GET(get_option(config, key, std::vector<std::string>(fallback.begin(), fallback.end())));
    if (names.size() != 2)
        return Err("{}: must be 2 strings, the singular then the plural", key);
    return Ok(std::array{ names[0], names[1] });
}

// A TOML string, with ESC as \e like the ANSI escapes in tags
static std::string toml_string(const std::string_view str)
{
    std::string ret = TomlAPI::EscapeString(std::string(str));
    replace_str(ret, "\\u001B", "\\e");
    return fmt::format("\"{}\"", ret);
}

// A TOML array of strings, on one line
template <typename Range>
static std::string toml_array(const Range& strs)
{
    std::string ret;
    for (const std::string& str : strs)
        ret += fmt::format("{}{}", ret.empty() ? "" : ", ", toml_string(str));
    return fmt::format("[{}]", ret);
}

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

    for (const auto& [key, o] : m_overrides)
    {
        switch (o.value_type)
        {
            case ValueType::Bool:     SetValueImpl(key, o.bool_value); break;
            case ValueType::String:   SetValueImpl(key, o.string_value); break;
            case ValueType::Int:      SetValueImpl(key, o.int_value); break;
            case ValueType::ArrayStr: SetValueImpl(key, VectorToArray(o.array_value)); break;
            case ValueType::kNone:    break;
        }
    }

    if (const toml::table* tbl = m_tbl["config"].as_table())
    {
        for (const auto& [key, node] : *tbl)
        {
            if (std::ranges::find(config_keys, key.str()) == config_keys.end())
                warn("unknown option '{}' in [config], ignoring it", key.str());
        }
    }

    layout             = TRY_GET(get_option(*this, "config.layout", layout));
    ascii_logo         = TRY_GET(get_option(*this, "config.ascii-logo", ascii_logo));
    image_logo         = TRY_GET(get_option(*this, "config.image-logo", image_logo));
    data_dir           = TRY_GET(get_option(*this, "config.data-dir", data_dir));
    ascii_logo_variant = TRY_GET(get_option(*this, "config.ascii-logo-variant", ascii_logo_variant));
    logo_padding_left  = TRY_GET(get_option(*this, "config.logo-padding-left", logo_padding_left));
    logo_padding_top   = TRY_GET(get_option(*this, "config.logo-padding-top", logo_padding_top));
    layout_padding_top = TRY_GET(get_option(*this, "config.layout-padding-top", layout_padding_top));
    wrap_lines         = TRY_GET(get_option(*this, "config.wrap-lines", wrap_lines));
    percentage_colors  = TRY_GET(get_option(*this, "config.percentage-colors", percentage_colors));

    // Its ${color} tags look like variables to expand_var()
    auto_disks_fmt       = TRY_GET(get_option(*this, "auto.disk.fmt", auto_disks_fmt, true));
    auto_disks_show_dupl = TRY_GET(get_option(*this, "auto.disk.show-duplicated", auto_disks_show_dupl));

    uptime_days  = TRY_GET(get_uptime_unit(*this, "os.uptime.days", uptime_days));
    uptime_hours = TRY_GET(get_uptime_unit(*this, "os.uptime.hours", uptime_hours));
    uptime_mins  = TRY_GET(get_uptime_unit(*this, "os.uptime.mins", uptime_mins));
    uptime_secs  = TRY_GET(get_uptime_unit(*this, "os.uptime.secs", uptime_secs));
    uptime_sep   = TRY_GET(get_option(*this, "os.uptime.separator", uptime_sep));

    pkgs_managers = TRY_GET(get_option(*this, "os.pkgs.pkg-managers", pkgs_managers));
    pacman_dirs   = TRY_GET(get_option(*this, "os.pkgs.pacman-dirs", pacman_dirs));
    dpkg_files    = TRY_GET(get_option(*this, "os.pkgs.dpkg-files", dpkg_files));
    flatpak_dirs  = TRY_GET(get_option(*this, "os.pkgs.flatpak-dirs", flatpak_dirs));
    apk_files     = TRY_GET(get_option(*this, "os.pkgs.apk-files", apk_files));

    const std::vector<std::string> disk_types =
        TRY_GET(get_option(*this, "auto.disk.display-types", auto_disks_types.SetNames()));
    auto_disks_types = {};
    for (const std::string& type : disk_types)
        auto_disks_types.Set(toe<DiskType>(TRY_GET(option_choice("auto.disk.display-types", type, disk_type_names))));

    logo_position = TRY_GET(get_choice(*this, "config.logo-position", logo_position_names, logo_position));
    image_backend = TRY_GET(get_choice(*this, "config.image-backend", image_backend_names, image_backend));

    const std::string units = TRY_GET(
        get_option(*this, "config.byte-units", std::string(byte_unit_names[byte_units == ByteBase::Binary ? 0 : 1])));
    byte_units =
        TRY_GET(option_choice("config.byte-units", units, byte_unit_names)) == 0 ? ByteBase::Binary : ByteBase::Decimal;

    no_logo        = ascii_logo.empty() && image_logo.empty();
    display_distro = ascii_logo == "os";

    // A number of spaces, or a percentage as a string
    std::string offset_str = offset_perc ? fmt::format("{}%", *offset_perc) : fmt::to_string(offset);
    if (const toml::node* node = m_tbl.at_path("config.offset").node())
    {
        if (const std::optional<std::int64_t> spaces = node->value_exact<std::int64_t>())
            offset_str = fmt::to_string(*spaces);
        else if (const std::optional<std::string> str = node->value_exact<std::string>())
            offset_str = *str;
        else
            return Err(R"(offset: must be a number of spaces, or a percentage like "20%")");
    }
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
    else if (const std::optional<std::uint16_t> spaces = str_to_num<std::uint16_t>(offset_str))
    {
        offset = *spaces;
    }
    else
    {
        return Err("offset: '{}' isn't a number of spaces from 0 to 65535, or a percentage like \"20%\"", offset_str);
    }

    if (const toml::table* tbl = m_tbl["colors"].as_table())
    {
        for (const auto& [key, node] : *tbl)
        {
            const override_config_value_t*   o     = GetOverride(fmt::format("colors.{}", key.str()));
            const std::optional<std::string> value = o && o->raw ? o->string_value : node.value<std::string>();
            if (!value)
            {
                warn("color '{}' in [colors] isn't a string, ignoring it", key.str());
                continue;
            }
            const std::string& color = *value;
            const auto it = std::ranges::find(colors_table, key.str(), &std::pair<std::string, std::string>::first);
            if (it != colors_table.end())
                it->second = color;
            else
                colors_table.emplace_back(key.str(), color);
        }
    }

    table_t color_values;
    for (const auto& [name, value] : colors_table)
    {
        if (valid_palette_name(name) && name != "0" && name != "1" &&
            !(name.starts_with("auto") && std::ranges::all_of(name.substr(4), ::isdigit)))
            color_values.insert_or_assign(name, value);
        else
            warn("'{}' can't be a color name, ignoring it", name);
    }

    colors.clear();
    for (const auto& [name, value] : color_values)
        MUST_OK(resolve_color_name(name, color_values, colors), warn("color '{}' ignored: {}", name, _r.error_v()));
    std::erase_if(colors, [](const auto& entry) {
        const std::string& color = entry.second.color;
        if (!color.starts_with('#') || hex_to_rgb(color))
            return false;
        warn("color '{}' ignored: '{}' isn't a #rrggbb color", entry.first, color);
        return true;
    });

    const char* no_color = std::getenv("NO_COLOR");
    if (no_color != nullptr && no_color[0] != '\0')
        args_disable_colors = true;

    return ValidateOptions();
}

Result<> Config::ValidateOptions() const
{
    for (const std::string& name : pkgs_managers)
        TRY(option_choice("os.pkgs.pkg-managers", name, pkg_manager_names));

    if (!ascii_logo.empty() && !display_distro && !fs::exists(ascii_logo))
        return Err("ascii-logo: '{}' doesn't exist", ascii_logo);

    if (!image_logo.empty() && !fs::exists(image_logo))
        return Err("image-logo: '{}' doesn't exist", image_logo);

    if (!image_logo.empty() && image_backend == ImageBackend::None)
        return Err("image-logo needs image-backend (-i) to be kitty or viu");

    if (args_print_logo_only && no_logo)
        return Err("-L prints only the logo, but ascii-logo and image-logo are both empty");

    if (percentage_colors.size() != 3)
        return Err("percentage-colors: needs 3 colors (good, normal and bad), not {}", percentage_colors.size());

    for (const std::string& color : percentage_colors)
    {
        const Result<color_spec_t> spec = resolve_color(color, colors);
        if (!spec.ok())
            return Err("percentage-colors: invalid color '{}': {}", color, spec.error_v());
        const std::string& resolved = spec.get().color;
        if (resolved.starts_with('#') && !hex_to_rgb(resolved))
            return Err("percentage-colors: invalid color '{}': '{}' isn't a #rrggbb color", color, resolved);
    }

    return Ok();
}

bool Config::GenerateConfig(const fs::path& filename)
{
    if (fs::exists(filename) &&
        !ask_user_yn(
            false, "WARNING: config file '{}' already exists. Do you want to overwrite it?", filename.string()))
        return false;

    std::string layout_lines;
    for (const std::string& line : layout)
        layout_lines += fmt::format("    {},\n", toml_string(line));

    std::string colors_lines;
    for (const auto& [name, value] : colors_table)
        colors_lines += fmt::format("{:<7} = {}\n", name, toml_string(value));

    auto out = fmt::output_file(filename.c_str());
    out.print(AUTOCONFIG,
              layout_lines,
              toml_string(ascii_logo),
              toml_string(image_logo),
              toml_string(image_backend_names[idx(image_backend)]),
              toml_string(data_dir),
              toml_string(ascii_logo_variant),
              toml_string(logo_position_names[idx(logo_position)]),
              offset_perc ? toml_string(fmt::format("{}%", *offset_perc)) : fmt::to_string(offset),
              logo_padding_left,
              logo_padding_top,
              layout_padding_top,
              wrap_lines,
              toml_string(byte_unit_names[byte_units == ByteBase::Binary ? 0 : 1]),
              toml_array(percentage_colors),
              colors_lines,
              toml_string(auto_disks_fmt),
              toml_array(auto_disks_types.SetNames()),
              auto_disks_show_dupl,
              toml_array(uptime_days),
              toml_array(uptime_hours),
              toml_array(uptime_mins),
              toml_array(uptime_secs),
              toml_string(uptime_sep),
              toml_array(pkgs_managers),
              toml_array(pacman_dirs),
              toml_array(dpkg_files),
              toml_array(flatpak_dirs),
              toml_array(apk_files));
    return true;
}
