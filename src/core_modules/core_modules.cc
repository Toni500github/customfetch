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

#include <dlfcn.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <string>
#include <string_view>
#include <utility>

#include "config.hpp"
#include "fmt/format.h"
#include "i18n.hpp"
#include "libcufetch/cufetch.hh"
#include "linux/utils/packages.hh"
#include "platform.hpp"
#include "switch_fnv1a.hpp"
#include "util/strings.hpp"

#if !CF_MACOS
#  include <mntent.h>
#endif

using unused = const callback_info_t*;

std::string amount(const double amount, const module_args_t* module_args)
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

static std::string get_auto_uptime(const std::uint16_t days,
                                   const std::uint16_t hours,
                                   const std::uint16_t mins,
                                   const std::uint16_t secs)
{
    if (days == 0 && hours == 0 && mins == 0)
        return fmt::format("{}{}", secs, g_config->uptime_s_fmt);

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
    const module_args_t* symbol_arg;
    for (symbol_arg = callback->module_args; symbol_arg && symbol_arg->name != "symbol"; symbol_arg = symbol_arg->next)
        ;
    if (symbol_arg->value.empty())
        die(
            _("color symbol palette argument module is empty.\n"
              "Must be used like 'colors_symbol(`symbol for printing the color palette`)'"));

    if (is_light)
        return parse(
            fmt::format("${{\033[90m}} {0} ${{\033[91m}} {0} ${{\033[92m}} {0} ${{\033[93m}} {0} ${{\033[94m}} "
                        "{0} ${{\033[95m}} {0} ${{\033[96m}} {0} ${{\033[97m}} {0} ${{0}}",
                        symbol_arg->value),
            callback->parse_args);
    else
        return parse(
            fmt::format("${{\033[30m}} {0} ${{\033[31m}} {0} ${{\033[32m}} {0} ${{\033[33m}} {0} ${{\033[34m}} "
                        "{0} ${{\033[35m}} {0} ${{\033[36m}} {0} ${{\033[37m}} {0} ${{0}}",
                        symbol_arg->value),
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
    if (perc == UNKNOWN)
        return Err("no battery found, or it reports no capacity");

    return Ok(fmt::format("{} [{}]",
                          get_and_color_percentage(std::stod(perc), 100, cb_info->parse_args, true),
                          TRY_GET(battery_status(cb_info))));
}

MODFUNC(theme_cursor_fmt)
{
    const Result<std::string>& size = theme_cursor_size(cb_info);
    const std::string&         name = TRY_GET(theme_cursor_name(cb_info));
    if (!size.ok() || size.get() == UNKNOWN)
        return Ok(name);

    return Ok(fmt::format("{} ({}px)", name, size.get()));
}

void core_plugins_start()
{
    // ------------ INIT STUFF ------------
    const Result<unsigned long>& uptime       = os_uptime(nullptr);
    const size_t                 uptime_secs  = uptime.ok() ? uptime.get() : 0;
    const size_t                 uptime_mins  = uptime_secs / (60);
    const size_t                 uptime_hours = uptime_secs / (60 * 60);
    const size_t                 uptime_days  = uptime_secs / (60 * 60 * 24);

    if (uname(&g_uname_infos) != 0)
        die(_("uname() failed: {}\nCould not get system infos"), std::strerror(errno));

    if (g_pwd = getpwuid(getuid()), !g_pwd)
        die(_("getpwent failed: {}\nCould not get user infos"), std::strerror(errno));

    const Result<std::string>& term_pid  = get_terminal_pid(nullptr);
    g_term_pid                           = term_pid.ok() ? term_pid.get() : "";
    const Result<std::string>& term_name = get_terminal_name(nullptr);
    g_term_name                          = term_name.ok() ? term_name.get() : UNKNOWN;
    if (has_start(str_tolower(g_term_name), "login") || has_start(g_term_name, "/dev/tty") ||
        has_start(g_term_name, "init") || has_start(g_term_name, "(init)"))
    {
        g_is_tty    = true;
        g_term_name = ttyname(STDIN_FILENO);
    }
#if !CF_MACOS
    g_os_release  = fopen("/etc/os-release", "r");
    g_cpuinfo     = fopen("/proc/cpuinfo", "r");
    g_meminfo     = fopen("/proc/meminfo", "r");
    g_mounts_file = setmntent("/proc/mounts", "r");
#endif

#if CF_ANDROID
    g_is_tty = true;
#endif

    // ------------ MODULES REGISTERING ------------
    module_t os_name_pretty_module = {
        "pretty", "OS pretty name [Ubuntu 22.04.4 LTS; Arch Linux]", {}, os_pretty_name
    };
    module_t os_name_id_module = { "id", "OS id name [ubuntu, arch]", {}, os_name_id };
    module_t os_name_module    = {
        "name", "OS basic name [Ubuntu]", { std::move(os_name_pretty_module), std::move(os_name_id_module) }, os_name
    };

    module_t os_uptime_s_module = { "secs", "uptime of the system in seconds [45]", {}, [=](unused) {
                                       return Ok(fmt::to_string(uptime_secs % 60));
                                   } };
    module_t os_uptime_m_module = { "mins", "uptime of the system in minutes [12]", {}, [=](unused) {
                                       return Ok(fmt::to_string(uptime_mins % 60));
                                   } };
    module_t os_uptime_h_module = { "hours", "uptime of the system in hours [34]", {}, [=](unused) {
                                       return Ok(fmt::to_string(uptime_hours % 24));
                                   } };
    module_t os_uptime_d_module = { "days", "uptime of the system in days [2]", {}, [=](unused) {
                                       return Ok(fmt::to_string(uptime_days));
                                   } };
    module_t os_uptime_module = {
        "uptime",
        "(auto) uptime of the system [36 mins, 3 hours, 23 days]",
        {
            std::move(os_uptime_s_module),
            std::move(os_uptime_m_module),
            std::move(os_uptime_h_module),
            std::move(os_uptime_d_module),
        },
        [=](unused) { return Ok(get_auto_uptime(uptime_days, uptime_hours % 24, uptime_mins % 60, uptime_secs % 60)); }
    };

    module_t os_hostname_module = { "hostname", "hostname of the OS [myMainPC]", {}, os_hostname };

    module_t os_kernel_name_module    = { "name", "kernel name [Linux]", {}, os_kernel_name };
    module_t os_kernel_version_module = { "version", "kernel version [6.9.3-zen1-1-zen]", {}, os_kernel_version };
    module_t os_kernel_module         = { "kernel",
                                          "kernel name and version [Linux 6.9.3-zen1-1-zen]",
                                          { std::move(os_kernel_name_module), std::move(os_kernel_version_module) },
                                          [](unused _) -> Result<std::string> {
                                      return Ok(TRY_GET(os_kernel_name(_)) + " " + TRY_GET(os_kernel_version(_)));
                                  } };

    module_t os_initsys_name_module    = { "name", "Init system name [systemd]", {}, os_initsys_name };
    module_t os_initsys_version_module = { "version", "Init system version [256.5-1-arch]", {}, os_initsys_version };
    module_t os_initsys_module         = { "initsys",
                                           "Init system name and version [systemd 256.5-1-arch]",
                                           {
                                               std::move(os_initsys_name_module),
                                               std::move(os_initsys_version_module),
                                           },
                                           [](unused _) -> Result<std::string> {
                                       return Ok(TRY_GET(os_initsys_name(_)) + " " + TRY_GET(os_initsys_version(_)));
                                   } };

    module_t os_pkgs_module = { "pkgs", "Count of system packages", {}, [](unused) { return get_all_pkgs(); } };

    // $<os>
    module_t os_module = { "os",
                           "OS modules",
                           {
                               std::move(os_name_module),
                               std::move(os_uptime_module),
                               std::move(os_kernel_module),
                               std::move(os_hostname_module),
                               std::move(os_initsys_module),
                               std::move(os_pkgs_module),
                           },
                           NULL };
    cf_register_module(os_module);

    // $<system>
    module_t host_name_module = {
        "name", "Host (aka. Motherboard) model name [PRO B550M-P GEN3 (MS-7D95)]", {}, host_name
    };
    module_t host_version_module = { "version", "Host (aka. Motherboard) model version [1.0]", {}, host_version };
    module_t host_vendor_module  = {
        "vendor", "Host (aka. Motherboard) model vendor [Micro-Star International Co., Ltd.]", {}, host_vendor
    };
    module_t host_module = {
        "host",
        "Host (aka. Motherboard) model name with vendor and version [MSI PRO B550M-P GEN3 (MS-7D95) 1.0]",
        { std::move(host_name_module), std::move(host_version_module), std::move(host_vendor_module) },
        host
    };

    module_t arch_module = { "arch", "the architecture of the machine [x86_64, aarch64]", {}, arch };

    module_t system_module = { "system",
                               "System modules",
                               {
                                   std::move(host_module),
                                   std::move(arch_module),
                               },
                               NULL };
    cf_register_module(system_module);

    // $<cpu>
    module_t cpu_name_module  = { "name", "CPU model name [AMD Ryzen 5 5500]", {}, cpu_name };
    module_t cpu_nproc_module = { "nproc", "CPU number of virtual processors [12]", {}, cpu_nproc };

    module_t cpu_freq_cur_module  = { "current", "CPU current frequency (in GHz) [3.42]", {}, cpu_freq_cur };
    module_t cpu_freq_max_module  = { "max", "CPU maximum frequency (in GHz) [4.90]", {}, cpu_freq_max };
    module_t cpu_freq_min_module  = { "min", "CPU minimum frequency (in GHz) [2.45]", {}, cpu_freq_min };
    module_t cpu_freq_bios_module = {
        "bios_limit", "CPU frequency limited by bios (in GHz) [4.32]", {}, cpu_freq_bios
    };
    module_t cpu_freq_module = { "freq",
                                 "CPU frequency info (GHz)",
                                 {
                                     std::move(cpu_freq_cur_module),
                                     std::move(cpu_freq_max_module),
                                     std::move(cpu_freq_min_module),
                                     std::move(cpu_freq_bios_module),
                                 },
                                 cpu_freq_max };

    module_t cpu_temp_C_module = { "C", "CPU temperature in Celsius [40.62]", {}, [](unused) -> Result<std::string> {
                                      return Ok(fmt::format("{:.2f}°C", TRY_GET(cpu_temp(nullptr))));
                                  } };
    module_t cpu_temp_F_module = { "F",
                                   "CPU temperature in Fahrenheit [105.12]",
                                   {},
                                   [](unused) -> Result<std::string> {
                                       return Ok(fmt::format("{:.2f}°F", TRY_GET(cpu_temp(nullptr)) * 1.8 + 34));
                                   } };
    module_t cpu_temp_K_module = { "K", "CPU temperature in Kelvin [313.77]", {}, [](unused) -> Result<std::string> {
                                      return Ok(fmt::format("{:.2f}°K", TRY_GET(cpu_temp(nullptr)) + 273.15));
                                  } };
    module_t cpu_temp_module = { "temp",
                                 "CPU temperature (by the chosen unit) [40.62]",
                                 {
                                     std::move(cpu_temp_C_module),
                                     std::move(cpu_temp_F_module),
                                     std::move(cpu_temp_K_module),
                                 },
                                 [](unused) -> Result<std::string> {
                                     return Ok(fmt::format("{:.2f}°C", TRY_GET(cpu_temp(nullptr))));
                                 } };

    module_t cpu_module = {
        "cpu",
        "CPU model name with number of virtual processors and max freq [AMD Ryzen 5 5500 (12) @ 4.90 GHz]",
        {
            std::move(cpu_name_module),
            std::move(cpu_nproc_module),
            std::move(cpu_freq_module),
            std::move(cpu_temp_module),
        },
        [](unused _) -> Result<std::string> {
            return Ok(
                fmt::format("{} ({}) @ {} GHz", TRY_GET(cpu_name(_)), TRY_GET(cpu_nproc(_)), TRY_GET(cpu_freq_max(_))));
        }
    };
    cf_register_module(cpu_module);

    // $<user>
    module_t user_name_module = { "name", "name you are currently logged in (not real name) [toni69]", {}, user_name };

    module_t user_shell_path_module    = { "path", "login shell (with path) [/bin/zsh]", {}, user_shell_path };
    module_t user_shell_name_module    = { "name", "login shell [zsh]", {}, user_shell_name };
    module_t user_shell_version_module = {
        "version", "login shell version (may be not correct) [5.9]", {}, user_shell_version
    };
    module_t user_shell_module = { "shell",
                                   "login shell name and version [zsh 5.9]",
                                   {
                                       std::move(user_shell_name_module),
                                       std::move(user_shell_path_module),
                                       std::move(user_shell_version_module),
                                   },
                                   [](unused _) -> Result<std::string> {
                                       return Ok(TRY_GET(user_shell_name(_)) + " " + TRY_GET(user_shell_version(_)));
                                   } };

    module_t user_term_name_module = { "name", "terminal name [alacritty]", {}, [](unused _) -> Result<std::string> {
                                          return Ok(prettify_term_name(TRY_GET(user_term_name(_))));
                                      } };
    module_t user_term_version_module = { "version", "terminal version [0.13.2]", {}, user_shell_version };
    module_t user_term_module         = { "terminal",
                                          "terminal name and version [alacritty 0.13.2]",
                                          { std::move(user_term_version_module), std::move(user_term_name_module) },
                                          [](unused _) -> Result<std::string> {
                                      return Ok(TRY_GET(user_term_name(_)) + " " + TRY_GET(user_term_version(_)));
                                  } };

    module_t user_wm_name_module    = { "name", "Window Manager current session name [dwm; xfwm4]", {}, user_wm_name };
    module_t user_wm_version_module = {
        "version", "Window Manager version (may not work correctly) [6.2; 4.18.0]", {}, user_wm_version
    };
    module_t user_wm_module = { "wm",
                                "Window Manager current session name and version",
                                { std::move(user_wm_version_module), std::move(user_wm_name_module) },
                                [](unused _) -> Result<std::string> {
                                    return Ok(TRY_GET(user_wm_name(_)) + " " + TRY_GET(user_wm_version(_)));
                                } };

    module_t user_de_name_module = { "name",
                                     "Desktop Environment current session name [Plasma]",
                                     {},
                                     [](unused _) -> Result<std::string> {
                                         return Ok(prettify_de_name(TRY_GET(user_de_name(_))));
                                     } };
    module_t user_de_version_module = { "version", "Desktop Environment version (if available)", {}, user_de_version };
    module_t user_de_module         = { "de",
                                        "Desktop Environment current session name and version",
                                        { std::move(user_de_version_module), std::move(user_de_name_module) },
                                        [](unused _) -> Result<std::string> {
                                    return Ok(TRY_GET(user_de_name(_)) + " " + TRY_GET(user_de_version(_)));
                                } };

    module_t user_module = { "user",
                             "User modules",
                             {
                                 std::move(user_name_module),
                                 std::move(user_shell_module),
                                 std::move(user_term_module),
                                 std::move(user_wm_module),
                                 std::move(user_de_module),
                             },
                             NULL };
    cf_register_module(user_module);

    // $<ram>
    module_t ram_free_perc_module = {
        "perc",
        "percentage of available amount of RAM in total [82.31%]",
        {},
        [](const callback_info_t* callback) -> Result<std::string> {
            return Ok(get_and_color_percentage(
                TRY_GET(ram_free(callback)), TRY_GET(ram_total(callback)), callback->parse_args, true));
        }
    };
    module_t ram_used_perc_module = {
        "perc",
        "percentage of used amount of RAM in total [17.69%]",
        {},
        [](const callback_info_t* callback) -> Result<std::string> {
            return Ok(get_and_color_percentage(
                TRY_GET(ram_used(callback)), TRY_GET(ram_total(callback)), callback->parse_args, false));
        }
    };
    module_t ram_free_module = { "free",
                                 "available amount of RAM (auto) [10.46 GiB]",
                                 { std::move(ram_free_perc_module) },
                                 [](const callback_info_t* callback) -> Result<std::string> {
                                     return Ok(amount(TRY_GET(ram_free(callback)) * 1024, callback->module_args));
                                 } };
    module_t ram_used_module = { "used",
                                 "used amount of RAM (auto) [2.81 GiB]",
                                 { std::move(ram_used_perc_module) },
                                 [](const callback_info_t* callback) -> Result<std::string> {
                                     return Ok(amount(TRY_GET(ram_used(callback)) * 1024, callback->module_args));
                                 } };
    module_t ram_total_module = { "total",
                                  "total amount of RAM (auto) [15.88 GiB]",
                                  {},
                                  [](const callback_info_t* callback) -> Result<std::string> {
                                      return Ok(amount(TRY_GET(ram_total(callback)) * 1024, callback->module_args));
                                  } };

    module_t ram_module = { "ram",
                            "used and total amount of RAM (auto) with used percentage [2.81 GiB / 15.88 GiB (5.34%)]",
                            { std::move(ram_free_module), std::move(ram_used_module), std::move(ram_total_module) },
                            ram_fmt };
    cf_register_module(ram_module);

    // $<swap>
    module_t swap_free_perc_module = {
        "perc",
        "percentage of available amount of the swapfile in total [6.71%]",
        {},
        [](const callback_info_t* callback) -> Result<std::string> {
            return Ok(get_and_color_percentage(
                TRY_GET(swap_free(callback)), TRY_GET(swap_total(callback)), callback->parse_args, true));
        }
    };
    module_t swap_used_perc_module = {
        "perc",
        "percentage of used amount of the swapfile in total [93.29%]",
        {},
        [](const callback_info_t* callback) -> Result<std::string> {
            return Ok(get_and_color_percentage(
                TRY_GET(swap_used(callback)), TRY_GET(swap_total(callback)), callback->parse_args, false));
        }
    };
    module_t swap_free_module = { "free",
                                  "available amount of the swapfile (auto) [34.32 MiB]",
                                  { std::move(swap_free_perc_module) },
                                  [](const callback_info_t* callback) -> Result<std::string> {
                                      return Ok(amount(TRY_GET(swap_free(callback)) * 1024, callback->module_args));
                                  } };
    module_t swap_used_module = { "used",
                                  "used amount of the swapfile (auto) [477.68 MiB]",
                                  { std::move(swap_used_perc_module) },
                                  [](const callback_info_t* callback) -> Result<std::string> {
                                      return Ok(amount(TRY_GET(swap_used(callback)) * 1024, callback->module_args));
                                  } };
    module_t swap_total_module = { "total",
                                   "total amount of the swapfile (auto) [512.00 MiB]",
                                   {},
                                   [](const callback_info_t* callback) -> Result<std::string> {
                                       return Ok(amount(TRY_GET(swap_total(callback)) * 1024, callback->module_args));
                                   } };

    module_t swap_module = {
        "swap",
        "used and total amount of the swapfile (auto) with used percentage [477.68 MiB / 512.00 MiB (88.45%)]",
        { std::move(swap_free_module), std::move(swap_used_module), std::move(swap_total_module) },
        swap_fmt
    };
    cf_register_module(swap_module);

    // $<disk>
    module_t disk_fsname_module   = { "fs", "type of filesystem [ext4]", {}, disk_fsname };
    module_t disk_device_module   = { "device", "path to device [/dev/sda5]", {}, disk_device };
    module_t disk_mountdir_module = { "mountdir", "path to the device mount point [/]", {}, disk_mountdir };
    module_t disk_types_module    = {
        "types", "an array of type options (pretty format) [Regular, External]", {}, disk_types
    };

    module_t disk_free_perc_module = {
        "perc",
        "percentage of available amount of the disk in total [17.82%]",
        {},
        [](const callback_info_t* callback) -> Result<std::string> {
            return Ok(get_and_color_percentage(
                TRY_GET(disk_free(callback)), TRY_GET(disk_total(callback)), callback->parse_args, true));
        }
    };
    module_t disk_used_perc_module = {
        "perc",
        "percentage of used amount of the disk in total [82.18%]",
        {},
        [](const callback_info_t* callback) -> Result<std::string> {
            return Ok(get_and_color_percentage(
                TRY_GET(disk_used(callback)), TRY_GET(disk_total(callback)), callback->parse_args, false));
        }
    };
    module_t disk_free_module = { "free",
                                  "available amount of disk space (auto) [438.08 GiB]",
                                  { std::move(disk_free_perc_module) },
                                  [](const callback_info_t* callback) -> Result<std::string> {
                                      return Ok(amount(TRY_GET(disk_free(callback)), callback->module_args));
                                  } };
    module_t disk_used_module = { "used",
                                  "used amount of disk space (auto) [360.02 GiB]",
                                  { std::move(disk_used_perc_module) },
                                  [](const callback_info_t* callback) -> Result<std::string> {
                                      return Ok(amount(TRY_GET(disk_used(callback)), callback->module_args));
                                  } };
    module_t disk_total_module = { "total",
                                   "total amount of disk space (auto) [100.08 GiB]",
                                   {},
                                   [](const callback_info_t* callback) -> Result<std::string> {
                                       return Ok(amount(TRY_GET(disk_total(callback)), callback->module_args));
                                   } };

    module_t disk_module = { "disk",
                             "used and total amount of disk space (auto) with type of filesystem and used percentage "
                             "[379.83 GiB / 438.08 GiB (86.70%) - ext4]",
                             {
                                 std::move(disk_fsname_module),
                                 std::move(disk_device_module),
                                 std::move(disk_mountdir_module),
                                 std::move(disk_types_module),
                                 std::move(disk_free_module),
                                 std::move(disk_used_module),
                                 std::move(disk_total_module),
                             },
                             disk_fmt };
    cf_register_module(disk_module);

    // $<battery>
    module_t battery_modelname_module = { "name", "battery model name", {}, battery_modelname };
    module_t battery_status_module    = {
        "status", "battery current status [Discharging, AC Connected]", {}, battery_status
    };
    module_t battery_capacity_module = {
        "capacity", "battery capacity level [Normal, Critical]", {}, battery_capacity_level
    };
    module_t battery_technology_module = { "technology", "battery technology [Li-lion]", {}, battery_technology };
    module_t battery_vendor_module     = { "manufacturer", "battery manufacturer name", {}, battery_vendor };
    module_t battery_perc_module       = { "perc", "battery current percentage", {}, battery_perc };

    module_t battery_temp_C_module = { "C",
                                       "battery temperature in Celsius [e.g. 37.12°C]",
                                       {},
                                       [](unused) -> Result<std::string> {
                                           return Ok(fmt::format("{:.2f}°C", TRY_GET(battery_temp(nullptr))));
                                       } };
    module_t battery_temp_F_module = { "F",
                                       "battery temperature in Fahrenheit [e.g. 98.81°F]",
                                       {},
                                       [](unused) -> Result<std::string> {
                                           return Ok(
                                               fmt::format("{:.2f}°F", TRY_GET(battery_temp(nullptr)) * 1.8 + 34));
                                       } };
    module_t battery_temp_K_module = { "K",
                                       "battery temperature in Kelvin [e.g. 310.27°K]",
                                       {},
                                       [](unused) -> Result<std::string> {
                                           return Ok(fmt::format("{:.2f}°K", TRY_GET(battery_temp(nullptr)) + 273.15));
                                       } };
    module_t battery_temp_module = { "temp",
                                     "battery temperature (by the chosen unit)",
                                     {
                                         std::move(battery_temp_C_module),
                                         std::move(battery_temp_F_module),
                                         std::move(battery_temp_K_module),
                                     },
                                     [](unused) -> Result<std::string> {
                                         return Ok(fmt::format("{:.2f}°C", TRY_GET(battery_temp(nullptr))));
                                     } };

    module_t battery_module = { "battery",
                                "battery current percentage and status [50.00% [Discharging]]",
                                {
                                    std::move(battery_modelname_module),
                                    std::move(battery_status_module),
                                    std::move(battery_capacity_module),
                                    std::move(battery_technology_module),
                                    std::move(battery_vendor_module),
                                    std::move(battery_perc_module),
                                    std::move(battery_temp_module),
                                },
                                battery_fmt };
    cf_register_module(battery_module);

    // $<theme>
    module_t theme_gtk_all_name_module = { "name", "all GTK theme name [Arc-Dark [GTK2/3/4]]", {}, theme_gtk_all_name };
    module_t theme_gtk_all_font_module = {
        "font", "all GTK icons theme name [Papirus-Dark [GTK2/3], Qogir [GTK4]]", {}, theme_gtk_all_font
    };
    module_t theme_gtk_all_icon_module = {
        "icon", "all GTK fonts theme name [Hack Nerd Font 13 [GTK2], Noto Sans 10 [GTK3/4]]", {}, theme_gtk_all_icon
    };
    module_t theme_gtk_all_module = { "all",
                                      "Auto format module for all GTK versions",
                                      { std::move(theme_gtk_all_name_module),
                                        std::move(theme_gtk_all_font_module),
                                        std::move(theme_gtk_all_icon_module) },
                                      NULL };

    module_t theme_gtk_name_module = { "name", "GTK theme name [Arc-Dark]", {}, theme_gtk_name };
    module_t theme_gtk_font_module = { "font", "GTK icons theme name [Qogir-Dark]", {}, theme_gtk_font };
    module_t theme_gtk_icon_module = { "icon", "GTK font theme name [Noto Sans 10]", {}, theme_gtk_icon };
    module_t theme_gtk_module      = { "gtk",
                                       "GTK module (take as argument the desidered GTK version to query (2,3,4))",
                                       { std::move(theme_gtk_name_module),
                                         std::move(theme_gtk_font_module),
                                         std::move(theme_gtk_icon_module),
                                         std::move(theme_gtk_all_module) },
                                       NULL };

    module_t theme_gsettings_name_module = { "name", "Gsettings theme name [Decay-Green]", {}, theme_gsettings_name };
    module_t theme_gsettings_font_module = {
        "font", "Gsettings icons theme name [Papirus-Dark]", {}, theme_gsettings_font
    };
    module_t theme_gsettings_icon_module = {
        "icon", "Gsettings font theme name [Cantarell 10]", {}, theme_gsettings_icon
    };
    module_t theme_gsettings_cursor_name_module = {
        "name", "Gsettings cursor name [Bibata-Modern-Ice]", {}, theme_gsettings_cursor_name
    };
    module_t theme_gsettings_cursor_size_module = {
        "size", "Gsettings cursor size (in px) [16]", {}, theme_gsettings_cursor_size
    };
    module_t theme_gsettings_cursor_module = {
        "cursor",
        "Gsettings cursor name with its size (if queried) [Bibata-Modern-Ice (16px)]",
        {
            std::move(theme_gsettings_cursor_size_module),
            std::move(theme_gsettings_cursor_name_module),
        },
        NULL
    };
    module_t theme_gsettings_module = {
        "gsettings",
        "If USE_DCONF flag is set, then we're going to use dconf, else backing up to gsettings command",
        { std::move(theme_gsettings_name_module),
          std::move(theme_gsettings_font_module),
          std::move(theme_gsettings_icon_module),
          std::move(theme_gsettings_cursor_module) },
        NULL
    };

    module_t theme_cursor_name_module = { "name", "cursor name [Bibata-Modern-Ice]", {}, theme_cursor_name };
    module_t theme_cursor_size_module = { "size", "cursor size (in px) [16]", {}, theme_cursor_size };
    module_t theme_cursor_module      = { "cursor",
                                          "Gsettings cursor name with its size (if queried) [Bibata-Modern-Ice (16px)]",
                                          {
                                              std::move(theme_cursor_size_module),
                                              std::move(theme_cursor_name_module),
                                          },
                                          theme_cursor_fmt };

    module_t theme_module = { "theme",
                              "module used for generic theme stuff such as cursor",
                              {
                                  std::move(theme_gtk_module),
                                  std::move(theme_gsettings_module),
                                  std::move(theme_cursor_module),
                              },
                              NULL };
    cf_register_module(theme_module);

    // $<gpu>
    module_t gpu_name_module         = { "name", "GPU model name [GeForce GTX 1650]", {}, gpu_name };
    module_t gpu_vendor_short_module = { "short",
                                         "GPU short vendor name [NVIDIA]",
                                         {},
                                         [](const callback_info_t* callback) -> Result<std::string> {
                                             return Ok(shorten_vendor_name(TRY_GET(gpu_vendor(callback))));
                                         } };
    module_t gpu_vendor_module = {
        "vendor", "GPU vendor name [NVIDIA Corporation]", { std::move(gpu_vendor_short_module) }, gpu_vendor
    };
    module_t gpu_module = { "gpu",
                            "GPU shorter vendor name and model name [NVIDIA GeForce GTX 1650]",
                            { std::move(gpu_name_module), std::move(gpu_vendor_module) },
                            [](const callback_info_t* callback) -> Result<std::string> {
                                return Ok(shorten_vendor_name(TRY_GET(gpu_vendor(callback))) + " " +
                                          TRY_GET(gpu_name(callback)));
                            } };
    cf_register_module(gpu_module);

    // $<auto>
    module_t auto_disk_module = { "disk", "Query all disks based on auto.disk.display-types", {}, auto_disk };
    module_t auto_module      = { "auto", "", { std::move(auto_disk_module) }, NULL };
    cf_register_module(auto_module);

    // $<title>
    module_t title_sep_module = {
        "sep",
        "separator between the title and the system infos (with the title length) [--------]",
        {},
        [&](unused _) -> Result<std::string> {
            const size_t title_len = std::string_view(TRY_GET(user_name(_)) + "@" + TRY_GET(os_hostname(_))).length();

            std::string str;
            str.reserve(g_config->title_sep.length() * title_len);
            for (size_t i = 0; i < title_len; i++)
                str += g_config->title_sep;

            return Ok(str);
        }
    };
    module_t title_module = { "title",
                              "user and hostname colored with ${auto2} [toni@arch2]",
                              { std::move(title_sep_module) },
                              [](const callback_info_t* callback) {
                                  return Ok(
                                      parse("${auto2}$<user.name>${0}@${auto2}$<os.hostname>", callback->parse_args));
                              } };
    cf_register_module(title_module);

    // $<colors>
    module_t colors_light_symbol_module = { "symbol",
                                            "light color palette with specific symbol",
                                            {},
                                            [](const callback_info_t* callback) {
                                                return Ok(get_colors_symbol(callback, true));
                                            } };
    module_t colors_symbol_module = { "symbol",
                                      "color palette with specific symbol",
                                      {},
                                      [](const callback_info_t* callback) {
                                          return Ok(get_colors_symbol(callback, false));
                                      } };
    module_t colors_light_module = {
        "light",
        "light color palette with background spaces",
        { std::move(colors_light_symbol_module) },
        [](const callback_info_t* callback) {
            return Ok(
                parse("${\033[100m}   ${\033[101m}   ${\033[102m}   ${\033[103m}   ${\033[104m}  "
                      " ${\033[105m}   ${\033[106m}   ${\033[107m}   ${0}",
                      callback->parse_args));
        }
    };
    module_t colors_module = { "colors",
                               "color palette with background spaces",
                               { std::move(colors_symbol_module), std::move(colors_light_module) },
                               [](const callback_info_t* callback) {
                                   return Ok(
                                       parse("${\033[40m}   ${\033[41m}   ${\033[42m}   ${\033[43m}   ${\033[44m}   "
                                             "${\033[45m}   ${\033[46m}   ${\033[47m}   ${0}",
                                             callback->parse_args));
                               } };
    cf_register_module(colors_module);

    // $<hide>
    module_t hide_module = { "hide", "drops the whole layout line (use it in a $[] branch)", {}, [](unused) {
                                return Err("hidden by $<hide>");
                            } };
    cf_register_module(hide_module);
}

void core_plugins_finish()
{
    if (g_mounts_file)
        fclose(g_mounts_file);
    if (g_os_release)
        fclose(g_os_release);
    if (g_meminfo)
        fclose(g_meminfo);
    if (g_cpuinfo)
        fclose(g_cpuinfo);
}
