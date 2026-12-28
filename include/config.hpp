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

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "libcufetch/common.hh"
#include "platform.hpp"
#include "toml_api.hpp"
#include "util/color.hpp"
#include "util/context.hpp"
#include "util/paths.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

namespace fs = std::filesystem;

// ------------------------------
// Types
// ------------------------------

// Where the logo goes, from logo-position
enum class LogoPosition : std::uint8_t
{
    Left,
    Top,
    Bottom,
    COUNT
};

// The program that draws an image logo, from image-backend
enum class ImageBackend : std::uint8_t
{
    None,
    Kitty,
    Viu,
    COUNT
};

// The kinds of disk, for [auto.disk] display-types and $<disk.types>
enum class DiskType : std::uint8_t
{
    Regular,   // internal M.2 SSD, ...
    External,  // USB, SATA, ...
    ReadOnly,  // a read-only filesystem
    Hidden,    // not really mounted by the user, as /boot
    COUNT
};

// The DiskType names display-types takes
inline constexpr auto disk_type_names =
    std::to_array<std::string_view>({ "regular", "external", "read-only", "hidden" });

// ------------------------------
// Classes
// ------------------------------

class Config : public TomlAPI
{
public:
    /**
     * A config with the default options. The file is loaded later, with LoadConfigFile(), after the CLI overrides are set
     * @param config_file The config file, which SetConfigPath() can change
     * @param config_dir The config directory
     **/
    Config(fs::path config_file, fs::path config_dir);

    // Options from the config file, with their defaults, which the generated config is written from.
    // --override and the CLI options that mirror them overwrite them

    // ------------------------------
    // [config]
    // ------------------------------

    // layout: the lines to print, with tags
    std::vector<std::string> layout = {
        "$<title>",
        "$<title.sep>",
        "${auto}OS${0}: $<os.name> $<system.arch>",
        "${auto}Host${0}: $<system.host>",
        "${auto}Kernel${0}: $<os.kernel>",
        "${auto}Uptime${0}: $<os.uptime>",
        "${auto}Terminal${0}: $<user.terminal>",
        "${auto}Shell${0}: $<user.shell>",
#if !CF_ANDROID
        "${auto}Theme${0}: $<theme.gtk.all.name>",
        "${auto}Icons${0}: $<theme.gtk.all.icon>",
        "${auto}Font${0}: $<theme.gtk.all.font>",
        "${auto}Cursor${0}: $<theme.cursor>",
        "${auto}WM${0}: $<user.wm.name>",
        "${auto}DE${0}: $<user.de.name>",
#endif
        "$<auto.disk>",
        "${auto}Swap${0}: $<swap>",
        "${auto}CPU${0}: $<cpu>",
        "${auto}GPU${0}: $<gpu>",
        "${auto}RAM${0}: $<ram>",
        "",
        "$<colors>",
        "$<colors.light>",
    };

    // ascii-logo: "os" for the distro's ASCII art, a path to an ASCII art file, or empty for none.
    // With an image-logo it isn't shown, but gives the image its ${auto} colors
    std::string ascii_logo = "os";

    // image-logo: a path to an image to show instead of the ASCII art, or empty for none
    std::string image_logo;

    // image-backend: the program that draws image-logo
    ImageBackend image_backend = ImageBackend::None;

    // data-dir: where the "ascii" folder of distro logos is
    std::string data_dir = get_data_dir("customfetch");

    // ascii-logo-variant: the distro's art to use instead of the regular one, if it has it ("small", "old")
    std::string ascii_logo_variant;

    // logo-position: "left", "top" or "bottom"
    LogoPosition logo_position = LogoPosition::Left;

    // offset: spaces between the logo and the layout. Unused when offset_perc is set
    std::uint16_t offset = 5;

    // offset as a percentage ("20%") of the terminal width the logo leaves
    std::optional<float> offset_perc;

    // logo-padding-left: spaces before the logo
    std::uint16_t logo_padding_left = 0;

    // logo-padding-top: empty lines above the logo
    std::uint16_t logo_padding_top = 0;

    // layout-padding-top: empty lines above the layout
    std::uint16_t layout_padding_top = 0;

    // wrap-lines: let the terminal wrap long lines, instead of cutting them
    bool wrap_lines = false;

    // async: evaluate the layout's lines at the same time, instead of one after the other
    bool async = true;

    // byte-units: "iec" for KiB/MiB, "si" for kB/MB, in the modules that pick the unit
    ByteBase byte_units = ByteBase::Binary;

    // decimals: digits after the decimal point of sizes, temperatures, frequencies and other numbers
    std::uint16_t decimals = 2;

    // percentage-decimals: the same for percentages
    std::uint16_t percentage_decimals = 2;

    // percentage-colors: the good, normal and bad colors of $%..% and percentage modules
    std::vector<std::string> percentage_colors = { "green", "yellow", "red" };

    // pci-ids-files: the pci.ids files with the PCI device names, before the built-in table
    std::vector<std::string> pci_ids_files = {
        "/usr/share/hwdata/pci.ids",
        "/usr/share/misc/pci.ids",
        "/usr/share/pci.ids",
    };

    // [colors]: the color names tags can use, as written
    std::vector<std::pair<std::string, std::string>> colors_table = {
        { "black", "\033[1;30m" },  { "red", "\033[1;31m" },   { "green", "\033[1;32m" },
        { "yellow", "\033[1;33m" }, { "blue", "\033[1;34m" },  { "magenta", "\033[1;35m" },
        { "cyan", "\033[1;36m" },   { "white", "\033[1;37m" }, { "purple", "magenta" },
    };

