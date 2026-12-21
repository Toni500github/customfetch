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

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "ast.hh"
#include "config.hpp"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "libcufetch/cufetch.hh"
#include "parse.hpp"
#include "tiny-process-library/process.hpp"
#include "util/color.hpp"
#include "util/result.hpp"

// Where evaluated nodes go
struct eval_out_t
{
    std::string& text;     // with ANSI escapes
    std::string* visible;  // without them, for a logo line's width. Null when nothing reads it
};

// Append `s` without its ANSI escape sequences
static void append_visible(std::string& pure, const std::string_view s)
{
    size_t i = 0;
    while (i < s.size())
    {
        const size_t esc = s.find('\033', i);
        if (esc == std::string_view::npos)
        {
            pure.append(s.substr(i));
            return;
        }
        pure.append(s.substr(i, esc - i));

        i = esc + 1;
        if (i < s.size() && s[i] == '[')
            // CSI, up to its final byte in '@'..'~'
            for (++i; i < s.size() && (s[i] < '@' || s[i] > '~');)
                ++i;
        // Past the final byte, or the char after a lone ESC
        ++i;
    }
}

template <typename... Styles>
static void append_styles(fmt::text_style& current_style, Styles&&... styles)
{
    current_style |= (styles | ...);
}

// Append the escape sequence of a color tag's value
static Result<> append_color(std::string& out, const std::string_view color, eval_state_t& state)
{
    if (state.ctx.no_colors)
        return Ok();

    std::vector<std::string>& auto_colors = state.ctx.auto_colors;

    Result<color_spec_t> resolved = resolve_color(color, g_config->colors);
    const bool           is_auto  = resolved.ok() && resolved.get().color.starts_with("auto");
    if (is_auto)
    {
        const std::string_view num = std::string_view(resolved.get().color).substr(4);
        size_t                 ver = 0;
        std::from_chars(num.data(), num.data() + num.size(), ver);
        ver = ver > 0 ? ver - 1 : 0;

        if (auto_colors.empty())
            auto_colors.emplace_back(NOCOLOR_BOLD);

        if (ver >= auto_colors.size())
            ver = 0;

        const std::string mods = std::move(resolved.get().mods);
        resolved               = resolve_color(auto_colors.at(ver), g_config->colors);
        if (resolved.ok())
            resolved.get().mods.insert(0, mods);
    }

    fmt::rgb rgb;
    if (resolved.ok() && resolved.get().color[0] == '#')
    {
        if (const std::optional<fmt::rgb> parsed = hex_to_rgb(resolved.get().color))
            rgb = *parsed;
        else
            resolved = Err("'{}' isn't a #rrggbb color", resolved.get().color);
    }

    if (!resolved.ok())
        return Err("invalid color '{}': {}", color, resolved.error_v());
    const color_spec_t& spec = resolved.get();

    if (spec.color == "1")
    {
        out += NOCOLOR_BOLD;
    }
    else if (spec.color == "0")
    {
        out += NOCOLOR;
    }
    else
    {
        const bool         hex     = spec.color[0] == '#';
        const std::string& opt_clr = spec.mods;

        fmt::text_style style;

        // Modifiers the old GUI app passed to Pango, skipped so configs using them still parse
        const auto& skip_argmode = [&opt_clr](const size_t index) -> size_t {
            if (index + 1 < opt_clr.size() && opt_clr[index + 1] == '(')
            {
                const size_t closebrak = opt_clr.find(')', index);
                if (closebrak == std::string::npos)
                    return 0;

                return closebrak - index;
            }
            return 0;
        };

        bool bgcolor = false;
        for (size_t i = 0; i < opt_clr.length(); ++i)
        {
            switch (opt_clr.at(i))
            {
                case 'b': bgcolor = true; break;
                case '!': append_styles(style, fmt::emphasis::bold); break;
                case 'u': append_styles(style, fmt::emphasis::underline); break;
                case 'i': append_styles(style, fmt::emphasis::italic); break;
                case 'l': append_styles(style, fmt::emphasis::blink); break;
                case 's': append_styles(style, fmt::emphasis::strikethrough); break;

                case 'U':
                case 'B':
                case 'S':
                case 'a':
                case 'w':
                case 'O':
                case 'A':
                case 'L': i += skip_argmode(i); break;
                default:  break;
            }
        }

        // you can't fmt::format(style, ""); ughh
        if (style.has_emphasis())
        {
            fmt::detail::ansi_color_escape<char> emph(style.get_emphasis());
            out += emph.begin();
        }
        if (hex)
        {
            fmt::detail::ansi_color_escape<char> ansi(rgb, bgcolor ? "\x1B[48;2;" : "\x1B[38;2;");
            out += ansi.begin();
        }
        else
        {
            // "\\e" is for checking in the ascii_art, \033 in the config
            const size_t prefix = spec.color.starts_with('\033') ? 2 : 3;
            if (spec.color.size() < prefix)
                return Err("invalid color '{}': '{}' is an incomplete escape", color, spec.color);
            out += "\033[";
            const std::string_view seq = std::string_view(spec.color).substr(prefix);
            if (!bgcolor || !seq.ends_with('m')) [[likely]]
            {
                out += seq;
            }
            else
            {
                // Its foreground colors become background ones; attributes and backgrounds stay
                const std::string_view params     = seq.substr(0, seq.size() - 1);
                bool                   after_38   = false;
                size_t                 color_args = 0;  // left of a 38;5;n or 38;2;r;g;b color, copied as they are
                for (size_t pos = 0; pos <= params.size();)
                {
                    const size_t           end   = std::min(params.find(';', pos), params.size());
                    const std::string_view param = params.substr(pos, end - pos);
                    int                    n     = -1;
                    if (std::from_chars(param.data(), param.data() + param.size(), n).ptr !=
                        param.data() + param.size())
                        n = -1;

                    if (pos > 0)
                        out += ';';
                    if (after_38)
                    {
                        after_38   = false;
                        color_args = n == 5 ? 1 : n == 2 ? 3 : 0;
                        out += param;
                    }
                    else if (color_args > 0)
                    {
                        --color_args;
                        out += param;
                    }
                    else if (n == 38)
                    {
                        after_38 = true;
                        out += "48";
                    }
                    else if (n == 39 || (n >= 30 && n <= 37) || (n >= 90 && n <= 97))
                    {
                        fmt::format_to(std::back_inserter(out), "{}", n + 10);
                    }
                    else if (param.starts_with("38:"))
                    {
                        out += "48";
                        out += param.substr(2);
                    }
                    else
                    {
                        out += param;
                    }
                    pos = end + 1;
                }
                out += 'm';
            }
        }

        if (state.kind == LineKind::Logo && !is_auto && std::ranges::find(auto_colors, color) == auto_colors.end())
            auto_colors.emplace_back(color);
    }
    return Ok();
}

