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

#include "util/color.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <initializer_list>
#include <span>
#include <string_view>
#include <variant>

#include "fmt/color.h"
#include "util/strings.hpp"

std::optional<fmt::rgb> hex_to_rgb(const std::string_view hex)
{
    if (hex.size() != 7 || hex[0] != '#')
        return std::nullopt;

    const std::optional<std::uint32_t> value = str_to_num<std::uint32_t>(hex.substr(1), NumBase::Hex);
    if (!value)
        return std::nullopt;
    return fmt::rgb(*value);
}

// "auto" or "auto2"
static bool is_auto_color(const std::string_view value)
{
    return value.starts_with("auto") &&
           std::ranges::all_of(value.substr(4), [](const unsigned char c) { return std::isdigit(c); });
}

bool valid_color_name(const std::string_view name)
{
    return !name.empty() && name != "0" && name != "1" && !name.starts_with("\\e") && !name.starts_with('\033') &&
           !is_auto_color(name) && name.find_first_of(":#") == name.npos;
}

// The number of an SGR parameter, an empty one being 0
static std::optional<unsigned> sgr_number(const std::string_view param)
{
    return param.empty() ? 0u : str_to_num<unsigned>(param);
}

// The next `delim`-separated part of `text` from `pos`, which it moves past the part
static std::string_view next_part(const std::string_view text, size_t& pos, const char delim)
{
    const size_t           end  = std::min(text.find(delim, pos), text.size());
    const std::string_view part = text.substr(pos, end - pos);
    pos                         = end + 1;
    return part;
}

// The color of 38's or 48's arguments: 5 and an index, or 2 and r, g, b
static std::optional<color_t> extended_color(const unsigned kind, const std::span<const unsigned> values)
{
    if (std::ranges::any_of(values, [](const unsigned n) { return n > 255; }))
        return std::nullopt;
    if (kind == 5 && values.size() == 1)
        return color_t{ .kind = ColorKind::Index, .index = static_cast<std::uint8_t>(values[0]) };
    if (kind == 2 && values.size() == 3)
        return color_t{ .kind = ColorKind::Rgb,
                        .rgb  = fmt::rgb(static_cast<std::uint8_t>(values[0]),
                                         static_cast<std::uint8_t>(values[1]),
                                         static_cast<std::uint8_t>(values[2])) };
    return std::nullopt;
}

