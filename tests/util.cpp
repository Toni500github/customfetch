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

#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>

#include <catch2/catch_amalgamated.hpp>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "common.hpp"
#include "dotenv.hpp"
#include "fmt/color.h"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "platform.hpp"
#include "util/color.hpp"
#include "util/exec.hpp"
#include "util/files.hpp"
#include "util/paths.hpp"
#include "util/pci.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

using strings = std::vector<std::string>;

TEST_CASE("split()", "[util]")
{
    CHECK(split("this;should;be;a;vector", ';') == strings{ "this", "should", "be", "a", "vector" });
    CHECK(split("abc", ',') == strings{ "abc" });
    CHECK(split("", ',').empty());

    SECTION("Empty fields between and before delimiters are kept, a trailing delimiter adds none")
    {
        CHECK(split("a,,b", ',') == strings{ "a", "", "b" });
        CHECK(split(",a", ',') == strings{ "", "a" });
        CHECK(split("a,b,", ',') == strings{ "a", "b" });
    }
}

TEST_CASE("replace_str()", "[util]")
{
    std::string s = "replace foo and foo with bar";
    replace_str(s, "foo", "bar");
    CHECK(s == "replace bar and bar with bar");

    SECTION("A replacement containing the pattern isn't replaced again")
    {
        std::string t = "aXa";
        replace_str(t, "a", "aa");
        CHECK(t == "aaXaa");
    }
}

TEST_CASE("str_tolower() and str_toupper()", "[util]")
{
    CHECK(str_tolower("ThIS SHouLD Be LOWER") == "this should be lower");
    CHECK(str_toupper("ThIS SHouLD Be UPPER") == "THIS SHOULD BE UPPER");

    SECTION("Bytes past ASCII are left alone")
    {
        CHECK(str_tolower("\xC3\x89T\xC3\x89") == "\xC3\x89t\xC3\x89");
        CHECK(str_toupper("caf\xC3\xA9") == "CAF\xC3\xA9");
    }
}

TEST_CASE("strip()", "[util]")
{
    std::string s = " \t padded \n text \r\n";
    SECTION("padding_only trims both ends")
    {
        strip(s);
        CHECK(s == "padded \n text");
    }
    SECTION("Without padding_only every whitespace goes")
    {
        strip(s, false);
        CHECK(s == "paddedtext");
    }
    SECTION("Only whitespace")
    {
        std::string ws = " \t\n";
        strip(ws);
        CHECK(ws.empty());
    }
}

TEST_CASE("str_columns()", "[util]")
{
    CHECK(str_columns("") == 0);
    CHECK(str_columns("hello") == 5);
    CHECK(str_columns("\u00e9\u2588\u2502") == 3);
    CHECK(str_columns("\u732b\uff21\uac00") == 6);
    CHECK(str_columns("\U0001f44d\U0001fae0x") == 5);
    CHECK(str_columns("\U00020000\U0010ffff") == 3);

    SECTION("Characters that take no column")
    {
        CHECK(str_columns("e\u0301") == 1);
        CHECK(str_columns("a\u200bb") == 2);
        CHECK(str_columns("\u1112\u1161\u11ab") == 2);
    }

    SECTION("Format characters that are drawn")
    {
        CHECK(str_columns("\u00ad\u0600") == 2);
    }

    SECTION("Each byte that isn't UTF-8 takes one")
    {
        CHECK(str_columns("a\xffz") == 3);
        CHECK(str_columns("caf\xe9") == 4);
        CHECK(str_columns("\xe7\x8c") == 2);
        CHECK(str_columns("\xff\u732b") == 3);
        // Past the last code point, and a surrogate
        CHECK(str_columns("\xf4\x90\x80\x80") == 4);
        CHECK(str_columns("\xed\xa0\x80") == 3);
    }
}

