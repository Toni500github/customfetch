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

#ifndef _CORE_MODULES_HH_
#define _CORE_MODULES_HH_

// The built-in modules ($<os>, $<cpu>, $<ram>, ...). Each platform implements these in src/core_modules/<platform>/

#include <pwd.h>
#include <sys/utsname.h>

#include <optional>
#include <string>
#include <unordered_map>

#include "dotenv.hpp"
#include "libcufetch/cufetch.hh"
#include "util/result.hpp"

// ------------------------------
// Macros
// ------------------------------

/**
 * Declare or define a module handler, `Result<std::string> name(const callback_info_t* cb_info)`.
 * An Err drops the layout line.
 * Core modules call the handlers that read no arguments with nullptr as cb_info
 * @param name The handler's name, usually the module path with '_' for '.' (os_kernel_version)
 **/
#define MODFUNC(name) Result<std::string> name([[maybe_unused]] const callback_info_t* cb_info)

/**
 * MODFUNC() returning a Result<type>, for a value that isn't text
 * @param type The value's type, one of module_value_t for a handler
 * @param name The function's name
 **/
#define MODFUNC2(type, name) Result<type> name([[maybe_unused]] const callback_info_t* cb_info)

// ------------------------------
// Types
// ------------------------------

// What the core modules share. core_plugins_start() fills it, except the WM, DE, GIO, os-release and /proc fields,
// which the modules fill
struct core_state_t
{
    // uname()
    utsname uname;

    // The user's passwd entry
    struct passwd* pwd = nullptr;

    // Running in a TTY (or on Android): no terminal emulator, WM or DE to report
    bool is_tty = false;

    // The terminal's PID from get_terminal_pid(), empty if it has none
    std::string term_pid;

    // The terminal's name, from get_terminal_name() (the TTY device in a TTY)
    std::string term_name;

    // Filled by the first user_wm_name() call, empty if no WM was found
    std::optional<std::string> wm_name;

    // The WM's process name, e.g. kwin_wayland for Kwin; filled by user_wm_name()
    std::string wm_process;

    // The WM's executable, for its version; filled by user_wm_name()
    std::string wm_path_exec;

    // Filled by user_de_name(), empty when there's none or it's the same as the WM
    std::string de_name;

    // Set by the first GSettings read, which also sets how GIO accesses files
    bool gio_started = false;

    // /etc/os-release, loaded by the first module that needs it
    Dotenv os_release;

    // The /proc files read in this frame, by path, from read_proc_file()
    std::unordered_map<std::string, std::string> proc_files;
};

// ------------------------------
// Globals
// ------------------------------

// Defined in core_modules.cc
extern core_state_t g_core_state;

// ------------------------------
// Functions
// ------------------------------

/**
 * Read what the core modules share (uname, passwd, the terminal)
 * and register the core modules. Called after loading the plugins, whose modules win over the core ones
 * @return An error if uname() or the passwd entry failed
 **/
Result<> core_plugins_start();

// Drop what read_proc_file() read, so the next frame of the live mode reads it again
void core_plugins_refresh();

/**
 * Read a /proc file whose values change. It's read once per frame, so that all the modules in it show the same moment
 * @param path The file to read, e.g. "/proc/meminfo"
 * @return Its text, empty if it can't be read
 **/
const std::string& read_proc_file(const char* path);

// The PID of the terminal we're running in, even if a script or make started us
// Not actually a module
MODFUNC(get_terminal_pid);

// The name of the process with g_core_state.term_pid, else guessed from the environment
// Not actually a module
MODFUNC(get_terminal_name);

// system.cc: $<system.arch>, $<system.host>
MODFUNC(arch);
MODFUNC(host);
MODFUNC(host_name);
MODFUNC(host_version);
MODFUNC(host_vendor);

// os.cc: $<os.*>
MODFUNC(os_name);
MODFUNC(os_pretty_name);
MODFUNC(os_name_id);
MODFUNC(os_version_id);
MODFUNC(os_version_codename);
MODFUNC(os_kernel_name);
MODFUNC(os_kernel_version);
MODFUNC(os_hostname);
MODFUNC(os_initsys_name);
MODFUNC(os_initsys_version);
MODFUNC2(unsigned long, os_uptime);

// cpu.cc: $<cpu.*>
MODFUNC2(double, cpu_freq_cur);
MODFUNC2(double, cpu_freq_max);
MODFUNC2(double, cpu_freq_min);
MODFUNC2(double, cpu_freq_bios);
MODFUNC2(int, cpu_nproc);
MODFUNC(cpu_name);
MODFUNC(cpu_name_full);
MODFUNC(cpu_vendor);

// Android: the SoC vendor and model, which $<gpu> also uses to guess the GPU
MODFUNC(android_cpu_vendor);
MODFUNC(android_cpu_model_name);
MODFUNC2(double, cpu_temp);

// user.cc: $<user.*>
MODFUNC(user_name);
MODFUNC(user_shell_path);
MODFUNC(user_shell_name);
MODFUNC(user_shell_version);
MODFUNC(user_term_name);
MODFUNC(user_term_name_full);
MODFUNC(user_term_version);
MODFUNC(user_wm_name);
MODFUNC(user_wm_name_full);
MODFUNC(user_wm_version);
MODFUNC(user_de_name);
MODFUNC(user_de_name_full);
MODFUNC(user_de_version);

// ram.cc: $<ram.*> and $<swap.*>, in bytes
MODFUNC2(double, ram_free);
MODFUNC2(double, ram_total);
MODFUNC2(double, ram_used);
MODFUNC2(double, swap_free);
MODFUNC2(double, swap_total);
MODFUNC2(double, swap_used);

// disk.cc: $<disk(path).*> and $<auto.disk>
MODFUNC(disk_fsname);
MODFUNC(disk_device);
MODFUNC(disk_mountdir);
MODFUNC(disk_types);
MODFUNC(auto_disk);

// Sizes of the disk given as the module argument ($<disk(/)>), in bytes; Err if it can't be read
MODFUNC2(double, disk_total);
MODFUNC2(double, disk_free);
MODFUNC2(double, disk_avail);
MODFUNC2(double, disk_used);

// battery.cc: $<battery.*>
MODFUNC(battery_modelname);
MODFUNC2(int, battery_perc);
MODFUNC(battery_status);
MODFUNC(battery_capacity_level);
MODFUNC(battery_technology);
MODFUNC(battery_vendor);
MODFUNC2(double, battery_temp);

// gpu.cc: $<gpu.*>
MODFUNC(gpu_name);
MODFUNC(gpu_vendor);

// theme.cc: $<theme.*>
MODFUNC(theme_gtk_name);
MODFUNC(theme_gtk_icon);
MODFUNC(theme_gtk_font);
MODFUNC(theme_cursor_name);
MODFUNC2(int, theme_cursor_size);
MODFUNC(theme_gtk_all_name);
MODFUNC(theme_gtk_all_icon);
MODFUNC(theme_gtk_all_font);
MODFUNC(theme_gsettings_name);
MODFUNC(theme_gsettings_icon);
MODFUNC(theme_gsettings_font);
MODFUNC(theme_gsettings_cursor_name);
MODFUNC2(int, theme_gsettings_cursor_size);

#endif  // _CORE_MODULES_HH_
