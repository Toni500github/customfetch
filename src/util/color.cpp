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
#include <cctype>
#include <cstdlib>
#include <string_view>

#include "fmt/color.h"
#include "util/strings.hpp"

bool hex_to_rgb(const std::string_view hex, fmt::rgb& out)
{
    if (hex.empty() || hex[0] != '#')
        return false;

    if (hex.size() != 7)
        return false;

    // strtoul() needs a NUL-terminated string
    const std::string s(hex.substr(1));

    // strtoul() also takes a sign, leading spaces and a 0x prefix
    if (!std::ranges::all_of(s, [](const unsigned char c) { return std::isxdigit(c); }))
        return false;

    char*         end    = nullptr;
    unsigned long parsed = std::strtoul(s.c_str(), &end, 16);

    // Ensure the entire string was consumed and no overflow occurred.
    if (end != s.c_str() + s.size() || parsed > 0xFFFFFFul)
        return false;

    const auto value = uint32_t(parsed);
    fmt::rgb   v(value);

    out = v;
    return true;
}

std::string rgb_to_col(const fmt::rgb& col)
{
    return fmt::format("#{:02x}{:02x}{:02x}", col.r, col.g, col.b);
}

bool hex_to_col(const std::string_view hex, uint32_t& out)
{
    fmt::rgb c;
    if (!hex_to_rgb(hex, c))
        return false;
    out = (c.r) << 16 | (c.g) << 8 | c.b;
    return true;
}

bool valid_palette_name(const std::string_view name)
{
    return !name.empty() && std::ranges::all_of(name, [](const char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
    });
}

static bool is_auto_color(const std::string_view value)
{
    return value.starts_with("auto") &&
           std::ranges::all_of(value.substr(4), [](const unsigned char c) { return std::isdigit(c); });
}

template <typename Lookup>
static Result<color_spec_t> resolve(const std::string_view value, const Lookup& lookup)
{
    // "\\e" is how the ASCII art and tags write it, \033 how the config does
    if (value == "0" || value == "1" || value.starts_with("\\e") || value.starts_with('\033') || is_auto_color(value))
        return Ok(color_spec_t{ .mods = "", .color = std::string(value) });

    if (const size_t colon = value.rfind(':'); colon != value.npos)
    {
        color_spec_t spec = TRY_GET(resolve(value.substr(colon + 1), lookup));
        spec.mods.insert(0, value.substr(0, colon));
        return Ok(std::move(spec));
    }

    // The ignored GUI modifiers take hex arguments, as in U(#ff0000)#00ff00, so the color is the last '#'
    if (const size_t hash = value.rfind('#'); hash != value.npos)
        return Ok(color_spec_t{ .mods = std::string(value.substr(0, hash)), .color = std::string(value.substr(hash)) });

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
    return Ok(std::move(spec));
}