TEST_CASE("shorten_vendor_name()", "[util]")
{
    CHECK(shorten_vendor_name("Advanced Micro Devices, Inc. [AMD/ATI]") == "AMD");
    CHECK(shorten_vendor_name("AuthenticAMD") == "AMD");
    CHECK(shorten_vendor_name("NVIDIA Corporation") == "NVIDIA");
    CHECK(shorten_vendor_name("Intel Corporation") == "Intel");
    CHECK(shorten_vendor_name("GenuineIntel") == "Intel");
    CHECK(shorten_vendor_name("Micro-Star International Co., Ltd.") == "MSI");
    CHECK(shorten_vendor_name("ASUSTeK COMPUTER INC.") == "ASUS");
    CHECK(shorten_vendor_name("Gigabyte Technology Co., Ltd.") == "Gigabyte");
    CHECK(shorten_vendor_name("Hewlett-Packard") == "HP");
    CHECK(shorten_vendor_name("Hewlett Packard Enterprise") == "HPE");
    CHECK(shorten_vendor_name("QTI") == "Qualcomm");

    SECTION("An unknown vendor only loses its legal suffixes and pci.ids notes")
    {
        CHECK(shorten_vendor_name("Dell Inc. (wrong ID)") == "Dell");
        CHECK(shorten_vendor_name("Acer Incorporated [ALI]") == "Acer");
        CHECK(shorten_vendor_name("Fujitsu Limited.") == "Fujitsu");
        CHECK(shorten_vendor_name("Foo Bar Co.,Ltd") == "Foo Bar");
        CHECK(shorten_vendor_name("ASRock") == "ASRock");
    }
    SECTION("A known brand only matches whole words")
    {
        CHECK(shorten_vendor_name("Intellon Corp.") == "Intellon");
    }
    SECTION("Nothing to shorten")
    {
        CHECK(shorten_vendor_name("").empty());
        CHECK(shorten_vendor_name("Inc.") == "Inc.");
        CHECK(shorten_vendor_name(UNKNOWN) == UNKNOWN);
    }
}

TEST_CASE("auto_divide_bytes() and divide_bytes()", "[util]")
{
    SECTION("auto_divide_bytes() picks the biggest unit that keeps the number at least 1")
    {
        byte_units_t b = auto_divide_bytes(512, ByteBase::Binary);
        CHECK(b.unit == "B");
        CHECK(b.num_bytes == 512);

        b = auto_divide_bytes(1536, ByteBase::Binary);
        CHECK(b.unit == "KiB");
        CHECK(b.num_bytes == 1.5);

        b = auto_divide_bytes(3.0 * 1024 * 1024 * 1024, ByteBase::Binary);
        CHECK(b.unit == "GiB");
        CHECK(b.num_bytes == 3);

        b = auto_divide_bytes(2'500'000, ByteBase::Decimal);
        CHECK(b.unit == "MB");
        CHECK(b.num_bytes == 2.5);
    }

    SECTION("maxprefix caps the unit")
    {
        byte_units_t b = auto_divide_bytes(3.0 * 1024 * 1024 * 1024, ByteBase::Binary, "MiB");
        CHECK(b.unit == "MiB");
        CHECK(b.num_bytes == 3072);

        b = auto_divide_bytes(5e12, ByteBase::Decimal, "GB");
        CHECK(b.unit == "GB");
        CHECK(b.num_bytes == 5000);

        b = auto_divide_bytes(4096, ByteBase::Binary, "B");
        CHECK(b.unit == "B");
        CHECK(b.num_bytes == 4096);
    }

    SECTION("divide_bytes() converts to the unit asked for")
    {
        byte_units_t b = divide_bytes(1024.0 * 1024 * 1024, "MiB");
        CHECK(b.unit == "MiB");
        CHECK(b.num_bytes == 1024);

        b = divide_bytes(1'500'000, "kB");
        CHECK(b.unit == "kB");
        CHECK(b.num_bytes == 1500);

        b = divide_bytes(42, "B");
        CHECK(b.unit == "B");
        CHECK(b.num_bytes == 42);
    }

    SECTION("divide_bytes() leaves an unknown unit in bytes")
    {
        const byte_units_t b = divide_bytes(4096, "XiB");
        CHECK(b.unit == "B");
        CHECK(b.num_bytes == 4096);
    }
}

TEST_CASE("format_bytes()", "[util]")
{
    CHECK(format_bytes(1536, ByteBase::Binary, 2) == "1.50 KiB");
    CHECK(format_bytes(2'500'000, ByteBase::Decimal, 2) == "2.50 MB");
    CHECK(format_bytes(0, ByteBase::Binary, 2) == "0.00 B");
    CHECK(format_bytes(1792, ByteBase::Binary, 0) == "2 KiB");
    CHECK(format_bytes(1792, ByteBase::Binary, 3) == "1.750 KiB");

    CHECK(format_bytes(1536, ByteBase::Binary, 2, "KiB") == "1.50000");
    CHECK(format_bytes(1536, ByteBase::Binary, 2, "kB") == "1.53600");
    CHECK(format_bytes(1536, ByteBase::Binary, 2, "B") == "1536.00000");
    CHECK(format_bytes(1536, ByteBase::Binary, 2, "XiB") == "0");
}