// `value` of `total` as a percentage, in the good, normal or bad color of percentage-colors
static Result<> append_percentage(const float   value,
                                  const float   total,
                                  const bool    invert,
                                  eval_state_t& state,
                                  eval_out_t&   out)
{
    const float result = value / total * static_cast<float>(100);

    size_t color = result <= 45 ? 0 : result <= 80 ? 1 : 2;
    if (invert)
        color = 2 - color;
    TRY_MSG(append_color(out.text, g_config->percentage_colors.at(color), state), "percentage-colors: {}");

    const size_t start = out.text.size();
    fmt::format_to(std::back_inserter(out.text), "{:.2f}%", result);
    if (out.visible)
        out.visible->append(out.text, start);

    if (!state.ctx.no_colors)
        out.text += NOCOLOR;
    return Ok();
}

static Result<> eval_nodes(const node_list_t& list, eval_state_t& state, eval_out_t& out);

// A tag's operand, e.g. the module path or one side of a $[] comparison. `buf` holds it unless it's plain text
static Result<std::string_view> eval_string(const node_list_t& list, eval_state_t& state, std::string& buf)
{
    if (list.nodes.empty())
        return Ok(std::string_view(list.text));

    eval_out_t out{ .text = buf, .visible = nullptr };
    TRY(eval_nodes(list, state, out));
    return Ok(std::string_view(buf));
}

static Result<> eval_node(const text_node_t& node, size_t, eval_state_t&, eval_out_t& out)
{
    out.text += node.text;
    if (out.visible)
        *out.visible += node.text;
    return Ok();
}

static Result<> eval_node(const color_node_t& node, const size_t pos, eval_state_t& state, eval_out_t& out)
{
    if (state.ctx.no_colors)
        return Ok();

    std::string            buf;
    const std::string_view color = TRY_GET(eval_string(node.name, state, buf));
    TRY_MSG(append_color(out.text, color, state), "{}: {}", pos);
    return Ok();
}