    // ------------------------------
    // [auto.disk]
    // ------------------------------

    // fmt: the layout line of each disk, %1 to %8 being its mount point, device...
    std::string auto_disks_fmt = "${auto}Disk (%1)${0}: $<disk(%1)>";

    // display-types: the kinds of disk to show
    NamedContext<DiskType, disk_type_names> auto_disks_types{ DiskType::Regular,
                                                              DiskType::External,
                                                              DiskType::ReadOnly };

    // show-duplicated: also show a mount of a filesystem already shown, e.g. a bind mount
    bool auto_disks_show_dupl = false;

    // ------------------------------
    // [os.uptime]
    // ------------------------------

    // days, hours, mins, secs: what follows a number of that unit, singular then plural
    std::array<std::string, 2> uptime_days  = { " day", " days" };
    std::array<std::string, 2> uptime_hours = { " hour", " hours" };
    std::array<std::string, 2> uptime_mins  = { " min", " mins" };
    std::array<std::string, 2> uptime_secs  = { " sec", " secs" };

    // separator: what goes between the units
    std::string uptime_sep = ", ";

    // ------------------------------
    // [os.pkgs]
    // ------------------------------

    // pkg-managers: the package managers $<os.pkgs> counts, in this order
    std::vector<std::string> pkgs_managers = { "pacman", "dpkg", "flatpak" };

    // pacman-dirs: the folders with one entry per pacman package
    std::vector<std::string> pacman_dirs = { "/var/lib/pacman/local" };

    // dpkg-files: the dpkg status files
#if CF_ANDROID
    std::vector<std::string> dpkg_files = { "/data/data/com.termux/files/usr/var/lib/dpkg/status" };
#else
    std::vector<std::string> dpkg_files = { "/var/lib/dpkg/status" };
#endif

    // flatpak-dirs: the folders with one entry per flatpak app
    std::vector<std::string> flatpak_dirs = { "/var/lib/flatpak/app", "~/.local/share/flatpak/app" };

    // apk-files: the apk databases
    std::vector<std::string> apk_files = { "/var/lib/apk/db/installed" };

    // ------------------------------
    // [gpu]
    // ------------------------------

    // amdgpu-ids-files: the libdrm amdgpu.ids files with the AMD GPU names, before pci_ids_files
    std::vector<std::string> amdgpu_ids_files = { "/usr/share/libdrm/amdgpu.ids" };

    // [colors], resolved
    color_map_t colors;

    // ------------------------------
    // Command line only
    // ------------------------------

    // --live-mode: redraw every this many milliseconds, 0 to print once
    std::uint32_t live_mode_ms = 0;

    // -m: layout lines that replace the config's layout
    std::vector<std::string> args_layout;

    // -d: the distro whose logo to show, instead of the detected one
    std::string args_custom_distro;

    // ascii-logo is "os": the ASCII art is the detected (or -d) distro's
    bool display_distro = true;

    // ascii-logo and image-logo are both empty, as -n sets them: no logo
    bool no_logo = false;

    // -N, or $NO_COLOR is set: no colors
    bool args_disable_colors = false;

    // --no-commands: a $(command) tag is a fatal error
    bool args_disallow_commands = false;

    // -L: print only the logo
    bool args_print_logo_only = false;

    // -l: print the modules instead of the fetch
    bool args_list_modules = false;

    // --list-logos: print the names of data-dir's logos instead of the fetch
    bool args_list_logos = false;

    /**
     * Create the config directory and the default config file if they're missing, with a warning if it can't.
     * A missing --config file isn't created
     **/
    void CreateDefaultFile();

    /**
     * Load the config file, apply the overrides and parse every option into the fields above.
     * An option the file doesn't set keeps its value, the default on a new Config.
     * Warns about unknown keys in our tables
     * @param filename The config file path
     * @return An error if a --config file is missing or the file doesn't parse, else a line for each option with the
     *         wrong type or value, then for each malformed tag in the layout if there's any.
     *         With -l or --list-logos those are only warnings
     **/
    Result<> LoadConfigFile(const fs::path& filename);

    /**
     * Write the config file of the options' values, the defaults until LoadConfigFile(). Asks before overwriting one.
     * Creates the config directory if the file goes there
     * @param filename The config file path
     * @return false if the user didn't want to overwrite it. An error if it can't be written
     **/
    Result<bool> GenerateConfig(const fs::path& filename);

    // --config: the config file to use instead of the default one
    void SetConfigPath(const fs::path& config_file) { m_config_path = config_file; }

    [[nodiscard]] const fs::path& GetConfigPath() const { return m_config_path; }
    [[nodiscard]] const fs::path& GetConfigDirPath() const { return m_config_dir_path; }

private:
    fs::path m_config_path;
    fs::path m_config_dir_path;

    /**
     * Check the values of the options LoadConfigFile() read, after [colors] is resolved
     * @return An error for each invalid one
     **/
    [[nodiscard]] std::vector<std::string> ValidateOptions() const;
};

// ------------------------------
// Globals
// ------------------------------

// Defined in libcufetch.so so the parser shares it with the program
EXPORT extern std::unique_ptr<Config> g_config;

#endif  // _CONFIG_HPP_
