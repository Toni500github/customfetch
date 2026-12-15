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

// Golden strings of what the parser outputs today, for the rewrite to match

static const module_map_t& test_modules()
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
              return Ok(parse("${red}in${0}ner", info->parse_args));
          } },
        // A module whose own parse() fails
        { .name        = "test.bad",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t* info) -> Result<std::string> {
              return Ok(parse("$%1 2%", info->parse_args));
          } },
        // Every part of the path, as "name(value)|"
        { .name        = "test.args",
          .description = "",
          .example     = "",
          .submodules  = {},
          .handler     = [](const callback_info_t* info) -> Result<std::string> {
              std::string out;
              for (const module_args_t* arg = info->module_args; arg; arg = arg->next)
                  out += arg->name + '(' + arg->value + ")|";
              return Ok(out);
          } },
    };
    static const module_map_t map = [] {
        module_map_t m;
        for (const module_t& module : modules)
            m.emplace(module.name, module);
        return m;
    }();
    return map;
}

struct parsed_t
{
    std::string out;
    std::string pure_output;
    bool        hide_line;
    std::string error;
};

static parsed_t parse_str(const std::string& input, const bool parsing_layout = true)
{
    std::string              pure_output;
    std::vector<std::string> layout, tmp_layout;
    parse_args_t             args{ .modules_info   = test_modules(),
                                   .pure_output    = pure_output,
                                   .layout         = layout,
                                   .tmp_layout     = tmp_layout,
                                   .parsing_layout = parsing_layout };
    std::string              out = parse(input, args);
    return { .out         = std::move(out),
             .pure_output = std::move(pure_output),
             .hide_line   = args.hide_line,
             .error       = std::move(args.error) };
}

static std::string parse_layout(const std::string& input)
{
    return parse_str(input).out;
}

