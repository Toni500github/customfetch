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

#include "config.hpp"
#include "libcufetch/cufetch.hh"

// ------------------------------
// Macros
// ------------------------------

/**
 * Declare or define a module handler, `std::string name(const callback_info_t* callback_info)`.
 * Core modules call each other with nullptr as callback_info, so handlers that read arguments must check it
 * @param name The handler's name, usually the module path with '_' for '.' (os_kernel_version)
 **/
#define MODFUNC(name) std::string name(__attribute__((unused)) const callback_info_t* callback_info)

// ------------------------------
// Globals
// ------------------------------

// Opened by core_plugins_start(), closed by core_plugins_finish(); null if they couldn't be opened.
// Readers rewind() them, so every read starts from the top
inline std::FILE* g_os_release;   // /etc/os-release
inline std::FILE* g_cpuinfo;      // /proc/cpuinfo
inline std::FILE* g_meminfo;      // /proc/meminfo
inline std::FILE* g_mounts_file;  // /proc/mounts

// uname(), from core_plugins_start()
inline utsname g_uname_infos;

// The user's passwd entry, from core_plugins_start()
inline struct passwd* g_pwd;

// Running in a TTY (or on Android): no terminal emulator, WM or DE to report
inline bool g_is_tty = false;

// The terminal's PID, or MAGIC_LINE, from get_terminal_pid()
inline std::string g_term_pid;

// The terminal's name, from get_terminal_name() (the TTY device in a TTY); user_term_name() prettifies it
inline std::string g_term_name;

// Filled by the first user_wm_name() call
inline std::string g_wm_name;

// Filled by user_de_name(), MAGIC_LINE when it's the same as the WM
inline std::string g_de_name;

// The WM's executable, for its version; filled by user_wm_name()
inline std::string g_wm_path_exec;

// ------------------------------
// Types
// ------------------------------

// Disk types, for [auto.disk] display-types and $<disk.types>
enum
{
    DISK_VOLUME_TYPE_HIDDEN    = 1 << 2,
    DISK_VOLUME_TYPE_REGULAR   = 1 << 3,
    DISK_VOLUME_TYPE_EXTERNAL  = 1 << 4,
    DISK_VOLUME_TYPE_READ_ONLY = 1 << 5,
};

// ------------------------------
// Functions
// ------------------------------

/**
 * Read what the core modules share (uname, passwd, the terminal, the /proc files)
 * and register every core module. Called after the plugins, which win on name conflicts
 * @param config The config, which some modules read when queried
 **/
void core_plugins_start(const Config& config);

// Close the files opened by core_plugins_start()
void core_plugins_finish();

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

// System uptime, in seconds
unsigned long os_uptime();

// cpu.cc: $<cpu.*>
MODFUNC(cpu_freq_cur);
MODFUNC(cpu_freq_max);
MODFUNC(cpu_freq_min);
MODFUNC(cpu_freq_bios);
MODFUNC(cpu_nproc);
MODFUNC(cpu_name);

// Android: the SoC vendor and model, which $<gpu> also uses to guess the GPU
MODFUNC(android_cpu_vendor);
MODFUNC(android_cpu_model_name);

// CPU temperature, in Celsius
float cpu_temp();

// user.cc: $<user.*>
MODFUNC(user_name);
MODFUNC(user_shell_path);
MODFUNC(user_shell_name);
MODFUNC(user_shell_version);
MODFUNC(user_term_name);
MODFUNC(user_term_version);
MODFUNC(user_wm_name);
MODFUNC(user_wm_version);
MODFUNC(user_de_name);
MODFUNC(user_de_version);

// The PID of the terminal customfetch runs in (the parent of its shell), or MAGIC_LINE
std::string get_terminal_pid();

// The name of the process with g_term_pid, else guessed from the environment
std::string get_terminal_name();

// ram.cc: $<ram.*> and $<swap.*>, in bytes
double ram_free();
double ram_total();
double ram_used();
double swap_free();
double swap_total();
double swap_used();

// disk.cc: $<disk(path).*> and $<auto.disk>
MODFUNC(disk_fsname);
MODFUNC(disk_device);
MODFUNC(disk_mountdir);
MODFUNC(disk_types);
MODFUNC(auto_disk);

// Sizes of the disk given as the module argument ($<disk(/)>), in bytes; 0 if it can't be read
double disk_total(const callback_info_t* callback_info);
double disk_free(const callback_info_t* callback_info);
double disk_used(const callback_info_t* callback_info);

// battery.cc: $<battery.*>
MODFUNC(battery_modelname);
MODFUNC(battery_perc);
MODFUNC(battery_status);
MODFUNC(battery_capacity_level);
MODFUNC(battery_technology);
MODFUNC(battery_vendor);

// Battery temperature, in Celsius
double battery_temp();

// gpu.cc: $<gpu.*>
MODFUNC(gpu_name);
MODFUNC(gpu_vendor);

// theme.cc: $<theme.*>
MODFUNC(theme_gtk_name);
MODFUNC(theme_gtk_icon);
MODFUNC(theme_gtk_font);
MODFUNC(theme_cursor_name);
MODFUNC(theme_cursor_size);
MODFUNC(theme_gtk_all_name);
MODFUNC(theme_gtk_all_icon);
MODFUNC(theme_gtk_all_font);
MODFUNC(theme_gsettings_name);
MODFUNC(theme_gsettings_icon);
MODFUNC(theme_gsettings_font);
MODFUNC(theme_gsettings_cursor_name);
MODFUNC(theme_gsettings_cursor_size);

#endif  // _CORE_MODULES_HH_
