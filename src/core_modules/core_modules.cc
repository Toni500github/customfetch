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

#include <pwd.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "config.hpp"
#include "fmt/format.h"
#include "fmt/ranges.h"
#include "libcufetch/common.hh"
#include "libcufetch/cufetch.hh"
#include "libcufetch/parse.hh"
#include "packages.hh"
#include "platform.hpp"
#include "registry.hpp"
#include "switch_fnv1a.hpp"
#include "util/strings.hpp"

#if !CF_MACOS
#  include <mntent.h>
#endif

core_state_t g_core_state;

// A row of the module table: the full dotted path, its description, an example output ("" for none) and handler
// (null if it only groups submodules)
struct core_module_t
{
    std::string_view name;
    std::string_view description;
    std::string_view example;
    Result<std::string> (*handler)(const callback_info_t*);
};

// In the unit given to the path's second part, as in $<ram.used(GiB)>, else in the best one
static std::string amount(const double amount, const std::vector<module_arg_t>& module_args)
{
    constexpr std::array<std::string_view, 32> sorted_valid_prefixes = { "B",   "EB", "EiB", "GB", "GiB", "kB",
                                                                         "KiB", "MB", "MiB", "PB", "PiB", "TB",
                                                                         "TiB", "YB", "YiB", "ZB", "ZiB" };

    byte_units_t amount_unit;
    if (module_args.size() < 2 || module_args[1].value.empty())
        amount_unit = auto_divide_bytes(amount, g_config->byte_units);
    else if (std::ranges::binary_search(sorted_valid_prefixes, module_args[1].value))
        amount_unit = divide_bytes(amount, module_args[1].value);
    else
        return "0";

    return fmt::format("{:.2f} {}", amount_unit.num_bytes, amount_unit.unit);
}

// amount() without the unit, in bytes when there's no unit argument
static std::string plain_amount(const double bytes, const std::vector<module_arg_t>& module_args)
{
    if (module_args.size() < 2 || module_args[1].value.empty())
        return fmt::format("{:.0f}", bytes);

    const std::string& str = amount(bytes, module_args);
    return str.substr(0, str.find(' '));
}

// The value of a `.raw` module
static std::string plain_number(const double n)
{
    return fmt::format("{:.2f}", n);
}

// Unlike get_and_color_percentage(), no color or '%'
static Result<std::string> plain_percentage(const double value, const double total)
{
    if (total <= 0)
        return Err("can't get a percentage of {}", total);
    return Ok(plain_number(value / total * 100));
}

// The count and its unit, singular for 1
static std::string count_with_unit(const unsigned long n, const std::array<std::string, 2>& unit)
{
    return fmt::format("{}{}", n, n == 1 ? unit[0] : unit[1]);
}

static std::string get_auto_uptime(const unsigned long uptime_secs)
{
    const unsigned long days  = uptime_secs / (60UL * 60 * 24);
    const unsigned long hours = uptime_secs / (60UL * 60) % 24;
    const unsigned long mins  = uptime_secs / 60 % 60;

    if (days == 0 && hours == 0 && mins == 0)
        return count_with_unit(uptime_secs, g_config->uptime_secs);

    std::vector<std::string> parts;
    if (days > 0)
        parts.push_back(count_with_unit(days, g_config->uptime_days));
    if (hours > 0)
        parts.push_back(count_with_unit(hours, g_config->uptime_hours));
    if (mins > 0)
        parts.push_back(count_with_unit(mins, g_config->uptime_mins));

    return fmt::to_string(fmt::join(parts, g_config->uptime_sep));
}

static std::string get_colors_symbol(const callback_info_t* callback, bool is_light)
{
    const std::string& arg    = callback->module_args.back().value;
    const std::string& symbol = arg.empty() ? "███" : arg;

    if (is_light)
        return parse(
            fmt::format("${{\033[90m}} {0} ${{\033[91m}} {0} ${{\033[92m}} {0} ${{\033[93m}} {0} ${{\033[94m}} "
                        "{0} ${{\033[95m}} {0} ${{\033[96m}} {0} ${{\033[97m}} {0} ${{0}}",
                        symbol),
            callback->state);
    else
        return parse(
            fmt::format("${{\033[30m}} {0} ${{\033[31m}} {0} ${{\033[32m}} {0} ${{\033[33m}} {0} ${{\033[34m}} "
                        "{0} ${{\033[35m}} {0} ${{\033[36m}} {0} ${{\033[37m}} {0} ${{0}}",
                        symbol),
            callback->state);
}

