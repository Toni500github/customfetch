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

#ifndef _DEWM_HH_
#define _DEWM_HH_

// Desktop environment and window manager detection, for $<user.de> and $<user.wm>

#include <string>
#include <string_view>

/**
 * Get the desktop environment from the environment variables (XDG_CURRENT_DESKTOP first)
 * @return Its name, else an empty string
 **/
std::string parse_de_env(void) noexcept;

/**
 * Turn a process name into a known window manager's name ("kwin_wayland" -> "Kwin")
 * @param name The process name
 * @return The WM's name, or an empty string if it isn't a known WM
 **/
std::string prettify_wm_name(const std::string_view name) noexcept;

// The version of each desktop environment, read from its files when possible, else from `<de> --version`
std::string get_mate_version();
std::string get_xfce4_version();
std::string get_cinnamon_version();
std::string get_kwin_version();

/**
 * Read xfwm4's version out of its executable, without running it
 * @param ret Set to the version
 * @param exec_path The xfwm4 executable
 * @return false if it wasn't found
 **/
bool get_fast_xfwm4_version(std::string& ret, const std::string& exec_path);

#endif  // _DEWM_HH_
