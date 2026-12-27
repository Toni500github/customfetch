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

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "fmt/color.h"
#include "libcufetch/common.hh"
#include "util/context.hpp"
#include "util/result.hpp"

// The [colors] table as written: name -> value. Transparent, so lookups by string_view don't allocate
using table_t = std::map<std::string, std::string, std::less<>>;

// A text attribute a color can turn off or on, in the order style_to_ansi() writes them
enum class Attr : std::uint8_t
{
    NotBold,  // nor dim
    NotItalic,
    NotUnderline,
    NotBlink,
    NotInverse,
    NotHidden,
    NotStrikethrough,
    Bold,
    Dim,
    Italic,
    Underline,
    Blink,
    Inverse,
    Hidden,
    Strikethrough,
    COUNT
};

// What a color_t holds
enum class ColorKind : std::uint8_t
{
    None,     // unchanged
    Default,  // the terminal's default
    Palette,  // one of the 16 terminal colors
    Index,    // one of the 256 colors
    Rgb
};

// The foreground or the background of a style
struct color_t
{
    ColorKind kind = ColorKind::None;

    // The color number, for Palette (0-15) and Index (0-255)
    std::uint8_t index = 0;

    // For Rgb
    fmt::rgb rgb{};

    // Written out, since fmt::rgb has no ==
    bool operator==(const color_t& other) const
    {
        return kind == other.kind && index == other.index && rgb.r == other.rgb.r && rgb.g == other.rgb.g &&
               rgb.b == other.rgb.b;
    }
};

// What a color tag or a [colors] entry sets
struct style_t
{
    // It starts with a reset, as ${0}, ${1} and "\e[0;31m"
    bool reset = false;

    // The text's color
    color_t fg{};

    // The color behind the text
    color_t bg{};

    // The attributes it turns off and on
    GeneralContext<Attr> attrs{};

    bool operator==(const style_t&) const = default;
};

// The modifiers before a color, as the "!u" of "!u#ff8000"
struct color_mods_t
{
    // ! u i s l
    GeneralContext<Attr> attrs{};

    // b: the foreground becomes the background
    bool background = false;

    bool operator==(const color_mods_t&) const = default;
};

// ${autoN}: the Nth color the logo used, with modifiers
struct auto_color_t
{
    // From 1, "auto" being 1
    size_t n = 1;

    // The modifiers added to that color
    color_mods_t mods{};

    bool operator==(const auto_color_t&) const = default;
};

// A color tag's value or a [colors] entry, resolved
using color_spec_t = std::variant<style_t, auto_color_t>;

// The [colors] table with every name resolved
using color_map_t = std::map<std::string, color_spec_t, std::less<>>;

/**
 * Convert a hex color to an fmt::rgb
 * @param hex The color, "#rrggbb"
 * @return The color, or nothing if `hex` isn't a "#rrggbb" color
 **/
EXPORT std::optional<fmt::rgb> hex_to_rgb(const std::string_view hex);

/**
 * Whether a [colors] entry can have this name, so resolve_color() doesn't read it as another kind of color
 * @param name The name
 **/
EXPORT bool valid_color_name(const std::string_view name);

/**
 * Read one or more SGR escapes, as "\e[1;31m" or "\033[1;31m", into a style
 * @param value The escapes, with "\e" (a backslash and an e) or the ESC character before each '['
 * @return An error if it isn't SGR escapes, or one sets something a style can't hold
 **/
EXPORT Result<style_t> parse_escape(const std::string_view value);

/**
 * Add modifiers to a style
 * @param style The style
 * @param mods The modifiers
 **/
EXPORT style_t apply_mods(const style_t style, const color_mods_t& mods);

/**
 * The SGR escape that sets a style
 * @param style The style
 * @return The escape, empty if it sets nothing
 **/
EXPORT std::string style_to_ansi(const style_t& style);

/**
 * Read a color tag's value, looking up the names it uses
 * @param value "[mods]#rrggbb", "[mods:]name", an ANSI escape, "[mods:]autoN", "0" or "1"
 * @param colors The resolved [colors] table
 * @return An error for an unknown name or modifier, a bad hex color or an escape that isn't a color
 **/
EXPORT Result<color_spec_t> resolve_color(const std::string_view value, const color_map_t& colors);

/**
 * Resolve one [colors] entry and the entries its value names, adding them all to `resolved`
 * @param name The entry's name
 * @param values The [colors] table as written
 * @param resolved The entries resolved so far, checked first
 * @param depth How many names led here, to stop cycles
 * @return An error for an invalid value, as resolve_color() gives, or a cycle
 **/
EXPORT Result<color_spec_t> resolve_color_name(const std::string_view name,
                                               const table_t&   values,
                                               color_map_t&     resolved,
                                               size_t           depth = 0);

#endif  // _UTIL_COLOR_HPP_
