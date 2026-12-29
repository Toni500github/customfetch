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

#include "libcufetch/parse.hh"

#include <catch2/catch_amalgamated.hpp>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "common.hpp"
#include "config.hpp"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "libcufetch/cufetch.hh"
#include "parse.hpp"
#include "registry.hpp"
#include "util/result.hpp"

// Golden strings of what the parser outputs today, for the rewrite to match

static const ModuleRegistry& test_modules()
{
    static const std::vector<module_t> modules = {
        { .name        = "test.hello",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t*) -> Result<std::string> { return Ok("hello"); } },
        { .name        = "test.fail",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t*) -> Result<std::string> { return Err("failed"); } },
        { .name        = "test.nested",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t* info) -> Result<std::string> {
              return Ok(parse("${red}in${0}ner", info->state));
          } },
        // A module whose own parse() fails
        { .name        = "test.bad",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t* info) -> Result<std::string> {
              return Ok(parse("$%1 2%", info->state));
          } },
        // A module whose own parse() can't be rendered
        { .name        = "test.badcolor",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t* info) -> Result<std::string> {
              return Ok(parse("a${nope}", info->state));
          } },
        // Replaces its line with one line per string, as auto.disk does, dropping the one whose module fails
        { .name        = "test.lines",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t* info) -> Result<std::string> {
              eval_state_t& state  = info->state;
              const bool    hidden = state.line.hidden;
              for (const std::string line : { "a:b", "c:$<test.fail>", "e:${red}f" })
              {
                  state.line.hidden = false;
                  std::string out   = parse(line, state);
                  if (!state.line.hidden)
                      state.line.extra_lines.push_back(std::move(out));
              }
              state.line.hidden = hidden;
              return Ok("");
          } },
        // Every part of the path, as "name(value)|"
        { .name        = "test.args",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t* info) -> Result<std::string> {
              std::string out;
              for (const module_arg_t& arg : info->module_args)
                  out += arg.name + '(' + arg.value + ")|";
              return Ok(out);
          } },
        // Values that aren't text
        { .name        = "test.int",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t*) -> Result<int> { return Ok(-42); } },
        { .name        = "test.double",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t*) -> Result<double> { return Ok(40.625001); } },
        { .name        = "test.bool",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t*) -> Result<bool> { return Ok(true); } },
        { .name        = "test.interr",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t*) -> Result<int> { return Err("failed"); } },
        // In the unit of its argument
        { .name        = "test.bytes",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t* info) -> Result<data_amount_t> {
              return Ok(data_amount_t{ .bytes = 1536, .unit = info->module_args.back().value });
          } },
        { .name        = "test.perc",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t*) -> Result<percentage_t> {
              return Ok(percentage_t{ .value = 1, .total = 10 });
          } },
        { .name        = "test.perc.invert",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t*) -> Result<percentage_t> {
              return Ok(percentage_t{ .value = 1, .total = 10, .invert = true });
          } },
    };
    static ModuleRegistry registry;
    if (registry.GetModules().empty())
        for (const module_t& module : modules)
            registry.Register(module);
    return registry;
}

// A line, or why it failed to parse or render
struct parsed_t
{
    line_t      line;
    std::string error;
};

static parsed_t parse_str(render_context_t& ctx, const std::string& input, const LineKind kind = LineKind::Layout)
{
    Result<ParsedString> parsed = ParsedString::Parse(input, kind, ctx.modules);
    if (!parsed.ok())
        return { .line = {}, .error = std::move(parsed.error_v()) };

    Result<line_t> line = parsed.get().Eval(ctx);
    if (!line.ok())
        return { .line = {}, .error = std::move(line.error_v()) };
    return { .line = std::move(line.get()), .error = {} };
}

// In a render of its own
static parsed_t parse_str(const std::string& input, const LineKind kind = LineKind::Layout)
{
    render_context_t ctx{ .modules = test_modules() };
    return parse_str(ctx, input, kind);
}

static std::string parse_layout(const std::string& input)
{
    const parsed_t p = parse_str(input);
    return p.error.empty() ? p.line.text : "ERROR: " + p.error;
}