// The auto colors are the logo's colors, in a list parse.cc keeps for the whole run. Every other
// logo parsed in the tests is only red (percentage tags included), so it can't change their order
TEST_CASE("Auto colors take the logo's colors", "[parse][color]")
{
    parse_str("${red}a${#00ff00}b${red}c", false);

    CHECK(parse_layout("${auto}x") == "\033[1;31mx");
    CHECK(parse_layout("${auto1}x") == "\033[1;31mx");
    CHECK(parse_layout("${auto2}x") == "\033[38;2;000;255;000mx");
    CHECK(parse_layout("${!:auto2}x") == "\033[1m\033[38;2;000;255;000mx");
    // Past the end is the first one
    CHECK(parse_layout("${auto9}x") == "\033[1;31mx");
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
        CHECK(parse_layout("${#ff8000}x") == "\033[38;2;255;128;000mx");
        CHECK(parse_layout("${b#ff8000}x") == "\033[48;2;255;128;000mx");
    }

    SECTION("Modifiers")
    {
        CHECK(parse_layout("${!#ff8000}x") == "\033[1m\033[38;2;255;128;000mx");
        CHECK(parse_layout("${u#ff8000}x") == "\033[4m\033[38;2;255;128;000mx");
        CHECK(parse_layout("${!u#ff8000}x") == "\033[1;4m\033[38;2;255;128;000mx");
        CHECK(parse_layout("${i:red}x") == "\033[3m\033[1;31mx");
        CHECK(parse_layout("${s:red}x") == "\033[9m\033[1;31mx");
        CHECK(parse_layout("${l:red}x") == "\033[5m\033[1;31mx");
        // The old GUI's modifiers are skipped, with their arguments
        CHECK(parse_layout("${U(#ff0000)a(1)!#00ff00}x") == "\033[1m\033[38;2;000;255;000mx");
    }

    SECTION("An invalid color outputs nothing")
    {
        CHECK(parse_layout("${nope}x") == "x");
        CHECK(parse_layout("${u:nope}x") == "x");
        CHECK(parse_layout("${#ff80}x") == "x");
    }

    SECTION("Tags inside the color are parsed first")
    {
        CHECK(parse_layout("${$[a,a,red,blue]}x") == "\033[1;31mx");
    }

    SECTION("Disabled colors")
    {
        g_config->args_disable_colors = true;
        CHECK(parse_layout("${red}a${#ff8000}b${0}c") == "abc");
        g_config->args_disable_colors = false;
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
        CHECK(parse_layout("$<test.args(GiB)>") == "test()|args(GiB)|()|");
        CHECK(parse_layout("$<test(/).args(x y)>") == "test(/)|args(x y)|()|");
        CHECK(parse_layout("$<test.args(1.5)>") == "test()|args(1.5)|()|");
        CHECK(parse_layout("$<test.args((a)b)>") == "test()|args((a)b)|()|");
        CHECK(parse_layout("$<test.args(a\\\\)b)>") == "test()|args(a)b)|()|");
    }

    SECTION("Tags inside the module path are parsed first")
    {
        CHECK(parse_layout("$<test.$[1,1,hello,fail]>") == "hello");
    }

    SECTION("An Err hides the layout line, not a logo line")
    {
        parsed_t p = parse_str("before $<test.fail> after");
        CHECK(p.out == "before  after");
        CHECK(p.hide_line);

        p = parse_str("before $<test.fail> after", false);
        CHECK(p.out == "before  after");
        CHECK_FALSE(p.hide_line);

        CHECK_FALSE(parse_str("$<test.hello>").hide_line);
        CHECK_FALSE(parse_str("$<test.nothing>").hide_line);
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
    CHECK(parse_layout("$[a,a,yes,no]") == "yes");
    CHECK(parse_layout("$[a,b,yes,no]") == "no");
    CHECK(parse_layout("$[,,empty,no]") == "empty");
    CHECK(parse_layout("$[$<test.hello>,hello,yes,no]") == "yes");
    CHECK(parse_layout("$[a\\,b,a\\,b,yes,no]") == "yes");
    CHECK(parse_layout("$[a,a,$[b,b,inner,x],no]") == "inner");
    CHECK(parse_layout("$[a,a,${red}yes,no]") == "\033[1;31myes");

    SECTION("The branch not taken isn't run")
    {
        const std::filesystem::path file = test_temp_dir() / "not_taken";
        parse_layout(fmt::format("$[a,b,$(touch {}),no]", file.string()));
        CHECK_FALSE(std::filesystem::exists(file));
        parse_layout(fmt::format("$[a,a,yes,$(touch {})]", file.string()));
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

    SECTION("! inverts the colors")
    {
        CHECK(parse_layout("$%!10,100%") == "\033[1;31m10.00%\033[0m");
        CHECK(parse_layout("$%!90,100%") == "\033[1;32m90.00%\033[0m");
    }

    SECTION("The numbers can be tags")
    {
        CHECK(parse_layout("$%$(echo 3),$(echo 4)%") == "\033[1;33m75.00%\033[0m");
    }
}

TEST_CASE("A tag that can't be rendered sets the error", "[parse]")
{
    CHECK(parse_str("ok $(echo hi) $%1,2%").error.empty());
    CHECK(parse_str("$%1 2%").error == "percentage tag '1 2' doesn't have a comma for separating the 2 numbers");

    SECTION("A $(cmd) with --disallow-command-tag doesn't run")
    {
        g_config->args_disallow_commands = true;
        const parsed_t p                 = parse_str("a$(echo hi)b");
        g_config->args_disallow_commands = false;
        CHECK(p.out == "ab");
        CHECK(p.error == "Trying to execute command $(echo hi) but --disallow-command-tag is set");
    }

    SECTION("The first error is kept, also from a module's own parse()")
    {
        CHECK(parse_str("$<test.bad> $%3 4%").error.starts_with("percentage tag '1 2'"));
    }
}

TEST_CASE("sep-reset", "[parse][config]")
{
    // sep-reset: ":"
    CHECK(parse_layout("OS: Linux") == "OS\033[0m: Linux");
    CHECK(parse_layout("a:b:c") == "a\033[0m:b\033[0m:c");

    SECTION("Only outside tags, and in $[] branches")
    {
        CHECK(parse_layout("$(echo a:b)") == "a:b");
        CHECK(parse_layout("${\\\\e[1;31m}x") == "\033[1;31mx");
        CHECK(parse_layout("$[a,a,x:y,n]") == "x\033[0m:y");
        CHECK(parse_layout("\\:") == ":");
    }

    SECTION("Only once per line")
    {
        std::string              pure_output;
        std::vector<std::string> layout, tmp_layout;
        parse_args_t             args{ .modules_info   = test_modules(),
                                       .pure_output    = pure_output,
                                       .layout         = layout,
                                       .tmp_layout     = tmp_layout,
                                       .parsing_layout = true };
        CHECK(parse("a:b", args) == "a\033[0m:b");
        CHECK(args.no_more_reset);
        CHECK(parse("a:b", args) == "a:b");
    }

    SECTION("Not in the logo")
    {
        CHECK(parse_str("a:b", false).out == "a:b");
    }

    SECTION("sep-reset-after")
    {
        g_config->sep_reset_after = true;
        CHECK(parse_layout("OS: Linux") == "OS:\033[0m Linux");
        g_config->sep_reset_after = false;
    }
}

TEST_CASE("pure_output of a logo line", "[parse][logo]")
{
    CHECK(parse_str("plain text", false).pure_output == "plain text");
    CHECK(parse_str("ab${red}cd${0}ef", false).pure_output == "abcdef");
    CHECK(parse_str("\\$x", false).pure_output == "$x");
    CHECK(parse_str("\\$x${red}y", false).pure_output == "$xy");

    SECTION("What tags print counts, without its escapes")
    {
        CHECK(parse_str("x$<test.hello>y", false).pure_output == "xhelloy");
        CHECK(parse_str("x$<test.nested>y", false).pure_output == "xinnery");
        CHECK(parse_str("x$(echo hello)y", false).pure_output == "xhelloy");
        CHECK(parse_str("x$(printf '\\\\033[31mhi')y", false).pure_output == "xhiy");
        CHECK(parse_str("ab$%90,100%cd", false).pure_output == "ab90.00%cd");
        CHECK(parse_str("<$[a,a,yes,no]>", false).pure_output == "<yes>");
        CHECK(parse_str("<$[a,b,yes,${red}no]>", false).pure_output == "<no>");
    }

    SECTION("$(!cmd) doesn't count, even in a $[] branch")
    {
        CHECK(parse_str("x$(!echo hello)y", false).pure_output == "xy");
        CHECK(parse_str("x$[a,a,$(!echo hello),no]y", false).pure_output == "xy");
    }
}
