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

// Checks what needs a terminal, which the test makes: finding which one it is, and image logos

#include <pty.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <unistd.h>

#include <array>
#include <catch2/catch_amalgamated.hpp>
#include <filesystem>
#include <string>

#include "common.hpp"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "util/files.hpp"
#include "util/paths.hpp"

// Run a command in a new terminal (which is us) and get what it prints. Its characters are 10x20 pixels
static std::string run_in_terminal(const std::string& command)
{
    const struct winsize size{ .ws_row = 24, .ws_col = 80, .ws_xpixel = 800, .ws_ypixel = 480 };
    int                  terminal = -1;
    const pid_t          pid      = forkpty(&terminal, nullptr, nullptr, &size);
    if (pid == 0)
    {
        execl("/bin/sh", "sh", "-c", command.c_str(), nullptr);
        _exit(127);
    }
    REQUIRE(pid > 0);

    std::string            output;
    std::array<char, 4096> buf;
    // read() fails with EIO when everybody has closed the terminal
    for (ssize_t len = 0; (len = read(terminal, buf.data(), buf.size())) > 0;)
        output.append(buf.data(), len);
    close(terminal);
    waitpid(pid, nullptr, 0);
    return output;
}

TEST_CASE("The terminal is found past whatever customfetch was started from", "[terminal]")
{
    // sh replaces itself with the last command it runs, so give it a useless one to stay around
    const std::string& customfetch = "'" CUSTOMFETCH_PATH "' -n -N -m '[$<user.terminal.name>]'";
    const std::string& terminal    = fmt::format("[{}]", read_by_syspath("/proc/self/comm"));
    const fs::path&    script      = test_temp_dir() / "script.sh";
    write_file(script, customfetch + "\n:\n");

    CHECK_THAT(run_in_terminal("exec " + customfetch), Catch::Matchers::ContainsSubstring(terminal));
    CHECK_THAT(run_in_terminal(customfetch + "; :"), Catch::Matchers::ContainsSubstring(terminal));
    CHECK_THAT(run_in_terminal(fmt::format("sh '{}'; :", script.string())),
               Catch::Matchers::ContainsSubstring(terminal));
    CHECK_THAT(run_in_terminal(fmt::format("sh -c \"sh '{}'; :\"; :", script.string())),
               Catch::Matchers::ContainsSubstring(terminal));

    SECTION("script has a terminal of its own")
    {
        if (which("script") == UNKNOWN)
            SKIP("script isn't installed");
        CHECK_THAT(run_in_terminal(fmt::format("script -qc \"sh '{}'; :\" /dev/null; :", script.string())),
                   Catch::Matchers::ContainsSubstring(terminal));
    }
}

TEST_CASE("The layout skips an image logo", "[terminal]")
{
    // 2 columns and rows
    const fs::path& image = test_temp_dir() / "image.ppm";
    write_file(image, "P6 20 40 255\n" + std::string(20UL * 40 * 3, 'x'));
    const fs::path& viewer = test_temp_dir() / "viu";
    write_file(viewer, "#!/bin/sh\necho \"[$*]\"\n");
    fs::permissions(viewer, fs::perms::owner_all);

    const std::string& output =
        run_in_terminal(fmt::format("PATH='{}':\"$PATH\" '" CUSTOMFETCH_PATH "' -N -i viu -I '{}' -o 3 -m 1 -m 2 -m 3",
                                    test_temp_dir().string(),
                                    image.string()));
    CHECK_THAT(output, Catch::Matchers::ContainsSubstring(fmt::format("[-t -w 2 -h 2 {}]", image.string())));
    CHECK_THAT(output, Catch::Matchers::ContainsSubstring("\033[2C   1\r\n\033[2C   2\r\n     3\r\n"));
}