static std::string logo_visible(const std::string& input)
{
    const parsed_t p = parse_str(input, LineKind::Logo);
    return p.error.empty() ? p.line.visible : "ERROR: " + p.error;
}

TEST_CASE("Auto colors take the logo's colors", "[parse][color]")
{
    render_context_t ctx{ .modules = test_modules() };
    parse_str(ctx, "${red}a${#00ff00}b${red}c", LineKind::Logo);

    CHECK(parse_str(ctx, "${auto}x").line.text == "\033[1;31mx");
    CHECK(parse_str(ctx, "${auto1}x").line.text == "\033[1;31mx");
    CHECK(parse_str(ctx, "${auto2}x").line.text == "\033[38;2;0;255;0mx");
    CHECK(parse_str(ctx, "${!:auto2}x").line.text == "\033[1;38;2;0;255;0mx");
    CHECK(parse_str(ctx, "${b:auto1}x").line.text == "\033[1;41mx");
    // Past the end is the first one
    CHECK(parse_str(ctx, "${auto9}x").line.text == "\033[1;31mx");

    SECTION("${0} and ${1} aren't in the list")
    {
        render_context_t resets{ .modules = test_modules() };
        parse_str(resets, "${1}a${red}b${0}c${green}d", LineKind::Logo);
        CHECK(parse_str(resets, "${auto}x").line.text == "\033[1;31mx");
        CHECK(parse_str(resets, "${auto2}x").line.text == "\033[1;32mx");
    }

    SECTION("Only the logo's, and only in their render")
    {
        parse_str(ctx, "${blue}x");
        CHECK(parse_str(ctx, "${auto3}x").line.text == "\033[1;31mx");
        CHECK(parse_str(ctx, "${auto2}x").line.text == "\033[38;2;0;255;0mx");
        CHECK(parse_layout("${auto2}x") == parse_layout("${1}x"));
    }
}

TEST_CASE("Plain text and escapes", "[parse]")
{
    CHECK(parse_layout("").empty());
    CHECK(parse_layout("hello world") == "hello world");
    CHECK(parse_layout("a $ b") == "a $ b");
    CHECK(parse_layout("100$") == "100$");
    CHECK(parse_layout("\\$<test.hello>") == "$<test.hello>");
    CHECK(parse_layout("\\${red}") == "${red}");
    CHECK(parse_layout("a\\\\b") == "a\\b");
    CHECK(parse_layout("\\n") == "n");
}

