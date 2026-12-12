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

#include "core_modules.hh"

#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

#include "config.hpp"
#include "fmt/format.h"
#include "i18n.hpp"
#include "libcufetch/cufetch.hh"
#include "packages.hh"
#include "platform.hpp"
#include "switch_fnv1a.hpp"
#include "util/strings.hpp"

#if !CF_MACOS
#  include <mntent.h>
#endif

core_state_t g_core_state;

// A row of the module table: the full dotted path, its description and handler (null if it only groups submodules)
struct core_module_t
{
    std::string_view name;
    std::string_view description;
    Result<std::string> (*handler)(const callback_info_t*);
};

static std::string amount(const double amount, const module_args_t* module_args)
{
    constexpr std::array<std::string_view, 32> sorted_valid_prefixes = { "B",   "EB", "EiB", "GB", "GiB", "kB",
                                                                         "KiB", "MB", "MiB", "PB", "PiB", "TB",
                                                                         "TiB", "YB", "YiB", "ZB", "ZiB" };

    if (!module_args->next || module_args->next->value.empty())
    {
        byte_units_t amount_unit = auto_divide_bytes(amount, 1024);
        return fmt::format("{:.2f} {}", amount_unit.num_bytes, amount_unit.unit);
    }

    const std::string& prefix = module_args->next->value;
    if (std::binary_search(sorted_valid_prefixes.begin(), sorted_valid_prefixes.end(), prefix))
        return fmt::format("{:.5f}", divide_bytes(amount, prefix).num_bytes);
    return "0";
}

static std::string get_auto_uptime(const unsigned long uptime_secs)
{
    const unsigned long days  = uptime_secs / (60 * 60 * 24);
    const unsigned long hours = uptime_secs / (60 * 60) % 24;
    const unsigned long mins  = uptime_secs / 60 % 60;

    if (days == 0 && hours == 0 && mins == 0)
        return fmt::format("{}{}", uptime_secs % 60, g_config->uptime_s_fmt);

    std::string ret;

    if (days > 0)
        ret += fmt::format("{}{}, ", days, g_config->uptime_d_fmt);

    if (hours > 0)
        ret += fmt::format("{}{}, ", hours, g_config->uptime_h_fmt);

    if (mins > 0)
        ret += fmt::format("{}{}, ", mins, g_config->uptime_m_fmt);

    ret.erase(ret.length() - 2);  // the last ", "

    return ret;
}

static std::string get_colors_symbol(const callback_info_t* callback, bool is_light)
{
    const module_args_t* symbol_arg = callback->module_args;
    while (symbol_arg && symbol_arg->name != "symbol")
        symbol_arg = symbol_arg->next;

    const std::string& symbol = (symbol_arg && !symbol_arg->value.empty()) ? symbol_arg->value : "███";

    if (is_light)
        return parse(
            fmt::format("${{\033[90m}} {0} ${{\033[91m}} {0} ${{\033[92m}} {0} ${{\033[93m}} {0} ${{\033[94m}} "
                        "{0} ${{\033[95m}} {0} ${{\033[96m}} {0} ${{\033[97m}} {0} ${{0}}",
                        symbol),
            callback->parse_args);
    else
        return parse(
            fmt::format("${{\033[30m}} {0} ${{\033[31m}} {0} ${{\033[32m}} {0} ${{\033[33m}} {0} ${{\033[34m}} "
                        "{0} ${{\033[35m}} {0} ${{\033[36m}} {0} ${{\033[37m}} {0} ${{0}}",
                        symbol),
            callback->parse_args);
}

static std::string prettify_de_name(const std::string_view de_name)
{
    switch (fnv1a32::hash(str_tolower(de_name.data())))
    {
        case "kde"_fnv1a32:
        case "plasma"_fnv1a32:
        case "plasmashell"_fnv1a32:
        case "plasmawayland"_fnv1a32: return "KDE Plasma";

        case "gnome"_fnv1a32:
        case "gnome-shell"_fnv1a32: return "GNOME";

        case "xfce"_fnv1a32:
        case "xfce4"_fnv1a32:
        case "xfce4-session"_fnv1a32: return "Xfce4";

        case "mate"_fnv1a32:
        case "mate-session"_fnv1a32: return "Mate";

        case "lxqt"_fnv1a32:
        case "lxqt-session"_fnv1a32: return "LXQt";
    }

    return de_name.data();
}

