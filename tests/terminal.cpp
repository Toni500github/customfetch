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

// Checks that customfetch finds its terminal. It has to run in a terminal made by the test

#include <pty.h>
#include <sys/types.h>
#include <sys/wait.h>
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

// Run a command in a new terminal (which is us) and get what it prints
static std::string run_in_terminal(const std::string& command)
{
    int         terminal = -1;
    const pid_t pid      = forkpty(&terminal, nullptr, nullptr, nullptr);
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
