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

#ifndef _UTIL_COLOR_HPP_
#define _UTIL_COLOR_HPP_

// Color conversions

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "fmt/color.h"
#include "libcufetch/common.hh"
#include "util/result.hpp"

// Where a color's value comes from
enum class Source : std::uint8_t
{
    Base,
    Include,
    File
};

// A theme color table: name -> value as written. Transparent, so lookups by string_view don't allocate
using table_t = std::map<std::string, std::string, std::less<>>;

// A color tag's value split into its modifiers and the color they apply to
struct color_spec_t
{
    std::string mods;   // modifier characters, e.g. "!u" or "bU(#ff0000)"
    std::string color;  // "#rrggbb", an ANSI escape, "autoN", "0" or "1"
};

// The [colors] table with every name resolved
using color_map_t = std::map<std::string, color_spec_t, std::less<>>;

/**
 * Convert a hex color to an fmt::rgb
 * @param hex The color, "#rrggbb"
 * @return The color, or nothing if `hex` isn't a "#rrggbb" color
 **/
EXPORT std::optional<fmt::rgb> hex_to_rgb(const std::string_view hex);

/**
 * Convert a hex color to a color number
 * @param hex The color, "#rrggbb"
 * @return The color as 0xrrggbb, or nothing if `hex` isn't a "#rrggbb" color
 **/
EXPORT std::optional<uint32_t> hex_to_col(const std::string_view hex);

/**
 * Convert a rgb to an hex string
 * @param hexstr The color
 **/
EXPORT std::string rgb_to_col(const fmt::rgb& rgb);

/**
 * Whether `name` can name a palette color: letters, digits, '-' and '_', so it's a bare TOML key
 * @param name The name, without '$'
 **/
EXPORT bool valid_palette_name(std::string_view name);

/**
 * Split a color tag's value into modifiers and color, looking up the names it uses
 * @param value "[mods]#rrggbb", "[mods:]name", an ANSI escape, "autoN", "0" or "1"
 * @param colors The resolved [colors] table
 * @return An error if a name isn't in `colors`
 **/
EXPORT Result<color_spec_t> resolve_color(std::string_view value, const color_map_t& colors);

/**
 * Resolve one [colors] entry and the entries its value names, adding them all to `resolved`
 * @param name The entry's name
 * @param values The [colors] table as written
 * @param resolved The entries resolved so far, checked first
 * @param depth How many names led here, to stop cycles
 * @return An error for an unknown name or a cycle
 **/
EXPORT Result<color_spec_t> resolve_color_name(std::string_view name,
                                               const table_t&   values,
                                               color_map_t&     resolved,
                                               size_t           depth = 0);

#endif  // _UTIL_COLOR_HPP_
