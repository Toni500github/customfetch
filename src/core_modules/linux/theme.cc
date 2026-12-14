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

#include <array>
#include <charconv>
#include <cstdint>
#include <fstream>

#include "config.hpp"
#include "core_modules.hh"
#include "dylib.hpp"
#include "fmt/format.h"
#include "rapidxml-1.13/rapidxml.hpp"
#include "switch_fnv1a.hpp"
#include "util/exec.hpp"
#include "util/files.hpp"
#include "util/paths.hpp"
#include "util/strings.hpp"

#if USE_DCONF
#  include <client/dconf-client.h>
#  include <glib/gvariant.h>
#endif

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

/**
 * Where the DE keeps its interface settings
 * @param dconf Get the dconf path instead of the gsettings schema
 **/
static const char* interface_settings(const bool dconf)
{
    const std::string& de = de_name();
    if (de == "cinnamon")
        return dconf ? "/org/cinnamon/desktop/interface/" : "org.cinnamon.desktop.interface";
    if (de == "mate")
        return dconf ? "/org/mate/interface/" : "org.mate.interface";
    return dconf ? "/org/gnome/desktop/interface/" : "org.gnome.desktop.interface";
}

// The GTK version argument of $<theme.gtk(3).name>
static Result<int> gtk_version(const callback_info_t* cb_info)
{
    const module_args_t* module_arg = cb_info ? cb_info->module_args : nullptr;
    while (module_arg && module_arg->name != "gtk")
        module_arg = module_arg->next;
    if (!module_arg)
        return Err("no GTK version given, e.g. $<theme.gtk(3).name>");

    const std::string& value = module_arg->value;
    int                ver   = 0;
    if (std::from_chars(value.data(), value.data() + value.size(), ver).ec != std::errc())
        return Err("GTK version '{}' isn't a number", value);

    return Ok(ver);
}

