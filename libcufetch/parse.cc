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

#include "parse.hpp"

#include <unistd.h>

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "config.hpp"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "libcufetch/cufetch.hh"
#include "tiny-process-library/process.hpp"
#include "util/color.hpp"
#include "util/strings.hpp"

// Reads a tag string one char at a time, copying the text outside tags to pure_output
class Parser
{
public:
    Parser(const std::string_view src, std::string& pure_output) : src{ src }, pure_output{ pure_output } {}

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

    // 0 at the end. With add_pure_output the char is also appended to pure_output
    char ReadChar(const bool add_pure_output = false)
    {
        if (IsEof())
            return 0;

        if (add_pure_output)
            pure_output += src[pos];

        ++pos;
        return src[pos - 1];
    }

    bool IsEof() { return pos >= src.length(); }

    // Step back `count` chars, at most to the start
    void Rewind(const size_t count = 1) { pos -= std::min(pos, count); }

    const std::string_view src;
    std::string&           pure_output;

    // Where the current tag starts in pure_output, to replace it there. npos leaves pure_output alone
    size_t dollar_pos = 0;

    size_t pos = 0;
};

// useless useful tmp string for parse() without using the original
// pure_output
std::string g_scratch_output;

EXPORT std::string parse(const std::string& input, std::string& _, parse_args_t& parse_args)
{
    parse_args.pure_output = _;
    return parse(input, parse_args);
}

EXPORT std::string get_and_color_percentage(const float n1, const float n2, parse_args_t& parse_args, const bool invert)
{
    const std::vector<std::string>& percentage_colors = g_config->percentage_colors;
    const float                     result            = n1 / n2 * static_cast<float>(100);

    std::string color;
    if (!invert)
    {
        if (result <= 45)
            color = "${" + percentage_colors.at(0) + "}";
        else if (result <= 80)
            color = "${" + percentage_colors.at(1) + "}";
        else
            color = "${" + percentage_colors.at(2) + "}";
    }
    else
    {
        if (result <= 45)
            color = "${" + percentage_colors.at(2) + "}";
        else if (result <= 80)
            color = "${" + percentage_colors.at(1) + "}";
        else
            color = "${" + percentage_colors.at(0) + "}";
    }

    return parse(fmt::format("{}{:.2f}%${{0}}", color, result), g_scratch_output, parse_args);
}

static std::string parse(Parser& parser, module_args_t* module_arg, bool collecting = false, const char until = 0);

static std::optional<std::string> parse_module(Parser& p)
{
    if (!p.TryRead('('))
        return {};

    // collect everything up to the matching ')', allowing '.' inside
    std::string arg;
    int         depth = 1;
    while (!p.IsEof() && depth > 0)
    {
        char c = p.ReadChar();
        if (c == '\\')
        {  // escaped char
            if (!p.IsEof())
                arg.push_back(p.ReadChar());
        }
        else if (c == '(')
        {
            ++depth;
            arg.push_back('(');
        }
        else if (c == ')')
        {
            --depth;
            if (depth > 0)
                arg.push_back(')');
        }
        else
        {
            arg.push_back(c);
        }
    }

    if (depth != 0)
    {
        error("PARSER: Missing closing ')' in string '{}'", p.src);
    }
    return arg;
}

// Parse module path with optional arguments
static std::string parse(Parser& p, module_args_t* m, bool collecting, char until)
{
    std::string token;

    while (until ? !p.TryRead(until) : !p.IsEof())
    {
        if (until && p.IsEof())
        {
            error("PARSER: Missing closing '{}' in string '{}'", until, p.src);
            break;
        }

        if (p.TryRead('\\'))
        {  // escape
            if (!p.IsEof())
                token.push_back(p.ReadChar());
        }
        else if (auto arg = parse_module(p))
        {  // found (...) argument
            m->name       = token;
            m->value      = *arg;
            m->next       = new module_args_t;
            m->next->prev = m;
            m             = m->next;
            token.clear();
        }
        else if (!collecting && p.TryRead('.'))
        {  // separator
            if (!token.empty())
            {
                m->name       = token;
                m->value      = "";
                m->next       = new module_args_t;
                m->next->prev = m;
                m             = m->next;
                token.clear();
            }
        }
        else
        {
            token.push_back(p.ReadChar());
        }
    }

    if (!collecting && !token.empty())
    {
        m->name  = token;
        m->value = "";
        m->next  = nullptr;  // end of list
    }
    else if (!collecting)
    {
        m->next = nullptr;
    }

    return token;
}

