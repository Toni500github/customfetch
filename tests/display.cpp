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

// Checks how the logo and the layout are joined, on what customfetch prints without a terminal

#include <catch2/catch_amalgamated.hpp>
#include <filesystem>
#include <string>
#include <vector>

#include "common.hpp"
#include "util/exec.hpp"
#include "util/paths.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

using strings = std::vector<std::string>;

// The lines printed, without colors, for a logo of 2 and 4 columns that is 2 columns before the layout
static strings render(const strings& args)
{
    const fs::path& logo = test_temp_dir() / "logo.txt";
    write_file(logo, "ab\nabcd\n");

    strings cmd = { CUSTOMFETCH_PATH, "-N", "-O", "wrap-lines=true", "-s", logo.string(), "-o", "2" };
    cmd.insert(cmd.end(), args.begin(), args.end());
    const Result<std::string>& output = read_exec(cmd);
    REQUIRE(output.ok());

    strings lines = split(output.get(), '\n');
    // Debug builds print these to stdout, too
    std::erase_if(lines, [](const std::string& line) { return line.find("[DEBUG]") != std::string::npos; });
    return lines;
}

TEST_CASE("The layout lines up next to the logo", "[display]")
{
    CHECK(render({ "-m", "1", "-m", "2", "-m", "3" }) == strings{ "ab    1", "abcd  2", "      3" });
    CHECK(render({ "-m", "1" }) == strings{ "ab    1", "abcd" });

    SECTION("Percentage offset, of the columns the logo leaves out of 80")
    {
        CHECK(render({ "-m", "1", "-o", "50%" }) == strings{ "ab" + std::string(40, ' ') + "1", "abcd" });
    }

    SECTION("Paddings")
    {
        CHECK(render({ "-m", "1", "-m", "2", "-O", "logo-padding-left=1" }) == strings{ " ab    1", " abcd  2" });
        CHECK(render({ "-m", "1", "-O", "logo-padding-top=1" }) == strings{ "      1", "ab", "abcd" });
        CHECK(render({ "-m", "1", "-O", "layout-padding-top=1" }) == strings{ "ab    ", "abcd  1" });
    }

    SECTION("Logo on the top, at the bottom, alone and without it")
    {
        CHECK(render({ "-m", "1", "-p", "top" }) == strings{ "ab", "abcd", "1" });
        CHECK(render({ "-m", "1", "-p", "bottom" }) == strings{ "1", "ab", "abcd" });
        CHECK(render({ "-m", "1", "-L" }) == strings{ "ab", "abcd" });
        CHECK(render({ "-m", "1", "-n" }) == strings{ "1" });
    }
}

TEST_CASE("The layout keeps its order when a line takes longer", "[display]")
{
    for (const std::string async : { "async=true", "async=false" })
        CHECK(render({ "-O", async, "-n", "-m", "$(sleep 0.1; echo 1)", "-m", "$(echo 2)", "-m", "3" }) ==
              strings{ "1", "2", "3" });
}

TEST_CASE("Debug messages have no colors in a pipe, and --debug=0 turns them off", "[display]")
{
    strings                    cmd = { CUSTOMFETCH_PATH, "--debug", "-N", "-n", "-O", "wrap-lines=true", "-m", "1" };
    const Result<std::string>& on  = read_exec(cmd);
    REQUIRE(on.ok());
    CHECK_THAT(on.get(), Catch::Matchers::ContainsSubstring("[DEBUG]: "));
    CHECK_THAT(on.get(), !Catch::Matchers::ContainsSubstring("\033"));

    cmd[1]                         = "--debug=0";
    const Result<std::string>& off = read_exec(cmd);
    REQUIRE(off.ok());
    CHECK(off.get() == "1");
}

TEST_CASE("Every line with an error is reported", "[display]")
{
    const fs::path& logo = test_temp_dir() / "bad_logo.txt";
    write_file(logo, "ab\n ${nope}cd\n$%1 2%\n");

    // The padding lines aren't counted
    const Result<std::string>& output = read_exec({ CUSTOMFETCH_PATH,
                                                    "-O",
                                                    "layout-padding-top=2",
                                                    "-s",
                                                    logo.string(),
                                                    "-m",
                                                    "1",
                                                    "-m",
                                                    "ab${nope}",
                                                    "-m",
                                                    "$<os.name" },
                                                  true);
    REQUIRE(output.ok());
    CHECK_THAT(
        output.get(),
        Catch::Matchers::ContainsSubstring("FATAL: logo line 2, at 1: invalid color 'nope': unknown color 'nope'\n"
                                           "       logo line 3, at 0: $%...% needs 2 numbers separated by ',' in "
                                           "'$%1 2%'\n"
                                           "       layout line 2, at 2: invalid color 'nope': unknown color 'nope'\n"
                                           "       layout line 3, at 0: missing '>' in '$<os.name'"));
}