static std::string get_xsettings_xfce4(const std::string_view property, const std::string_view subproperty)
{
    static bool                     done = false;
    static rapidxml::xml_document<> doc;
    static std::string              buffer;

    if (!done)
    {
        const fs::path& path =
            g_config->GetConfigDirPath().parent_path() / "xfce4/xfconf/xfce-perchannel-xml/xsettings.xml";
        std::ifstream f(path, std::ios::in);
        if (!f.is_open())
            return "";

        buffer.assign(std::istreambuf_iterator<char>{ f }, std::istreambuf_iterator<char>());
        buffer.push_back('\0');

        doc.parse<0>(&buffer[0]);
        done = true;
    }

    rapidxml::xml_node<>* node1 = doc.first_node("channel")->first_node("property");
    for (; node1 && std::string_view(node1->first_attribute("name")->value()) != property;
         node1 = node1->next_sibling("property"))
        ;

    rapidxml::xml_node<>* node2 = node1->first_node("property");
    for (; node2; node2 = node2->next_sibling())
    {
        if (std::string_view(node2->first_attribute("name")->value()) == subproperty && node2->first_attribute("value"))
            return node2->first_attribute("value")->value();
    }

    return "";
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

// The settings readers below leave what they don't find empty. gtk_ver 0 leaves the GTK version out
static Result<std::string> found_or_err(const std::string& str, const std::string_view what, const int gtk_ver = 0)
{
    if (str.empty())
    {
        if (gtk_ver != 0)
            return Err("no GTK{} {} found", gtk_ver, what);
        return Err("no {} found", what);
    }

    return Ok(str);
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

    std::uint16_t iter_index = 0;
    std::string   line;
    while (std::getline(f, line) && iter_index < 2)
    {
        if (line.starts_with("Xcursor.theme:"))
        {
            get_file_value(iter_index, line, cursor_name, "Xcursor.theme:"_len);
            strip(cursor_name);
        }

        else if (line.starts_with("Xcursor.size:"))
        {
            get_file_value(iter_index, line, cursor_size, "Xcursor.size:"_len);
            strip(cursor_size);
        }
    }

    return { cursor_name, cursor_size };
}

static cursor_info_t get_cursor_dconf()
{
    std::string cursor, cursor_size;
#if USE_DCONF
    try
    {
        dylib::library lib("dconf", dylib::decorations::os_default());

        auto dconf_client_new     = lib.get_function<DConfClient*()>("dconf_client_new");
        auto dconf_client_read    = lib.get_function<GVariant*(DConfClient*, const char*)>("dconf_client_read");
        auto g_variant_get_string = lib.get_function<const gchar*(GVariant*, gsize*)>("g_variant_get_string");
        auto g_variant_get_int32  = lib.get_function<gint32(GVariant*)>("g_variant_get_int32");

        debug("calling {}", __PRETTY_FUNCTION__);
        DConfClient*      client    = dconf_client_new();
        const std::string interface = interface_settings(true);
        GVariant*         variant;

        variant = dconf_client_read(client, (interface + "cursor-theme").c_str());
        if (variant)
            cursor = g_variant_get_string(variant, nullptr);

        variant = dconf_client_read(client, (interface + "cursor-size").c_str());
        if (variant)
            cursor_size = fmt::to_string(g_variant_get_int32(variant));
    }
    catch (const dylib::exception& e)
    {
        debug("{}", e.what());
        return {};
    }
#endif
    return { cursor, cursor_size };
}

static cursor_info_t get_cursor_gsettings()
{
    const cursor_info_t& dconf = get_cursor_dconf();
    if (dconf != cursor_info_t{})
        return dconf;

    const char* schema = interface_settings(false);

    std::string cursor;
    read_exec({ "gsettings", "get", schema, "cursor-theme" }, cursor);
    std::erase(cursor, '\'');

    std::string cursor_size;
    read_exec({ "gsettings", "get", schema, "cursor-size" }, cursor_size);
    std::erase(cursor_size, '\'');

    return { cursor, cursor_size };
}

static cursor_info_t get_gtk_cursor_config(const std::string& path)
{
    std::string   cursor, cursor_size;
    std::ifstream f(path, std::ios::in);
    if (!f.is_open())
        return { cursor, cursor_size };

    std::string   line;
    std::uint16_t iter_index = 0;
    while (std::getline(f, line) && iter_index < 2)
    {
        if (line.starts_with("gtk-cursor-theme-name="))
            get_file_value(iter_index, line, cursor, "gtk-cursor-theme-name="_len);

        else if (line.starts_with("gtk-cursor-theme-size="))
            get_file_value(iter_index, line, cursor_size, "gtk-cursor-theme-size="_len);
    }

    return { cursor, cursor_size };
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
            return { get_xsettings_xfce4("Gtk", "CursorThemeName"), get_xsettings_xfce4("Gtk", "CursorThemeSize") };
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
    std::string   theme, icon_theme, font;
    std::ifstream f(path, std::ios::in);
    if (!f.is_open())
        return { theme, icon_theme, font };

    std::string   line;
    std::uint16_t iter_index = 0;
    while (std::getline(f, line) && iter_index < 3)
    {
        if (line.starts_with("gtk-theme-name="))
            get_file_value(iter_index, line, theme, "gtk-theme-name="_len);

        else if (line.starts_with("gtk-icon-theme-name="))
            get_file_value(iter_index, line, icon_theme, "gtk-icon-theme-name="_len);

        else if (line.starts_with("gtk-font-name="))
            get_file_value(iter_index, line, font, "gtk-font-name="_len);
    }

    return { theme, icon_theme, font };
}

static theme_info_t get_gtk_theme_dconf()
{
    std::string theme, icon_theme, font;
#if USE_DCONF
    try
    {
        dylib::library lib("dconf", dylib::decorations::os_default());

        auto dconf_client_new     = lib.get_function<DConfClient*()>("dconf_client_new");
        auto dconf_client_read    = lib.get_function<GVariant*(DConfClient*, const char*)>("dconf_client_read");
        auto g_variant_get_string = lib.get_function<const gchar*(GVariant*, gsize*)>("g_variant_get_string");

        debug("calling {}", __PRETTY_FUNCTION__);
        DConfClient*      client    = dconf_client_new();
        const std::string interface = interface_settings(true);
        GVariant*         variant;

        variant = dconf_client_read(client, (interface + "gtk-theme").c_str());
        if (variant)
            theme = g_variant_get_string(variant, nullptr);

        variant = dconf_client_read(client, (interface + "icon-theme").c_str());
        if (variant)
            icon_theme = g_variant_get_string(variant, nullptr);

        variant = dconf_client_read(client, (interface + "font-name").c_str());
        if (variant)
            font = g_variant_get_string(variant, nullptr);
    }
    catch (const dylib::exception& e)
    {
        debug("{}", e.what());
        return {};
    }
#endif
    return { theme, icon_theme, font };
}

static theme_info_t get_gtk_theme_gsettings()
{
    const theme_info_t& dconf = get_gtk_theme_dconf();
    if (dconf != theme_info_t{})
        return dconf;

    const char* schema = interface_settings(false);
    std::string theme, icon_theme, font;

    read_exec({ "gsettings", "get", schema, "gtk-theme" }, theme);
    std::erase(theme, '\'');

    read_exec({ "gsettings", "get", schema, "icon-theme" }, icon_theme);
    std::erase(icon_theme, '\'');

    read_exec({ "gsettings", "get", schema, "font-name" }, font);
    std::erase(font, '\'');

    return { theme, icon_theme, font };
}

static theme_info_t get_gtk_theme_from_configs(const std::uint8_t ver)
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
        if (result != theme_info_t{})
            return result;
    }
    return get_gtk_theme_gsettings();
}

