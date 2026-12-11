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

#ifndef _DISPLAY_HPP_
#define _DISPLAY_HPP_

// Rendering the logo and the layout side by side in the terminal

#include <string>
#include <vector>

#include "config.hpp"
#include "libcufetch/parse.hh"
#include "platform.hpp"

// ------------------------------
// Constants
// ------------------------------

// The logo used when the distro's ASCII art isn't found in the data dir
#if CF_MACOS
constexpr std::string_view ascii_logo =
    R"(${green}                    c.'
${green}                 ,xNMM.
${green}               .OMMMMo
${green}               lMM"
${green}     .;loddo:.  .olloddol;.
${green}   cKMMMMMMMMMMNWMMMMMMMMMM0:
${yellow} .KMMMMMMMMMMMMMMMMMMMMMMMWd.
${yellow} XMMMMMMMMMMMMMMMMMMMMMMMX.
${red};MMMMMMMMMMMMMMMMMMMMMMMM:
${red}:MMMMMMMMMMMMMMMMMMMMMMMM:
${red}.MMMMMMMMMMMMMMMMMMMMMMMMX.
${red} kMMMMMMMMMMMMMMMMMMMMMMMMWd.
${magenta} 'XMMMMMMMMMMMMMMMMMMMMMMMMMMk
${magenta}  'XMMMMMMMMMMMMMMMMMMMMMMMMK.
    ${blue}kMMMMMMMMMMMMMMMMMMMMMMd
     ${blue};KMMMMMMMWXXWMMMMMMMk.
       ${blue}"cooc*"    "*coo'"
)";
#elif CF_ANDROID
constexpr std::string_view ascii_logo =
    R"(${green}  ;,           ,;
${green}   ';,.-----.,;'
${green}  ,'           ',
${green} /    O     O    \\
${green}|                 |
${green}'-----------------'
)";
#else
constexpr std::string_view ascii_logo =
    R"(${black}        #####
${black}       #######
${black}       ##${1}O${black}#${1}O${black}##
${black}       #${yellow}#####${black}#
${black}     ##${1}##${yellow}###${1}##${black}##
${black}    #${1}##########${black}##
${black}   #${1}############${black}##
${black}   #${1}############${black}###
${yellow}  ##${black}#${1}###########${black}##${yellow}#
${yellow}######${black}#${1}#######${black}#${yellow}######
${yellow}#######${black}#${1}#####${black}#${yellow}#######
${yellow}  #####${black}#######${yellow}#####
)";
#endif

// ------------------------------
// Functions
// ------------------------------

namespace display
{

/**
 * Render the layout along side the source file and return the vector
 * @param config The config class
 * @param already_analyzed_path If already checked that the source path is not a binary file
 * @param path Path to source file
 * @param module_map The modules the tags can query
 * @return The output lines, logo and layout joined
 **/
std::vector<std::string> render(const Config&       config,
                                const bool          already_analyzed_path,
                                const fs::path&     path,
                                const module_map_t& module_map);

/**
 * Print the rendered lines to stdout
 * @param render_result The lines, usually from display::render()
 **/
void print(const std::vector<std::string>& render_result);

/**
 * Detect the distro you are using and return the path to its ASCII art in the data dir:
 * the -d distro's, else the one named after the os-release ID or NAME, else the generic OS one
 * @param config The config class
 **/
std::string detect_distro(const Config& config);

// default ascii logo fd: the temp file ascii_logo is written to, removed once rendered. -1 when unused
inline int g_ascii_logo_fd = -1;

}  // namespace display

#endif  // _DISPLAY_HPP_
