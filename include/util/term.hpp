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
#include <utility>

#include "fmt/format.h"
#include "libcufetch/common.hh"

// ------------------------------
// Functions
// ------------------------------

/**
 * Turn off echo and line buffering on stdin, so what's typed doesn't show up in the live mode.
 * disable_raw_mode() restores the terminal at exit
 **/
EXPORT void enable_raw_mode();

// Restore the terminal settings saved by enable_raw_mode(), dropping what was typed. Async-signal-safe
EXPORT void disable_raw_mode();

// Show the cursor and turn line wrapping back on
EXPORT void enable_cursor();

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
    debug("{}% of {} columns, {} of them taken, is {}", perc, width, len, ret);
    return ret > 0 ? ret : 0;
}

// ------------------------------
// Template functions
// ------------------------------

/**
 * Ask the user a yes or no question on stdin
 * @param def The answer when the user just presses enter
 * @param fmt The question's {fmt} format string, checked at compile time
 * @param args The format arguments
 * @return true for yes, false for no or on EOF (usually CTRL-D)
 **/
template <typename... Args>
EXPORT bool ask_user_yn(bool def, fmt::format_string<Args...> fmt, Args&&... args)
{
    const std::string& inputs_str = fmt::format(" [{}]: ", def ? "Y/n" : "y/N");
    std::string        result;
    fmt::print("{}{}", fmt::format(fmt, std::forward<Args>(args)...), inputs_str);
    // musl doesn't flush stdout before reading stdin
    std::fflush(stdout);

    while (std::getline(std::cin, result) && (result.length() > 1))
    {
        fmt::print("Please answer y or n{}", inputs_str);
        std::fflush(stdout);
    }

    if (std::cin.eof())
    {
        fmt::print("\n");
        return false;
    }

    if (result.empty())
        return def;

    if (def ? std::tolower(result[0]) != 'n' : std::tolower(result[0]) != 'y')
        return def;

    return !def;
}

/**
 * Print a step that succeeded to stdout, in green with a "==>" header
 * @param fmt The {fmt} format string, checked at compile time
 * @param args The format arguments
 **/
template <typename... Args>
void success(fmt::format_string<Args...> fmt, Args&&... args) noexcept
{
    log_vprint(stdout, "\033[1;32m", "==> ", fmt.get(), fmt::make_format_args(args...));
}

/**
 * Print the step that starts now to stdout, in blue with a "==>" header and a trailing "..."
 * @param fmt The {fmt} format string, checked at compile time
 * @param args The format arguments
 **/
template <typename... Args>
void status(fmt::format_string<Args...> fmt, Args&&... args) noexcept
{
    const std::string& step = fmt::format(fmt, std::forward<Args>(args)...);
    log_vprint(stdout, "\033[1;34m", "==> ", "{} ...", fmt::make_format_args(step));
}

#endif  // _UTIL_TERM_HPP_