static std::string prettify_term_name(const std::string_view term_name)
{
    switch (fnv1a32::hash(str_tolower(term_name.data())))
    {
        case "gnome-terminal"_fnv1a32:
        case "gnome terminal"_fnv1a32: return "GNOME Terminal";

        case "gnome-console"_fnv1a32:
        case "gnome console"_fnv1a32: return "GNOME console";
    }
    return term_name.data();
}

// "name version", or only the name when the version can't be found
static Result<std::string> name_version(const std::string& name, const Result<std::string>& version)
{
    if (!version.ok())
        return Ok(name);
    return Ok(name + " " + version.get());
}

MODFUNC(disk_fmt)
{
    const double       used  = TRY_GET(disk_used(cb_info));
    const double       total = TRY_GET(disk_total(cb_info));
    const std::string& perc  = get_and_color_percentage(used, total, cb_info->parse_args, false);

    std::string result{ fmt::format("{} / {} {}",
                                    amount(used, cb_info->module_args),
                                    amount(total, cb_info->module_args),
                                    parse("${0}(" + perc + ")", cb_info->parse_args)) };

    const Result<std::string>& fsname = disk_fsname(cb_info);
    if (fsname.ok())
        result += " - " + fsname.get();

    const Result<std::string>& types = disk_types(cb_info);
    if (types.ok() && !types.get().empty())
        result += " [" + types.get() + "]";

    return Ok(result);
}

MODFUNC(ram_fmt)
{
    const double       used  = TRY_GET(ram_used(cb_info));
    const double       total = TRY_GET(ram_total(cb_info));
    const std::string& perc  = get_and_color_percentage(used, total, cb_info->parse_args, false);

    return Ok(fmt::format("{} / {} {}",
                          amount(used, cb_info->module_args),
                          amount(total, cb_info->module_args),
                          parse("${0}(" + perc + ")", cb_info->parse_args)));
}

MODFUNC(swap_fmt)
{
    const double used  = TRY_GET(swap_used(cb_info));
    const double total = TRY_GET(swap_total(cb_info));
    if (used < 1)
        return Ok("Disabled");

    const std::string& perc = get_and_color_percentage(used, total, cb_info->parse_args, false);

    return Ok(fmt::format("{} / {} {}",
                          amount(used, cb_info->module_args),
                          amount(total, cb_info->module_args),
                          parse("${0}(" + perc + ")", cb_info->parse_args)));
}

MODFUNC(battery_fmt)
{
    const std::string& perc = TRY_GET(battery_perc(cb_info));

    char*        end;
    const double perc_num = std::strtod(perc.c_str(), &end);
    if (end == perc.c_str())
        return Err("battery capacity '{}' isn't a number", perc);

    return Ok(fmt::format("{} [{}]",
                          get_and_color_percentage(perc_num, 100, cb_info->parse_args, true),
                          TRY_GET(battery_status(cb_info))));
}

MODFUNC(theme_cursor_fmt)
{
    const Result<std::string>& size = theme_cursor_size(cb_info);
    const std::string&         name = TRY_GET(theme_cursor_name(cb_info));
    if (!size.ok())
        return Ok(name);

    return Ok(fmt::format("{} ({}px)", name, size.get()));
}