static theme_info_t get_de_gtk_theme(const std::string_view de_name, const std::uint8_t ver)
{
    switch (fnv1a32::hash(str_tolower(std::string(de_name))))
    {
        case "xfce"_fnv1a32:
        case "xfce4"_fnv1a32:
        {
            debug("getting info on xfce4");
            return { get_xsettings_xfce4("Net", "ThemeName"),
                     get_xsettings_xfce4("Net", "IconThemeName"),
                     get_xsettings_xfce4("Gtk", "FontName") };
        }

        default: return get_gtk_theme_from_configs(ver);
    }
}

MODFUNC(theme_gtk_name)
{
    const int           ver    = TRY_GET(gtk_version(cb_info));
    const theme_info_t& result = get_de_gtk_theme(de_name(), ver);

    return found_or_err(result[THEME_NAME], "theme", ver);
}

MODFUNC(theme_gtk_icon)
{
    const int           ver    = TRY_GET(gtk_version(cb_info));
    const theme_info_t& result = get_de_gtk_theme(de_name(), ver);

    return found_or_err(result[THEME_ICON], "icon theme", ver);
}

MODFUNC(theme_gtk_font)
{
    const int           ver    = TRY_GET(gtk_version(cb_info));
    const theme_info_t& result = get_de_gtk_theme(de_name(), ver);

    return found_or_err(result[THEME_FONT], "font", ver);
}

MODFUNC(theme_gtk_all_name)
{
    const std::string&  de          = de_name();
    const theme_info_t& result_gtk2 = get_de_gtk_theme(de, 2);
    const theme_info_t& result_gtk3 = get_de_gtk_theme(de, 3);
    const theme_info_t& result_gtk4 = get_de_gtk_theme(de, 4);

    return found_or_err(get_auto_gtk_format(result_gtk2[THEME_NAME], result_gtk3[THEME_NAME], result_gtk4[THEME_NAME]),
                        "GTK2/3/4 theme");
}

MODFUNC(theme_gtk_all_icon)
{
    const std::string&  de          = de_name();
    const theme_info_t& result_gtk2 = get_de_gtk_theme(de, 2);
    const theme_info_t& result_gtk3 = get_de_gtk_theme(de, 3);
    const theme_info_t& result_gtk4 = get_de_gtk_theme(de, 4);

    return found_or_err(get_auto_gtk_format(result_gtk2[THEME_ICON], result_gtk3[THEME_ICON], result_gtk4[THEME_ICON]),
                        "GTK2/3/4 icon theme");
}

MODFUNC(theme_gtk_all_font)
{
    const std::string&  de          = de_name();
    const theme_info_t& result_gtk2 = get_de_gtk_theme(de, 2);
    const theme_info_t& result_gtk3 = get_de_gtk_theme(de, 3);
    const theme_info_t& result_gtk4 = get_de_gtk_theme(de, 4);

    return found_or_err(get_auto_gtk_format(result_gtk2[THEME_FONT], result_gtk3[THEME_FONT], result_gtk4[THEME_FONT]),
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

MODFUNC(theme_gsettings_cursor_size)
{
    const cursor_info_t& result = get_cursor_gsettings();
    return found_or_err(result[CURSOR_SIZE], "gsettings cursor size");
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

    std::string& cursor_name = result[CURSOR_NAME];
    if (const size_t pos = cursor_name.rfind("cursor"); pos != std::string::npos)
        cursor_name.erase(pos);
    if (const size_t pos = cursor_name.rfind('_'); pos != std::string::npos)
        cursor_name.erase(pos - 1);

    return Ok(cursor_name);
}

MODFUNC(theme_cursor_size)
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

    std::string& cursor_size = result[CURSOR_SIZE];
    if (const size_t pos = cursor_size.rfind("cursor"); pos != std::string::npos)
        cursor_size.erase(pos);
    if (const size_t pos = cursor_size.rfind('_'); pos != std::string::npos)
        cursor_size.erase(pos - 1);

    return Ok(cursor_size);
}