static std::string prettify_de_name(const std::string_view de_name)
{
    switch (fnv1a32::hash(str_tolower(std::string(de_name))))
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

        default: return std::string(de_name);
    }
}

static std::string prettify_term_name(const std::string_view term_name)
{
    switch (fnv1a32::hash(str_tolower(std::string(term_name))))
    {
        case "gnome-terminal"_fnv1a32:
        case "gnome terminal"_fnv1a32: return "GNOME Terminal";

        case "gnome-console"_fnv1a32:
        case "gnome console"_fnv1a32: return "GNOME console";

        default: return std::string(term_name);
    }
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
    const std::string& perc =
        get_and_color_percentage(static_cast<float>(used), static_cast<float>(total), cb_info->state, false);

    std::string result{ fmt::format("{} / {} {}",
                                    amount(used, cb_info->module_args),
                                    amount(total, cb_info->module_args),
                                    parse("${0}(" + perc + ")", cb_info->state)) };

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
    const std::string& perc =
        get_and_color_percentage(static_cast<float>(used), static_cast<float>(total), cb_info->state, false);

    return Ok(fmt::format("{} / {} {}",
                          amount(used, cb_info->module_args),
                          amount(total, cb_info->module_args),
                          parse("${0}(" + perc + ")", cb_info->state)));
}

MODFUNC(swap_fmt)
{
    const double used  = TRY_GET(swap_used(cb_info));
    const double total = TRY_GET(swap_total(cb_info));
    if (total < 1)
        return Ok("Disabled");

    const std::string& perc =
        get_and_color_percentage(static_cast<float>(used), static_cast<float>(total), cb_info->state, false);

    return Ok(fmt::format("{} / {} {}",
                          amount(used, cb_info->module_args),
                          amount(total, cb_info->module_args),
                          parse("${0}(" + perc + ")", cb_info->state)));
}