TEST_CASE("Color tags", "[parse][color]")
{
    SECTION("Names from [colors], ANSI escapes, and resets")
    {
        CHECK(parse_layout("${red}x") == "\033[1;31mx");
        CHECK(parse_layout("${purple}x") == "\033[1;35mx");
        // The tag's own parse eats one backslash, so a file writes ${\\e[0;32m}
        CHECK(parse_layout("${\\\\e[0;32m}x") == "\033[0;32mx");
        CHECK(parse_layout("${0}") == NOCOLOR);
        CHECK(parse_layout("${1}") == NOCOLOR_BOLD);
    }

    SECTION("Hex colors")
    {
        CHECK(parse_layout("${#ff8000}x") == "\033[38;2;255;128;0mx");
        CHECK(parse_layout("${b#ff8000}x") == "\033[48;2;255;128;0mx");
    }

    SECTION("b turns an ANSI escape's foreground color into the background")
    {
        CHECK(parse_layout("${b:red}x") == "\033[1;41mx");
        CHECK(parse_layout("${b:\\\\e[97;4m}x") == "\033[4;107mx");
        CHECK(parse_layout("${b:\\\\e[39m}x") == "\033[49mx");
        CHECK(parse_layout("${b!:\\\\e[38;5;31m}x") == "\033[1;48;5;31mx");
        CHECK(parse_layout("${b:\\\\e[38;2;31;32;33;34m}x") == "\033[44mx");
        CHECK(parse_layout("${b:\\\\e[42;0m}x") == "\033[0mx");
        CHECK(parse_layout("${b:\\\\e[m}x") == "\033[0mx");

        render_context_t ctx{ .modules = test_modules() };
        g_config->colors["colon"] = parse_escape("\033[38:2::1:2:3m").get();
        CHECK(parse_str(ctx, "${b:colon}x").line.text == "\033[48;2;1;2;3mx");
        g_config->colors.erase("colon");
    }

    SECTION("Modifiers, in the color's one escape")
    {
        CHECK(parse_layout("${!#ff8000}x") == "\033[1;38;2;255;128;0mx");
        CHECK(parse_layout("${u#ff8000}x") == "\033[4;38;2;255;128;0mx");
        CHECK(parse_layout("${!u#ff8000}x") == "\033[1;4;38;2;255;128;0mx");
        CHECK(parse_layout("${i:red}x") == "\033[1;3;31mx");
        CHECK(parse_layout("${s:red}x") == "\033[1;9;31mx");
        CHECK(parse_layout("${l:red}x") == "\033[1;5;31mx");
    }

    SECTION("An invalid color is an error, unless colors are off")
    {
        CHECK(parse_str("a${nope}x").error == "1: invalid color 'nope': unknown color 'nope'");
        CHECK(parse_str("${u:nope}x").error == "0: invalid color 'u:nope': unknown color 'nope'");
        CHECK(parse_str("${#ff80}x").error == "0: invalid color '#ff80': '#ff80' isn't a #rrggbb color");
        CHECK(parse_str("${\\\\e}x").error == "0: invalid color '\\e': '\\e' is an incomplete escape");
        CHECK(parse_str("${u:\033}x").error == "0: invalid color 'u:\033': '\033' is an incomplete escape");
        CHECK(parse_str("${\\\\e[31}x").error ==
              "0: invalid color '\\e[31': '\\e[31' isn't a color escape like \\e[1;31m");
        CHECK(parse_str("${U(#ff0000)a(1)!#00ff00}x").error ==
              "0: invalid color 'U(#ff0000)a(1)!#00ff00': unknown modifier 'U'");

        render_context_t ctx{ .modules = test_modules(), .no_colors = true };
        CHECK(parse_str(ctx, "${nope}x").line.text == "x");
    }

    SECTION("An invalid percentage-colors color is an error")
    {
        const std::vector<std::string> colors = g_config->percentage_colors;
        g_config->percentage_colors[0]        = "nope";
        CHECK(parse_str("$%1,10%").error == "0: percentage-colors: invalid color 'nope': unknown color 'nope'");
        CHECK(parse_str("$<test.perc>").error ==
              "0: test.perc: percentage-colors: invalid color 'nope': unknown color 'nope'");
        g_config->percentage_colors = colors;
    }

    SECTION("Tags inside the color are parsed first")
    {
        CHECK(parse_layout("${$[a,==,a,red,blue]}x") == "\033[1;31mx");
    }

    SECTION("Disabled colors")
    {
        render_context_t ctx{ .modules = test_modules(), .no_colors = true };
        CHECK(parse_str(ctx, "${red}a${#ff8000}b${0}c").line.text == "abc");
        CHECK(parse_str(ctx, "$%1,2%").line.text == "50.00%");
    }
}