static Result<> eval_node(const module_node_t& node, const size_t pos, eval_state_t& state, eval_out_t& out)
{
    const module_path_t* path = std::get_if<module_path_t>(&node.path);
    module_path_t        split;
    if (!path)
    {
        std::string buf;
        if (Result<> res = split_module_path(TRY_GET(eval_string(std::get<node_list_t>(node.path), state, buf)), split);
            !res.ok())
            return Err("{}: {}", pos, res.error_v());
        if (const auto it = state.ctx.modules.find(split.name); it != state.ctx.modules.end())
            split.module = &it->second;
        path = &split;
    }

    if (!path->module)
    {
        out.text += "(unknown/invalid module)";
        if (out.visible)
            *out.visible += "(unknown/invalid module)";
        return Ok();
    }

    const callback_info_t callback_info{ .module_args = path->args.data(), .state = state };
    Result<std::string>   res = path->module->handler(&callback_info);
    // A parse() of the handler's that failed fails the render, unlike the handler's own Err
    if (!state.error.empty())
        return Err(std::exchange(state.error, {}));

    if (!res.ok())
    {
        debug("module {} failed: {}", path->name, res.error_v());
        if (state.kind == LineKind::Layout)
            state.line.hidden = true;
        return Ok();
    }

    out.text += res.get();
    if (out.visible)
        append_visible(*out.visible, res.get());
    return Ok();
}

static Result<> eval_node(const command_node_t& node, size_t, eval_state_t& state, eval_out_t& out)
{
    std::string       buf;
    const std::string command{ TRY_GET(eval_string(node.command, state, buf)) };
    if (state.ctx.no_commands)
        return Err(
            "Trying to execute command $({}{}) but --disallow-command-tag is set", node.hidden ? "!" : "", command);

    std::string             cmd_output;
    TinyProcessLib::Process proc(command, "", [&](const char* bytes, size_t n) { cmd_output.append(bytes, n); });
    // Waits for the reader thread too, so the output is complete
    proc.get_exit_status();

    if (!cmd_output.empty() && cmd_output.back() == '\n')
        cmd_output.pop_back();

    out.text += cmd_output;
    if (!node.hidden && out.visible)
        append_visible(*out.visible, cmd_output);
    return Ok();
}

static Result<> eval_node(const conditional_node_t& node, size_t, eval_state_t& state, eval_out_t& out)
{
    // Two statements, so a $(cmd) on the left always runs first
    std::string            lhs_buf, rhs_buf;
    const std::string_view lhs = TRY_GET(eval_string(node.lhs, state, lhs_buf));
    const std::string_view rhs = TRY_GET(eval_string(node.rhs, state, rhs_buf));
    return eval_nodes(lhs == rhs ? node.then_branch : node.else_branch, state, out);
}

static Result<> eval_node(const percentage_node_t& node, size_t, eval_state_t& state, eval_out_t& out)
{
    // Text after the number is ignored, so "1.5 GiB" from a module works
    const auto& to_float = [](const std::string& s) -> Result<float> {
        char*       end = nullptr;
        const float f   = std::strtof(s.c_str(), &end);
        if (end == s.c_str())
            return Err("percentage tag: '{}' isn't a number", s);
        return Ok(f);
    };

    std::string value_buf, total_buf;
    const float value = TRY_GET(to_float(std::string(TRY_GET(eval_string(node.value, state, value_buf)))));
    const float total = TRY_GET(to_float(std::string(TRY_GET(eval_string(node.total, state, total_buf)))));
    return append_percentage(value, total, node.invert, state, out);
}

// The boxed nodes
template <typename T>
static Result<> eval_node(const std::unique_ptr<T>& node, const size_t pos, eval_state_t& state, eval_out_t& out)
{
    return eval_node(*node, pos, state, out);
}

static Result<> eval_nodes(const node_list_t& list, eval_state_t& state, eval_out_t& out)
{
    if (list.nodes.empty())
    {
        out.text += list.text;
        if (out.visible)
            *out.visible += list.text;
        return Ok();
    }

    for (const node_t& node : list.nodes)
        TRY(std::visit([&](const auto& n) { return eval_node(n, node.pos, state, out); }, node.value));
    return Ok();
}