MODFUNC(battery_fmt)
{
    const std::string& perc = TRY_GET(battery_perc(cb_info));

    char*        end;
    const double perc_num = std::strtod(perc.c_str(), &end);
    if (end == perc.c_str())
        return Err("battery capacity '{}' isn't a number", perc);

    return Ok(fmt::format("{} [{}]",
                          get_and_color_percentage(static_cast<float>(perc_num), 100, cb_info->state, true),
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
// NOLINTBEGIN(modernize-use-designated-initializers)
static constexpr auto core_modules = std::to_array<core_module_t>({
    // $<os>
    { "os", "OS modules", "", nullptr },
    { "os.name", "OS basic name", "Ubuntu", os_name },
    { "os.name.pretty", "OS pretty name", "Ubuntu 22.04.4 LTS; Arch Linux", os_pretty_name },
    { "os.name.id", "OS ID name", "ubuntu; arch", os_name_id },
    { "os.uptime",
      "System uptime, with the unit names from [os.uptime]",
      "3 hours, 36 mins",
      [](const callback_info_t*) -> Result<std::string> { return Ok(get_auto_uptime(TRY_GET(os_uptime(nullptr)))); } },
    { "os.uptime.raw",
      "Whole uptime in seconds, as a plain number",
      "12960",
      [](const callback_info_t*) -> Result<std::string> { return Ok(fmt::to_string(TRY_GET(os_uptime(nullptr)))); } },
    { "os.uptime.secs",
      "Seconds part of the uptime",
      "45",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::to_string(TRY_GET(os_uptime(nullptr)) % 60));
      } },
    { "os.uptime.mins",
      "Minutes part of the uptime",
      "12",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::to_string(TRY_GET(os_uptime(nullptr)) / 60 % 60));
      } },
    { "os.uptime.hours",
      "Hours part of the uptime",
      "3",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::to_string(TRY_GET(os_uptime(nullptr)) / (60UL * 60) % 24));
      } },
    { "os.uptime.days",
      "Uptime in days",
      "2",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::to_string(TRY_GET(os_uptime(nullptr)) / (60UL * 60 * 24)));
      } },
    { "os.kernel",
      "Kernel name and version",
      "Linux 6.9.3-zen1-1-zen",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(TRY_GET(os_kernel_name(cb_info)) + " " + TRY_GET(os_kernel_version(cb_info)));
      } },
    { "os.kernel.name", "Kernel name", "Linux", os_kernel_name },
    { "os.kernel.version", "Kernel version", "6.9.3-zen1-1-zen", os_kernel_version },
    { "os.hostname", "Hostname of the OS", "myMainPC", os_hostname },
    { "os.initsys",
      "Init system name and version",
      "systemd 256.5-1-arch",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return name_version(TRY_GET(os_initsys_name(cb_info)), os_initsys_version(cb_info));
      } },
    { "os.initsys.name", "Init system name", "systemd", os_initsys_name },
    { "os.initsys.version", "Init system version", "256.5-1-arch", os_initsys_version },
    { "os.pkgs",
      "Count of system packages",
      "1204 (pacman), 6 (flatpak)",
      [](const callback_info_t*) { return get_all_pkgs(); } },

    // $<system>
    { "system", "System modules", "", nullptr },
    { "system.host",
      "Host (aka. Motherboard) model name with vendor and version",
      "MSI PRO B550M-P GEN3 (MS-7D95) 1.0",
      host },
    { "system.host.name", "Host (aka. Motherboard) model name", "PRO B550M-P GEN3 (MS-7D95)", host_name },
    { "system.host.version", "Host (aka. Motherboard) model version", "1.0", host_version },
    { "system.host.vendor",
      "Host (aka. Motherboard) short vendor name",
      "MSI",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(shorten_vendor_name(TRY_GET(host_vendor(cb_info))));
      } },
    { "system.host.vendor.full",
      "Host (aka. Motherboard) full vendor name",
      "Micro-Star International Co., Ltd.",
      host_vendor },
    { "system.arch", "Architecture of the machine", "x86_64; aarch64", arch },

    // $<cpu>
    { "cpu",
      "CPU model name with number of virtual processors and max frequency",
      "AMD Ryzen 5 5500 (12) @ 4.90 GHz",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          const std::string& cpu = fmt::format("{} ({})", TRY_GET(cpu_name(cb_info)), TRY_GET(cpu_nproc(cb_info)));
          // VMs often have no cpufreq
          const Result<std::string>& freq = cpu_freq_max(cb_info);
          return Ok(freq.ok() ? fmt::format("{} @ {} GHz", cpu, freq.get()) : cpu);
      } },
    { "cpu.name", "CPU model name", "AMD Ryzen 5 5500", cpu_name },
    { "cpu.vendor",
      "CPU short vendor name",
      "AMD",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(shorten_vendor_name(TRY_GET(cpu_vendor(cb_info))));
      } },
    { "cpu.vendor.full", "CPU full vendor name", "AuthenticAMD", cpu_vendor },
    { "cpu.nproc", "CPU number of virtual processors", "12", cpu_nproc },
    { "cpu.freq", "CPU maximum frequency (in GHz)", "4.90", cpu_freq_max },
    { "cpu.freq.current", "CPU current frequency (in GHz)", "3.42", cpu_freq_cur },
    { "cpu.freq.max", "CPU maximum frequency (in GHz)", "4.90", cpu_freq_max },
    { "cpu.freq.min", "CPU minimum frequency (in GHz)", "2.45", cpu_freq_min },
    { "cpu.freq.bios_limit", "CPU frequency limited by the BIOS (in GHz)", "4.32", cpu_freq_bios },
    { "cpu.temp",
      "CPU temperature in Celsius",
      "40.62°C",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°C", TRY_GET(cpu_temp(nullptr))));
      } },
    { "cpu.temp.raw",
      "CPU temperature in Celsius, as a plain number",
      "40.62",
      [](const callback_info_t*) -> Result<std::string> { return Ok(plain_number(TRY_GET(cpu_temp(nullptr)))); } },
    { "cpu.temp.C",
      "CPU temperature in Celsius",
      "40.62°C",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°C", TRY_GET(cpu_temp(nullptr))));
      } },
    { "cpu.temp.C.raw",
      "CPU temperature in Celsius, as a plain number",
      "40.62",
      [](const callback_info_t*) -> Result<std::string> { return Ok(plain_number(TRY_GET(cpu_temp(nullptr)))); } },
    { "cpu.temp.F",
      "CPU temperature in Fahrenheit",
      "105.12°F",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°F", TRY_GET(cpu_temp(nullptr)) * 1.8 + 32));
      } },
    { "cpu.temp.F.raw",
      "CPU temperature in Fahrenheit, as a plain number",
      "105.12",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(plain_number(TRY_GET(cpu_temp(nullptr)) * 1.8 + 32));
      } },
    { "cpu.temp.K",
      "CPU temperature in Kelvin",
      "313.77K",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}K", TRY_GET(cpu_temp(nullptr)) + 273.15));
      } },
    { "cpu.temp.K.raw",
      "CPU temperature in Kelvin, as a plain number",
      "313.77",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(plain_number(TRY_GET(cpu_temp(nullptr)) + 273.15));
      } },

    // $<user>
    { "user", "User modules", "", nullptr },
    { "user.name", "Name of the logged in user (not the real name)", "toni69", user_name },
    { "user.shell",
      "Login shell name and version",
      "zsh 5.9",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return name_version(TRY_GET(user_shell_name(cb_info)), user_shell_version(cb_info));
      } },
    { "user.shell.name", "Login shell name", "zsh", user_shell_name },
    { "user.shell.path", "Login shell path", "/bin/zsh", user_shell_path },
    { "user.shell.version", "Login shell version (may not be correct)", "5.9", user_shell_version },
    { "user.terminal",
      "Terminal name and version",
      "alacritty 0.13.2",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return name_version(TRY_GET(user_term_name(cb_info)), user_term_version(cb_info));
      } },
    { "user.terminal.version", "Terminal version", "0.13.2", user_term_version },
    { "user.terminal.name",
      "Terminal name",
      "alacritty",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(prettify_term_name(TRY_GET(user_term_name(cb_info))));
      } },
    { "user.wm",
      "Window manager name and version",
      "xfwm4 4.18.0",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return name_version(TRY_GET(user_wm_name(cb_info)), user_wm_version(cb_info));
      } },
    { "user.wm.version", "Window manager version (may not be correct)", "6.2; 4.18.0", user_wm_version },
    { "user.wm.name", "Window manager name", "dwm; xfwm4", user_wm_name },
    { "user.de",
      "Desktop environment name and version",
      "KDE 6.2.4",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return name_version(TRY_GET(user_de_name(cb_info)), user_de_version(cb_info));
      } },
    { "user.de.version", "Desktop environment version (if available)", "6.2.4", user_de_version },
    { "user.de.name",
      "Desktop environment name",
      "KDE Plasma",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(prettify_de_name(TRY_GET(user_de_name(cb_info))));
      } },

    // $<ram>
    { "ram", "Used and total amount of RAM with used percentage", "2.81 GiB / 15.88 GiB (17.69%)", ram_fmt },
    { "ram.free",
      "Available amount of RAM (auto)",
      "10.46 GiB",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(ram_free(cb_info)), cb_info->module_args));
      } },
    { "ram.free.raw",
      "Available amount of RAM as a plain number, in bytes or the unit given to its parent",
      "11231339479",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(plain_amount(TRY_GET(ram_free(cb_info)), cb_info->module_args));
      } },
    { "ram.free.perc",
      "Percentage of RAM available",
      "82.31%",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(
              get_and_color_percentage(TRY_GET(ram_free(cb_info)), TRY_GET(ram_total(cb_info)), cb_info->state, true));
      } },
    { "ram.free.perc.raw",
      "Percentage of RAM available, as a plain number",
      "82.31",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return plain_percentage(TRY_GET(ram_free(cb_info)), TRY_GET(ram_total(cb_info)));
      } },
    { "ram.used",
      "Used amount of RAM (auto)",
      "2.81 GiB",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(ram_used(cb_info)), cb_info->module_args));
      } },
    { "ram.used.raw",
      "Used amount of RAM as a plain number, in bytes or the unit given to its parent",
      "3017214525",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(plain_amount(TRY_GET(ram_used(cb_info)), cb_info->module_args));
      } },
    { "ram.used.perc",
      "Percentage of RAM used",
      "17.69%",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(
              get_and_color_percentage(TRY_GET(ram_used(cb_info)), TRY_GET(ram_total(cb_info)), cb_info->state, false));
      } },
    { "ram.used.perc.raw",
      "Percentage of RAM used, as a plain number",
      "17.69",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return plain_percentage(TRY_GET(ram_used(cb_info)), TRY_GET(ram_total(cb_info)));
      } },
    { "ram.total",
      "Total amount of RAM (auto)",
      "15.88 GiB",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(ram_total(cb_info)), cb_info->module_args));
      } },
    { "ram.total.raw",
      "Total amount of RAM as a plain number, in bytes or the unit given to its parent",
      "17051020165",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(plain_amount(TRY_GET(ram_total(cb_info)), cb_info->module_args));
      } },

    // $<swap>
    { "swap", "Used and total amount of swap with used percentage", "477.68 MiB / 512.00 MiB (93.29%)", swap_fmt },
    { "swap.free",
      "Available amount of swap (auto)",
      "34.32 MiB",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(swap_free(cb_info)), cb_info->module_args));
      } },
    { "swap.free.raw",
      "Available amount of swap as a plain number, in bytes or the unit given to its parent",
      "35987128",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(plain_amount(TRY_GET(swap_free(cb_info)), cb_info->module_args));
      } },
    { "swap.free.perc",
      "Percentage of swap available",
      "6.71%",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          const double total = TRY_GET(swap_total(cb_info));
          if (total < 1)
              return Err("swap is disabled");
          return Ok(get_and_color_percentage(TRY_GET(swap_free(cb_info)), total, cb_info->state, true));
      } },
    { "swap.free.perc.raw",
      "Percentage of swap available, as a plain number",
      "6.71",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return plain_percentage(TRY_GET(swap_free(cb_info)), TRY_GET(swap_total(cb_info)));
      } },
    { "swap.used",
      "Used amount of swap (auto)",
      "477.68 MiB",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(swap_used(cb_info)), cb_info->module_args));
      } },
    { "swap.used.raw",
      "Used amount of swap as a plain number, in bytes or the unit given to its parent",
      "500883783",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(plain_amount(TRY_GET(swap_used(cb_info)), cb_info->module_args));
      } },
    { "swap.used.perc",
      "Percentage of swap used",
      "93.29%",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          const double total = TRY_GET(swap_total(cb_info));
          if (total < 1)
              return Err("swap is disabled");
          return Ok(get_and_color_percentage(TRY_GET(swap_used(cb_info)), total, cb_info->state, false));
      } },
    { "swap.used.perc.raw",
      "Percentage of swap used, as a plain number",
      "93.29",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return plain_percentage(TRY_GET(swap_used(cb_info)), TRY_GET(swap_total(cb_info)));
      } },
    { "swap.total",
      "Total amount of swap (auto)",
      "512.00 MiB",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(swap_total(cb_info)), cb_info->module_args));
      } },
    { "swap.total.raw",
      "Total amount of swap as a plain number, in bytes or the unit given to its parent",
      "536870912",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(plain_amount(TRY_GET(swap_total(cb_info)), cb_info->module_args));
      } },

    // $<disk>
    { "disk",
      "Used and total space of the disk at the path given as argument: $<disk(/)>",
      "379.83 GiB / 438.08 GiB (86.70%) - ext4",
      disk_fmt },
    { "disk.fs", "Filesystem type", "ext4", disk_fsname },
    { "disk.device", "Path to the device", "/dev/sda5", disk_device },
    { "disk.mountdir", "Mount point of the device", "/", disk_mountdir },
    { "disk.types", "Disk types other than regular, pretty formatted", "External, Read-only", disk_types },
    { "disk.free",
      "Available disk space (auto)",
      "58.25 GiB",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(disk_free(cb_info)), cb_info->module_args));
      } },
    { "disk.free.raw",
      "Available disk space as a plain number, in bytes or the unit given to its parent",
      "62545461248",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(plain_amount(TRY_GET(disk_free(cb_info)), cb_info->module_args));
      } },
    { "disk.free.perc",
      "Percentage of disk space available",
      "13.30%",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(get_and_color_percentage(
              TRY_GET(disk_free(cb_info)), TRY_GET(disk_total(cb_info)), cb_info->state, true));
      } },
    { "disk.free.perc.raw",
      "Percentage of disk space available, as a plain number",
      "13.30",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return plain_percentage(TRY_GET(disk_free(cb_info)), TRY_GET(disk_total(cb_info)));
      } },
    { "disk.used",
      "Used disk space (auto)",
      "379.83 GiB",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(disk_used(cb_info)), cb_info->module_args));
      } },
    { "disk.used.raw",
      "Used disk space as a plain number, in bytes or the unit given to its parent",
      "407839357009",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(plain_amount(TRY_GET(disk_used(cb_info)), cb_info->module_args));
      } },
    { "disk.used.perc",
      "Percentage of disk space used",
      "86.70%",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(get_and_color_percentage(
              TRY_GET(disk_used(cb_info)), TRY_GET(disk_total(cb_info)), cb_info->state, false));
      } },
    { "disk.used.perc.raw",
      "Percentage of disk space used, as a plain number",
      "86.70",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return plain_percentage(TRY_GET(disk_used(cb_info)), TRY_GET(disk_total(cb_info)));
      } },
    { "disk.total",
      "Total disk space (auto)",
      "438.08 GiB",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(amount(TRY_GET(disk_total(cb_info)), cb_info->module_args));
      } },
    { "disk.total.raw",
      "Total disk space as a plain number, in bytes or the unit given to its parent",
      "470384818257",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(plain_amount(TRY_GET(disk_total(cb_info)), cb_info->module_args));
      } },

    // $<battery>
    { "battery", "Battery current percentage and status", "50.00% [Discharging]", battery_fmt },
    { "battery.name", "Battery model name", "Primary", battery_modelname },
    { "battery.status", "Battery current status", "Discharging; AC Connected", battery_status },
    { "battery.capacity", "Battery capacity level", "Normal; Critical", battery_capacity_level },
    { "battery.technology", "Battery technology", "Li-ion", battery_technology },
    { "battery.manufacturer", "Battery manufacturer name", "HP", battery_vendor },
    { "battery.vendor",
      "Battery short vendor name",
      "HP",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(shorten_vendor_name(TRY_GET(battery_vendor(cb_info))));
      } },
    { "battery.vendor.full", "Battery full vendor name", "Hewlett-Packard", battery_vendor },
    { "battery.perc", "Battery current percentage", "50", battery_perc },
    { "battery.perc.raw", "Battery current percentage, as a plain number", "50", battery_perc },
    { "battery.temp",
      "Battery temperature in Celsius",
      "37.12°C",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°C", TRY_GET(battery_temp(nullptr))));
      } },
    { "battery.temp.raw",
      "Battery temperature in Celsius, as a plain number",
      "37.12",
      [](const callback_info_t*) -> Result<std::string> { return Ok(plain_number(TRY_GET(battery_temp(nullptr)))); } },
    { "battery.temp.C",
      "Battery temperature in Celsius",
      "37.12°C",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°C", TRY_GET(battery_temp(nullptr))));
      } },
    { "battery.temp.C.raw",
      "Battery temperature in Celsius, as a plain number",
      "37.12",
      [](const callback_info_t*) -> Result<std::string> { return Ok(plain_number(TRY_GET(battery_temp(nullptr)))); } },
    { "battery.temp.F",
      "Battery temperature in Fahrenheit",
      "98.82°F",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}°F", TRY_GET(battery_temp(nullptr)) * 1.8 + 32));
      } },
    { "battery.temp.F.raw",
      "Battery temperature in Fahrenheit, as a plain number",
      "98.82",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(plain_number(TRY_GET(battery_temp(nullptr)) * 1.8 + 32));
      } },
    { "battery.temp.K",
      "Battery temperature in Kelvin",
      "310.27K",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(fmt::format("{:.2f}K", TRY_GET(battery_temp(nullptr)) + 273.15));
      } },
    { "battery.temp.K.raw",
      "Battery temperature in Kelvin, as a plain number",
      "310.27",
      [](const callback_info_t*) -> Result<std::string> {
          return Ok(plain_number(TRY_GET(battery_temp(nullptr)) + 273.15));
      } },

    // $<theme>
    { "theme", "Theme modules, such as the cursor", "", nullptr },
    { "theme.gtk", "GTK theme modules, with the GTK version to query as argument: $<theme.gtk(3).name>", "", nullptr },
    { "theme.gtk.name", "GTK theme name", "Arc-Dark", theme_gtk_name },
    { "theme.gtk.font", "GTK font name", "Noto Sans 10", theme_gtk_font },
    { "theme.gtk.icon", "GTK icon theme name", "Qogir-Dark", theme_gtk_icon },
    { "theme.gtk.all", "GTK theme modules for all GTK versions at once", "", nullptr },
    { "theme.gtk.all.name", "GTK theme name of every GTK version", "Arc-Dark [GTK2/3/4]", theme_gtk_all_name },
    { "theme.gtk.all.font",
      "GTK font name of every GTK version",
      "Hack Nerd Font 13 [GTK2], Noto Sans 10 [GTK3/4]",
      theme_gtk_all_font },
    { "theme.gtk.all.icon",
      "GTK icon theme name of every GTK version",
      "Papirus-Dark [GTK2/3], Qogir [GTK4]",
      theme_gtk_all_icon },
    { "theme.gsettings",
      "GSettings theme modules, read through libgio, else the gsettings command",
      "",
      nullptr },
    { "theme.gsettings.name", "GSettings theme name", "Decay-Green", theme_gsettings_name },
    { "theme.gsettings.font", "GSettings font name", "Cantarell 10", theme_gsettings_font },
    { "theme.gsettings.icon", "GSettings icon theme name", "Papirus-Dark", theme_gsettings_icon },
    { "theme.gsettings.cursor",
      "GSettings cursor name with its size (if available)",
      "Bibata-Modern-Ice (16px)",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          const Result<std::string>& size = theme_gsettings_cursor_size(cb_info);
          const std::string&         name = TRY_GET(theme_gsettings_cursor_name(cb_info));
          if (!size.ok())
              return Ok(name);

          return Ok(fmt::format("{} ({}px)", name, size.get()));
      } },
    { "theme.gsettings.cursor.size", "GSettings cursor size (in px)", "16", theme_gsettings_cursor_size },
    { "theme.gsettings.cursor.name", "GSettings cursor name", "Bibata-Modern-Ice", theme_gsettings_cursor_name },
    { "theme.cursor", "Cursor name with its size (if available)", "Bibata-Modern-Ice (16px)", theme_cursor_fmt },
    { "theme.cursor.size", "Cursor size (in px)", "16", theme_cursor_size },
    { "theme.cursor.name", "Cursor name", "Bibata-Modern-Ice", theme_cursor_name },

    // $<gpu>
    { "gpu",
      "GPU short vendor name and model name",
      "NVIDIA GeForce GTX 1650",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(shorten_vendor_name(TRY_GET(gpu_vendor(cb_info))) + " " + TRY_GET(gpu_name(cb_info)));
      } },
    { "gpu.name", "GPU model name", "GeForce GTX 1650", gpu_name },
    { "gpu.vendor",
      "GPU short vendor name",
      "NVIDIA",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(shorten_vendor_name(TRY_GET(gpu_vendor(cb_info))));
      } },
    { "gpu.vendor.full", "GPU full vendor name", "NVIDIA Corporation", gpu_vendor },

    // $<auto>
    { "auto", "Modules that query every item of a kind", "", nullptr },
    { "auto.disk",
      "Every disk of the types in auto.disk.display-types, one line each, formatted with auto.disk.fmt",
      "Disk (/): 379.83 GiB / 438.08 GiB (86.70%) - ext4",
      auto_disk },

    // $<title>
    { "title",
      "User and hostname colored with ${auto2}",
      "toni@arch2",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(parse("${auto2}$<user.name>${0}@${auto2}$<os.hostname>", cb_info->state));
      } },
    { "title.sep",
      "Separator between the title and the infos, as long as the title. Its argument, \"-\" by default, is "
      "repeated: $<title.sep(=)>",
      "----------",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          const size_t title_len =
              TRY_GET(user_name(cb_info)).length() + "@"_len + TRY_GET(os_hostname(cb_info)).length();
          std::string_view sep = cb_info->module_args.back().value;
          if (sep.empty())
              sep = "-";

          std::string str;
          str.reserve(sep.length() * title_len);
          for (size_t i = 0; i < title_len; i++)
              str += sep;

          return Ok(str);
      } },

    // $<colors>
    { "colors",
      "Color palette with background spaces",
      "",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(
              parse("${\033[40m}   ${\033[41m}   ${\033[42m}   ${\033[43m}   ${\033[44m}   "
                    "${\033[45m}   ${\033[46m}   ${\033[47m}   ${0}",
                    cb_info->state));
      } },
    { "colors.symbol",
      "Color palette made of the symbol given as argument: $<colors.symbol(@)>",
      "",
      [](const callback_info_t* cb_info) -> Result<std::string> { return Ok(get_colors_symbol(cb_info, false)); } },
    { "colors.light",
      "Light color palette with background spaces",
      "",
      [](const callback_info_t* cb_info) -> Result<std::string> {
          return Ok(
              parse("${\033[100m}   ${\033[101m}   ${\033[102m}   ${\033[103m}   ${\033[104m}  "
                    " ${\033[105m}   ${\033[106m}   ${\033[107m}   ${0}",
                    cb_info->state));
      } },
    { "colors.light.symbol",
      "Light color palette made of the symbol given as argument",
      "",
      [](const callback_info_t* cb_info) -> Result<std::string> { return Ok(get_colors_symbol(cb_info, true)); } },

    // $<hide>
    { "hide",
      "Drops the whole layout line (use it in a $[] branch)",
      "",
      [](const callback_info_t*) -> Result<std::string> { return Err("hidden by $<hide>"); } },
});
// NOLINTEND(modernize-use-designated-initializers)