TEST_CASE("Module tags", "[parse][module]")
{
    CHECK(parse_layout("$<test.hello>") == "hello");
    CHECK(parse_layout("[$<test.hello>] [$<test.hello>]") == "[hello] [hello]");
    CHECK(parse_layout("$<test.nothing>") == "(unknown/invalid module)");
    CHECK(parse_layout("$<test>") == "(unknown/invalid module)");

    SECTION("Arguments on any part of the path")
    {
        CHECK(parse_layout("$<test.args>") == "test()|args()|");
        CHECK(parse_layout("$<test.args(GiB)>") == "test()|args(GiB)|");
        CHECK(parse_layout("$<test(/).args(x y)>") == "test(/)|args(x y)|");
        CHECK(parse_layout("$<test.args(1.5)>") == "test()|args(1.5)|");
        CHECK(parse_layout("$<test.args((a)b)>") == "test()|args((a)b)|");
        CHECK(parse_layout("$<test.args(a\\\\)b)>") == "test()|args(a)b)|");
        // An escaped dot doesn't split the path, but still finds the module
        CHECK(parse_layout("$<test\\\\.args(a)>") == "test.args(a)|");
    }

    SECTION("Tags inside the module path are parsed first")
    {
        CHECK(parse_layout("$<test.$[1,==,1,hello,fail]>") == "hello");
    }

    SECTION("An Err hides the layout line, not a logo line")
    {
        parsed_t p = parse_str("before $<test.fail> after");
        CHECK(p.line.text == "before  after");
        CHECK(p.line.hidden);

        p = parse_str("before $<test.fail> after", LineKind::Logo);
        CHECK(p.line.text == "before  after");
        CHECK_FALSE(p.line.hidden);

        CHECK_FALSE(parse_str("$<test.hello>").line.hidden);
        CHECK_FALSE(parse_str("$<test.nothing>").line.hidden);
    }

    SECTION("A value that isn't text is written as text")
    {
        CHECK(parse_layout("$<test.int>") == "-42");
        CHECK(parse_layout("$<test.double>") == "40.63");
        CHECK(parse_layout("$<test.bool>") == "true");
        CHECK(parse_layout("$[$<test.int>,<,0,below,above]") == "below");

        CHECK(parse_layout("$<test.bytes>") == "1.50 KiB");
        CHECK(parse_layout("$<test.bytes(kB)>") == "1.53600");
        CHECK(parse_layout("$<test.bytes(nope)>") == "0");
        g_config->byte_units = ByteBase::Decimal;
        CHECK(parse_layout("$<test.bytes>") == "1.54 kB");
        g_config->byte_units = ByteBase::Binary;

        CHECK(parse_layout("$<test.perc>") == parse_layout("$%1,10%"));
        CHECK(parse_layout("$<test.perc.invert>") == parse_layout("$%!1,10%"));
        CHECK(logo_visible("a$<test.perc>b") == "a10.00%b");

        g_config->decimals            = 0;
        g_config->percentage_decimals = 1;
        CHECK(parse_layout("$<test.double>") == "41");
        CHECK(parse_layout("$<test.bytes>") == "2 KiB");
        CHECK(parse_layout("$<test.bytes(kB)>") == "1.53600");
        CHECK(logo_visible("$<test.perc> $%1,3%") == "10.0% 33.3%");
        // From 1.5 KiB, and not the 2 KiB it shows
        CHECK(logo_visible("$%$<test.bytes>,3072 B%") == "50.0%");
        g_config->decimals            = 2;
        g_config->percentage_decimals = 2;

        const parsed_t p = parse_str("a$<test.interr>b");
        CHECK(p.line.text == "ab");
        CHECK(p.line.hidden);
    }

    SECTION("A module can replace its line with others, each parsed as a layout line")
    {
        const parsed_t p = parse_str("x:$<test.lines>");
        CHECK(p.error.empty());
        CHECK_FALSE(p.line.hidden);
        CHECK(p.line.extra_lines == std::vector<std::string>{ "a:b", "e:\033[1;31mf" });
    }
}

TEST_CASE("Command tags", "[parse][command]")
{
    CHECK(parse_layout("$(echo hello)") == "hello");
    CHECK(parse_layout("$(printf 'a\\nb')") == "anb");
    CHECK(parse_layout("<$(printf 'a\\\\nb\\\\n\\\\n')>") == "<a\nb\n>");
    CHECK(parse_layout("$(!echo hello)") == "hello");
    CHECK(parse_layout("$(true)").empty());
    CHECK(parse_layout("$(echo $<test.hello>)") == "hello");
    CHECK(parse_layout("$(echo \\$HOME)") == std::getenv("HOME"));
}

