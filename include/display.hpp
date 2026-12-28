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

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "libcufetch/parse.hh"
#include "parse.hpp"
#include "platform.hpp"
#include "util/paths.hpp"
#include "util/result.hpp"

// ------------------------------
// Constants
// ------------------------------

// The logo used when the distro's ASCII art can't be read from the data dir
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
// Types
// ------------------------------

namespace display
{

// A line of the logo or the layout
struct source_line_t
{
    // As written, with its tags
    std::string text;

    // The parsed text, or why it can't be. Filled by the first render(), and kept for the live mode's next frames
    std::optional<Result<ParsedString>> parsed{};
};

// The logo and the layout
struct source_t
{
    // The image-logo, else the ASCII art file
    fs::path path;

    // There's an image-logo, shown through kitty or viu
    bool is_image = false;

    // The ASCII art's lines. Empty for an image
    std::vector<source_line_t> logo;

    // The layout's lines
    std::vector<source_line_t> layout;

    // With an image-logo, the ASCII art's lines, only evaluated for the ${auto} colors
    std::vector<source_line_t> colors_logo;
};

}  // namespace display

// ------------------------------
// Functions
// ------------------------------

namespace display
{

/**
 * Read the ASCII art and the layout
 * @param ascii_path The ASCII art file, empty for none. With an image-logo it only gives the ${auto} colors.
 *                   If it's the distro's and can't be read, the built-in ascii_logo is used
 * @return The logo and layout. An error if the logo can't be read. render() gives the ones of the lines
 **/
Result<source_t> load(const fs::path& ascii_path);

/**
 * Render the layout along side the logo and return the vector.
 * The layout is evaluated on several threads if `async` is on, and after the logo, as ${auto} takes its colors
 * @param source The logo and layout from load(), whose lines the first call parses
 * @param ctx The render context, the same on every frame
 * @return The output lines, logo and layout joined. An error with a line for each logo or layout line that can't be
 *         parsed or rendered
 **/
Result<std::vector<std::string>> render(source_t& source, render_context_t& ctx);

/**
 * Print the rendered lines to stdout
 * @param render_result The lines, usually from display::render()
 * @param redraw Replace what's on the screen, for the next frame of the live mode
 **/
void print(const std::vector<std::string>& render_result, const bool redraw = false);

/**
 * Detect the distro you are using and return the path to its ASCII art in the data dir:
 * the -d distro's, else the one named after the os-release ID or NAME, else the generic OS one.
 * Its ascii-logo-variant art if it has one
 **/
std::string detect_distro();

}  // namespace display

#endif  // _DISPLAY_HPP_
