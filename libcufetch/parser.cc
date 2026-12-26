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
#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "ast.hh"
#include "libcufetch/parse.hh"
#include "util/result.hpp"

// Reads a tag string one char at a time
struct Parser
{
    Parser(const std::string_view src, const module_map_t& modules) : src{ src }, modules{ modules } {}

    // Consume `c` if it's the next char
    bool TryRead(const char c)
    {
        if (IsEof())
            return false;

        if (src[pos] == c)
        {
            ++pos;
            return true;
        }

        return false;
    }

    // 0 at the end
    char ReadChar()
    {
        if (IsEof())
            return 0;

        ++pos;
        return src[pos - 1];
    }

    [[nodiscard]] bool IsEof() const { return pos >= src.length(); }

    // Step back `count` chars, at most to the start
    void Rewind(const size_t count = 1) { pos -= std::min(pos, count); }

    // 0 past the end
    [[nodiscard]] char Peek(const size_t ahead = 0) const { return pos + ahead < src.size() ? src[pos + ahead] : 0; }

    const std::string_view src;

    // What module paths are looked up in
    const module_map_t& modules;

    size_t pos = 0;
};

// Parses into `list`, which starts empty, stopping before `until` without reading it. 0 reads to the end
static Result<> parse_nodes(Parser& p, node_list_t& list, const char until = 0);

// Reads the operator of the conditional tag at `pos`, up to its ','
static Result<CompareOp> parse_compare_op(Parser& p, const size_t pos)
{
    static constexpr auto ops = std::to_array<std::pair<std::string_view, CompareOp>>({
        { "==", CompareOp::Equal },
        { "!=", CompareOp::NotEqual },
        { "<", CompareOp::Less },
        { "<=", CompareOp::LessEqual },
        { ">", CompareOp::Greater },
        { ">=", CompareOp::GreaterEqual },
    });

    const std::string_view rest = p.src.substr(p.pos);
    const std::string_view part = rest.substr(0, rest.find_first_of(",]"));
    for (const auto& [str, op] : ops)
    {
        if (part == str)
        {
            p.pos += str.size();
            return Ok(op);
        }
    }
    return Err("{}: the 2nd part of $[...] must be ==, !=, <, <=, > or >=, not '{}'", pos, part);
}

static Result<> parse_conditional_tag(Parser& p, const size_t pos, conditional_node_t& cond)
{
    for (node_list_t* part : { &cond.lhs, &cond.rhs, &cond.then_branch })
    {
        if (part == &cond.rhs)
        {
            cond.op = TRY_GET(parse_compare_op(p, pos));
            if (!p.TryRead(','))
                return Err("{}: $[...] needs 5 parts separated by ','", pos);
        }
        TRY(parse_nodes(p, *part, ','));
        if (!p.TryRead(','))
            return Err("{}: $[...] needs 5 parts separated by ','", pos);
    }

    TRY(parse_nodes(p, cond.else_branch, ']'));
    if (!p.TryRead(']'))
        return Err("{}: missing ']'", pos);

    return Ok();
}

static Result<> parse_command_tag(Parser& p, const size_t pos, command_node_t& cmd)
{
    cmd.hidden = p.TryRead('!');
    TRY(parse_nodes(p, cmd.command, ')'));
    if (!p.TryRead(')'))
        return Err("{}: missing ')'", pos);

    return Ok();
}

static Result<> parse_percentage_tag(Parser& p, const size_t pos, percentage_node_t& perc)
{
    perc.invert = p.TryRead('!');
    TRY(parse_nodes(p, perc.value, ','));
    if (!p.TryRead(','))
        return Err("{}: $%...% needs 2 numbers separated by ','", pos);
    TRY(parse_nodes(p, perc.total, '%'));
    if (!p.TryRead('%'))
        return Err("{}: missing '%'", pos);

    return Ok();
}

static Result<> parse_module_tag(Parser& p, const size_t pos, module_node_t& module)
{
    node_list_t path;
    TRY(parse_nodes(p, path, '>'));
    if (!p.TryRead('>'))
        return Err("{}: missing '>'", pos);

    // The variant starts as an empty module_path_t
    auto& split = std::get<module_path_t>(module.path);
    if (!path.nodes.empty() || !split_module_path(path.text, split).ok())
        module.path = std::move(path);
    else if (const auto it = p.modules.find(split.name); it != p.modules.end())
        split.module = &it->second;
    return Ok();
}