std::string get_info_from_name(parse_args_t& parse_args, const std::string& module_name)
{
    Parser parser(module_name, g_scratch_output);
    auto*  module_args = new module_args_t;
    parse(parser, module_args);

    std::string    name;
    module_args_t* module_arg = module_args;
    do
    {
        name += module_arg->name;
        if (name.back() != '.')
            name.push_back('.');
        module_arg = module_arg->next;
    } while (module_arg);

    name.pop_back();
    debug("name = {}", name);

    std::string result = "(unknown/invalid module)";
    if (const auto& it = parse_args.modules_info.find(name); it != parse_args.modules_info.end())
    {
        callback_info_t callback_info = { .module_args = module_args, .parse_args = parse_args };

        Result<std::string> res = it->second.handler(&callback_info);
        if (res.ok())
        {
            result = std::move(res.get());
        }
        else
        {
            debug("module {} failed: {}", name, res.error_v());
            result.clear();
            if (parse_args.parsing_layout)
                parse_args.hide_line = true;
        }
    }

    while (module_args)
    {
        module_args_t* next = module_args->next;

        delete module_args;

        module_args = next;
    }

    return result;
}

std::string parse(Parser& parser, parse_args_t& parse_args, const bool evaluate = true, const char until = 0);

std::optional<std::string> parse_conditional_tag(Parser& parser, parse_args_t& parse_args, const bool evaluate)
{
    if (!parser.TryRead('['))
        return {};

    const std::string& cond_a = parse(parser, parse_args, evaluate, ',');
    const std::string& cond_b = parse(parser, parse_args, evaluate, ',');

    const bool cond = (cond_a == cond_b);

    const std::string& cond_true  = parse(parser, parse_args, evaluate && cond, ',');
    const std::string& cond_false = parse(parser, parse_args, evaluate && !cond, ']');

    return cond ? cond_true : cond_false;
}

std::optional<std::string> parse_command_tag(Parser& parser, parse_args_t& parse_args, const bool evaluate)
{
    if (!parser.TryRead('('))
        return {};

    std::string command = parse(parser, parse_args, evaluate, ')');

    if (!evaluate)
        return {};

    if (g_config->args_disallow_commands)
        die("Trying to execute command $({}) but --disallow-command-tag is set", command);

    const bool removetag = (command.front() == '!');
    if (removetag)
        command.erase(0, 1);

    std::string             cmd_output;
    TinyProcessLib::Process proc(command, "", [&](const char* bytes, size_t n) { cmd_output.append(bytes, n); });
    // Waits for the reader thread too, so the output is complete
    proc.get_exit_status();

    if (!cmd_output.empty() && cmd_output.back() == '\n')
        cmd_output.pop_back();

    if (!parse_args.parsing_layout && !removetag && parser.dollar_pos != std::string::npos)
        parse_args.pure_output.replace(parser.dollar_pos, command.length() + "$()"_len, cmd_output);

    return cmd_output;
}

template <typename... Styles>
static void append_styles(fmt::text_style& current_style, Styles&&... styles)
{
    current_style |= (styles | ...);
}

std::optional<std::string> parse_color_tag(Parser& parser, parse_args_t& parse_args, const bool evaluate)
{
    if (!parser.TryRead('{'))
        return {};

    std::string color = parse(parser, parse_args, evaluate, '}');

    if (!evaluate)
        return {};

    std::string  output;
    const size_t taglen = color.length() + "${}"_len;

    if (g_config->args_disable_colors)
    {
        if (parser.dollar_pos != std::string::npos)
            parse_args.pure_output.erase(parser.dollar_pos, taglen);
        return "";
    }

    static std::vector<std::string> auto_colors;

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
    if (resolved.ok() && resolved.get().color[0] == '#' && !hex_to_rgb(resolved.get().color, rgb))
        resolved = Err("'{}' isn't a #rrggbb color", resolved.get().color);

    if (!resolved.ok())
    {
        error("PARSER: failed to parse color '{}': {}", color, resolved.error_v());
        if (!parse_args.parsing_layout && parser.dollar_pos != std::string::npos)
            parse_args.pure_output.erase(parser.dollar_pos, taglen);
        return output;
    }
    const color_spec_t& spec = resolved.get();

    if (spec.color == "1")
    {
        output += NOCOLOR_BOLD;
    }
    else if (spec.color == "0")
    {
        output += NOCOLOR;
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
                case 'b':
                    bgcolor = true;
                    if (hex)
                        append_styles(style, fmt::bg(rgb));
                    break;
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

        if (hex && !bgcolor)
            append_styles(style, fmt::fg(rgb));

        // you can't fmt::format(style, ""); ughh
        if (style.has_emphasis())
        {
            fmt::detail::ansi_color_escape<char> emph(style.get_emphasis());
            output += emph.begin();
        }
        if (style.has_background() || style.has_foreground())
        {
            fmt::detail::ansi_color_escape<char> ansi(rgb, bgcolor ? "\x1B[48;2;" : "\x1B[38;2;");
            output += ansi.begin();
        }

        // "\\e" is for checking in the ascii_art, \033 in the config
        if (!hex)
        {
            output += "\033[";
            output += spec.color.starts_with('\033') ? spec.color.substr(2) : spec.color.substr(3);
        }

        if (!parse_args.parsing_layout && !is_auto && std::ranges::find(auto_colors, color) == auto_colors.end())
            auto_colors.push_back(color);
    }

    if (!parse_args.parsing_layout && parser.dollar_pos != std::string::npos)
        parse_args.pure_output.erase(parser.dollar_pos, taglen);

    return output;
}