TEST_CASE("Conditional tags", "[parse][conditional]")
{
    CHECK(parse_layout("$[a,==,a,yes,no]") == "yes");
    CHECK(parse_layout("$[a,==,b,yes,no]") == "no");
    CHECK(parse_layout("$[,==,,empty,no]") == "empty");
    CHECK(parse_layout("$[$<test.hello>,==,hello,yes,no]") == "yes");
    CHECK(parse_layout("$[a\\,b,==,a\\,b,yes,no]") == "yes");
    CHECK(parse_layout("$[a,==,a,$[b,==,b,inner,x],no]") == "inner");
    CHECK(parse_layout("$[a,==,a,${red}yes,no]") == "\033[1;31myes");
    CHECK(parse_layout("$[a,==,b,yes,no, thanks]") == "no, thanks");

    SECTION("== and != compare text")
    {
        CHECK(parse_layout("$[a,!=,b,yes,no]") == "yes");
        CHECK(parse_layout("$[a,!=,a,yes,no]") == "no");
        CHECK(parse_layout("$[1,==,1.0,yes,no]") == "no");
        CHECK(parse_layout("$[$<test.hello>,!=,,yes,no]") == "yes");
    }

    SECTION("<, <=, > and >= compare numbers")
    {
        CHECK(parse_layout("$[9,<,10,yes,no]") == "yes");
        CHECK(parse_layout("$[10,<,10,yes,no]") == "no");
        CHECK(parse_layout("$[10,<=,10.0,yes,no]") == "yes");
        CHECK(parse_layout("$[10.5,<=,10,yes,no]") == "no");
        CHECK(parse_layout("$[10,>,9,yes,no]") == "yes");
        CHECK(parse_layout("$[-1,>,-1,yes,no]") == "no");
        CHECK(parse_layout("$[-1,>=,-1,yes,no]") == "yes");
        CHECK(parse_layout("$[9,>=,10,yes,no]") == "no");
        CHECK(parse_layout("$[$(echo 3),<,$(echo 20),$[2,>,1,inner,x],no]") == "inner");
    }

    SECTION("Not a number")
    {
        CHECK(parse_str("x$[abc,<,1,yes,no]").error == "1: $[...] can't compare 'abc', it isn't a plain number");
        CHECK(parse_str("$[1.5 GiB,<,800 MiB,yes,no]").error ==
              "0: $[...] can't compare '1.5 GiB', it isn't a plain number");
        CHECK(parse_str("$[1,<,,yes,no]").error == "0: $[...] can't compare '', it isn't a plain number");
    }

    SECTION("A failed module is empty text")
    {
        CHECK(parse_layout("$[$<test.fail>,==,,none,$<test.fail>]") == "none");
        CHECK(parse_layout("$[$<test.fail>,!=,,$<test.fail>,none]") == "none");
        CHECK(parse_layout("$[hello,==,$<test.fail>,yes,no]") == "no");
        CHECK(parse_layout("$[$[$<test.fail>,==,,a,b],==,a,yes,no]") == "yes");
        CHECK(parse_layout("$[$<test.fail>,==,$%30,100%,yes,no]") == "no");
    }

    SECTION("A failed module still drops the line outside of the comparison, or if it needs a number")
    {
        for (const std::string tag : { "$[a,==,a,$<test.fail>,no]",
                                       "$<test.fail>$[$<test.fail>,==,,yes,no]",
                                       "$<test.fail>$[$%a,100%,==,,yes,no]",
                                       "$[$<test.fail>,<,20,yes,no]",
                                       "$[20,>=,$<test.fail>,yes,no]" })
        {
            const parsed_t res = parse_str(tag);
            CHECK(res.error.empty());
            CHECK(res.line.hidden);
        }
    }

    SECTION("An operator's text can be compared")
    {
        CHECK(parse_layout("$[<,==,<,yes,no]") == "yes");
        CHECK(parse_layout("$[==,!=,==,yes,no]") == "no");
    }

    SECTION("A missing or invalid operator")
    {
        const std::string error = "0: the 2nd part of $[...] must be ==, !=, <, <=, > or >=, not ";
        for (const std::string op : { "b", "", "=", "=>", " <", "<b", "\\<", "$(echo <)" })
        {
            const std::string tag = fmt::format("$[a,{},b,yes,no]", op);
            CHECK(parse_str(tag).error == fmt::format("{}'{}' in '{}'", error, op, tag));
        }
        CHECK(parse_str("$[a,b]").error == error + "'b' in '$[a,b]'");
        CHECK(parse_str("$[a,").error == error + "'' in '$[a,'");
    }

    SECTION("Missing parts")
    {
        for (const std::string tag : { "$[", "$[a]", "$[a,==", "$[a,==]", "$[a,==,a]", "$[a,==,a,yes]" })
            CHECK(parse_str(tag).error == fmt::format("0: $[...] needs 5 parts separated by ',' in '{}'", tag));
        CHECK(parse_str("$[a,==,a,yes,no").error == "0: missing ']' in '$[a,==,a,yes,no'");
    }

    SECTION("The branch not taken isn't run")
    {
        const std::filesystem::path file = test_temp_dir() / "not_taken";
        parse_layout(fmt::format("$[a,==,b,$(touch {}),no]", file.string()));
        CHECK_FALSE(std::filesystem::exists(file));
        parse_layout(fmt::format("$[a,==,a,yes,$(touch {})]", file.string()));
        CHECK_FALSE(std::filesystem::exists(file));
    }
}