ParsedString::ParsedString()                                   = default;
ParsedString::~ParsedString()                                  = default;
ParsedString::ParsedString(ParsedString&&) noexcept            = default;
ParsedString& ParsedString::operator=(ParsedString&&) noexcept = default;

// The tree of `input`, with the sep-reset resets if `add_resets` and its module paths looked up in `modules`
static Result<node_list_t> parse_tree(const std::string_view input, const bool add_resets, const module_map_t& modules)
{
    std::string_view   src = input;
    std::string        with_resets;
    const std::string& sep_reset = g_config->sep_reset;
    if (add_resets && input.find(sep_reset) != std::string_view::npos)
    {
        const std::string reset = g_config->sep_reset_after ? sep_reset + "${0}" : "${0}" + sep_reset;

        // Only outside tags, so it can't split "${u:red}" or "$(date +%H:%M)". A $[] branch is plain text
        std::string closers;     // of the tags open at `i`
        size_t      in_tag = 0;  // how many of those aren't $[]
        size_t      copied = 0;  // how much of `input` is in `with_resets`
        for (size_t i = 0; i < input.size(); ++i)
        {
            const char c = input[i];
            if (c == '\\' && i + 1 < input.size())
            {
                ++i;
                continue;
            }

            const size_t open = (c == '$' && i + 1 < input.size()) ? std::string_view("{(<[%").find(input[i + 1])
                                                                   : std::string_view::npos;
            if (open != std::string_view::npos)
            {
                closers += "})>]%"[open];
                in_tag += closers.back() != ']';
                ++i;
            }
            else if (!closers.empty() && c == closers.back())
            {
                in_tag -= c != ']';
                closers.pop_back();
            }
            else if (in_tag == 0 && input.compare(i, sep_reset.size(), sep_reset) == 0)
            {
                with_resets.append(input.substr(copied, i - copied));
                with_resets += reset;
                i += sep_reset.size() - 1;
                copied = i + 1;
            }
        }
        with_resets.append(input.substr(copied));
        src = with_resets;
    }

    Result<node_list_t> nodes = parse_ast(src, modules);
    if (!nodes.ok())
        return Err("{} in '{}'", nodes.error_v(), src);
    return nodes;
}

Result<ParsedString> ParsedString::Parse(const std::string_view input, const LineKind kind, const module_map_t& modules)
{
    ParsedString res;
    res.m_kind          = kind;
    res.m_no_more_reset = kind == LineKind::Layout && !g_config->sep_reset.empty();
    res.m_nodes         = std::make_unique<node_list_t>(TRY_GET(parse_tree(input, res.m_no_more_reset, modules)));
    return Ok(std::move(res));
}

Result<line_t> ParsedString::Eval(render_context_t& ctx) const
{
    // Built in place, so the line isn't moved into the Result
    Result<line_t> res  = Ok(line_t{});
    line_t&        line = res.get();
    eval_state_t   state{ .ctx = ctx, .line = line, .kind = m_kind, .no_more_reset = m_no_more_reset };
    eval_out_t     out{ .text = line.text, .visible = m_kind == LineKind::Logo ? &line.visible : nullptr };
    TRY(eval_nodes(*m_nodes, state, out));
    return res;
}

EXPORT std::string parse(const std::string& input, eval_state_t& state)
{
    const bool sep_reset = state.kind == LineKind::Layout && !state.no_more_reset && !g_config->sep_reset.empty();
    state.no_more_reset |= sep_reset;

    // What the handler returns counts in the line's width, so this doesn't
    std::string text;
    eval_out_t  out{ .text = text, .visible = nullptr };

    Result<node_list_t> nodes = parse_tree(input, sep_reset, state.ctx.modules);
    Result<> res = nodes.ok() ? eval_nodes(nodes.get(), state, out) : Result<>(Err(std::move(nodes.error_v())));
    if (!res.ok())
    {
        if (state.error.empty())
            state.error = std::move(res.error_v());
        return {};
    }
    return text;
}

EXPORT std::string get_and_color_percentage(const float n1, const float n2, eval_state_t& state, const bool invert)
{
    std::string text;
    eval_out_t  out{ .text = text, .visible = nullptr };
    if (Result<> res = append_percentage(n1, n2, invert, state, out); !res.ok())
    {
        if (state.error.empty())
            state.error = std::move(res.error_v());
        return {};
    }
    return text;
}
