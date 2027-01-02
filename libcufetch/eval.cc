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
#include <concepts>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <memory>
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
#include "libcufetch/parse.hh"
#include "parse.hpp"
#include "registry.hpp"
#include "tiny-process-library/process.hpp"
#include "util/color.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

// Where evaluated nodes go
struct eval_out_t
{
    std::string& text;     // with ANSI escapes
    std::string* visible;  // without them, for a logo line's width. Null when nothing reads it

    // For a calculation, which needs more decimals than the config asks to show
    bool exact = false;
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

// Append the escape sequence of a color tag's value
static Result<> append_color(std::string& out, const std::string_view color, eval_state_t& state)
{
    if (state.ctx.no_colors)
        return Ok();

    std::vector<logo_color_t>& auto_colors = state.ctx.auto_colors;

    const Result<color_spec_t> spec = resolve_color(color, g_config->colors);
    if (!spec.ok())
        return Err("invalid color '{}': {}", color, spec.error_v());

    style_t style;
    if (const auto_color_t* auto_color = std::get_if<auto_color_t>(&spec.get()))
    {
        // Past the logo's colors it's the first one, and bold without any
        style_t base{ .reset = true };
        if (auto_colors.empty())
            base.attrs.Set(Attr::Bold);
        else
            base = auto_colors[auto_color->n - 1 < auto_colors.size() ? auto_color->n - 1 : 0].style;
        style = apply_mods(base, auto_color->mods);
    }
    else
    {
        style = std::get<style_t>(spec.get());
        // ${0} and ${1} aren't colors of the logo
        if (state.kind == LineKind::Logo && color != "0" && color != "1" &&
            std::ranges::find(auto_colors, color, &logo_color_t::value) == auto_colors.end())
            auto_colors.push_back({ .value = std::string(color), .style = style });
    }

    out += style_to_ansi(style);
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
    fmt::format_to(std::back_inserter(out.text), "{:.{}f}%", result, g_config->percentage_decimals);
    if (out.visible)
        out.visible->append(out.text, start);

    if (!state.ctx.no_colors)
        out.text += NOCOLOR;
    return Ok();
}

static Result<> eval_nodes(const node_list_t& list, eval_state_t& state, eval_out_t& out);

// A tag's operand, e.g. the module path or one side of a $[] comparison. `buf` holds it unless it's plain text
static Result<std::string_view> eval_string(const node_list_t& list,
                                            eval_state_t&      state,
                                            std::string&       buf,
                                            const bool         exact = false)
{
    if (list.nodes.empty())
        return Ok(std::string_view(list.text));

    eval_out_t out{ .text = buf, .visible = nullptr, .exact = exact };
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
        split.module = state.ctx.modules.Find(split.name);
        path         = &split;
    }

    if (!path->module)
    {
        debug("no module is named '{}'", path->name);
        out.text += "(unknown/invalid module)";
        if (out.visible)
            *out.visible += "(unknown/invalid module)";
        return Ok();
    }

    const callback_info_t        callback_info{ .module_args = path->args, .state = state };
    const Result<module_value_t> res = path->module->handler(&callback_info);
    // A parse() of the handler's that failed fails the render, unlike the handler's own Err
    if (!state.error.empty())
        return Err("{}: {}: {}", pos, path->name, std::exchange(state.error, {}));

    if (!res.ok())
    {
        debug("module {} failed: {}", path->name, res.error_v());
        if (state.kind == LineKind::Layout)
            state.line.hidden = true;
        return Ok();
    }

    const int   decimals     = out.exact ? 5 : g_config->decimals;
    const auto& append_value = [&]<typename T>(const T& value) -> Result<> {
        if constexpr (std::same_as<T, percentage_t>)
        {
            eval_out_t perc{ .text = out.text, .visible = nullptr };
            return append_percentage(
                static_cast<float>(value.value), static_cast<float>(value.total), value.invert, state, perc);
        }
        else if constexpr (std::same_as<T, data_amount_t>)
            out.text += format_bytes(value.bytes, g_config->byte_units, decimals, value.unit);
        else if constexpr (std::same_as<T, std::string>)
            out.text += value;
        else if constexpr (std::floating_point<T>)
            fmt::format_to(std::back_inserter(out.text), "{:.{}f}", value, decimals);
        else
            fmt::format_to(std::back_inserter(out.text), "{}", value);
        return Ok();
    };

    const size_t start = out.text.size();
    TRY_MSG(std::visit(append_value, res.get()), "{}: {}: {}", pos, path->name);
    if (out.visible)
        append_visible(*out.visible, std::string_view(out.text).substr(start));
    return Ok();
}

static Result<> eval_node(const command_node_t& node, const size_t pos, eval_state_t& state, eval_out_t& out)
{
    std::string       buf;
    const std::string command{ TRY_GET(eval_string(node.command, state, buf)) };
    if (state.ctx.no_commands)
        return Err(
            "{}: Trying to execute command $({}{}) but --no-commands is set", pos, node.hidden ? "!" : "", command);

    std::string             cmd_output;
    TinyProcessLib::Process proc(command, "", [&](const char* bytes, size_t n) { cmd_output.append(bytes, n); });
    // Waits for the reader thread too, so the output is complete
    const int exit_status = proc.get_exit_status();
    debug("$({}) exited with {} and printed {} bytes", command, exit_status, cmd_output.size());

    if (!cmd_output.empty() && cmd_output.back() == '\n')
        cmd_output.pop_back();

    out.text += cmd_output;
    if (!node.hidden && out.visible)
        append_visible(*out.visible, cmd_output);
    return Ok();
}

