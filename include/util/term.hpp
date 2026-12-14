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

#ifndef _UTIL_TERM_HPP_
#define _UTIL_TERM_HPP_

// Terminal input and output: questions, raw mode, the cursor and progress lines

#include <cctype>
#include <iostream>
#include <string>
#include <string_view>

#include "fmt/base.h"
#include "fmt/format.h"
#include "libcufetch/common.hh"

// ------------------------------
// Functions
// ------------------------------

/**
 * Die with a message if the input hit EOF (usually CTRL-D)
 * @param cin The stream read from
 **/
EXPORT void ctrl_d_handler(const std::istream& cin);

/**
 * Turn off echo and line buffering on stdin, so kbhit() sees single key presses.
 * disable_raw_mode() restores the terminal at exit
 **/
EXPORT void enable_raw_mode();

// Restore the terminal settings saved by enable_raw_mode()
EXPORT void disable_raw_mode();

/**
 * Check, without blocking, if there is input to read on stdin
 * @return Non-zero if there is
 **/
EXPORT int kbhit();

// Show the cursor and turn line wrapping back on
EXPORT void enable_cursor();

/**
 * Ask the terminal where the cursor is (ESC[6n). Dies if it doesn't answer
 * @param y Set to the cursor's row
 * @param x Set to the cursor's column
 * @return false if the answer was too short
 **/
EXPORT bool get_pos(int& y, int& x);

/**
 * Turn a percentage offset into a number of spaces
 * @param perc The percentage (20 for "20%")
 * @param width The width it's a percentage of, usually the terminal's
 * @param len The width already taken, usually by the logo
 * @return perc% of what's left of width after len, at least 0
 **/
inline unsigned int calc_perc(const float perc, const int width, const int len)
{
    const int ret = static_cast<int>((perc / 100 * static_cast<float>(width)) - (perc / 100 * static_cast<float>(len)));
    debug("max_line_length = {}", len);
    debug("calc_perc ret = {}", ret);
    return ret > 0 ? ret : 0;
}

// ------------------------------
// Template functions
// ------------------------------

/**
 * Ask the user a yes or no question on stdin. Dies on EOF
 * @param def The answer when the user just presses enter
 * @param fmt The question's format string
 * @param args The format arguments
 * @return true for yes, false for no
 **/
template <typename... Args>
EXPORT bool ask_user_yn(bool def, const std::string_view fmt, Args&&... args)
{
    const std::string& inputs_str = fmt::format(" [{}]: ", def ? "Y/n" : "y/N");
    std::string        result;
    fmt::print(fmt::runtime(fmt), std::forward<Args>(args)...);
    fmt::print("{}", inputs_str);

    while (std::getline(std::cin, result) && (result.length() > 1))
        warn("Please answear y or n {}", inputs_str);

    ctrl_d_handler(std::cin);

    if (result.empty())
        return def;

    if (def ? std::tolower(result[0]) != 'n' : std::tolower(result[0]) != 'y')
        return def;

    return !def;
}

/**
 * Print a step that succeeded, in green with a "==>" header
 * @param fmt The {fmt} format string
 * @param args The format arguments
 **/
template <typename... Args>
void success(const std::string_view fmt, Args&&... args) noexcept
{
    fmt::print("\033[1;32m==> {}\033[0m\n", fmt::format(fmt::runtime(fmt), std::forward<Args>(args)...));
}

/**
 * Print the step that starts now, in blue with a "==>" header and a trailing "..."
 * @param fmt The {fmt} format string
 * @param args The format arguments
 **/
template <typename... Args>
void status(const std::string_view fmt, Args&&... args) noexcept
{
    fmt::print("\033[1;34m==> {} ...\033[0m\n", fmt::format(fmt::runtime(fmt), std::forward<Args>(args)...));
}

#endif  // _UTIL_TERM_HPP_