std::optional<std::string> parse_info_tag(Parser& parser, parse_args_t& parse_args, const bool evaluate)
{
    if (!parser.TryRead('<'))
        return {};

    const std::string& module = parse(parser, parse_args, evaluate, '>');

    if (!evaluate)
        return {};

    const std::string& info = get_info_from_name(parse_args, module);

    if (parser.dollar_pos != std::string::npos)
        parse_args.pure_output.replace(parser.dollar_pos, module.length() + "$<>"_len, info);
    return info;
}

std::optional<std::string> parse_perc_tag(Parser& parser, parse_args_t& parse_args, const bool evaluate)
{
    if (!parser.TryRead('%'))
        return {};

    const std::string& command = parse(parser, parse_args, evaluate, '%');

    if (!evaluate)
        return {};

    const size_t comma_pos = command.find(',');
    if (comma_pos == std::string::npos)
        die("percentage tag '{}' doesn't have a comma for separating the 2 numbers", command);

    const bool invert = (command.front() == '!');

    const float n1 = std::stof(parse(command.substr(invert ? 1 : 0, comma_pos), g_scratch_output, parse_args));
    const float n2 = std::stof(parse(command.substr(comma_pos + 1), g_scratch_output, parse_args));

    return get_and_color_percentage(n1, n2, parse_args, invert);
}

std::optional<std::string> parse_tags(Parser& parser, parse_args_t& parse_args, const bool evaluate)
{
    if (!parser.TryRead('$'))
        return {};

    if (parser.dollar_pos != std::string::npos)
        parser.dollar_pos = parser.pure_output.find('$', parser.dollar_pos);

    if (const auto& color_tag = parse_color_tag(parser, parse_args, evaluate))
        return color_tag;

    if (const auto& module_tag = parse_info_tag(parser, parse_args, evaluate))
        return module_tag;

    if (const auto& command_tag = parse_command_tag(parser, parse_args, evaluate))
        return command_tag;

    if (const auto& if_tag = parse_conditional_tag(parser, parse_args, evaluate))
        return if_tag;

    if (const auto& perc_tag = parse_perc_tag(parser, parse_args, evaluate))
        return perc_tag;

    parser.Rewind();
    return {};
}

std::string parse(Parser& parser, parse_args_t& parse_args, const bool evaluate, const char until)
{
    std::string result;

    while (until == 0 ? !parser.IsEof() : !parser.TryRead(until))
    {
        if (until != 0 && parser.IsEof())
        {
            error("PARSER: Missing tag close bracket {} in string '{}'", until, parser.src);
            return result;
        }

        // NOLINTBEGIN(bugprone-branch-clone): TryRead() skips the backslash, so the escaped char is read as text
        if (parser.TryRead('\\'))
        {
            result += parser.ReadChar(until == 0);
        }
        else if (const auto& tag_str = parse_tags(parser, parse_args, evaluate))
        {
            result += *tag_str;
        }
        else
        {
            result += parser.ReadChar(until == 0);
        }
        // NOLINTEND(bugprone-branch-clone)
    }

    return result;
}

EXPORT std::string parse(std::string input, parse_args_t& parse_args)
{
    const std::string& sep_reset = g_config->sep_reset;
    if (!sep_reset.empty() && parse_args.parsing_layout && !parse_args.no_more_reset)
    {
        const std::string reset = g_config->sep_reset_after ? sep_reset + "${0}" : "${0}" + sep_reset;

        // Only outside tags, so it can't split "${u:red}" or "$(date +%H:%M)". A $[] branch is plain text
        std::string with_resets;
        std::string closers;     // of the tags open at `i`
        size_t      in_tag = 0;  // how many of those aren't $[]
        for (size_t i = 0; i < input.size(); ++i)
        {
            const char c = input[i];
            if (c == '\\' && i + 1 < input.size())
            {
                with_resets += c;
                with_resets += input[++i];
                continue;
            }

            const size_t open = (c == '$' && i + 1 < input.size()) ? std::string_view("{(<[%").find(input[i + 1])
                                                                   : std::string_view::npos;
            if (open != std::string_view::npos)
            {
                closers += "})>]%"[open];
                in_tag += closers.back() != ']';
                with_resets += c;
                with_resets += input[++i];
            }
            else if (!closers.empty() && c == closers.back())
            {
                in_tag -= c != ']';
                closers.pop_back();
                with_resets += c;
            }
            else if (in_tag == 0 && input.compare(i, sep_reset.size(), sep_reset) == 0)
            {
                with_resets += reset;
                i += sep_reset.size() - 1;
            }
            else
            {
                with_resets += c;
            }
        }
        input = std::move(with_resets);

        parse_args.no_more_reset = true;
    }

    Parser parser{ input, parse_args.pure_output };
    return parse(parser, parse_args);
}
