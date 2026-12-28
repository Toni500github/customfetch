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
#include <fstream>
#include <iterator>
#include <string>
#include <variant>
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

// The escape a resolved [colors] entry writes
static std::string ansi(const Config& c, const std::string& name)
{
    REQUIRE(c.colors.contains(name));
    return style_to_ansi(std::get<style_t>(c.colors.at(name)));
}

// The error of loading `content`, with `overrides` applied
static std::string load_error(const std::string& content, const std::vector<std::string>& overrides = {})
{
    const fs::path dir = test_temp_dir() / "configs" / "bad";
    write_file(dir / "config.toml", content);
    Config config(dir / "config.toml", dir);
    for (const std::string& opt : overrides)
        REQUIRE(config.OverrideOption(opt).ok());
    const Result<>& res = config.LoadConfigFile(config.GetConfigPath());
    REQUIRE_FALSE(res.ok());
    return res.error_v();
}

// The config `c` generates, written to `name` in a folder of its own
static std::string generated(Config& c, const std::string& name)
{
    const fs::path file = test_temp_dir() / "generated" / name;
    fs::create_directories(file.parent_path());
    fs::remove(file);
    const Result<bool>& written = c.GenerateConfig(file);
    REQUIRE(written.ok());
    REQUIRE(written.get());
    std::ifstream in(file);
    return { std::istreambuf_iterator<char>(in), {} };
}

TEST_CASE("The generated config loads with its defaults", "[config]")
{
    Config& c = *g_config;
    CHECK(fs::exists(c.GetConfigPath()));
    CHECK(c.GetConfigPath() == test_temp_dir() / "config" / "config.toml");
    CHECK(c.auto_disks_types.SetNames() == strings{ "regular", "external", "read-only" });
    CHECK(c.display_distro);

    const fs::path dir = test_temp_dir() / "configs" / "unloaded";
    write_file(dir / "config.toml", "");
    Config unloaded(dir / "config.toml", dir);
    CHECK(generated(c, "loaded.toml") == generated(unloaded, "unloaded.toml"));

    SECTION("[colors] is resolved, with names pointing at names")
    {
        CHECK(ansi(c, "red") == "\033[1;31m");
        CHECK(ansi(c, "purple") == "\033[1;35m");
    }

    SECTION("data-dir is left to $XDG_DATA_DIRS")
    {
        CHECK_FALSE(c.GetTbl().at_path("config.data-dir"));
    }
}

TEST_CASE("Without a config file the options keep their defaults", "[config]")
{
    const fs::path dir = test_temp_dir() / "configs" / "missing";
    Config         c(dir / "config.toml", dir);
    CHECK(c.LoadConfigFile(c.GetConfigPath()).ok());
    CHECK(generated(c, "missing.toml") == generated(*g_config, "existing.toml"));
}

TEST_CASE("Every option survives generating and loading the config", "[config]")
{
    const fs::path dir = test_temp_dir() / "configs" / "round-trip";
    write_file(dir / "config.toml", "");
    write_file(dir / "pic.png", "");
    Config c(dir / "config.toml", dir);
    c.layout              = { "a \"quoted\" ${red}line", "\\e[1m" };
    c.ascii_logo          = "";
    c.image_logo          = (dir / "pic.png").string();
    c.image_backend       = ImageBackend::Viu;
    c.ascii_logo_variant  = "small";
    c.logo_position       = LogoPosition::Bottom;
    c.offset_perc         = 12.5f;
    c.logo_padding_left   = 1;
    c.logo_padding_top    = 2;
    c.layout_padding_top  = 3;
    c.wrap_lines          = true;
    c.async               = false;
    c.byte_units          = ByteBase::Decimal;
    c.decimals            = 0;
    c.percentage_decimals = 1;
    c.percentage_colors   = { "cyan", "blue", "magenta" };
    c.colors_table.emplace_back("orange", "!#ff8000");
    c.auto_disks_fmt   = "%1 $HOME";
    c.auto_disks_types = {};
    c.auto_disks_types.Set(DiskType::Hidden);
    c.auto_disks_show_dupl    = true;
    c.uptime_days             = { "d", "ds" };
    c.uptime_secs             = { "s", "ss" };
    c.uptime_sep              = " ";
    c.pkgs_managers           = { "apk" };
    c.pacman_dirs             = { "/p" };
    c.dpkg_files              = { "/d" };
    c.flatpak_dirs            = { "/f" };
    c.apk_files               = { "/a" };
    c.pci_ids_files           = { "/pci" };
    c.amdgpu_ids_files        = {};
    const std::string written = generated(c, "round-trip.toml");

    const fs::path dir2 = test_temp_dir() / "configs" / "round-trip-load";
    write_file(dir2 / "config.toml", written);
    Config loaded(dir2 / "config.toml", dir2);
    REQUIRE(loaded.LoadConfigFile(loaded.GetConfigPath()).ok());
    CHECK(generated(loaded, "round-trip-load.toml") == written);
}