TEST_CASE("hex_to_rgb()", "[util][color]")
{
    const fmt::rgb orange = hex_to_rgb("#ff8000").value_or(fmt::rgb());
    CHECK((orange.r == 0xff && orange.g == 0x80 && orange.b == 0x00));
    const fmt::rgb amber = hex_to_rgb("#FFAA00").value_or(fmt::rgb());
    CHECK((amber.r == 0xff && amber.g == 0xaa && amber.b == 0x00));

    SECTION("Invalid colors are rejected")
    {
        for (const char* hex :
             { "", "#", "ff8000", "#ff800", "#ff80000", "#gg0000", "#0x1234", "#+12345", "#-12345", "# 12345" })
        {
            INFO("'" << hex << "'");
            CHECK_FALSE(hex_to_rgb(hex));
        }
    }
}

TEST_CASE("valid_color_name()", "[util][color]")
{
    for (const char* name : { "red", "my-color_2", "my color", "gruvbox.red", "ros\u00e9", "automatic", "10" })
    {
        INFO(name);
        CHECK(valid_color_name(name));
    }
    for (const char* name : { "", "0", "1", "auto", "auto2", "u:red", "a#b", "\\e[1m", "\033[1m" })
    {
        INFO(name);
        CHECK_FALSE(valid_color_name(name));
    }
}

// A style with these attributes
static style_t with_attrs(style_t style, const std::initializer_list<Attr> attrs)
{
    for (const Attr a : attrs)
        style.attrs.Set(a);
    return style;
}

TEST_CASE("parse_escape() and style_to_ansi()", "[util][color]")
{
    const auto parsed = [](const std::string_view value) {
        const Result<style_t> r = parse_escape(value);
        REQUIRE(r.ok());
        return r.get();
    };
    const color_t red{ .kind = ColorKind::Palette, .index = 1 };

    SECTION("Attributes and the 16 colors")
    {
        CHECK(parsed("\033[1;31m") == with_attrs({ .fg = red }, { Attr::Bold }));
        CHECK(parsed("\\e[1;31m") == parsed("\033[1;31m"));
        CHECK(parsed("\\e[97;104m").fg == color_t{ .kind = ColorKind::Palette, .index = 15 });
        CHECK(parsed("\\e[97;104m").bg == color_t{ .kind = ColorKind::Palette, .index = 12 });
        CHECK(style_to_ansi(parsed("\\e[1;2;3;4;5;7;8;9m")) == "\033[1;2;3;4;5;7;8;9m");
        CHECK(parsed("\\e[39;49m").fg.kind == ColorKind::Default);
    }

    SECTION("256 and RGB colors, with ';' or ':'")
    {
        CHECK(parsed("\\e[38;5;208m").fg == color_t{ .kind = ColorKind::Index, .index = 208 });
        CHECK(parsed("\\e[48;2;10;20;30m").bg == color_t{ .kind = ColorKind::Rgb, .rgb = fmt::rgb(10, 20, 30) });
        CHECK(parsed("\\e[38:5:208m") == parsed("\\e[38;5;208m"));
        CHECK(parsed("\\e[38:2:1:2:3m") == parsed("\\e[38;2;1;2;3m"));
        CHECK(parsed("\\e[38:2::1:2:3m") == parsed("\\e[38;2;1;2;3m"));
        CHECK(parsed("\\e[38;2;31;32;33;34m").bg.kind == ColorKind::None);
        CHECK(parsed("\\e[38;2;31;32;33;34m").fg == color_t{ .kind = ColorKind::Palette, .index = 4 });
    }

    SECTION("22 to 29 turn attributes off")
    {
        CHECK(style_to_ansi(parsed("\\e[22m")) == "\033[22m");
        CHECK(style_to_ansi(parsed("\\e[24;31m")) == "\033[24;31m");
        CHECK(style_to_ansi(parsed("\\e[1;2;4;22m")) == "\033[22;4m");
        CHECK(style_to_ansi(parsed("\\e[1;22m")) == "\033[22m");
        CHECK(style_to_ansi(parsed("\\e[22;1m")) == "\033[22;1m");
        CHECK(style_to_ansi(parsed("\\e[24;0m")) == NOCOLOR);
        CHECK(style_to_ansi(parsed("\\e[0;22;23;24;25;27;28;29;1;2;3;4;5;7;8;9;38;2;255;255;255;48;2;255;255;255m")) ==
              "\033[0;22;23;24;25;27;28;29;1;2;3;4;5;7;8;9;38;2;255;255;255;48;2;255;255;255m");
    }

    SECTION("0, an empty parameter and a missing one reset, and the rest follows")
    {
        CHECK(parsed("\\e[m") == style_t{ .reset = true });
        CHECK(parsed("\\e[0;32m") == style_t{ .reset = true, .fg = { .kind = ColorKind::Palette, .index = 2 } });
        CHECK(parsed("\\e[42;0m") == style_t{ .reset = true });
        CHECK(parsed("\\e[1;m") == style_t{ .reset = true });
        CHECK(parsed("\033[0m\033[1m") == with_attrs({ .reset = true }, { Attr::Bold }));
    }

    SECTION("Anything that isn't a color is an error")
    {
        for (const char* bad : { "\\e",
                                 "\033",
                                 "\\e[2J",
                                 "\\e[31",
                                 "\\e[1;999m",
                                 "\\e[21m",
                                 "\\e[26m",
                                 "\\e[38;5m",
                                 "\\e[38;2;1;2m",
                                 "\\e[38;5;256m",
                                 "\\e[1mx",
                                 "\\e[38:9:1m" })
        {
            INFO(bad);
            CHECK_FALSE(parse_escape(bad).ok());
        }
        CHECK(parse_escape("\\e").error_v() == "'\\e' is an incomplete escape");
        CHECK(parse_escape("\\e[2J").error_v() == "'\\e[2J' isn't a color escape like \\e[1;31m");
        CHECK(parse_escape("\\e[1;999m").error_v() == "'\\e[1;999m' has a parameter that isn't a color: 999");
    }

    SECTION("One escape out, in the order reset, attributes, foreground, background")
    {
        CHECK(style_to_ansi(parsed("\\e[31;1m")) == "\033[1;31m");
        CHECK(style_to_ansi(parsed("\\e[0;44;3;92m")) == "\033[0;3;92;44m");
        CHECK(style_to_ansi(parsed("\\e[38;5;7;48;2;1;2;3m")) == "\033[38;5;7;48;2;1;2;3m");
        CHECK(style_to_ansi(parsed("\\e[39;49m")) == "\033[39;49m");
        CHECK(style_to_ansi(style_t{ .reset = true }) == NOCOLOR);
        CHECK(style_to_ansi(style_t{}).empty());
    }
}

