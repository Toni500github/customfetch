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

#include <gio/gio.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "config.hpp"
#include "core_modules.hh"
#include "dotenv.hpp"
#include "dylib.hpp"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "libcufetch/cufetch.hh"
#include "rapidxml-1.13/rapidxml.hpp"
#include "switch_fnv1a.hpp"
#include "util/exec.hpp"
#include "util/files.hpp"
#include "util/paths.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

using theme_info_t  = std::array<std::string, 3>;  // [theme, icon_theme, font]
using cursor_info_t = std::array<std::string, 2>;  // [name, size]

enum : std::uint8_t
{
    THEME_NAME,
    THEME_ICON,
    THEME_FONT
};

enum : std::uint8_t
{
    CURSOR_NAME,
    CURSOR_SIZE
};

// The DE's name, for where it keeps its theme settings; empty if there's none
static std::string de_name()
{
    const Result<std::string>& de = user_de_name(nullptr);
    return de.ok() ? de.get() : "";
}

// The gsettings schema of the DE's interface settings
static const char* interface_schema()
{
    const std::string& de = str_tolower(de_name());
    if (de == "cinnamon")
        return "org.cinnamon.desktop.interface";
    if (de == "mate")
        return "org.mate.interface";
    return "org.gnome.desktop.interface";
}

// A gsettings key without its quotes, or an empty string if it can't be read
static std::string gsettings_get(const char* schema_id, const char* key)
{
    std::string ret;
    try
    {
        // By its soname, since the plain .so is only in the development packages
        dylib::library lib("libgio-2.0.so.0");

        auto get_default_source =
            lib.get_function<decltype(g_settings_schema_source_get_default)>("g_settings_schema_source_get_default");
        auto source_lookup =
            lib.get_function<decltype(g_settings_schema_source_lookup)>("g_settings_schema_source_lookup");
        auto schema_has_key = lib.get_function<decltype(g_settings_schema_has_key)>("g_settings_schema_has_key");
        auto schema_unref   = lib.get_function<decltype(g_settings_schema_unref)>("g_settings_schema_unref");
        auto settings_new   = lib.get_function<decltype(g_settings_new_full)>("g_settings_new_full");
        auto settings_get   = lib.get_function<decltype(g_settings_get_value)>("g_settings_get_value");
        auto object_unref   = lib.get_function<decltype(g_object_unref)>("g_object_unref");
        auto variant_print  = lib.get_function<decltype(g_variant_print)>("g_variant_print");
        auto variant_unref  = lib.get_function<decltype(g_variant_unref)>("g_variant_unref");
        auto glib_free      = lib.get_function<decltype(g_free)>("g_free");

        GSettingsSchemaSource* source = get_default_source();
        GSettingsSchema*       schema = source ? source_lookup(source, schema_id, true) : nullptr;
        if (!schema)
            return "";

        // Keep GIO from loading gvfs, which connects to D-Bus and isn't needed to read settings.
        // Only the first time, since GLib's threads may read the environment later
        if (!g_core_state.gio_started)
        {
            g_core_state.gio_started = true;
            const bool user_vfs      = std::getenv("GIO_USE_VFS") != nullptr;
            setenv("GIO_USE_VFS", "local", 0);
            lib.get_function<decltype(g_vfs_get_default)>("g_vfs_get_default")();
            // The programs in $(cmd) may need gvfs
            if (!user_vfs)
                unsetenv("GIO_USE_VFS");
        }

        // GLib aborts on a key that isn't in the schema
        if (schema_has_key(schema, key))
        {
            GSettings* settings = settings_new(schema, nullptr, nullptr);
            GVariant*  value    = settings_get(settings, key);
            char*      text     = variant_print(value, false);
            ret                 = text;
            glib_free(text);
            variant_unref(value);
            object_unref(settings);
        }
        schema_unref(schema);
    }
    catch (const dylib::exception& e)
    {
        debug("{}", e.what());
        // Cheaper than a fork that fails, for each key
        if (which("gsettings") == UNKNOWN)
            return "";

        Result<std::string> output = read_exec({ "gsettings", "get", schema_id, key });
        if (!output.ok())
            return "";
        ret = std::move(output.get());
    }

    std::erase(ret, '\'');
    return ret;
}

