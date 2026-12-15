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
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

#include "common.hpp"
#include "dotenv.hpp"
#include "fmt/color.h"
#include "util/color.hpp"
#include "util/exec.hpp"
#include "util/files.hpp"
#include "util/paths.hpp"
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

TEST_CASE("shorten_vendor_name()", "[util]")
{
    CHECK(shorten_vendor_name("Advanced Micro Devices, Inc. [AMD/ATI]") == "AMD");
    CHECK(shorten_vendor_name("AuthenticAMD") == "AMD");
    CHECK(shorten_vendor_name("NVIDIA Corporation") == "NVIDIA");
    CHECK(shorten_vendor_name("Intel Corporation") == "Intel");
    CHECK(shorten_vendor_name("GenuineIntel") == "GenuineIntel");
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

TEST_CASE("hex_to_rgb(), hex_to_col() and rgb_to_col()", "[util][color]")
{
    std::optional<fmt::rgb> rgb = hex_to_rgb("#ff8000");
    REQUIRE(rgb);
    CHECK((rgb->r == 0xff && rgb->g == 0x80 && rgb->b == 0x00));
    CHECK(rgb_to_col(*rgb) == "#ff8000");

    rgb = hex_to_rgb("#FFAA00");
    REQUIRE(rgb);
    CHECK(rgb_to_col(*rgb) == "#ffaa00");

    CHECK(hex_to_col("#123456") == 0x123456u);

    SECTION("Invalid colors are rejected")
    {
        for (const char* hex :
             { "", "#", "ff8000", "#ff800", "#ff80000", "#gg0000", "#0x1234", "#+12345", "#-12345", "# 12345" })
        {
            INFO("'" << hex << "'");
            CHECK_FALSE(hex_to_rgb(hex));
            CHECK_FALSE(hex_to_col(hex));
        }
    }
}

TEST_CASE("valid_palette_name()", "[util][color]")
{
    CHECK(valid_palette_name("red"));
    CHECK(valid_palette_name("my-color_2"));
    CHECK_FALSE(valid_palette_name(""));
    CHECK_FALSE(valid_palette_name("my color"));
    CHECK_FALSE(valid_palette_name("a.b"));
    CHECK_FALSE(valid_palette_name("$red"));
}

TEST_CASE("resolve_color_name() and resolve_color()", "[util][color]")
{
    const table_t values = {
        { "red", "\\e[1;31m" }, { "orange", "!#ff8000" }, { "alert", "u:red" },     { "warning", "orange" },
        { "loop-a", "loop-b" }, { "loop-b", "loop-a" },   { "missing", "nowhere" },
    };
    color_map_t resolved;

    SECTION("A value with modifiers and a hex color")
    {
        const Result<color_spec_t> r = resolve_color_name("orange", values, resolved);
        REQUIRE(r.ok());
        CHECK(r.get().mods == "!");
        CHECK(r.get().color == "#ff8000");
    }

    SECTION("Names are followed, and a name's modifiers come first")
    {
        Result<color_spec_t> r = resolve_color_name("alert", values, resolved);
        REQUIRE(r.ok());
        CHECK(r.get().mods == "u");
        CHECK(r.get().color == "\\e[1;31m");

        r = resolve_color_name("warning", values, resolved);
        REQUIRE(r.ok());
        CHECK(r.get().mods == "!");
        CHECK(r.get().color == "#ff8000");

        // Every name on the way is resolved too
        CHECK(resolved.contains("red"));
        CHECK(resolved.contains("orange"));
    }

    SECTION("Cycles and unknown names are errors")
    {
        CHECK_FALSE(resolve_color_name("loop-a", values, resolved).ok());
        CHECK_FALSE(resolve_color_name("missing", values, resolved).ok());
        CHECK_FALSE(resolve_color_name("nothing", values, resolved).ok());
    }

    SECTION("resolve_color() reads a tag's value against the resolved table")
    {
        for (const auto& [name, _] : values)
            (void)resolve_color_name(name, values, resolved);

        Result<color_spec_t> r = resolve_color("bi:alert", resolved);
        REQUIRE(r.ok());
        CHECK(r.get().mods == "biu");
        CHECK(r.get().color == "\\e[1;31m");

        // GUI modifiers take hex arguments, so the color is the last '#'
        r = resolve_color("U(#ff0000)#00ff00", resolved);
        REQUIRE(r.ok());
        CHECK(r.get().mods == "U(#ff0000)");
        CHECK(r.get().color == "#00ff00");

        for (const char* plain : { "0", "1", "auto", "auto3", "\\e[0;32m", "\033[0;32m" })
        {
            INFO(plain);
            r = resolve_color(plain, resolved);
            REQUIRE(r.ok());
            CHECK(r.get().mods.empty());
            CHECK(r.get().color == plain);
        }

        CHECK_FALSE(resolve_color("nowhere", resolved).ok());
        CHECK_FALSE(resolve_color("u:nowhere", resolved).ok());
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
        unsetenv("HOME");
        CHECK(expand_var("~/x") == std::string(pw->pw_dir) + "/x");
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
    const std::string config_home = std::getenv("XDG_CONFIG_HOME");
    const std::string home        = std::getenv("HOME");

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
        out = read_exec({ "printf", "a\\nb\\n\\n" });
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
                              "DOUBLE=\"a \\\"b\\\"\\tc\"",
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
    CHECK(data.at("PLAIN") == "value");  // the first one wins
    CHECK(data.at("SPACED") == "spaced value");
    CHECK(data.at("DOUBLE") == "a \"b\"\tc");
    CHECK(data.at("SINGLE") == "$PLAIN kept");
    CHECK(data.at("SPACED_QUOTES") == "quoted");
    CHECK(data.at("EXPANDED") == "value/x");
    CHECK(data.at("TRAILING") == "value");
    CHECK(data.at("HASH") == "a # b");
    CHECK(data.at("EMPTY").empty());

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