Result<> core_plugins_start()
{
    if (uname(&g_core_state.uname) != 0)
        return Err("uname() failed: {}\nCould not get system infos", std::strerror(errno));

    g_core_state.pwd = getpwuid(getuid());
    if (!g_core_state.pwd)
        return Err("getpwent failed: {}\nCould not get user infos", std::strerror(errno));

#if CF_ANDROID
    g_core_state.is_tty = true;
#else
    const Result<std::string>& term_pid = get_terminal_pid(nullptr);
    g_core_state.term_pid               = term_pid.ok() ? term_pid.get() : "";

    const Result<std::string>& term_name = get_terminal_name(nullptr);
    g_core_state.term_name               = term_name.ok() ? term_name.get() : "";
    if (str_tolower(g_core_state.term_name).starts_with("login") || g_core_state.term_name.starts_with("/dev/tty") ||
        g_core_state.term_name.starts_with("init") || g_core_state.term_name.starts_with("(init)"))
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
    {
        if (g_registry.Find(module.name))
        {
            debug("a plugin replaces the module '{}'", module.name);
            continue;
        }

        g_registry.Register({ .name        = std::string(module.name),
                              .description = std::string(module.description),
                              .example     = std::string(module.example),
                              .submodules  = {},
                              .handler     = module.handler });
    }

    return Ok();
}

void core_plugins_refresh()
{
    // fseek() alone may keep the buffer. The other two files don't change
    for (std::FILE* f : { g_meminfo, g_mounts_file })
        if (f)
            fflush(f);
}

void core_plugins_finish()
{
    for (std::FILE* f : { g_cpuinfo, g_meminfo, g_os_release, g_mounts_file })
        if (f)
            fclose(f);
}