// Parents before their submodules, in the order --list-modules prints them
static constexpr core_module_t core_modules[] = {
    // $<os>
    { "os", "OS modules", nullptr },
    { "os.name", "OS basic name [Ubuntu]", os_name },
    { "os.name.pretty", "OS pretty name [Ubuntu 22.04.4 LTS; Arch Linux]", os_pretty_name },
    { "os.name.id", "OS id name [ubuntu, arch]", os_name_id },
    { "os.uptime",
      "(auto) uptime of the system [36 mins, 3 hours, 23 days]",
      [](const callback_info_t*) -> Result<std::string> { return Ok(get_auto_uptime(TRY_GET(os_uptime(nullptr)))); } },
    { "os.uptime.secs",
      "uptime of the system in seconds [45]",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::to_string(TRY_GET(os_uptime(nullptr)) % 60));
      } },
    { "os.uptime.mins",
      "uptime of the system in minutes [12]",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::to_string(TRY_GET(os_uptime(nullptr)) / 60 % 60));
      } },
    { "os.uptime.hours",
      "uptime of the system in hours [34]",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::to_string(TRY_GET(os_uptime(nullptr)) / (60 * 60) % 24));
      } },
    { "os.uptime.days",
      "uptime of the system in days [2]",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::to_string(TRY_GET(os_uptime(nullptr)) / (60 * 60 * 24)));
      } },
    { "os.kernel",
      "kernel name and version [Linux 6.9.3-zen1-1-zen]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(TRY_GET(os_kernel_name(cb_info)) + " " + TRY_GET(os_kernel_version(cb_info)));
      } },
    { "os.kernel.name", "kernel name [Linux]", os_kernel_name },
    { "os.kernel.version", "kernel version [6.9.3-zen1-1-zen]", os_kernel_version },
    { "os.hostname", "hostname of the OS [myMainPC]", os_hostname },
    { "os.initsys",
      "Init system name and version [systemd 256.5-1-arch]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return name_version(TRY_GET(os_initsys_name(cb_info)), os_initsys_version(cb_info));
      } },
    { "os.initsys.name", "Init system name [systemd]", os_initsys_name },
    { "os.initsys.version", "Init system version [256.5-1-arch]", os_initsys_version },
    { "os.pkgs", "Count of system packages", [](const callback_info_t*) { return get_all_pkgs(); } },

    // $<system>
    { "system", "System modules", nullptr },
    { "system.host",
      "Host (aka. Motherboard) model name with vendor and version [MSI PRO B550M-P GEN3 (MS-7D95) 1.0]",
      host },
    { "system.host.name", "Host (aka. Motherboard) model name [PRO B550M-P GEN3 (MS-7D95)]", host_name },
    { "system.host.version", "Host (aka. Motherboard) model version [1.0]", host_version },
    { "system.host.vendor", "Host (aka. Motherboard) model vendor [Micro-Star International Co., Ltd.]", host_vendor },
    { "system.arch", "the architecture of the machine [x86_64, aarch64]", arch },

    // $<cpu>
    { "cpu",
      "CPU model name with number of virtual processors and max freq [AMD Ryzen 5 5500 (12) @ 4.90 GHz]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(fmt::format("{} ({}) @ {} GHz",
                                TRY_GET(cpu_name(cb_info)),
                                TRY_GET(cpu_nproc(cb_info)),
                                TRY_GET(cpu_freq_max(cb_info))));
      } },
    { "cpu.name", "CPU model name [AMD Ryzen 5 5500]", cpu_name },
    { "cpu.nproc", "CPU number of virtual processors [12]", cpu_nproc },
    { "cpu.freq", "CPU frequency info (GHz)", cpu_freq_max },
    { "cpu.freq.current", "CPU current frequency (in GHz) [3.42]", cpu_freq_cur },
    { "cpu.freq.max", "CPU maximum frequency (in GHz) [4.90]", cpu_freq_max },
    { "cpu.freq.min", "CPU minimum frequency (in GHz) [2.45]", cpu_freq_min },
    { "cpu.freq.bios_limit", "CPU frequency limited by bios (in GHz) [4.32]", cpu_freq_bios },
    { "cpu.temp",
      "CPU temperature (by the chosen unit) [40.62]",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°C", TRY_GET(cpu_temp(nullptr))));
      } },
    { "cpu.temp.C",
      "CPU temperature in Celsius [40.62]",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°C", TRY_GET(cpu_temp(nullptr))));
      } },
    { "cpu.temp.F",
      "CPU temperature in Fahrenheit [105.12]",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°F", TRY_GET(cpu_temp(nullptr)) * 1.8 + 32));
      } },
    { "cpu.temp.K",
      "CPU temperature in Kelvin [313.77]",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}K", TRY_GET(cpu_temp(nullptr)) + 273.15));
      } },

    // $<user>
    { "user", "User modules", nullptr },
    { "user.name", "name you are currently logged in (not real name) [toni69]", user_name },
    { "user.shell",
      "login shell name and version [zsh 5.9]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return name_version(TRY_GET(user_shell_name(cb_info)), user_shell_version(cb_info));
      } },
    { "user.shell.name", "login shell [zsh]", user_shell_name },
    { "user.shell.path", "login shell (with path) [/bin/zsh]", user_shell_path },
    { "user.shell.version", "login shell version (may be not correct) [5.9]", user_shell_version },
    { "user.terminal",
      "terminal name and version [alacritty 0.13.2]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return name_version(TRY_GET(user_term_name(cb_info)), user_term_version(cb_info));
      } },
    { "user.terminal.version", "terminal version [0.13.2]", user_term_version },
    { "user.terminal.name",
      "terminal name [alacritty]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(prettify_term_name(TRY_GET(user_term_name(cb_info))));
      } },
    { "user.wm",
      "Window Manager current session name and version",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return name_version(TRY_GET(user_wm_name(cb_info)), user_wm_version(cb_info));
      } },
    { "user.wm.version", "Window Manager version (may not work correctly) [6.2; 4.18.0]", user_wm_version },
    { "user.wm.name", "Window Manager current session name [dwm; xfwm4]", user_wm_name },
    { "user.de",
      "Desktop Environment current session name and version",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return name_version(TRY_GET(user_de_name(cb_info)), user_de_version(cb_info));
      } },
    { "user.de.version", "Desktop Environment version (if available)", user_de_version },
    { "user.de.name",
      "Desktop Environment current session name [Plasma]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(prettify_de_name(TRY_GET(user_de_name(cb_info))));
      } },

    // $<ram>
    { "ram", "used and total amount of RAM (auto) with used percentage [2.81 GiB / 15.88 GiB (5.34%)]", ram_fmt },
    { "ram.free",
      "available amount of RAM (auto) [10.46 GiB]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(ram_free(cb_info)), cb_info->module_args));
      } },
    { "ram.free.perc",
      "percentage of available amount of RAM in total [82.31%]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(get_and_color_percentage(
              TRY_GET(ram_free(cb_info)), TRY_GET(ram_total(cb_info)), cb_info->parse_args, true));
      } },
    { "ram.used",
      "used amount of RAM (auto) [2.81 GiB]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(ram_used(cb_info)), cb_info->module_args));
      } },
    { "ram.used.perc",
      "percentage of used amount of RAM in total [17.69%]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(get_and_color_percentage(
              TRY_GET(ram_used(cb_info)), TRY_GET(ram_total(cb_info)), cb_info->parse_args, false));
      } },
    { "ram.total",
      "total amount of RAM (auto) [15.88 GiB]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(ram_total(cb_info)), cb_info->module_args));
      } },

    // $<swap>
    { "swap",
      "used and total amount of the swapfile (auto) with used percentage [477.68 MiB / 512.00 MiB (88.45%)]",
      swap_fmt },
    { "swap.free",
      "available amount of the swapfile (auto) [34.32 MiB]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(swap_free(cb_info)), cb_info->module_args));
      } },
    { "swap.free.perc",
      "percentage of available amount of the swapfile in total [6.71%]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(get_and_color_percentage(
              TRY_GET(swap_free(cb_info)), TRY_GET(swap_total(cb_info)), cb_info->parse_args, true));
      } },
    { "swap.used",
      "used amount of the swapfile (auto) [477.68 MiB]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(swap_used(cb_info)), cb_info->module_args));
      } },
    { "swap.used.perc",
      "percentage of used amount of the swapfile in total [93.29%]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(get_and_color_percentage(
              TRY_GET(swap_used(cb_info)), TRY_GET(swap_total(cb_info)), cb_info->parse_args, false));
      } },
    { "swap.total",
      "total amount of the swapfile (auto) [512.00 MiB]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(swap_total(cb_info)), cb_info->module_args));
      } },

    // $<disk>
    { "disk",
      "used and total amount of disk space (auto) with type of filesystem and used percentage "
      "[379.83 GiB / 438.08 GiB (86.70%) - ext4]",
      disk_fmt },
    { "disk.fs", "type of filesystem [ext4]", disk_fsname },
    { "disk.device", "path to device [/dev/sda5]", disk_device },
    { "disk.mountdir", "path to the device mount point [/]", disk_mountdir },
    { "disk.types", "an array of type options (pretty format) [Regular, External]", disk_types },
    { "disk.free",
      "available amount of disk space (auto) [438.08 GiB]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(disk_free(cb_info)), cb_info->module_args));
      } },
    { "disk.free.perc",
      "percentage of available amount of the disk in total [17.82%]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(get_and_color_percentage(
              TRY_GET(disk_free(cb_info)), TRY_GET(disk_total(cb_info)), cb_info->parse_args, true));
      } },
    { "disk.used",
      "used amount of disk space (auto) [360.02 GiB]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(disk_used(cb_info)), cb_info->module_args));
      } },
    { "disk.used.perc",
      "percentage of used amount of the disk in total [82.18%]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(get_and_color_percentage(
              TRY_GET(disk_used(cb_info)), TRY_GET(disk_total(cb_info)), cb_info->parse_args, false));
      } },
    { "disk.total",
      "total amount of disk space (auto) [100.08 GiB]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(disk_total(cb_info)), cb_info->module_args));
      } },

    // $<battery>
    { "battery", "battery current percentage and status [50.00% [Discharging]]", battery_fmt },
    { "battery.name", "battery model name", battery_modelname },
    { "battery.status", "battery current status [Discharging, AC Connected]", battery_status },
    { "battery.capacity", "battery capacity level [Normal, Critical]", battery_capacity_level },
    { "battery.technology", "battery technology [Li-lion]", battery_technology },
    { "battery.manufacturer", "battery manufacturer name", battery_vendor },
    { "battery.perc", "battery current percentage", battery_perc },
    { "battery.temp",
      "battery temperature (by the chosen unit)",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°C", TRY_GET(battery_temp(nullptr))));
      } },
    { "battery.temp.C",
      "battery temperature in Celsius [e.g. 37.12°C]",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°C", TRY_GET(battery_temp(nullptr))));
      } },
    { "battery.temp.F",
      "battery temperature in Fahrenheit [e.g. 98.82°F]",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°F", TRY_GET(battery_temp(nullptr)) * 1.8 + 32));
      } },
    { "battery.temp.K",
      "battery temperature in Kelvin [e.g. 310.27K]",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}K", TRY_GET(battery_temp(nullptr)) + 273.15));
      } },

    // $<theme>
    { "theme", "module used for generic theme stuff such as cursor", nullptr },
    { "theme.gtk", "GTK module (take as argument the desidered GTK version to query (2,3,4))", nullptr },
    { "theme.gtk.name", "GTK theme name [Arc-Dark]", theme_gtk_name },
    { "theme.gtk.font", "GTK font theme name [Noto Sans 10]", theme_gtk_font },
    { "theme.gtk.icon", "GTK icons theme name [Qogir-Dark]", theme_gtk_icon },
    { "theme.gtk.all", "Auto format module for all GTK versions", nullptr },
    { "theme.gtk.all.name", "all GTK theme name [Arc-Dark [GTK2/3/4]]", theme_gtk_all_name },
    { "theme.gtk.all.font",
      "all GTK fonts theme name [Hack Nerd Font 13 [GTK2], Noto Sans 10 [GTK3/4]]",
      theme_gtk_all_font },
    { "theme.gtk.all.icon", "all GTK icons theme name [Papirus-Dark [GTK2/3], Qogir [GTK4]]", theme_gtk_all_icon },
    { "theme.gsettings",
      "If USE_DCONF flag is set, then we're going to use dconf, else backing up to gsettings command",
      nullptr },
    { "theme.gsettings.name", "Gsettings theme name [Decay-Green]", theme_gsettings_name },
    { "theme.gsettings.font", "Gsettings font theme name [Cantarell 10]", theme_gsettings_font },
    { "theme.gsettings.icon", "Gsettings icons theme name [Papirus-Dark]", theme_gsettings_icon },
    { "theme.gsettings.cursor",
      "Gsettings cursor name with its size (if queried) [Bibata-Modern-Ice (16px)]",
      nullptr },
    { "theme.gsettings.cursor.size", "Gsettings cursor size (in px) [16]", theme_gsettings_cursor_size },
    { "theme.gsettings.cursor.name", "Gsettings cursor name [Bibata-Modern-Ice]", theme_gsettings_cursor_name },
    { "theme.cursor", "cursor name with its size (if queried) [Bibata-Modern-Ice (16px)]", theme_cursor_fmt },
    { "theme.cursor.size", "cursor size (in px) [16]", theme_cursor_size },
    { "theme.cursor.name", "cursor name [Bibata-Modern-Ice]", theme_cursor_name },

    // $<gpu>
    { "gpu",
      "GPU shorter vendor name and model name [NVIDIA GeForce GTX 1650]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(shorten_vendor_name(TRY_GET(gpu_vendor(cb_info))) + " " + TRY_GET(gpu_name(cb_info)));
      } },
    { "gpu.name", "GPU model name [GeForce GTX 1650]", gpu_name },
    { "gpu.vendor", "GPU vendor name [NVIDIA Corporation]", gpu_vendor },
    { "gpu.vendor.short",
      "GPU short vendor name [NVIDIA]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(shorten_vendor_name(TRY_GET(gpu_vendor(cb_info))));
      } },

    // $<auto>
    { "auto", "", nullptr },
    { "auto.disk", "Query all disks based on auto.disk.display-types", auto_disk },

    // $<title>
    { "title",
      "user and hostname colored with ${auto2} [toni@arch2]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(parse("${auto2}$<user.name>${0}@${auto2}$<os.hostname>", cb_info->parse_args));
      } },
    { "title.sep",
      "separator between the title and the system infos (with the title length) [--------]",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          const size_t title_len =
              TRY_GET(user_name(cb_info)).length() + "@"_len + TRY_GET(os_hostname(cb_info)).length();

          std::string str;
          str.reserve(g_config->title_sep.length() * title_len);
          for (size_t i = 0; i < title_len; i++)
              str += g_config->title_sep;

          return Ok(str);
      } },

    // $<colors>
    { "colors",
      "color palette with background spaces",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(
              parse("${\033[40m}   ${\033[41m}   ${\033[42m}   ${\033[43m}   ${\033[44m}   "
                    "${\033[45m}   ${\033[46m}   ${\033[47m}   ${0}",
                    cb_info->parse_args));
      } },
    { "colors.symbol",
      "color palette with specific symbol",
      [](const callback_info_t* cb_info) -> Result<std::string> { return Ok(get_colors_symbol(cb_info, false)); } },
    { "colors.light",
      "light color palette with background spaces",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(
              parse("${\033[100m}   ${\033[101m}   ${\033[102m}   ${\033[103m}   ${\033[104m}  "
                    " ${\033[105m}   ${\033[106m}   ${\033[107m}   ${0}",
                    cb_info->parse_args));
      } },
    { "colors.light.symbol",
      "light color palette with specific symbol",
      [](const callback_info_t* cb_info) -> Result<std::string> { return Ok(get_colors_symbol(cb_info, true)); } },

    // $<hide>
    { "hide",
      "drops the whole layout line (use it in a $[] branch)",
      [](const callback_info_t*) -> Result<std::string> { return Err("hidden by $<hide>"); } },
};