TEST_CASE("resolve_color_name() and resolve_color()", "[util][color]")
{
    const table_t values = {
        { "red", "\\e[1;31m" },   { "orange", "!#ff8000" }, { "alert", "u:red" },
        { "warning", "orange" },  { "loop-a", "loop-b" },   { "loop-b", "loop-a" },
        { "missing", "nowhere" }, { "bad", "#ff80zz" },     { "gui", "U(#ff0000)#00ff00" },
    };
    color_map_t   resolved;
    const color_t red{ .kind = ColorKind::Palette, .index = 1 };
    const color_t orange{ .kind = ColorKind::Rgb, .rgb = fmt::rgb(0xff8000) };

    SECTION("A value with modifiers and a hex color")
    {
        const Result<color_spec_t> r = resolve_color_name("orange", values, resolved);
        REQUIRE(r.ok());
        CHECK(std::get<style_t>(r.get()) == with_attrs({ .fg = orange }, { Attr::Bold }));
    }

    SECTION("Names are followed, adding their modifiers")
    {
        Result<color_spec_t> r = resolve_color_name("alert", values, resolved);
        REQUIRE(r.ok());
        CHECK(std::get<style_t>(r.get()) == with_attrs({ .fg = red }, { Attr::Bold, Attr::Underline }));

        r = resolve_color_name("warning", values, resolved);
        REQUIRE(r.ok());
        CHECK(std::get<style_t>(r.get()) == with_attrs({ .fg = orange }, { Attr::Bold }));

        // Every name on the way is resolved too
        CHECK(resolved.contains("red"));
        CHECK(resolved.contains("orange"));
    }

    SECTION("Cycles, unknown names, bad hex colors and the old GUI modifiers are errors")
    {
        for (const char* name : { "loop-a", "missing", "nothing", "bad", "gui" })
        {
            INFO(name);
            CHECK_FALSE(resolve_color_name(name, values, resolved).ok());
        }
        CHECK(resolve_color_name("gui", values, resolved).error_v() == "unknown modifier 'U'");
    }

    SECTION("resolve_color() reads a tag's value against the resolved table")
    {
        for (const auto& [name, _] : values)
            (void)resolve_color_name(name, values, resolved);

        Result<color_spec_t> r = resolve_color("i:alert", resolved);
        REQUIRE(r.ok());
        CHECK(std::get<style_t>(r.get()) == with_attrs({ .fg = red }, { Attr::Bold, Attr::Italic, Attr::Underline }));

        // b turns the foreground into the background
        r = resolve_color("b:red", resolved);
        REQUIRE(r.ok());
        CHECK(std::get<style_t>(r.get()) == with_attrs({ .bg = red }, { Attr::Bold }));

        r = resolve_color("0", resolved);
        REQUIRE(r.ok());
        CHECK(std::get<style_t>(r.get()) == style_t{ .reset = true });
        r = resolve_color("1", resolved);
        REQUIRE(r.ok());
        CHECK(std::get<style_t>(r.get()) == with_attrs({ .reset = true }, { Attr::Bold }));

        SECTION("autoN waits for the logo's colors, keeping its modifiers")
        {
            r = resolve_color("auto", resolved);
            REQUIRE(r.ok());
            CHECK(std::get<auto_color_t>(r.get()) == auto_color_t{ .n = 1 });

            r = resolve_color("bu:auto3", resolved);
            REQUIRE(r.ok());
            const auto_color_t& a = std::get<auto_color_t>(r.get());
            CHECK(a.n == 3);
            CHECK(a.mods.background);
            CHECK(a.mods.attrs.Has(Attr::Underline));
        }

        CHECK_FALSE(resolve_color("nowhere", resolved).ok());
        CHECK_FALSE(resolve_color("u:nowhere", resolved).ok());
        CHECK_FALSE(resolve_color("x:red", resolved).ok());
    }
}