TEST_CASE("Options from the file", "[config]")
{
    const Config c = load_config("options", R"([config]
layout = ["a", "b"]
offset = "20%"
logo-padding-left = 3
logo-position = "top"
image-backend = "kitty"
byte-units = "si"
percentage-colors = ["blue", "cyan", "magenta"]

[os.uptime]
days = ["d", "ds"]
)");
    CHECK(c.layout == strings{ "a", "b" });
    CHECK(c.offset_perc == 20.0f);
    CHECK(c.logo_padding_left == 3);
    CHECK(c.logo_position == LogoPosition::Top);
    CHECK(c.image_backend == ImageBackend::Kitty);
    CHECK(c.byte_units == ByteBase::Decimal);
    CHECK(c.percentage_colors == strings{ "blue", "cyan", "magenta" });
    CHECK(c.uptime_days == std::array<std::string, 2>{ "d", "ds" });
    CHECK(c.uptime_hours == std::array<std::string, 2>{ " hour", " hours" });

    SECTION("An uptime unit is a singular and a plural")
    {
        CHECK(load_error("[os.uptime]\nmins = [\"m\"]\n") ==
              "os.uptime.mins: must be 2 strings, the singular then the plural");
    }
}

TEST_CASE("[colors]", "[config][color]")
{
    const Config c = load_config("colors", R"([colors]
bad-hex = "#ff80zz"
orange  = "!#ff8000"
warning = "u:orange"
red     = "#ff0000"
loop-a  = "loop-b"
loop-b  = "loop-a"
lost    = "nowhere"
clear   = "\e[2J"
gui     = "U(#ff0000)#00ff00"
number  = 3
auto2   = "#00ff00"
)");

    CHECK(ansi(c, "warning") == "\033[1;4;38;2;255;128;0m");

    // The built-in ones can be replaced
    CHECK(ansi(c, "red") == "\033[38;2;255;0;0m");
    CHECK(ansi(c, "green") == "\033[1;32m");

    SECTION(
        "Cycles, unknown names, bad hex colors, escapes that aren't colors, the old GUI modifiers, values "
        "that aren't strings and reserved names are skipped")
    {
        CHECK_FALSE(c.colors.contains("clear"));
        CHECK_FALSE(c.colors.contains("gui"));
        CHECK_FALSE(c.colors.contains("loop-a"));
        CHECK_FALSE(c.colors.contains("loop-b"));
        CHECK_FALSE(c.colors.contains("lost"));
        CHECK_FALSE(c.colors.contains("number"));
        CHECK_FALSE(c.colors.contains("auto2"));
        CHECK_FALSE(c.colors.contains("bad-hex"));
    }

    SECTION("A name can be any TOML key, in quotes or not")
    {
        Config       named = load_config("color-names", R"([colors]
rosé = "#ebbcba"
"my color" = "u:rosé"
"a.b" = "my color"
)");
        const Config again = load_config("color-names-again", generated(named, "color-names.toml"));
        CHECK(ansi(named, "a.b") == "\033[4;38;2;235;188;186m");
        CHECK(ansi(again, "a.b") == "\033[4;38;2;235;188;186m");
    }
}