// The GTK version argument of $<theme.gtk(3).name>
static Result<int> gtk_version(const callback_info_t* cb_info)
{
    const auto gtk = std::ranges::find(cb_info->module_args, "gtk", &module_arg_t::name);
    if (gtk == cb_info->module_args.end() || gtk->value.empty())
        return Err("no GTK version given, e.g. $<theme.gtk(3).name>");

    const std::optional<int> ver = str_to_num<int>(gtk->value);
    if (!ver)
        return Err("GTK version '{}' isn't a number", gtk->value);

    return Ok(*ver);
}

// Values from xfce4's xsettings, each by its path as { "Net", "ThemeName" }. What isn't there stays empty
template <size_t N>
static std::array<std::string, N> get_xsettings_xfce4(
    const std::array<std::pair<std::string_view, std::string_view>, N>& paths)
{
    std::array<std::string, N> ret;
    const fs::path&            file =
        g_config->GetConfigDirPath().parent_path() / "xfce4/xfconf/xfce-perchannel-xml/xsettings.xml";
    std::ifstream f(file, std::ios::in);
    if (!f.is_open())
        return ret;

    std::string              buffer(std::istreambuf_iterator<char>{ f }, std::istreambuf_iterator<char>{});
    rapidxml::xml_document<> doc;
    try
    {
        doc.parse<0>(buffer.data());
    }
    catch (const rapidxml::parse_error& e)
    {
        debug("{}: {}", file.string(), e.what());
        return ret;
    }

    const auto& find_property = [](const rapidxml::xml_node<>* parent, const std::string_view name) {
        const rapidxml::xml_node<>* node = parent ? parent->first_node("property") : nullptr;
        for (; node; node = node->next_sibling("property"))
            if (const auto* attr = node->first_attribute("name"); attr && attr->value() == name)
                break;
        return node;
    };

    for (size_t i = 0; i < N; i++)
    {
        const auto& [group, name] = paths[i];
        if (const auto* property = find_property(find_property(doc.first_node("channel"), group), name))
            if (const auto* value = property->first_attribute("value"))
                ret[i] = value->value();
    }
    return ret;
}

static std::string get_auto_gtk_format(const std::string_view gtk2,
                                       const std::string_view gtk3,
                                       const std::string_view gtk4)
{
    if (!gtk2.empty() && !gtk3.empty() && !gtk4.empty())
    {
        if (gtk2 == gtk3 && gtk2 == gtk4)
            return fmt::format("{} [GTK2/3/4]", gtk4);
        else if (gtk2 == gtk3)
            return fmt::format("{} [GTK2/3], {} [GTK4]", gtk2, gtk4);
        else if (gtk4 == gtk3)
            return fmt::format("{} [GTK2], {} [GTK3/4]", gtk2, gtk4);
        else
            return fmt::format("{} [GTK2], {} [GTK3], {} [GTK4]", gtk2, gtk3, gtk4);
    }

    else if (!gtk3.empty() && !gtk4.empty())
    {
        if (gtk3 == gtk4)
            return fmt::format("{} [GTK3/4]", gtk4);
        else
            return fmt::format("{} [GTK3], {} [GTK4]", gtk3, gtk4);
    }

    else if (!gtk2.empty() && !gtk3.empty())
    {
        if (gtk2 == gtk3)
            return fmt::format("{} [GTK2/3]", gtk3);
        else
            return fmt::format("{} [GTK2], {} [GTK3]", gtk2, gtk3);
    }

    else if (!gtk4.empty())
        return fmt::format("{} [GTK4]", gtk4);
    else if (!gtk3.empty())
        return fmt::format("{} [GTK3]", gtk3);
    else if (!gtk2.empty())
        return fmt::format("{} [GTK2]", gtk2);

    return "";
}

// The settings readers below leave what they don't find empty
static Result<std::string> found_or_err(const std::string& str, const std::string_view what)
{
    if (str.empty())
        return Err("no {} found", what);

    return Ok(str);
}

static Result<int> cursor_size_to_num(const std::string& size)
{
    const std::optional<int> num = str_to_num<int>(size);
    if (!num)
        return Err("cursor size '{}' isn't a number", size);
    return Ok(*num);
}

//
//
// 1. Cursor
//
static cursor_info_t get_cursor_xresources()
{
    std::string        cursor_name, cursor_size;
    const std::string& path = expand_var("~/.Xresources");
    std::ifstream      f(path, std::ios::in);
    if (!f.is_open())
        return { cursor_name, cursor_size };

    std::string line;
    while ((cursor_name.empty() || cursor_size.empty()) && std::getline(f, line))
    {
        if (line.starts_with("Xcursor.theme:"))
        {
            cursor_name = get_file_value(line, "Xcursor.theme:"_len);
            strip(cursor_name);
        }

        else if (line.starts_with("Xcursor.size:"))
        {
            cursor_size = get_file_value(line, "Xcursor.size:"_len);
            strip(cursor_size);
        }
    }

    return { cursor_name, cursor_size };
}