static Result<> parse_color_tag(Parser& p, const size_t pos, color_node_t& color)
{
    TRY(parse_nodes(p, color.name, '}'));
    if (!p.TryRead('}'))
        return Err("{}: missing '}}'", pos);

    return Ok();
}

// Parses the tag at `p` into a new node at the end of `nodes`, built in place so it's never moved
static Result<> parse_tag(Parser& p, std::vector<node_t>& nodes)
{
    const size_t pos  = p.pos;
    node_t&      node = nodes.emplace_back(node_t{ .value = {}, .pos = pos });
    p.ReadChar();  // '$'
    switch (p.ReadChar())
    {
        case '{': return parse_color_tag(p, pos, node.value.emplace<color_node_t>());
        case '<': return parse_module_tag(p, pos, node.value.emplace<module_node_t>());
        case '(': return parse_command_tag(p, pos, node.value.emplace<command_node_t>());
        case '[':
            return parse_conditional_tag(
                p,
                pos,
                *node.value.emplace<std::unique_ptr<conditional_node_t>>(std::make_unique<conditional_node_t>()));
        case '%':
        default:
            return parse_percentage_tag(
                p, pos, *node.value.emplace<std::unique_ptr<percentage_node_t>>(std::make_unique<percentage_node_t>()));
    }
}

static Result<> parse_nodes(Parser& p, node_list_t& list, const char until)
{
    std::string& text     = list.text;
    size_t       text_pos = p.pos;

    while (!p.IsEof() && (until == 0 || p.Peek() != until))
    {
        if (p.TryRead('\\'))
        {
            if (!p.IsEof())
                text += p.ReadChar();
            continue;
        }

        if (p.Peek() == '$' && std::string_view("{<([%").find(p.Peek(1)) != std::string_view::npos)
        {
            // Each `$` left opens at most one tag of this list, with text around it, so the nodes never move
            if (list.nodes.empty())
                list.nodes.reserve((2 * std::count(p.src.begin() + p.pos, p.src.end(), '$')) + 1);
            if (!text.empty())
                list.nodes.push_back({ .value = text_node_t{ std::move(text) }, .pos = text_pos });
            text.clear();
            TRY(parse_tag(p, list.nodes));
            text_pos = p.pos;
            continue;
        }

        // The char at `pos` is text, even a `$` that opens no tag
        size_t end = p.pos + 1;
        while (end < p.src.size() && p.src[end] != '\\' && p.src[end] != '$' && (until == 0 || p.src[end] != until))
            ++end;
        text.append(p.src, p.pos, end - p.pos);
        p.pos = end;
    }

    if (!list.nodes.empty() && !text.empty())
    {
        list.nodes.push_back({ .value = text_node_t{ std::move(text) }, .pos = text_pos });
        text.clear();
    }
    return Ok();
}

Result<> split_module_path(const std::string_view path, module_path_t& res)
{
    std::string segment;
    res.args.reserve(1 + std::ranges::count(path, '.'));

    const auto push = [&](std::string arg) {
        if (!res.name.empty())
            res.name += '.';
        res.name += segment;
        res.args.push_back({ .name = std::move(segment), .value = std::move(arg) });
        segment.clear();
    };

    for (size_t i = 0; i < path.size(); ++i)
    {
        const char c = path[i];
        if (c == '\\' && i + 1 < path.size())
        {
            segment += path[++i];
        }
        else if (c == '(')
        {
            std::string arg;
            int         depth = 1;
            for (++i; i < path.size(); ++i)
            {
                if (path[i] == '\\' && i + 1 < path.size())
                    arg += path[++i];
                else if (path[i] == ')' && --depth == 0)
                    break;
                else
                {
                    depth += path[i] == '(';
                    arg += path[i];
                }
            }
            if (depth != 0)
                return Err("missing ')' in module path '{}'", path);
            push(std::move(arg));
        }
        else if (c == '.')
        {
            if (!segment.empty())
                push("");
        }
        else
        {
            segment += c;
        }
    }
    if (!segment.empty())
        push("");

    // The handler API takes a linked list
    for (size_t i = 0; i < res.args.size(); ++i)
    {
        res.args[i].prev = i > 0 ? &res.args[i - 1] : nullptr;
        res.args[i].next = i + 1 < res.args.size() ? &res.args[i + 1] : nullptr;
    }
    return Ok();
}

Result<node_list_t> parse_ast(const std::string_view src, const module_map_t& modules)
{
    Parser      p{ src, modules };
    node_list_t list;
    TRY(parse_nodes(p, list));
    return Ok(std::move(list));
}