static Result<> eval_node(const conditional_node_t& node, const size_t pos, eval_state_t& state, eval_out_t& out)
{
    const bool hidden = state.line.hidden;

    // Two statements, so a $(cmd) on the left always runs first
    std::string            lhs_buf, rhs_buf;
    const std::string_view lhs        = TRY_GET(eval_string(node.lhs, state, lhs_buf));
    const bool             lhs_hidden = std::exchange(state.line.hidden, hidden);
    const std::string_view rhs        = TRY_GET(eval_string(node.rhs, state, rhs_buf));

    bool res = false;
    if (node.op == CompareOp::Equal || node.op == CompareOp::NotEqual)
    {
        // A module that failed is only empty text here, so that $[] can test for it
        state.line.hidden = hidden;
        res               = (lhs == rhs) == (node.op == CompareOp::Equal);
    }
    else
    {
        // Text after the number is an error, since "1.5 GiB" would be less than "800 MiB"
        const auto& to_double = [pos](const std::string& s) -> Result<double> {
            char*        end = nullptr;
            const double d   = std::strtod(s.c_str(), &end);
            if (end == s.c_str() || *end != '\0')
                return Err("{}: $[...] can't compare '{}', it isn't a plain number", pos, s);
            return Ok(d);
        };

        // A module that failed leaves no number, so drop the line
        state.line.hidden = state.line.hidden || lhs_hidden;
        if (state.line.hidden)
            return Ok();

        const double lhs_num = TRY_GET(to_double(std::string(lhs)));
        const double rhs_num = TRY_GET(to_double(std::string(rhs)));
        switch (node.op)
        {
            case CompareOp::Less:         res = lhs_num < rhs_num; break;
            case CompareOp::LessEqual:    res = lhs_num <= rhs_num; break;
            case CompareOp::Greater:      res = lhs_num > rhs_num; break;
            case CompareOp::GreaterEqual: res = lhs_num >= rhs_num; break;
            default:                      break;
        }
    }
    return eval_nodes(res ? node.then_branch : node.else_branch, state, out);
}

static Result<> eval_node(const percentage_node_t& node, const size_t pos, eval_state_t& state, eval_out_t& out)
{
    // The number and the word after it, so "1.5 GiB" from a module works
    const auto& to_amount = [pos](const std::string& s) -> Result<std::pair<float, std::string_view>> {
        char*       end = nullptr;
        const float f   = std::strtof(s.c_str(), &end);
        if (end == s.c_str())
            return Err("{}: percentage tag: '{}' isn't a number", pos, s);
        end += std::strspn(end, " ");
        return Ok(std::pair(f, std::string_view(end, std::strcspn(end, " "))));
    };

    std::string       value_buf, total_buf;
    const std::string value{ TRY_GET(eval_string(node.value, state, value_buf, true)) };
    const std::string total{ TRY_GET(eval_string(node.total, state, total_buf, true)) };

    // A module that failed leaves no number, but its line is dropped anyway
    if (state.line.hidden)
        return Ok();

    auto [value_num, value_unit]       = TRY_GET(to_amount(value));
    const auto [total_num, total_unit] = TRY_GET(to_amount(total));
    if (value_unit != total_unit)
    {
        // How much of its unit a byte is. Only two known units can be converted
        const byte_units_t& value_byte = divide_bytes(1, value_unit);
        const byte_units_t& total_byte = divide_bytes(1, total_unit);
        if (value_byte.unit == value_unit && total_byte.unit == total_unit)
            value_num *= static_cast<float>(total_byte.num_bytes / value_byte.num_bytes);
    }

    TRY_MSG(append_percentage(value_num, total_num, node.invert, state, out), "{}: {}", pos);
    return Ok();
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

Result<ParsedString> ParsedString::Parse(const std::string_view input,
                                         const LineKind         kind,
                                         const ModuleRegistry&  modules)
{
    Result<node_list_t> nodes = parse_ast(input, modules);
    if (!nodes.ok())
        return Err("{} in '{}'", nodes.error_v(), input);

    ParsedString res;
    res.m_kind  = kind;
    res.m_nodes = std::make_unique<node_list_t>(std::move(nodes.get()));
    return Ok(std::move(res));
}

Result<line_t> ParsedString::Eval(render_context_t& ctx) const
{
    // Built in place, so the line isn't moved into the Result
    Result<line_t> res  = Ok(line_t{});
    line_t&        line = res.get();
    eval_state_t   state{ .ctx = ctx, .line = line, .kind = m_kind };
    eval_out_t     out{ .text = line.text, .visible = m_kind == LineKind::Logo ? &line.visible : nullptr };
    TRY(eval_nodes(*m_nodes, state, out));
    return res;
}

EXPORT std::string parse(const std::string& input, eval_state_t& state)
{
    // What the handler returns counts in the line's width, so this doesn't
    std::string text;
    eval_out_t  out{ .text = text, .visible = nullptr };

    Result<node_list_t> nodes = parse_ast(input, state.ctx.modules);
    Result<> res = nodes.ok() ? eval_nodes(nodes.get(), state, out) : Result<>(Err(std::move(nodes.error_v())));
    if (!res.ok())
    {
        if (state.error.empty())
            state.error = fmt::format("{} in '{}'", res.error_v(), input);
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