static cursor_info_t get_cursor_gsettings()
{
    // MATE's interface schema has no cursor
    const char* schema = str_tolower(de_name()) == "mate" ? "org.mate.peripherals-mouse" : interface_schema();
    return { gsettings_get(schema, "cursor-theme"), gsettings_get(schema, "cursor-size") };
}

static cursor_info_t get_gtk_cursor_config(const std::string& path)
{
    Dotenv config;
    if (!config.load(path, path.ends_with(".ini")))
        return {};

    return { config.get("gtk-cursor-theme-name"), config.get("gtk-cursor-theme-size") };
}

static cursor_info_t get_cursor_from_gtk_configs(const std::uint8_t ver)
{
    const std::string&               config_dir = g_config->GetConfigDirPath().parent_path().string();
    const std::array<std::string, 6> paths      = { fmt::format("{}/gtk-{}.0/settings.ini", config_dir, ver),
                                                    fmt::format("{}/gtk-{}.0/gtkrc", config_dir, ver),
                                                    fmt::format("{}/gtkrc-{}.0", config_dir, ver),
                                                    fmt::format("{}/.gtkrc-{}.0", std::getenv("HOME"), ver),
                                                    fmt::format("{}/.gtkrc-{}.0-kde", std::getenv("HOME"), ver),
                                                    fmt::format("{}/.gtkrc-{}.0-kde4", std::getenv("HOME"), ver) };

    for (const std::string& path : paths)
    {
        const cursor_info_t& result = get_gtk_cursor_config(path);
        if (result != cursor_info_t{})
            return result;
    }
    return {};
}

static cursor_info_t get_de_cursor(const std::string_view de_name)
{
    switch (fnv1a32::hash(str_tolower(std::string(de_name))))
    {
        case "xfce"_fnv1a32:
        case "xfce4"_fnv1a32:
        {
            debug("getting info on xfce4");
            return get_xsettings_xfce4<2>({ { { "Gtk", "CursorThemeName" }, { "Gtk", "CursorThemeSize" } } });
        }

        default: return {};
    }
}

//
//
// 2. GTK theme
//
static theme_info_t get_gtk_theme_config(const std::string& path)
{
    Dotenv config;
    if (!config.load(path, path.ends_with(".ini")))
        return {};

    return { config.get("gtk-theme-name"), config.get("gtk-icon-theme-name"), config.get("gtk-font-name") };
}

static theme_info_t get_gtk_theme_gsettings()
{
    const char* schema = interface_schema();
    return { gsettings_get(schema, "gtk-theme"),
             gsettings_get(schema, "icon-theme"),
             gsettings_get(schema, "font-name") };
}

// `value` is a theme_info_t index. A file can have only some of them, as KDE's without a theme name
static std::string get_gtk_theme_from_configs(const std::uint8_t ver, const size_t value)
{
    const std::string&               config_dir = g_config->GetConfigDirPath().parent_path().string();
    const std::array<std::string, 6> paths      = { fmt::format("{}/gtk-{}.0/settings.ini", config_dir, ver),
                                                    fmt::format("{}/gtk-{}.0/gtkrc", config_dir, ver),
                                                    fmt::format("{}/gtkrc-{}.0", config_dir, ver),
                                                    fmt::format("{}/.gtkrc-{}.0", std::getenv("HOME"), ver),
                                                    fmt::format("{}/.gtkrc-{}.0-kde", std::getenv("HOME"), ver),
                                                    fmt::format("{}/.gtkrc-{}.0-kde4", std::getenv("HOME"), ver) };

    for (const auto& path : paths)
    {
        const theme_info_t& result = get_gtk_theme_config(path);
        if (!result[value].empty())
            return result[value];
    }
    return get_gtk_theme_gsettings()[value];
}