TEST_CASE("expand_var()", "[util][paths]")
{
    const char* home_env = std::getenv("HOME");
    REQUIRE(home_env != nullptr);
    const std::string home = home_env;
    CHECK(expand_var("~/.config/customfetch") == home + "/.config/customfetch");
    CHECK(expand_var("$HOME/x/y") == home + "/x/y");
    CHECK(expand_var("$HOME") == home);
    CHECK(expand_var("no/vars/here") == "no/vars/here");
    CHECK(expand_var("").empty());

    SECTION("Variables anywhere, with or without braces")
    {
        CHECK(expand_var("${HOME}/x") == home + "/x");
        CHECK(expand_var("a:$HOME:b") == "a:" + home + ":b");
        CHECK(expand_var("${HOME}${HOME}") == home + home);
    }

    SECTION("'~' only alone or before a '/'")
    {
        CHECK(expand_var("~") == home);
        CHECK(expand_var("~user/x") == "~user/x");
        CHECK(expand_var("a/~/b") == "a/~/b");
    }

    SECTION("What isn't a variable is left as it is")
    {
        CHECK(expand_var("$") == "$");
        CHECK(expand_var("100$") == "100$");
        CHECK(expand_var("$1x") == "$1x");
        CHECK(expand_var("$<cpu>") == "$<cpu>");
        CHECK(expand_var("${HOME") == "${HOME");
        CHECK(expand_var("${}") == "${}");
    }

    SECTION("An unset variable is left as it is")
    {
        unsetenv("CUFETCH_TEST_UNSET_VAR");
        CHECK(expand_var("$CUFETCH_TEST_UNSET_VAR/x") == "$CUFETCH_TEST_UNSET_VAR/x");
        CHECK(expand_var("$CUFETCH_TEST_UNSET_VAR") == "$CUFETCH_TEST_UNSET_VAR");
        CHECK(expand_var("${CUFETCH_TEST_UNSET_VAR}x") == "${CUFETCH_TEST_UNSET_VAR}x");
    }

    SECTION("Without $HOME, '~' is the passwd entry's home")
    {
        const struct passwd* pw = getpwuid(getuid());
        REQUIRE(pw != nullptr);
        // Up to Android 10, getpwuid_r() overwrites the entry of getpwuid()
        const std::string pw_dir = pw->pw_dir;
        unsetenv("HOME");
        CHECK(expand_var("~/x") == pw_dir + "/x");
        setenv("HOME", home.c_str(), 1);
    }
}