TEST_CASE("Percentage tags", "[parse][percentage]")
{
    // percentage-colors: green, yellow, red
    CHECK(parse_layout("$%10,100%") == "\033[1;32m10.00%\033[0m");
    CHECK(parse_layout("$%50,100%") == "\033[1;33m50.00%\033[0m");
    CHECK(parse_layout("$%90,100%") == "\033[1;31m90.00%\033[0m");
    CHECK(parse_layout("$%45,100%") == "\033[1;32m45.00%\033[0m");
    CHECK(parse_layout("$%1,3%") == "\033[1;32m33.33%\033[0m");

    SECTION("Two different byte units are converted")
    {
        CHECK(parse_layout("$%512 MiB,2 GiB%") == parse_layout("$%25,100%"));
        CHECK(parse_layout("$%1 GiB,512 MiB%") == parse_layout("$%200,100%"));
        CHECK(parse_layout("$%500MB,2 GB%") == parse_layout("$%25,100%"));
        CHECK(parse_layout("$%1.024 kB,1 KiB%") == parse_layout("$%100,100%"));
        CHECK(parse_layout("$%512 B,1 KiB used%") == parse_layout("$%50,100%"));
        CHECK(parse_layout("$%$<test.bytes>,3072 B%") == parse_layout("$%50,100%"));
    }

    SECTION("Other text after a number is ignored")
    {
        CHECK(parse_layout("$%1 GiB,4 GiB%") == parse_layout("$%1,4%"));
        CHECK(parse_layout("$%1 GiB,4%") == parse_layout("$%1,4%"));
        CHECK(parse_layout("$%1 GiB,4 foo%") == parse_layout("$%1,4%"));
        CHECK(parse_layout("$%1px,4em%") == parse_layout("$%1,4%"));
    }

    SECTION("! inverts the colors")
    {
        CHECK(parse_layout("$%!10,100%") == "\033[1;31m10.00%\033[0m");
        CHECK(parse_layout("$%!90,100%") == "\033[1;32m90.00%\033[0m");
    }

    SECTION("The numbers can be tags")
    {
        CHECK(parse_layout("$%$(echo 3),$(echo 4)%") == "\033[1;33m75.00%\033[0m");
    }

    SECTION("A failed module drops the line instead of failing the render")
    {
        for (const std::string tag : { "$%$<test.fail>,100%", "$%1,$<test.fail>%" })
        {
            const parsed_t res = parse_str(tag);
            CHECK(res.error.empty());
            CHECK(res.line.hidden);
        }
    }
}

TEST_CASE("A tag that can't be parsed or rendered is an error", "[parse]")
{
    CHECK(parse_str("ok $(echo hi) $%1,2%").error.empty());
    CHECK(parse_str("$%1 2%").error == "0: $%...% needs 2 numbers separated by ',' in '$%1 2%'");
    CHECK(parse_str("$%abc,1%").error == "0: percentage tag: 'abc' isn't a number");
    CHECK(parse_str("a $(echo").error == "2: missing ')' in 'a $(echo'");

    SECTION("A $(cmd) with --no-commands doesn't run")
    {
        const std::filesystem::path file = test_temp_dir() / "disallowed";
        render_context_t            ctx{ .modules = test_modules(), .no_commands = true };
        const std::string           cmd = fmt::format("touch {}", file.string());
        CHECK(parse_str(ctx, fmt::format("a$({})b", cmd)).error ==
              fmt::format("1: Trying to execute command $({}) but --no-commands is set", cmd));
        CHECK_FALSE(std::filesystem::exists(file));
    }

    SECTION("The first error is kept, also from a module's own parse()")
    {
        CHECK(parse_str("$<test.bad> $%x,4%").error ==
              "0: test.bad: 0: $%...% needs 2 numbers separated by ',' in '$%1 2%'");
        CHECK(parse_str("ab $<test.badcolor>").error ==
              "3: test.badcolor: 1: invalid color 'nope': unknown color 'nope' in 'a${nope}'");
    }
}

