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

#include "config.hpp"

#include <catch2/catch_amalgamated.hpp>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "common.hpp"
#include "fmt/format.h"

namespace fs = std::filesystem;

using strings = std::vector<std::string>;

// A Config loaded from `content`, in a folder of its own
static Config load_config(const std::string& name, const std::string& content)
{
    const fs::path dir = test_temp_dir() / "configs" / name;
    write_file(dir / "config.toml", content);
    Config config(dir / "config.toml", dir);
    REQUIRE(config.LoadConfigFile(config.GetConfigPath()).ok());
    return config;
}

TEST_CASE("The generated config loads with its defaults", "[config]")
{
    const Config& c = *g_config;
    CHECK(fs::exists(c.GetConfigPath()));
    CHECK(c.GetConfigPath() == test_temp_dir() / "config" / "config.toml");

    REQUIRE_FALSE(c.layout.empty());
    CHECK(c.layout.front() == "$<title>");
    CHECK(c.percentage_colors == strings{ "green", "yellow", "red" });
    CHECK(c.source_path == "os");
    CHECK(c.sep_reset == ":");
    CHECK_FALSE(c.sep_reset_after);
    CHECK(c.title_sep == "-");
    CHECK(c.offset == 5);
    CHECK_FALSE(c.offset_perc);
    CHECK(c.logo_position == "left");
    CHECK(c.logo_padding_left == 0);
    CHECK(c.logo_padding_top == 0);
    CHECK(c.layout_padding_top == 0);
    CHECK_FALSE(c.wrap_lines);
    CHECK(c.uptime_d_fmt == " days");
    CHECK(c.uptime_s_fmt == " secs");

    SECTION("[colors] is resolved, with names pointing at names")
    {
        REQUIRE(c.colors.contains("red"));
        CHECK(c.colors.at("red").color == "\033[1;31m");
        REQUIRE(c.colors.contains("purple"));
        CHECK(c.colors.at("purple").color == "\033[1;35m");
    }
}

TEST_CASE("Options from the file", "[config]")
{
    const Config c = load_config("options", R"([config]
layout = ["a", "b"]
sep-reset = "->"
sep-reset-after = true
title-sep = "="
offset = "20%"
logo-padding-left = 3
logo-position = "top"
percentage-colors = ["blue", "cyan", "magenta"]

[os.uptime]
days = "d"
)");
    CHECK(c.layout == strings{ "a", "b" });
    CHECK(c.sep_reset == "->");
    CHECK(c.sep_reset_after);
    CHECK(c.title_sep == "=");
    CHECK(c.offset_perc == 20.0f);
    CHECK(c.logo_padding_left == 3);
    CHECK(c.logo_position == "top");
    CHECK(c.percentage_colors == strings{ "blue", "cyan", "magenta" });
    CHECK(c.uptime_d_fmt == "d");
    CHECK(c.uptime_h_fmt == " hours");

    SECTION("percentage-colors with fewer than 3 colors falls back to the default")
    {
        const Config short_colors = load_config("short-colors", "[config]\npercentage-colors = [\"blue\"]\n");
        CHECK(short_colors.percentage_colors == strings{ "green", "yellow", "red" });
    }
}

TEST_CASE("[colors]", "[config][color]")
{
    const Config c = load_config("colors", R"([colors]
orange  = "!#ff8000"
warning = "u:orange"
red     = "#ff0000"
loop-a  = "loop-b"
loop-b  = "loop-a"
lost    = "nowhere"
number  = 3
auto2   = "#00ff00"
)");

    REQUIRE(c.colors.contains("warning"));
    CHECK(c.colors.at("warning").mods == "u!");
    CHECK(c.colors.at("warning").color == "#ff8000");

    // The built-in ones can be replaced
    CHECK(c.colors.at("red").color == "#ff0000");
    CHECK(c.colors.at("green").color == "\033[1;32m");

    SECTION("Cycles, unknown names, values that aren't strings and reserved names are skipped")
    {
        CHECK_FALSE(c.colors.contains("loop-a"));
        CHECK_FALSE(c.colors.contains("loop-b"));
        CHECK_FALSE(c.colors.contains("lost"));
        CHECK_FALSE(c.colors.contains("number"));
        CHECK_FALSE(c.colors.contains("auto2"));
    }
}

