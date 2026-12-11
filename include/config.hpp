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

#ifndef _CONFIG_HPP_
#define _CONFIG_HPP_

// The config file and the options set from the command line

#undef TOML_HEADER_ONLY
#define TOML_HEADER_ONLY 0

#include <filesystem>

#include "libcufetch/config.hh"

namespace fs = std::filesystem;

class Config : public ConfigBase
{
public:
    /**
     * Create the config directory and a default config file if they're missing.
     * The file is loaded later, with LoadConfigFile(), after the CLI overrides are set
     * @param config_file The config file, from --config or the default one
     * @param config_dir The config directory
     **/
    Config(const fs::path& config_file, const fs::path& config_dir);

    // config colors
    // those without gui_ prefix are for the terminal.
    // Unused: the parser reads config.<color> and gui.<color> itself
    struct colors_t
    {
        std::string black;
        std::string red;
        std::string green;
        std::string blue;
        std::string cyan;
        std::string yellow;
        std::string magenta;
        std::string white;

        std::string gui_black;
        std::string gui_red;
        std::string gui_green;
        std::string gui_blue;
        std::string gui_cyan;
        std::string gui_yellow;
        std::string gui_magenta;
        std::string gui_white;
    } colors;

    // ------------------------------
    // [config] and [gui] options
    // ------------------------------

    // layout: the lines to print, with tags
    std::vector<std::string> layout;

    // percentage-colors: the good, normal and bad colors of $%..% and percentage modules
    std::vector<std::string> percentage_colors;

    // Names and values of the --color aliases. Unused: the parser only reads config.alias-colors
    std::vector<std::string> colors_name;
    std::vector<std::string> colors_value;

    // source-path: "os" for the distro's ASCII art, "off", or a path to an ASCII art or image file
    std::string source_path;

    // data-dir: where the "ascii" folder of distro logos is
    std::string data_dir;

    // sep-reset: in the layout, a ${0} is added before (or after) this separator
    std::string sep_reset;

    // title-sep: what $<title.sep> repeats
    std::string title_sep;

    // gui.bg-image: background image of the GUI window, or "disable"
    std::string gui_bg_image;

    // gui.gtk-css: CSS file for the GUI window, or "disable"
    std::string gui_css_file;

    // ascii-logo-type: "_<type>" is added to the logo's file name ("small", "old")
    std::string ascii_logo_type;

    // logo-position: "left", "top" or "bottom"
    std::string logo_position;

    // offset: spaces between the logo and the layout, or a percentage of the terminal width ("20%")
    std::string offset;

    // logo-padding-left: spaces before the logo
    std::uint16_t logo_padding_left = 0;

    // logo-padding-top: empty lines above the logo
    std::uint16_t logo_padding_top = 0;

    // layout-padding-top: empty lines above the layout
    std::uint16_t layout_padding_top = 0;

    // sep-reset-after: the ${0} goes after sep-reset. Unused: the parser reads it itself
    bool sep_reset_after = false;

    // slow-query-warnings: warn when a slower fallback is used. Unused
    bool slow_query_warnings = false;

    // use-SI-byte-unit: kB/MB instead of KiB/MiB. Unused
    bool use_si_unit = false;

    // wrap-lines: let the terminal wrap long lines, instead of cutting them
    bool wrap_lines = false;

    // ------------------------------
    // Module options
    // ------------------------------

    std::string auto_disks_fmt;
    int         auto_disks_types     = 0;
    bool        auto_disks_show_dupl = false;

    // [os.uptime]
    std::string uptime_d_fmt;
    std::string uptime_h_fmt;
    std::string uptime_m_fmt;
    std::string uptime_s_fmt;

    // [os.pkgs]
    std::vector<std::string> pkgs_managers;
    std::vector<std::string> pacman_dirs;
    std::vector<std::string> flatpak_dirs;
    std::vector<std::string> dpkg_files;
    std::vector<std::string> apk_files;

    // ------------------------------
    // Command line only
    // ------------------------------

    // --loop-ms: redraw every this many milliseconds (live mode, from 200), 0 to print once
    std::uint32_t loop_ms = 0;

    // -m: layout lines that replace the config's layout
    std::vector<std::string> args_layout;

    // -d: the distro whose logo to show, instead of the detected one
    std::string args_custom_distro;

    // -i: the program that draws an image logo, "kitty" or "viu"
    std::string args_image_backend;

    // Unused
    std::uint16_t offset_calc = 0;

    // source-path is "os": show the detected (or -d) distro's logo
    bool display_distro = true;

    // -n, or source-path is "off" or empty: no logo
    bool args_disable_source = false;

    // -N, or $NO_COLOR is set: no colors
    bool args_disable_colors = false;

    // --disallow-command-tag: a $(command) tag is a fatal error
    bool args_disallow_commands = false;

    // -L: print only the logo
    bool args_print_logo_only = false;

    /**
     * Load the config file and parse every option into the fields above.
     * Dies if the file doesn't parse
     * @param filename The config file path
     **/
    void LoadConfigFile(const fs::path& filename);

    /**
     * Write the default config file. Asks before overwriting one, and exits if the user says no
     * @param filename The config file path
     **/
    void GenerateConfig(const fs::path& filename);

    /**
     * Add an alias color to colors_name and colors_value. Dies without a '='
     * @param str The alias, "name=value" (e.g "pink=!#FFC0CB")
     **/
    void AddAliasColors(const std::string& str);

    /**
     * Override a config value from --override. Dies if it isn't valid
     * @param opt "name=value", with no spaces. A name without a dot is under "config.".
     *            The value is true/false, digits, or a string in quotes
     **/
    void OverrideOption(const std::string& opt);

    /**
     * Override a config value, for the CLI options that have one
     * @param key The full config variable "path" (e.g "config.wrap-lines")
     * @param value The value, a bool, string or int
     **/
    template <typename T>
    void OverrideOption(const std::string& key, const T& value)
    {
        override_config_value_t o;
        if constexpr (std::is_same_v<T, bool>)
        {
            o.value_type = ValueType::Bool;
            o.bool_value = value;
        }
        else if constexpr (std::is_convertible_v<T, std::string>)
        {
            o.value_type   = ValueType::String;
            o.string_value = value;
        }
        else if constexpr (std::is_convertible_v<T, int>)
        {
            o.value_type = ValueType::Int;
            o.int_value  = value;
        }
        m_overrides[key] = std::move(o);
    }
};

#endif  // _CONFIG_HPP_