TEST_CASE("get_config_dir() and get_cache_dir() follow XDG", "[util][paths]")
{
    const Result<fs::path>& config_dir = get_config_dir();
    REQUIRE(config_dir.ok());
    CHECK(config_dir.get() == test_temp_dir() / "xdg-config" / "customfetch");

    const Result<fs::path>& cache_dir = get_cache_dir();
    REQUIRE(cache_dir.ok());
    CHECK(cache_dir.get() == test_temp_dir() / "xdg-cache" / "customfetch");
}

TEST_CASE("XDG base dirs must be absolute, but needn't exist", "[util][paths]")
{
    const char* const config_home_env = std::getenv("XDG_CONFIG_HOME");
    const char* const home            = std::getenv("HOME");
    REQUIRE((config_home_env && home));
    const std::string config_home = config_home_env;

    setenv("XDG_CONFIG_HOME", "relative/dir", 1);
    Result<fs::path> dir = get_home_config_dir();
    REQUIRE(dir.ok());
    CHECK(dir.get() == fs::path(home) / ".config");

    setenv("XDG_CONFIG_HOME", "/cufetch-test/no/such/dir", 1);
    dir = get_home_config_dir();
    REQUIRE(dir.ok());
    CHECK(dir.get() == "/cufetch-test/no/such/dir");

    setenv("XDG_CONFIG_HOME", config_home.c_str(), 1);
}

TEST_CASE("which() and get_relative_path()", "[util][paths]")
{
    const std::string sh = which("sh");
    CHECK(sh != UNKNOWN);
    CHECK(sh.ends_with("/sh"));
    CHECK(which("customfetch-no-such-command") == UNKNOWN);

    write_file(test_temp_dir() / "data1" / "customfetch" / "file.txt", "");
    write_file(test_temp_dir() / "data2" / "customfetch" / "file.txt", "");
    const std::string dirs = (test_temp_dir() / "data1").string() + ':' + (test_temp_dir() / "data2").string();
    setenv("CUFETCH_TEST_DIRS", dirs.c_str(), 1);

    // The first directory that has it wins
    CHECK(get_relative_path("customfetch/file.txt", "CUFETCH_TEST_DIRS", S_IFREG) ==
          (test_temp_dir() / "data1" / "customfetch" / "file.txt").string());
    CHECK(get_relative_path("customfetch/none.txt", "CUFETCH_TEST_DIRS", S_IFREG) == UNKNOWN);
    CHECK(get_relative_path("customfetch/file.txt", "CUFETCH_TEST_UNSET_VAR", S_IFREG) == UNKNOWN);
    unsetenv("CUFETCH_TEST_DIRS");
}

TEST_CASE("read_exec()", "[util][exec]")
{
    Result<std::string> out = read_exec({ "echo", "hello" });
    REQUIRE(out.ok());
    CHECK(out.get() == "hello");

    SECTION("Only one trailing newline is dropped")
    {
        out = read_exec({ "printf", R"(a\nb\n\n)" });
        REQUIRE(out.ok());
        CHECK(out.get() == "a\nb\n");
    }

    SECTION("stderr instead of stdout")
    {
        out = read_exec({ "sh", "-c", "echo out; echo err >&2" }, true);
        REQUIRE(out.ok());
        CHECK(out.get() == "err");
    }

    SECTION("A failing command keeps its output, as dwm -v exits with 1")
    {
        out = read_exec({ "sh", "-c", "echo dwm-6.8 >&2; exit 1" }, true);
        REQUIRE(out.ok());
        CHECK(out.get() == "dwm-6.8");
    }

    SECTION("A failing command that prints nothing is an error")
    {
        CHECK_FALSE(read_exec({ "sh", "-c", "exit 3" }).ok());
        CHECK_FALSE(read_exec({ "cufetch-test-no-such-program" }).ok());
    }
}

TEST_CASE("read_version_exec() runs a program again only when its file changes", "[util][exec]")
{
    const std::string prog    = (test_temp_dir() / "versioned").string();
    const std::string runs    = (test_temp_dir() / "versioned-runs").string();
    const auto        install = [&](const std::string& version) {
        // Replaced as a package manager does, not written in place
        std::ofstream(prog + ".new") << "#!/bin/sh\necho run >> " << runs << "\necho " << version << " $1\n";
        std::filesystem::permissions(prog + ".new", std::filesystem::perms::owner_all);
        std::filesystem::rename(prog + ".new", prog);
    };
    const auto version = [&](const std::string& arg) {
        const Result<std::string>& out = read_version_exec({ prog, arg });
        return out.ok() ? out.get() : "failed";
    };
    const auto run_count = [&] { return std::filesystem::file_size(runs) / "run\n"_len; };

    install("1.0");
    CHECK(version("-v") == "1.0 -v");
    CHECK(version("-v") == "1.0 -v");
    CHECK(run_count() == 1);

    CHECK(version("--version") == "1.0 --version");
    CHECK(version("-v") == "1.0 -v");
    CHECK(run_count() == 2);

    install("1.0.1");
    CHECK(version("--version") == "1.0.1 --version");
    CHECK(run_count() == 3);

    CHECK_FALSE(read_version_exec({ "cufetch-test-no-such-program", "-v" }).ok());
}