Result<style_t> parse_escape(const std::string_view value)
{
    style_t          style;
    std::string_view rest     = value;
    const auto       turn_off = [&style](const Attr off, const std::initializer_list<Attr> on) {
        style.attrs.Set(off);
        for (const Attr attr : on)
            style.attrs.Clear(attr);
    };
    while (!rest.empty())
    {
        const size_t prefix = rest.starts_with("\\e[") ? "\\e["_len : rest.starts_with("\033[") ? "\033["_len : 0;
        if (prefix == 0)
        {
            if (value == "\\e" || value == "\033")
                return Err("'{}' is an incomplete escape", value);
            return Err("'{}' isn't a color escape like \\e[1;31m", value);
        }

        const size_t end = rest.find_first_not_of("0123456789;:", prefix);
        if (end == std::string_view::npos || rest[end] != 'm')
            return Err("'{}' isn't a color escape like \\e[1;31m", value);
        const std::string_view params = rest.substr(prefix, end - prefix);
        rest                          = rest.substr(end + 1);

        // An empty or missing parameter is 0, so "\e[m" is a reset too
        for (size_t pos = 0; pos <= params.size();)
        {
            const std::string_view param = next_part(params, pos, ';');

            // 38:5:n, 38:2:r:g:b and 38:2:space:r:g:b keep the color in one parameter
            if (param.find(':') != std::string_view::npos)
            {
                const bool              has_space = std::ranges::count(param, ':') == 5;
                std::array<unsigned, 5> args{};
                size_t                  count = 0;
                for (size_t sub = 0, part = 0; sub <= param.size(); ++part)
                {
                    const std::optional<unsigned> n = sgr_number(next_part(param, sub, ':'));
                    if (has_space && part == 2)
                        continue;
                    if (!n || count == args.size())
                        return Err("'{}' has a parameter that isn't a color: {}", value, param);
                    args[count++] = *n;
                }
                const std::optional<color_t> color =
                    count >= 2 ? extended_color(args[1], std::span(args).subspan(2, count - 2)) : std::nullopt;
                if ((args[0] != 38 && args[0] != 48) || !color)
                    return Err("'{}' has a parameter that isn't a color: {}", value, param);
                (args[0] == 38 ? style.fg : style.bg) = *color;
                continue;
            }

            const std::optional<unsigned> number = sgr_number(param);
            if (!number)
                return Err("'{}' has a parameter that isn't a color: {}", value, param);
            const unsigned n = *number;

            switch (n)
            {
                case 0:  style = { .reset = true }; break;
                case 1:  style.attrs.Set(Attr::Bold); break;
                case 2:  style.attrs.Set(Attr::Dim); break;
                case 3:  style.attrs.Set(Attr::Italic); break;
                case 4:  style.attrs.Set(Attr::Underline); break;
                case 5:  style.attrs.Set(Attr::Blink); break;
                case 7:  style.attrs.Set(Attr::Inverse); break;
                case 8:  style.attrs.Set(Attr::Hidden); break;
                case 9:  style.attrs.Set(Attr::Strikethrough); break;
                case 22: turn_off(Attr::NotBold, { Attr::Bold, Attr::Dim }); break;
                case 23: turn_off(Attr::NotItalic, { Attr::Italic }); break;
                case 24: turn_off(Attr::NotUnderline, { Attr::Underline }); break;
                case 25: turn_off(Attr::NotBlink, { Attr::Blink }); break;
                case 27: turn_off(Attr::NotInverse, { Attr::Inverse }); break;
                case 28: turn_off(Attr::NotHidden, { Attr::Hidden }); break;
                case 29: turn_off(Attr::NotStrikethrough, { Attr::Strikethrough }); break;
                case 39: style.fg = { .kind = ColorKind::Default }; break;
                case 49: style.bg = { .kind = ColorKind::Default }; break;
                case 38:
                case 48:
                {
                    const std::optional<unsigned> kind =
                        pos <= params.size() ? sgr_number(next_part(params, pos, ';')) : std::nullopt;
                    const size_t            wanted = kind == 5u ? 1 : kind == 2u ? 3 : 0;
                    std::array<unsigned, 3> values{};
                    size_t                  count = 0;
                    while (count < wanted && pos <= params.size())
                    {
                        const std::optional<unsigned> v = sgr_number(next_part(params, pos, ';'));
                        if (!v)
                            break;
                        values[count++] = *v;
                    }
                    const std::optional<color_t> color =
                        kind ? extended_color(*kind, std::span(values).first(count)) : std::nullopt;
                    if (!color)
                        return Err("'{}' has a parameter that isn't a color: {}", value, param);
                    (n == 38 ? style.fg : style.bg) = *color;
                    break;
                }
                default:
                {
                    const bool fg = (n >= 30 && n <= 37) || (n >= 90 && n <= 97);
                    const bool bg = (n >= 40 && n <= 47) || (n >= 100 && n <= 107);
                    if (!fg && !bg)
                        return Err("'{}' has a parameter that isn't a color: {}", value, param);
                    const unsigned base = n >= 90 ? (fg ? 90 : 100) - 8 : (fg ? 30 : 40);
                    (fg ? style.fg : style.bg) =
                        color_t{ .kind = ColorKind::Palette, .index = static_cast<std::uint8_t>(n - base) };
                }
            }
        }
    }
    return Ok(style);
}

style_t apply_mods(style_t style, const color_mods_t& mods)
{
    style.attrs.flags |= mods.attrs.flags;
    if (mods.background && style.fg.kind != ColorKind::None)
    {
        style.bg = style.fg;
        style.fg = {};
    }
    return style;
}

std::string style_to_ansi(const style_t& style)
{
    // The SGR codes of the attributes, in Attr's order
    static constexpr std::array<unsigned, idx(Attr::COUNT)> attr_codes = { 22, 23, 24, 25, 27, 28, 29, 1,
                                                                           2,  3,  4,  5,  7,  8,  9 };

    // Fits a reset, every attribute off and on, and two RGB colors
    std::array<char, 80> buf{ '\033', '[' };
    char* const          params = buf.data() + 2;
    char*                p      = params;
    const auto           add    = [&](const std::initializer_list<unsigned> codes) {
        for (const unsigned code : codes)
        {
            if (p != params)
                *p++ = ';';
            p = std::to_chars(p, buf.data() + buf.size(), code).ptr;
        }
    };
    const auto add_color = [&](const color_t& color, const unsigned base) {
        switch (color.kind)
        {
            case ColorKind::None:    break;
            case ColorKind::Default: add({ base + 9 }); break;
            case ColorKind::Palette: add({ color.index < 8 ? base + color.index : base + 60 + color.index - 8 }); break;
            case ColorKind::Index:   add({ base + 8, 5, color.index }); break;
            case ColorKind::Rgb:     add({ base + 8, 2, color.rgb.r, color.rgb.g, color.rgb.b }); break;
        }
    };

    if (style.reset)
        add({ 0 });
    for (size_t i = 0; i < attr_codes.size(); ++i)
        if (style.attrs.Has(toe<Attr>(i)))
            add({ attr_codes[i] });
    add_color(style.fg, 30);
    add_color(style.bg, 40);

    if (p == params)
        return {};
    *p++ = 'm';
    return { buf.data(), p };
}

