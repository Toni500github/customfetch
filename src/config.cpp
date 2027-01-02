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
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "fmt/format.h"
#include "fmt/ranges.h"
#include "libcufetch/parse.hh"
#include "parse.hpp"
#include "registry.hpp"
#include "texts.hpp"
#include "util/color.hpp"
#include "util/paths.hpp"
#include "util/strings.hpp"
#include "util/term.hpp"

// The tables with our options. The others may be a plugin's
static constexpr auto option_tables =
    std::to_array<std::string_view>({ "config", "auto.disk", "os.uptime", "os.pkgs", "gpu" });

// An option in them, and the field it's read into
struct option_t
{
    std::string_view key;

    // Empty if LoadConfigFile() has more to do than reading it
    std::variant<std::monostate,
                 bool                       Config::*,
                 std::uint16_t              Config::*,
                 std::string                Config::*,
                 std::vector<std::string>   Config::*,
                 std::array<std::string, 2> Config::*>
        field;

    // For ${color} tags, which look like variables to expand_var()
    bool dont_expand_var = false;

    // The biggest value of a number
    std::uint16_t max = UINT16_MAX;
};

// With more, a double would show digits that are not real
static constexpr std::uint16_t max_decimals = 10;

// LoadConfigFile() reads them, and warns about any other
// NOLINTBEGIN(modernize-use-designated-initializers)
// clang-format off
static constexpr auto options = std::to_array<option_t>({
    { "config.layout",              &Config::layout },
    { "config.ascii-logo",          &Config::ascii_logo },
    { "config.image-logo",          &Config::image_logo },
    { "config.image-backend",       {} },
    { "config.data-dir",            &Config::data_dir },
    { "config.ascii-logo-variant",  &Config::ascii_logo_variant },
    { "config.logo-position",       {} },
    { "config.offset",              {} },
    { "config.logo-padding-left",   &Config::logo_padding_left },
    { "config.logo-padding-top",    &Config::logo_padding_top },
    { "config.layout-padding-top",  &Config::layout_padding_top },
    { "config.wrap-lines",          &Config::wrap_lines },
    { "config.async",               &Config::async },
    { "config.byte-units",          {} },
    { "config.decimals",            &Config::decimals, false, max_decimals },
    { "config.percentage-decimals", &Config::percentage_decimals, false, max_decimals },
    { "config.percentage-colors",   &Config::percentage_colors },
    { "config.pci-ids-files",       &Config::pci_ids_files },
    { "auto.disk.fmt",              &Config::auto_disks_fmt, true },
    { "auto.disk.display-types",    {} },
    { "auto.disk.show-duplicated",  &Config::auto_disks_show_dupl },
    { "os.uptime.days",             &Config::uptime_days },
    { "os.uptime.hours",            &Config::uptime_hours },
    { "os.uptime.mins",             &Config::uptime_mins },
    { "os.uptime.secs",             &Config::uptime_secs },
    { "os.uptime.separator",        &Config::uptime_sep },
    { "os.pkgs.pkg-managers",       &Config::pkgs_managers },
    { "os.pkgs.pacman-dirs",        &Config::pacman_dirs },
    { "os.pkgs.dpkg-files",         &Config::dpkg_files },
    { "os.pkgs.flatpak-dirs",       &Config::flatpak_dirs },
    { "os.pkgs.apk-files",          &Config::apk_files },
    { "gpu.amdgpu-ids-files",       &Config::amdgpu_ids_files },
});
// clang-format on
// NOLINTEND(modernize-use-designated-initializers)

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
                            const bool             dont_expand_var = false,
                            const std::uint16_t    max             = UINT16_MAX)
{
    const std::string_view name = option_name(key);
    const toml::node*      node = config.GetTbl().at_path(key).node();

    if constexpr (std::is_same_v<T, std::uint16_t>)
    {
        if (!node)
            return Ok(fallback);
        const std::int64_t value = node->value_exact<std::int64_t>().value_or(-1);
        if (value < 0 || std::cmp_greater(value, max))
            return Err("{}: must be a whole number from 0 to {}", name, max);
        return Ok(static_cast<std::uint16_t>(value));
    }
    else if constexpr (std::is_same_v<T, std::vector<std::string>>)
    {
        const toml::array* array = node ? node->as_array() : nullptr;
        if (node && (!array || (!array->empty() && !array->is_homogeneous(toml::node_type::string))))
            return Err("{}: must be an array of strings", name);
        return Ok(config.GetValueArrayStr(key, fallback));
    }
    // An [os.uptime] unit
    else if constexpr (std::is_same_v<T, std::array<std::string, 2>>)
    {
        const std::vector<std::string> names =
            TRY_GET(get_option(config, key, std::vector<std::string>(fallback.begin(), fallback.end())));
        if (names.size() != 2)
            return Err("{}: must be 2 strings, the singular then the plural", name);
        return Ok(T{ names[0], names[1] });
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

Config::Config(fs::path config_file, fs::path config_dir)
    : m_config_path(std::move(config_file)), m_config_dir_path(std::move(config_dir))
{}

void Config::CreateDefaultFile()
{
    std::error_code ec;
    if (!fs::exists(m_config_dir_path, ec))
    {
        fs::create_directories(m_config_dir_path, ec);
        if (ec)
        {
            warn("can't create the config folder '{}', using the default options: {}",
                 m_config_dir_path.string(),
                 ec.message());
            return;
        }
    }

    // LoadConfigFile() fails if a --config file is missing
    if (m_config_path == m_config_dir_path / "config.toml" && !fs::exists(m_config_path, ec))
    {
        const Result<bool>& written = GenerateConfig(m_config_path);
        if (written.ok())
            info("generated the default config file '{}'", m_config_path.string());
        else
            warn("{}, using the default options", written.error_v());
    }
}

Result<> Config::LoadConfigFile(const fs::path& filename)
{
    std::error_code ec;
    const bool      exists = fs::exists(filename, ec);
    if (!exists && filename != m_config_dir_path / "config.toml")
        return Err("config file '{}' {}", filename.string(), ec ? "can't be accessed" : "doesn't exist");

    // Without the default one, which CreateDefaultFile() couldn't write, the options keep their defaults
    if (exists)
        TRY(LoadFile(filename.string()));
    debug("config file = '{}'{}", filename.string(), exists ? "" : ", which doesn't exist");

    for (const auto& [key, o] : m_overrides)
    {
        debug("the command line sets '{}'", key);
        switch (o.value_type)
        {
            case ValueType::Bool:     SetValueImpl(key, o.bool_value); break;
            case ValueType::String:   SetValueImpl(key, o.string_value); break;
            case ValueType::Int:      SetValueImpl(key, o.int_value); break;
            case ValueType::ArrayStr: SetValueImpl(key, VectorToArray(o.array_value)); break;
            case ValueType::kNone:    break;
        }
    }

    // Every invalid option, to show them all at once
    std::vector<std::string> errors;
    const auto&              read = [&](auto& option, auto&& value) {
        if (value.ok())
            option = std::move(value.get());
        else
            errors.push_back(std::move(value.error_v()));
    };

    for (const std::string_view name : option_tables)
    {
        const toml::node* node = m_tbl.at_path(name).node();
        if (!node)
            continue;
        if (!node->is_table())
        {
            errors.push_back(fmt::format("{}: is a table, set one of its options", name));
            continue;
        }

        for (const auto& [key, value] : *node->as_table())
        {
            if (std::ranges::find(options, fmt::format("{}.{}", name, key.str()), &option_t::key) == options.end())
                warn("unknown option '{}' in [{}], ignoring it", key.str(), name);
        }
    }

    for (const option_t& option : options)
        std::visit(
            [&]<typename T>(const T field) {
                if constexpr (!std::is_same_v<T, std::monostate>)
                    read(this->*field, get_option(*this, option.key, this->*field, option.dont_expand_var, option.max));
            },
            option.field);

    std::vector<std::string> disk_types = auto_disks_types.SetNames();
    read(disk_types, get_option(*this, "auto.disk.display-types", disk_types));
    auto_disks_types = {};
    for (const std::string& type : disk_types)
    {
        size_t i = 0;
        read(i, option_choice("auto.disk.display-types", type, disk_type_names));
        auto_disks_types.Set(toe<DiskType>(i));
    }

    read(logo_position, get_choice(*this, "config.logo-position", logo_position_names, logo_position));
    read(image_backend, get_choice(*this, "config.image-backend", image_backend_names, image_backend));

    size_t      unit  = byte_units == ByteBase::Binary ? 0 : 1;
    std::string units = std::string(byte_unit_names[unit]);
    read(units, get_option(*this, "config.byte-units", units));
    read(unit, option_choice("config.byte-units", units, byte_unit_names));
    byte_units = unit == 0 ? ByteBase::Binary : ByteBase::Decimal;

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
            errors.emplace_back(R"(offset: must be a number of spaces, or a percentage like "20%")");
    }
    offset_perc.reset();
    if (offset_str.ends_with('%'))
    {
        const std::string perc = offset_str.substr(0, offset_str.size() - 1);
        char*             end  = nullptr;
        const float       f    = std::strtof(perc.c_str(), &end);
        if (perc.empty() || end != perc.c_str() + perc.size() || !(f >= 0 && f <= 100))
            errors.push_back(fmt::format("offset: '{}' isn't a percentage from 0 to 100 like \"20%\"", offset_str));
        else
            offset_perc = f;
    }
    else if (const std::optional<std::uint16_t> spaces = str_to_num<std::uint16_t>(offset_str))
    {
        offset = *spaces;
    }
    else
    {
        errors.push_back(fmt::format("offset: '{}' isn't a number of spaces from 0 to {}, or a percentage like \"20%\"",
                                     offset_str,
                                     UINT16_MAX));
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
        if (valid_color_name(name))
            color_values.insert_or_assign(name, value);
        else
            warn("'{}' can't be a color name, ignoring it", name);
    }

    colors.clear();
    for (const auto& [name, value] : color_values)
        MUST_OK(resolve_color_name(name, color_values, colors), warn("color '{}' ignored: {}", name, _r.error_v()));

    const char* no_color = std::getenv("NO_COLOR");
    if (no_color != nullptr && no_color[0] != '\0')
        args_disable_colors = true;

    for (std::string& error : ValidateOptions())
        errors.push_back(std::move(error));
    if (errors.empty())
        return Ok();

    // The layout's malformed tags too, since nothing gets to parse it
    const std::vector<std::string>& lines = args_layout.empty() ? layout : args_layout;
    for (size_t i = 0; i < lines.size(); ++i)
        if (const Result<ParsedString>& line = ParsedString::Parse(lines[i], LineKind::Layout, g_registry); !line.ok())
            errors.push_back(fmt::format("layout line {}, at {}", i + 1, line.error_v()));

    // The lists help to fix the config
    if (args_list_modules || args_list_logos)
    {
        for (const std::string& error : errors)
            warn("{}", error);
        return Ok();
    }
    return Err(fmt::to_string(fmt::join(errors, "\n")));
}

std::vector<std::string> Config::ValidateOptions() const
{
    std::vector<std::string> errors;

    for (const std::string& name : pkgs_managers)
        if (const Result<size_t>& choice = option_choice("os.pkgs.pkg-managers", name, pkg_manager_names); !choice.ok())
            errors.push_back(choice.error_v());

    std::error_code ec;
    if (!ascii_logo.empty() && !display_distro && !fs::exists(ascii_logo, ec))
        errors.push_back(fmt::format("ascii-logo: '{}' {}", ascii_logo, ec ? "can't be accessed" : "doesn't exist"));
    if (!display_distro && fs::is_directory(ascii_logo, ec))
        errors.push_back(fmt::format("ascii-logo: '{}' is a folder", ascii_logo));

    if (!image_logo.empty() && !fs::exists(image_logo, ec))
        errors.push_back(fmt::format("image-logo: '{}' {}", image_logo, ec ? "can't be accessed" : "doesn't exist"));

    if (!image_logo.empty() && image_backend == ImageBackend::None)
        errors.emplace_back("image-logo needs image-backend (-i) to be kitty or viu");

    if (args_print_logo_only && no_logo)
        errors.emplace_back("-L prints only the logo, but ascii-logo and image-logo are both empty");

    if (percentage_colors.size() != 3)
        errors.push_back(
            fmt::format("percentage-colors: needs 3 colors (good, normal and bad), not {}", percentage_colors.size()));

    for (const std::string& color : percentage_colors)
        if (const Result<color_spec_t>& spec = resolve_color(color, colors); !spec.ok())
            errors.push_back(fmt::format("percentage-colors: invalid color '{}': {}", color, spec.error_v()));

    return errors;
}

Result<bool> Config::GenerateConfig(const fs::path& filename)
{
    std::error_code ec;
    if (fs::exists(filename, ec) &&
        !ask_user_yn(false, "config file '{}' already exists. Do you want to overwrite it?", filename.string()))
        return Ok(false);

    // Only our own folder, since another path may be mistyped
    if (filename.parent_path() == m_config_dir_path)
        fs::create_directories(m_config_dir_path, ec);

    std::string layout_lines;
    for (const std::string& line : layout)
        layout_lines += fmt::format("    {},\n", toml_string(line));

    std::string colors_lines;
    for (const auto& [name, value] : colors_table)
    {
        const bool bare_key =
            std::ranges::all_of(name, [](const unsigned char c) { return std::isalnum(c) || c == '-' || c == '_'; });
        colors_lines += fmt::format("{:<7} = {}\n", bare_key ? name : toml_string(name), toml_string(value));
    }

    const std::string& content =
        fmt::format(AUTOCONFIG,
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
                    async,
                    toml_string(byte_unit_names[byte_units == ByteBase::Binary ? 0 : 1]),
                    decimals,
                    percentage_decimals,
                    toml_array(percentage_colors),
                    toml_array(pci_ids_files),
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
                    toml_array(apk_files),
                    toml_array(amdgpu_ids_files));
    if (!SaveFile(content, filename.string()))
        return Err("can't write config file '{}': {}", filename.string(), std::strerror(errno));
    return Ok(true);
}