TEST_CASE("--override", "[config]")
{
    const fs::path dir = test_temp_dir() / "configs" / "override";
    write_file(dir / "config.toml", "[config]\nsep-reset = \":\"\ntitle-sep = \"-\"\n");
    Config c(dir / "config.toml", dir);

    REQUIRE(c.OverrideOption(R"(sep-reset="|")").ok());
    REQUIRE(c.OverrideOption("config.title-sep='~'").ok());
    REQUIRE(c.OverrideOption("wrap-lines=true").ok());
    REQUIRE(c.OverrideOption("logo-padding-top=4").ok());
    REQUIRE(c.OverrideOption(R"(layout=["x", "y"])").ok());
    REQUIRE(c.OverrideOption(R"(colors.red="#123456")").ok());
    REQUIRE(c.LoadConfigFile(c.GetConfigPath()).ok());

    CHECK(c.sep_reset == "|");
    CHECK(c.title_sep == "~");
    CHECK(c.wrap_lines);
    CHECK(c.logo_padding_top == 4);
    CHECK(c.layout == strings{ "x", "y" });
    CHECK(c.colors.at("red").color == "#123456");
}

TEST_CASE("A malformed --override is an error", "[config]")
{
    const fs::path dir = test_temp_dir() / "configs" / "override-bad";
    write_file(dir / "config.toml", "");
    Config c(dir / "config.toml", dir);

    for (const char* opt : { "foo", "foo=bar=baz", "layout=[1, 2", "layout=[1, 2]" })
    {
        INFO(opt);
        const Result<>& res = c.OverrideOption(opt);
        CHECK_FALSE(res.ok());
        CHECK_FALSE(res.error_v().empty());
    }
}

TEST_CASE("offset", "[config]")
{
    SECTION("A number of spaces, as a TOML integer or string")
    {
        CHECK(load_config("offset-int", "[config]\noffset = 12\n").offset == 12);
        CHECK(load_config("offset-str", "[config]\noffset = \"12\"\n").offset == 12);
    }

    SECTION("A percentage of the terminal width")
    {
        const Config c = load_config("offset-perc", "[config]\noffset = \"12.5%\"\n");
        CHECK(c.offset_perc == 12.5f);
    }

    SECTION("Anything else is an error")
    {
        for (const char* value :
             { "-3", "70000", "\"\"", "\"5x\"", "\"70000\"", "\"%\"", "\"x%\"", "\"-1%\"", "\"150%\"" })
        {
            INFO(value);
            const fs::path dir = test_temp_dir() / "configs" / "offset-bad";
            write_file(dir / "config.toml", fmt::format("[config]\noffset = {}\n", value));
            Config          c(dir / "config.toml", dir);
            const Result<>& res = c.LoadConfigFile(c.GetConfigPath());
            REQUIRE_FALSE(res.ok());
            CHECK(res.error_v().starts_with("offset: "));
        }
    }
}

TEST_CASE("A config file that doesn't parse is an error", "[config]")
{
    const fs::path dir = test_temp_dir() / "configs" / "broken";
    write_file(dir / "config.toml", "[config\n");
    Config c(dir / "config.toml", dir);

    const Result<>& res = c.LoadConfigFile(c.GetConfigPath());
    REQUIRE_FALSE(res.ok());
    CHECK(res.error_v().starts_with("Parsing config file"));
}

TEST_CASE("NO_COLOR disables colors", "[config][color]")
{
    setenv("NO_COLOR", "1", 1);
    const Config with = load_config("no-color", "");
    unsetenv("NO_COLOR");
    CHECK(with.args_disable_colors);

    setenv("NO_COLOR", "", 1);
    const Config empty = load_config("no-color-empty", "");
    unsetenv("NO_COLOR");
    CHECK_FALSE(empty.args_disable_colors);
}