// The modifiers before a color, as "!u"
static Result<color_mods_t> parse_mods(const std::string_view value)
{
    color_mods_t mods;
    for (const char c : value)
    {
        switch (c)
        {
            case '!': mods.attrs.Set(Attr::Bold); break;
            case 'u': mods.attrs.Set(Attr::Underline); break;
            case 'i': mods.attrs.Set(Attr::Italic); break;
            case 's': mods.attrs.Set(Attr::Strikethrough); break;
            case 'l': mods.attrs.Set(Attr::Blink); break;
            case 'b': mods.background = true; break;
            default:  return Err("unknown modifier '{}'", c);
        }
    }
    return Ok(mods);
}

// `spec` with `mods` added, which an auto color keeps until the logo's color is known
static color_spec_t with_mods(const color_spec_t& spec, const color_mods_t& mods)
{
    if (const style_t* style = std::get_if<style_t>(&spec))
        return apply_mods(*style, mods);

    auto_color_t color = std::get<auto_color_t>(spec);
    color.mods.attrs.flags |= mods.attrs.flags;
    color.mods.background |= mods.background;
    return color;
}

template <typename Lookup>
static Result<color_spec_t> resolve(const std::string_view value, const Lookup& lookup)
{
    if (value == "0")
        return Ok(style_t{ .reset = true });
    if (value == "1")
    {
        style_t style{ .reset = true };
        style.attrs.Set(Attr::Bold);
        return Ok(style);
    }

    if (value.starts_with("\\e") || value.starts_with('\033'))
        return Ok(color_spec_t(TRY_GET(parse_escape(value))));

    if (is_auto_color(value))
    {
        const unsigned n = sgr_number(value.substr(4)).value_or(1);
        return Ok(auto_color_t{ .n = n > 0 ? n : 1 });
    }

    if (const size_t colon = value.find(':'); colon != value.npos)
    {
        const color_mods_t mods = TRY_GET(parse_mods(value.substr(0, colon)));
        return Ok(with_mods(TRY_GET(resolve(value.substr(colon + 1), lookup)), mods));
    }

    if (const size_t hash = value.find('#'); hash != value.npos)
    {
        const color_mods_t            mods = TRY_GET(parse_mods(value.substr(0, hash)));
        const std::optional<fmt::rgb> rgb  = hex_to_rgb(value.substr(hash));
        if (!rgb)
            return Err("'{}' isn't a #rrggbb color", value.substr(hash));
        return Ok(color_spec_t(apply_mods({ .fg = { .kind = ColorKind::Rgb, .rgb = *rgb } }, mods)));
    }

    return lookup(value);
}

Result<color_spec_t> resolve_color(const std::string_view value, const color_map_t& colors)
{
    return resolve(value, [&colors](const std::string_view name) -> Result<color_spec_t> {
        const auto it = colors.find(name);
        if (it == colors.end())
            return Err("unknown color '{}'", name);
        return Ok(it->second);
    });
}

Result<color_spec_t> resolve_color_name(const std::string_view name,
                                        const table_t&         values,
                                        color_map_t&           resolved,
                                        const size_t           depth)
{
    if (const auto it = resolved.find(name); it != resolved.end())
        return Ok(it->second);

    const auto it = values.find(name);
    if (it == values.end())
        return Err("unknown color '{}'", name);

    // A chain longer than the table must visit a name twice
    if (depth > values.size())
        return Err("color '{}' refers to itself", name);

    color_spec_t spec = TRY_GET(resolve(it->second, [&](const std::string_view next) {
        return resolve_color_name(next, values, resolved, depth + 1);
    }));
    resolved.emplace(name, spec);
    return Ok(spec);
}
