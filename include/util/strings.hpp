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

#ifndef _UTIL_STRINGS_HPP_
#define _UTIL_STRINGS_HPP_

// String helpers and byte units

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "libcufetch/common.hh"

// ------------------------------
// Types
// ------------------------------

// String literal length, without the null: "PPid:"_len == 5
constexpr std::size_t operator""_len(const char*, std::size_t ln) noexcept
{
    return ln;
}

// A number of bytes in a unit, from auto_divide_bytes() and divide_bytes()
struct byte_units_t
{
    // "B", "KiB", "MB", ...
    std::string unit;

    // The amount in that unit
    double num_bytes;
};

// ------------------------------
// Functions
// ------------------------------

/**
 * Check if a string ends with another one
 * @param str The string to look in
 * @param ending The ending to look for
 **/
EXPORT bool has_ending(const std::string_view str, const std::string_view ending);

/**
 * Check if a string starts with another one
 * @param str The string to look in
 * @param start The start to look for
 **/
EXPORT bool has_start(const std::string_view str, const std::string_view start);

/**
 * Split a string at every delimiter
 * @param text The string to split
 * @param delim The delimiter
 **/
EXPORT std::vector<std::string> split(const std::string_view text, const char delim);

/**
 * Replace every instance of a substring, in place
 * @param str The string to modify
 * @param from The substring to replace
 * @param to What to replace `from` with
 **/
EXPORT void replace_str(std::string& str, const std::string_view from, const std::string_view to);

/**
 * Make the whole string lowercase (ASCII only)
 * @param str The string to convert
 **/
EXPORT std::string str_tolower(std::string str);

/**
 * Make the whole string uppercase (ASCII only)
 * @param str The string to convert
 **/
EXPORT std::string str_toupper(std::string str);

/**
 * Remove whitespace (' ', '\t', '\n', ...) from a string, in place
 * @param input The string to strip
 * @param padding_only Only trim both ends, else remove every whitespace character
 **/
EXPORT void strip(std::string& input, bool padding_only = true);

/**
 * Shorten a CPU/GPU vendor name: "Advanced Micro Devices, Inc." -> "AMD", "NVIDIA Corporation" -> "NVIDIA"
 * @param vendor The vendor name
 **/
EXPORT std::string shorten_vendor_name(std::string vendor);

/**
 * Convert bytes to the biggest unit that keeps the number at least 1
 * @param num The number of bytes
 * @param base 1024 for KiB/MiB/..., 1000 for kB/MB/...
 * @param maxprefix The biggest unit allowed (e.g. "GiB"), or empty for no limit
 **/
EXPORT byte_units_t auto_divide_bytes(const double           num,
                                      const std::uint16_t    base,
                                      const std::string_view maxprefix = "");

/**
 * Convert bytes to a specific unit
 * @param num The number of bytes
 * @param prefix The unit to convert to ("GiB", "MB", ...). An unknown unit leaves it in bytes
 **/
EXPORT byte_units_t divide_bytes(const double num, const std::string_view prefix);

#endif  // _UTIL_STRINGS_HPP_