TEST_CASE("--override", "[config]")
{
    const fs::path dir = test_temp_dir() / "configs" / "override";
    write_file(dir / "config.toml", "[config]\nascii-logo-variant = \"old\"\nlogo-position = \"left\"\n");
    Config c(dir / "config.toml", dir);

    REQUIRE(c.OverrideOption(R"(ascii-logo-variant="small")").ok());
    REQUIRE(c.OverrideOption("config.logo-position='top'").ok());
    REQUIRE(c.OverrideOption("wrap-lines=true").ok());
    REQUIRE(c.OverrideOption("logo-padding-top=4").ok());
    REQUIRE(c.OverrideOption(R"(layout=["x", "y"])").ok());
    REQUIRE(c.OverrideOption(R"(colors.red="#123456")").ok());
    REQUIRE(c.LoadConfigFile(c.GetConfigPath()).ok());

    CHECK(c.ascii_logo_variant == "small");
    CHECK(c.logo_position == LogoPosition::Top);
    CHECK(c.wrap_lines);
    CHECK(c.logo_padding_top == 4);
    CHECK(c.layout == strings{ "x", "y" });
    CHECK(ansi(c, "red") == "\033[38;2;18;52;86m");
}

TEST_CASE("An --override without quotes is read as the option's type", "[config]")
{
    const fs::path dir = test_temp_dir() / "configs" / "override-raw";
    write_file(dir / "config.toml", "");
    Config c(dir / "config.toml", dir);

    REQUIRE(c.OverrideOption("logo-position=top").ok());
    REQUIRE(c.OverrideOption("ascii-logo-variant=1").ok());
    REQUIRE(c.OverrideOption("wrap-lines=true").ok());
    REQUIRE(c.OverrideOption("logo-padding-left=2").ok());
    REQUIRE(c.OverrideOption("auto.disk.fmt=Disk(%1): %6").ok());
    REQUIRE(c.OverrideOption("colors.magenta=#FF00FF").ok());
    REQUIRE(c.OverrideOption("colors.plain=0").ok());
    REQUIRE(c.LoadConfigFile(c.GetConfigPath()).ok());

    CHECK(c.logo_position == LogoPosition::Top);
    CHECK(c.ascii_logo_variant == "1");
    CHECK(c.wrap_lines);
    CHECK(c.logo_padding_left == 2);
    CHECK(c.auto_disks_fmt == "Disk(%1): %6");
    CHECK(ansi(c, "magenta") == "\033[38;2;255;0;255m");
    CHECK(ansi(c, "plain") == NOCOLOR);

    SECTION("Text the option's type can't take is an error")
    {
        CHECK(load_error("", { "wrap-lines=yes" }) == "wrap-lines: must be true or false");
        CHECK(load_error("", { "logo-padding-top=x" }) == "logo-padding-top: must be a whole number from 0 to 65535");
        CHECK(load_error("", { "layout=x" }) == "layout: must be an array of strings");
    }
}

TEST_CASE("A malformed --override is an error", "[config]")
{
    const fs::path dir = test_temp_dir() / "configs" / "override-bad";
    write_file(dir / "config.toml", "");
    Config c(dir / "config.toml", dir);

    for (const char* opt : { "foo", "layout=[1, 2", "layout=[1, 2]" })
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

TEST_CASE("Every invalid option is reported, then the layout's malformed tags", "[config]")
{
    CHECK(load_error(R"([config]
wrap-lines = 3
byte-units = "x"
offset = "x%"
layout = ["ok", "a $%1 2%", "$<os.name"]
[os.pkgs]
pkg-managers = ["x", "pacman", "y"]
)") == R"(wrap-lines: must be true or false
byte-units: 'x' isn't "iec" or "si"
offset: 'x%' isn't a percentage from 0 to 100 like "20%"
os.pkgs.pkg-managers: 'x' isn't "pacman", "dpkg", "flatpak" or "apk"
os.pkgs.pkg-managers: 'y' isn't "pacman", "dpkg", "flatpak" or "apk"
layout line 2, at 2: $%...% needs 2 numbers separated by ',' in 'a $%1 2%'
layout line 3, at 0: missing '>' in '$<os.name')");
}

TEST_CASE("-l and --list-logos work with an invalid option, not with a file that doesn't parse", "[config]")
{
    const fs::path dir = test_temp_dir() / "configs" / "lists";
    for (bool Config::* const list : { &Config::args_list_modules, &Config::args_list_logos })
    {
        write_file(dir / "config.toml", "[config]\nascii-logo = \"nope\"\ndata-dir = \"/x\"\n");
        Config c(dir / "config.toml", dir);
        c.*list = true;
        CHECK(c.LoadConfigFile(c.GetConfigPath()).ok());
        CHECK(c.data_dir == "/x");

        write_file(dir / "config.toml", "[config\n");
        CHECK_FALSE(c.LoadConfigFile(c.GetConfigPath()).ok());
    }
}

TEST_CASE("An option of the wrong type is an error", "[config]")
{
    CHECK(load_error("[config]\nwrap-lines = \"yes\"\n") == "wrap-lines: must be true or false");
    CHECK(load_error("[config]\nascii-logo-variant = 1\n") == "ascii-logo-variant: must be a string");
    CHECK(load_error("[config]\nlayout = \"$<os>\"\n") == "layout: must be an array of strings");
    CHECK(load_error("[config]\nlayout = [\"a\", 1]\n") == "layout: must be an array of strings");
    CHECK(load_error("[config]\noffset = true\n").starts_with("offset: "));
    CHECK(load_error("[os.uptime]\ndays = false\n") == "os.uptime.days: must be an array of strings");
    CHECK(load_error("[auto.disk]\nshow-duplicated = \"no\"\n") == "auto.disk.show-duplicated: must be true or false");
    CHECK(load_error("[auto.disk]\nfmt = []\n") == "auto.disk.fmt: must be a string");

    SECTION("From --override too")
    {
        CHECK(load_error("", { "wrap-lines=1" }) == "wrap-lines: must be true or false");
        CHECK(load_error("", { "logo-padding-top='3'" }) == "logo-padding-top: must be a whole number from 0 to 65535");
    }
}

TEST_CASE("Paddings are whole numbers from 0 to 65535", "[config]")
{
    CHECK(load_config("padding-max", "[config]\nlogo-padding-left = 65535\n").logo_padding_left == 65535);
    for (const char* value : { "-1", "65536", "1.5", "\"3\"" })
    {
        INFO(value);
        CHECK(load_error(fmt::format("[config]\nlayout-padding-top = {}\n", value)) ==
              "layout-padding-top: must be a whole number from 0 to 65535");
    }
}

TEST_CASE("Decimals are whole numbers from 0 to 10", "[config]")
{
    const Config c = load_config("decimals", "[config]\ndecimals = 0\npercentage-decimals = 10\n");
    CHECK(c.decimals == 0);
    CHECK(c.percentage_decimals == 10);
    for (const char* value : { "-1", "11", "70000", "1.5", "\"2\"" })
    {
        INFO(value);
        CHECK(load_error(fmt::format("[config]\ndecimals = {}\n", value)) ==
              "decimals: must be a whole number from 0 to 10");
    }
    CHECK(load_error("", { "percentage-decimals=11" }) == "percentage-decimals: must be a whole number from 0 to 10");
}

TEST_CASE("Options with a fixed set of values", "[config]")
{
    CHECK(load_config("bottom", "[config]\nlogo-position = \"bottom\"\n").logo_position == LogoPosition::Bottom);
    CHECK(load_error("[config]\nimage-backend = \"foo\"\n") == R"(image-backend: 'foo' isn't "", "kitty" or "viu")");
    CHECK(load_error("[config]\nbyte-units = \"metric\"\n") == R"(byte-units: 'metric' isn't "iec" or "si")");
    CHECK(load_error("[config]\nlogo-position = \"right\"\n").starts_with("logo-position: 'right' isn't"));

    CHECK(load_config("pkgs", "[os.pkgs]\npkg-managers = [\"apk\", \"dpkg\"]\n").pkgs_managers ==
          strings{ "apk", "dpkg" });
    CHECK(load_error("[os.pkgs]\npkg-managers = [\"pacman\", \"rpm\"]\n")
              .starts_with("os.pkgs.pkg-managers: 'rpm' isn't"));

    CHECK(load_config("disk-types", "[auto.disk]\ndisplay-types = [\"hidden\", \"regular\"]\n")
              .auto_disks_types.SetNames() == strings{ "regular", "hidden" });
    CHECK(load_error("[auto.disk]\ndisplay-types = [\"usb\"]\n").starts_with("auto.disk.display-types: 'usb' isn't"));
    CHECK(load_error("[auto.disk]\ndisplay-types = [\"removable\"]\n").starts_with("auto.disk.display-types: "));
}

TEST_CASE("auto.disk.fmt keeps its tags", "[config]")
{
    CHECK(load_config("disk-fmt", "[auto.disk]\nfmt = \"${auto}%1${0}: $<disk(%1)>\"\n").auto_disks_fmt ==
          "${auto}%1${0}: $<disk(%1)>");
}

TEST_CASE("percentage-colors", "[config][color]")
{
    CHECK(load_config("perc-auto", "[config]\npercentage-colors = [\"auto\", \"u:red\", \"#ff0000\"]\n")
              .percentage_colors.size() == 3);

    SECTION("Anything but 3 colors is an error")
    {
        CHECK(load_error("[config]\npercentage-colors = [\"blue\"]\n") ==
              "percentage-colors: needs 3 colors (good, normal and bad), not 1");
        CHECK(load_error("[config]\npercentage-colors = [\"a\", \"b\", \"c\", \"d\"]\n")
                  .starts_with("percentage-colors: needs 3 colors"));
    }

    SECTION("A color that doesn't resolve is an error, even with colors off")
    {
        CHECK(load_error("[config]\npercentage-colors = [\"green\", \"nope\", \"red\"]\n") ==
              "percentage-colors: invalid color 'nope': unknown color 'nope'");
        CHECK(load_error("[config]\npercentage-colors = [\"green\", \"#zz\", \"red\"]\n") ==
              "percentage-colors: invalid color '#zz': '#zz' isn't a #rrggbb color");
    }
}

TEST_CASE("ascii-logo and image-logo", "[config]")
{
    const fs::path dir = test_temp_dir() / "configs" / "logos";
    const fs::path art = dir / "art.txt";
    const fs::path pic = dir / "pic.png";
    write_file(art, "${red}art\n");
    write_file(pic, "");

    const Config os = load_config("logo-os", "");
    CHECK(os.display_distro);
    CHECK_FALSE(os.no_logo);

    const Config file = load_config("logo-file", fmt::format("[config]\nascii-logo = \"{}\"\n", art.string()));
    CHECK_FALSE(file.display_distro);

    CHECK(load_config("logo-none", "[config]\nascii-logo = \"\"\n").no_logo);

    SECTION("An image-logo keeps ascii-logo for its colors")
    {
        const Config c = load_config(
            "logo-image", fmt::format("[config]\nimage-logo = \"{}\"\nimage-backend = \"viu\"\n", pic.string()));
        CHECK(c.image_logo == pic.string());
        CHECK(c.display_distro);
        CHECK_FALSE(c.no_logo);

        const Config alone = load_config(
            "logo-image-alone",
            fmt::format("[config]\nascii-logo = \"\"\nimage-logo = \"{}\"\nimage-backend = \"kitty\"\n", pic.string()));
        CHECK_FALSE(alone.no_logo);
    }

    SECTION("A file that doesn't exist is an error")
    {
        CHECK(load_error("[config]\nascii-logo = \"/nonexistent/logo.txt\"\n") ==
              "ascii-logo: '/nonexistent/logo.txt' doesn't exist");
        CHECK(load_error("[config]\nimage-logo = \"/nonexistent/pic.png\"\nimage-backend = \"viu\"\n") ==
              "image-logo: '/nonexistent/pic.png' doesn't exist");
        CHECK(load_error("[config]\nascii-logo = \"off\"\n") == "ascii-logo: 'off' doesn't exist");
    }

    SECTION("An image-logo needs an image-backend")
    {
        CHECK(load_error(fmt::format("[config]\nimage-logo = \"{}\"\n", pic.string())) ==
              "image-logo needs image-backend (-i) to be kitty or viu");
    }
}

TEST_CASE("-L with no logo is an error", "[config]")
{
    const fs::path dir = test_temp_dir() / "configs" / "logo-only";
    write_file(dir / "config.toml", "[config]\nascii-logo = \"\"\n");
    Config c(dir / "config.toml", dir);
    c.args_print_logo_only = true;

    const Result<>& res = c.LoadConfigFile(c.GetConfigPath());
    REQUIRE_FALSE(res.ok());
    CHECK(res.error_v() == "-L prints only the logo, but ascii-logo and image-logo are both empty");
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