// Android builds leave the table out
#if !CF_ANDROID
TEST_CASE("bs_pci_array()", "[util][pci]")
{
    CHECK(bs_pci_array("10de") == "NVIDIA Corporation");
    CHECK(bs_pci_array("0x10de", "0x1f82") == "TU117 [GeForce GTX 1650]");
    CHECK(bs_pci_array("1af4", "1050") == "Virtio 1.0 GPU");

    SECTION("The first and last vendor")
    {
        CHECK(bs_pci_array("0001") == "SafeNet (wrong ID)");
        CHECK(bs_pci_array("ffff") == "Illegal Vendor ID");
    }

    SECTION("An ID that is also a subdevice's gives the device")
    {
        CHECK(bs_pci_array("1002", "7340").starts_with("Navi 14 [Radeon RX 5500"));
        CHECK(bs_pci_array("1002", "68e0") == "Park [Mobility Radeon HD 5430/5450/5470]");
    }

    SECTION("An ID that isn't in the table, or isn't one")
    {
        CHECK(bs_pci_array("0002") == UNKNOWN);
        CHECK(bs_pci_array("10de", "0000") == UNKNOWN);
        CHECK(bs_pci_array("", "") == UNKNOWN);
        CHECK(bs_pci_array("10de", "1f82 ") == UNKNOWN);
        CHECK(bs_pci_array("nope") == UNKNOWN);
    }
}
#endif  // !CF_ANDROID

TEST_CASE("search_pci_ids()", "[util][pci]")
{
    const std::string first  = (test_temp_dir() / "first.ids").string();
    const std::string second = (test_temp_dir() / "second.ids").string();
    write_file(first, R"(10de  My Vendor
	1f82  TU117 [My GPU]
)");
    write_file(second, R"(#
#	List of PCI IDs

1002  Advanced Micro Devices, Inc. [AMD/ATI]
	6611  Oland [Radeon HD 8570]
		148c 7340  Radeon R7 340
# a comment
	7340  Navi 14 [Radeon RX 5500]
10de  NVIDIA Corporation
	1f82  TU117 [GeForce GTX 1650]
	2000  No brackets
C 03  Display controller
	00  VGA compatible controller)");

    const strings files{ "/nonexistent/pci.ids", test_temp_dir().string(), first, second };
    CHECK(search_pci_ids({ second }, "0x10de", "0x1f82") == "TU117 [GeForce GTX 1650]");
    CHECK(search_pci_ids({ second }, "10de", "2000") == "No brackets");
    CHECK(search_pci_ids({ second }, "1002") == "Advanced Micro Devices, Inc. [AMD/ATI]");

    SECTION("The first file that has the ID is used")
    {
        CHECK(search_pci_ids(files, "10de", "1f82") == "TU117 [My GPU]");
        CHECK(search_pci_ids(files, "10de") == "My Vendor");
        CHECK(search_pci_ids(files, "10de", "2000") == "No brackets");
    }

    SECTION("An ID that is also a subdevice's gives the device")
    {
        CHECK(search_pci_ids(files, "1002", "7340") == "Navi 14 [Radeon RX 5500]");
    }

    SECTION("An ID that isn't there, or is another vendor's")
    {
        CHECK_FALSE(search_pci_ids(files, "1002", "1f82"));
        CHECK_FALSE(search_pci_ids(files, "10de", "0000"));
        CHECK_FALSE(search_pci_ids(files, "148c"));
        CHECK_FALSE(search_pci_ids(files, "10de", "nope"));
        CHECK_FALSE(search_pci_ids({}, "10de", "1f82"));
    }
}