void core_plugins_start()
{
    if (uname(&g_core_state.uname) != 0)
        die(_("uname() failed: {}\nCould not get system infos"), std::strerror(errno));

    if (g_core_state.pwd = getpwuid(getuid()), !g_core_state.pwd)
        die(_("getpwent failed: {}\nCould not get user infos"), std::strerror(errno));

#if CF_ANDROID
    g_core_state.is_tty = true;
#else
    const Result<std::string>& term_pid = get_terminal_pid(nullptr);
    g_core_state.term_pid               = term_pid.ok() ? term_pid.get() : "";

    const Result<std::string>& term_name = get_terminal_name(nullptr);
    g_core_state.term_name               = term_name.ok() ? term_name.get() : "";
    if (has_start(str_tolower(g_core_state.term_name), "login") || has_start(g_core_state.term_name, "/dev/tty") ||
        has_start(g_core_state.term_name, "init") || has_start(g_core_state.term_name, "(init)"))
    {
        g_core_state.is_tty = true;
        if (const char* tty = ttyname(STDIN_FILENO))
            g_core_state.term_name = tty;
    }
#endif

#if !CF_MACOS
    g_os_release  = fopen("/etc/os-release", "r");
    g_cpuinfo     = fopen("/proc/cpuinfo", "r");
    g_meminfo     = fopen("/proc/meminfo", "r");
    g_mounts_file = setmntent("/proc/mounts", "r");
#endif

    for (const core_module_t& module : core_modules)
        cf_register_module({ std::string(module.name), std::string(module.description), {}, module.handler });
}

void core_plugins_finish()
{
    for (std::FILE* f : { g_cpuinfo, g_meminfo, g_os_release, g_mounts_file })
        if (f)
            fclose(f);
}