static std::string get_de_gtk_theme(const std::string_view de_name, const std::uint8_t ver, const size_t value)
{
    switch (fnv1a32::hash(str_tolower(std::string(de_name))))
    {
        case "xfce"_fnv1a32:
        case "xfce4"_fnv1a32:
        {
            debug("getting info on xfce4");
            const theme_info_t& result = get_xsettings_xfce4<3>(
                { { { "Net", "ThemeName" }, { "Net", "IconThemeName" }, { "Gtk", "FontName" } } });
            if (!result[value].empty())
                return result[value];
        }
        break;

        default: break;
    }
    return get_gtk_theme_from_configs(ver, value);
}

MODFUNC(theme_gtk_name)
{
    const int ver = TRY_GET(gtk_version(cb_info));
    return found_or_err(get_de_gtk_theme(de_name(), ver, THEME_NAME), "GTK theme");
}

MODFUNC(theme_gtk_icon)
{
    const int ver = TRY_GET(gtk_version(cb_info));
    return found_or_err(get_de_gtk_theme(de_name(), ver, THEME_ICON), "GTK icon theme");
}

MODFUNC(theme_gtk_font)
{
    const int ver = TRY_GET(gtk_version(cb_info));
    return found_or_err(get_de_gtk_theme(de_name(), ver, THEME_FONT), "GTK font");
}

MODFUNC(theme_gtk_all_name)
{
    const std::string& de = de_name();
    return found_or_err(get_auto_gtk_format(get_de_gtk_theme(de, 2, THEME_NAME),
                                            get_de_gtk_theme(de, 3, THEME_NAME),
                                            get_de_gtk_theme(de, 4, THEME_NAME)),
                        "GTK2/3/4 theme");
}

MODFUNC(theme_gtk_all_icon)
{
    const std::string& de = de_name();
    return found_or_err(get_auto_gtk_format(get_de_gtk_theme(de, 2, THEME_ICON),
                                            get_de_gtk_theme(de, 3, THEME_ICON),
                                            get_de_gtk_theme(de, 4, THEME_ICON)),
                        "GTK2/3/4 icon theme");
}

MODFUNC(theme_gtk_all_font)
{
    const std::string& de = de_name();
    return found_or_err(get_auto_gtk_format(get_de_gtk_theme(de, 2, THEME_FONT),
                                            get_de_gtk_theme(de, 3, THEME_FONT),
                                            get_de_gtk_theme(de, 4, THEME_FONT)),
                        "GTK2/3/4 font");
}

MODFUNC(theme_gsettings_name)
{
    const theme_info_t& result = get_gtk_theme_gsettings();
    return found_or_err(result[THEME_NAME], "gsettings theme");
}

MODFUNC(theme_gsettings_icon)
{
    const theme_info_t& result = get_gtk_theme_gsettings();
    return found_or_err(result[THEME_ICON], "gsettings icon theme");
}

MODFUNC(theme_gsettings_font)
{
    const theme_info_t& result = get_gtk_theme_gsettings();
    return found_or_err(result[THEME_FONT], "gsettings font");
}

MODFUNC(theme_gsettings_cursor_name)
{
    const cursor_info_t& result = get_cursor_gsettings();
    return found_or_err(result[CURSOR_NAME], "gsettings cursor theme");
}

MODFUNC2(int, theme_gsettings_cursor_size)
{
    return cursor_size_to_num(TRY_GET(found_or_err(get_cursor_gsettings()[CURSOR_SIZE], "gsettings cursor size")));
}

static constexpr std::array<cursor_info_t (*)(), 6> funcs{ []() { return get_de_cursor(de_name()); },
                                                           []() { return get_cursor_from_gtk_configs(4); },
                                                           []() { return get_cursor_from_gtk_configs(3); },
                                                           []() { return get_cursor_from_gtk_configs(2); },
                                                           get_cursor_xresources,
                                                           get_cursor_gsettings };

MODFUNC(theme_cursor_name)
{
    cursor_info_t result;

    for (const auto& method : funcs)
    {
        result = method();
        if (result != cursor_info_t{})
            break;
    }

    if (result[CURSOR_NAME].empty())
        return Err("no cursor theme found in the DE settings, GTK configs, ~/.Xresources or gsettings");

    return Ok(result[CURSOR_NAME]);
}

MODFUNC2(int, theme_cursor_size)
{
    cursor_info_t result;

    for (const auto& method : funcs)
    {
        result = method();
        if (result != cursor_info_t{})
            break;
    }

    if (result[CURSOR_SIZE].empty())
        return Err("no cursor size found in the DE settings, GTK configs, ~/.Xresources or gsettings");

    return cursor_size_to_num(result[CURSOR_SIZE]);
}
