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

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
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

// What auto_divide_bytes() divides by
enum class ByteBase : std::uint16_t
{
    Binary  = 1024,  // KiB, MiB, ...
    Decimal = 1000   // kB, MB, ...
};

// The base of the number str_to_num() reads
enum class NumBase : std::uint8_t
{
    Decimal = 10,
    Hex     = 16
};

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
 * How many terminal columns a text takes: 2 for a wide character (CJK, emoji), 0 for one drawn over the
 * character before it (combining accents), 1 for any other and for a byte that isn't UTF-8
 * @param text The text, without ANSI escapes
 **/
EXPORT std::size_t str_columns(const std::string_view text);

/**
 * Shorten the vendor name of any hardware to its brand: "Micro-Star International Co., Ltd." -> "MSI",
 * "NVIDIA Corporation" -> "NVIDIA"
 * @param vendor The vendor name, from pci.ids, the DMI, /proc/cpuinfo...
 * @return The brand, or the name without legal suffixes ("Inc.", "Co., Ltd.") if it isn't a known one
 **/
EXPORT std::string shorten_vendor_name(std::string vendor);

/**
 * Convert bytes to the biggest unit that keeps the number at least 1
 * @param num The number of bytes
 * @param base Binary for KiB/MiB/..., Decimal for kB/MB/...
 * @param maxprefix The biggest unit allowed (e.g. "GiB"), or empty for no limit
 **/
EXPORT byte_units_t auto_divide_bytes(const double num, const ByteBase base, const std::string_view maxprefix = "");

/**
 * Convert bytes to a specific unit
 * @param num The number of bytes
 * @param prefix The unit to convert to ("GiB", "MB", ...). An unknown unit leaves it in bytes
 **/
EXPORT byte_units_t divide_bytes(const double num, const std::string_view prefix);

/**
 * Write bytes as "2.81 GiB", or as a number with five decimals and no unit after it when asking for one
 * @param num The number of bytes
 * @param base Binary for KiB/MiB/..., Decimal for kB/MB/... Ignored with `unit`
 * @param decimals How many digits to write after the decimal point. Ignored with `unit`
 * @param unit The unit to convert to ("GiB", "MB", ...), or empty for the biggest that keeps the number at least 1
 * @return The text, "0" if `unit` is unknown
 **/
EXPORT std::string format_bytes(const double           num,
                                const ByteBase         base,
                                const int              decimals,
                                const std::string_view unit = "");

// ------------------------------
// Template functions
// ------------------------------

/**
 * Read a whole number that is all of `text`
 * @param text The number, e.g. "42"
 * @param base The base it's written in, without a prefix like "0x"
 * @return The number, or nothing if `text` is empty, has anything else or doesn't fit in T
 **/
template <typename T>
std::optional<T> str_to_num(const std::string_view text, const NumBase base = NumBase::Decimal) noexcept
{
    static_assert(std::is_integral_v<T>);
    T value{};
    const auto [ptr, ec] = std::from_chars(text.data(), text.data() + text.size(), value, static_cast<int>(base));
    if (ec != std::errc{} || ptr != text.data() + text.size())
        return std::nullopt;
    return value;
}

#endif  // _UTIL_STRINGS_HPP_
