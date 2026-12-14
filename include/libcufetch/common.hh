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

#ifndef _COMMON_HH_
#define _COMMON_HH_

// Constants, export macros and log helpers shared by customfetch and its plugins

#include <cstdio>
#include <cstdlib>

#include "fmt/format.h"

// ------------------------------
// Constants
// ------------------------------

// Resets the terminal color
constexpr const char NOCOLOR[] = "\033[0m";

// Resets the terminal color, then turns bold on
constexpr const char NOCOLOR_BOLD[] = "\033[0m\033[1m";

// Didn't find what you were looking for.
constexpr const char UNKNOWN[] = "(unknown)";

// ------------------------------
// Macros
// ------------------------------

// Unmangled symbol name, so dlsym() finds it
#define APICALL extern "C"

// Visible outside the shared library, which is built with -fvisibility=hidden
#define EXPORT __attribute__((visibility("default")))

// Plugin entry point, called once after loading: `APICALL EXPORT PLUGIN_INIT(void* handle, const TomlAPI& config)`
#define PLUGIN_INIT void start

// Plugin exit point, called before unloading: `APICALL EXPORT PLUGIN_FINISH(void* handle)`
#define PLUGIN_FINISH void finish

// ------------------------------
// Globals
// ------------------------------

// Print debug() messages. On in debug builds, else set by --debug. Defined in libcufetch.so, so the program,
// the parser and plugins share one copy (cufetchpm, which doesn't link it, defines its own)
EXPORT extern bool g_debug_print;

// ------------------------------
// Functions
// ------------------------------

/**
 * Write header, message and a color reset as one log line
 * @param file The stream to write to
 * @param header The colored header, printed before the message
 * @param fmt The {fmt} format string
 * @param args The format arguments
 **/
inline void log_vprint(std::FILE* file, fmt::string_view header, fmt::string_view fmt, fmt::format_args args) noexcept
{
    fmt::memory_buffer buf;
    buf.append(header);
    fmt::vformat_to(fmt::appender(buf), fmt, args);
    buf.append(fmt::string_view("\033[0m\n"));
    std::fwrite(buf.data(), 1, buf.size(), file);
}

/**
 * Print an error to stderr, with a red "ERROR:" header
 * @param fmt The {fmt} format string, checked at compile time
 * @param args The format arguments
 **/
template <typename... Args>
void error(fmt::format_string<Args...> fmt, Args&&... args) noexcept
{
    log_vprint(stderr, "\033[1;31mERROR: ", fmt.get(), fmt::make_format_args(args...));
}

/**
 * Print an error to stderr, with a red "FATAL:" header, and exit with EXIT_FAILURE
 * @param fmt The {fmt} format string, checked at compile time
 * @param args The format arguments
 **/
template <typename... Args>
void die(fmt::format_string<Args...> fmt, Args&&... args) noexcept
{
    log_vprint(stderr, "\033[1;31mFATAL: ", fmt.get(), fmt::make_format_args(args...));
    std::exit(EXIT_FAILURE);
}

/**
 * Print a debug message to stdout, with a pink "[DEBUG]:" header, if g_debug_print is set
 * @param fmt The {fmt} format string, checked at compile time
 * @param args The format arguments
 **/
template <typename... Args>
void debug(fmt::format_string<Args...> fmt, Args&&... args) noexcept
{
    if (g_debug_print)
        log_vprint(stdout, "\033[1;35m[DEBUG]:\033[0m ", fmt.get(), fmt::make_format_args(args...));
}

/**
 * Print a warning to stderr, with a yellow "WARNING:" header
 * @param fmt The {fmt} format string, checked at compile time
 * @param args The format arguments
 **/
template <typename... Args>
void warn(fmt::format_string<Args...> fmt, Args&&... args) noexcept
{
    log_vprint(stderr, "\033[1;33mWARNING: ", fmt.get(), fmt::make_format_args(args...));
}

/**
 * Print a message to stdout, with a cyan "INFO:" header
 * @param fmt The {fmt} format string, checked at compile time
 * @param args The format arguments
 **/
template <typename... Args>
void info(fmt::format_string<Args...> fmt, Args&&... args) noexcept
{
    log_vprint(stdout, "\033[1;36mINFO: ", fmt.get(), fmt::make_format_args(args...));
}

#endif  // _COMMON_HH_