TEST_CASE("search_amdgpu_ids()", "[util][pci]")
{
    const std::string file = (test_temp_dir() / "amdgpu.ids").string();
    write_file(file, R"(# List of AMDGPU IDs

1.0.0
6809,	00,	ATI FirePro W5000
7340,	C1,	AMD Radeon RX 5500M
7340,	C5,	AMD Radeon RX 5500 XT
7481,   C7,     AMD Steam Machine
)");

    const strings files{ "/nonexistent/amdgpu.ids", file };
    CHECK(search_amdgpu_ids(files, "0x7340", "0xc5") == "AMD Radeon RX 5500 XT");
    CHECK(search_amdgpu_ids(files, "7340", "c1") == "AMD Radeon RX 5500M");
    CHECK(search_amdgpu_ids(files, "6809", "00") == "ATI FirePro W5000");
    CHECK(search_amdgpu_ids(files, "7481", "c7") == "AMD Steam Machine");
    CHECK_FALSE(search_amdgpu_ids(files, "7340", "ff"));
    CHECK_FALSE(search_amdgpu_ids(files, "1f82", "c5"));
    CHECK_FALSE(search_amdgpu_ids(files, "7340", UNKNOWN));
}

TEST_CASE("get_file_value()", "[util][files]")
{
    CHECK(get_file_value("NAME=\"Arch Linux\"", "NAME="_len) == "Arch Linux");
    CHECK(get_file_value("gtk-theme-name='Adwaita'", "gtk-theme-name="_len) == "Adwaita");
    CHECK(get_file_value("Xcursor.size: 24", "Xcursor.size:"_len) == " 24");
    CHECK(get_file_value("KEY=", "KEY="_len).empty());
}

TEST_CASE("Dotenv parses key=value files", "[util][dotenv]")
{
    Dotenv env;
    for (const char* line : { "# comment",
                              "",
                              "[Settings]",
                              "PLAIN=value",
                              "  SPACED  =  spaced value  ",
                              R"(DOUBLE="a \"b\"\tc")",
                              "SINGLE='$PLAIN kept'",
                              "SPACED_QUOTES = \"quoted\"",
                              "EXPANDED=${PLAIN}/x",
                              "TRAILING=value # comment",
                              "HASH=\"a # b\"",
                              "EMPTY=",
                              "PLAIN=second" })
        env.parse_line(line);

    const auto& data = env.data();
    CHECK(data.size() == 9);
    CHECK(data.at("PLAIN") == "second");  // the last one wins
    CHECK(data.at("SPACED") == "spaced value");
    CHECK(data.at("DOUBLE") == "a \"b\"\tc");
    CHECK(data.at("SINGLE") == "$PLAIN kept");
    CHECK(data.at("SPACED_QUOTES") == "quoted");
    CHECK(data.at("EXPANDED") == "value/x");
    CHECK(data.at("TRAILING") == "value");
    CHECK(data.at("HASH") == "a # b");
    CHECK(data.at("EMPTY").empty());

    SECTION("An ini file has only whole-line comments and no variables")
    {
        write_file(test_temp_dir() / "settings.ini",
                   "[Settings]\n# gtk-theme-name=Old\n  # indented\ngtk-theme-name = Arc # Dark\n"
                   "gtk-icon-theme-name=$HOME\ngtk-font-name=Sans 10\ngtk-font-name=Sans 11\n");
        Dotenv file;
        REQUIRE(file.load((test_temp_dir() / "settings.ini").string(), true));
        CHECK(file.data().size() == 3);
        CHECK(file.get("gtk-theme-name") == "Arc # Dark");
        CHECK(file.get("gtk-icon-theme-name") == "$HOME");
        CHECK(file.get("gtk-font-name") == "Sans 11");
    }

    SECTION("load() reads a whole file, without a trailing newline too")
    {
        write_file(test_temp_dir() / "dotenv.env", "A=1\r\nB=\"two\"\nC=3");
        Dotenv file;
        REQUIRE(file.load((test_temp_dir() / "dotenv.env").string()));
        CHECK(file.get("A") == "1");
        CHECK(file.get("B") == "two");
        CHECK(file.get("C") == "3");
        CHECK_FALSE(file.load((test_temp_dir() / "no-such.env").string()));
    }

    SECTION("load() reads files bigger than its buffer")
    {
        std::string content;
        for (int i = 0; i < 1000; ++i)
            content += fmt::format("KEY_{}=value_{}\n", i, i);
        REQUIRE(content.size() > 3 * 4096);
        write_file(test_temp_dir() / "big.env", content);

        Dotenv file;
        REQUIRE(file.load((test_temp_dir() / "big.env").string()));
        CHECK(file.data().size() == 1000);
        CHECK(file.get("KEY_999") == "value_999");
    }
}