TEST_CASE("A parsed string gives the same on every evaluation", "[parse]")
{
    render_context_t ctx{ .modules = test_modules() };
    for (const LineKind kind : { LineKind::Layout, LineKind::Logo })
    {
        for (const std::string input : { "OS: $<test.hello> ${red}x${0}",
                                         "$<test.args(GiB)>:$[a,==,a,y:es,no]",
                                         "a:$%9,10%b",
                                         "x:$<test.nested>y",
                                         "a $<test.fail> b",
                                         "$<test.$[1,==,1,hello,fail]>",
                                         "x:$<test.lines>" })
        {
            Result<ParsedString> parsed = ParsedString::Parse(input, kind, test_modules());
            REQUIRE(parsed.ok());
            Result<line_t> first = parsed.get().Eval(ctx);
            REQUIRE(first.ok());
            for (int i = 0; i < 2; ++i)
            {
                Result<line_t> line = parsed.get().Eval(ctx);
                REQUIRE(line.ok());
                CHECK(line.get().text == first.get().text);
                CHECK(line.get().visible == first.get().visible);
                CHECK(line.get().hidden == first.get().hidden);
                CHECK(line.get().extra_lines == first.get().extra_lines);
            }
        }
    }

    SECTION("A malformed tag fails to parse")
    {
        const Result<ParsedString> parsed = ParsedString::Parse("a $(echo", LineKind::Layout, test_modules());
        REQUIRE_FALSE(parsed.ok());
        CHECK(parsed.error_v() == "2: missing ')' in 'a $(echo'");
    }

    SECTION("A tag that can't be rendered fails every evaluation")
    {
        Result<ParsedString> parsed = ParsedString::Parse("a$(echo hi)b", LineKind::Layout, test_modules());
        REQUIRE(parsed.ok());
        ctx.no_commands = true;
        for (int i = 0; i < 2; ++i)
        {
            const Result<line_t> line = parsed.get().Eval(ctx);
            REQUIRE_FALSE(line.ok());
            CHECK(line.error_v() == "1: Trying to execute command $(echo hi) but --no-commands is set");
        }
    }
}

TEST_CASE("A layout line has no resets it doesn't write", "[parse]")
{
    CHECK(parse_layout("OS: Linux") == "OS: Linux");
    CHECK(parse_layout("${red}OS${0}: Linux") == "\033[1;31mOS\033[0m: Linux");
}

TEST_CASE("The visible text of a logo line", "[parse][logo]")
{
    CHECK(logo_visible("plain text") == "plain text");
    CHECK(logo_visible("ab${red}cd${0}ef") == "abcdef");
    CHECK(logo_visible("\\$x") == "$x");
    CHECK(logo_visible("\\$x${red}y") == "$xy");

    SECTION("What tags print counts, without its escapes")
    {
        CHECK(logo_visible("x$<test.hello>y") == "xhelloy");
        CHECK(logo_visible("x$<test.nested>y") == "xinnery");
        CHECK(logo_visible("x$(echo hello)y") == "xhelloy");
        CHECK(logo_visible("x$(printf '\\\\033[31mhi')y") == "xhiy");
        CHECK(logo_visible("ab$%90,100%cd") == "ab90.00%cd");
        CHECK(logo_visible("<$[a,==,a,yes,no]>") == "<yes>");
        CHECK(logo_visible("<$[a,==,b,yes,${red}no]>") == "<no>");
    }

    SECTION("$(!cmd) doesn't count, even in a $[] branch")
    {
        CHECK(logo_visible("x$(!echo hello)y") == "xy");
        CHECK(logo_visible("x$[a,==,a,$(!echo hello),no]y") == "xy");
    }
}
