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

#include <catch2/catch_amalgamated.hpp>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <system_error>

#include "common.hpp"
#include "config.hpp"
#include "fmt/format.h"

namespace fs = std::filesystem;

static fs::path g_temp_dir;

const fs::path& test_temp_dir()
{
    return g_temp_dir;
}

// Prints each test case's name before its checks, and its results after,
// since Catch2 alone prints nothing for the ones that pass
class ProgressListener : public Catch::EventListenerBase
{
public:
    using EventListenerBase::EventListenerBase;

    void testCaseStarting(const Catch::TestCaseInfo& info) override
    {
        fmt::println("\n{}", info.name);
        // ThreadSanitizer would print it again from the commands that read_exec() can't start
        std::fflush(stdout);
        m_start = std::chrono::steady_clock::now();
    }

    void testCaseEnded(const Catch::TestCaseStats& stats) override
    {
        const std::chrono::duration<double> took = std::chrono::steady_clock::now() - m_start;
        fmt::println("  -> {} passed, {} failed ({:.3f} s)",
                     stats.totals.assertions.passed,
                     stats.totals.assertions.failed + stats.totals.assertions.failedButOk,
                     took.count());
        std::fflush(stdout);
    }

private:
    std::chrono::steady_clock::time_point m_start;
};
CATCH_REGISTER_LISTENER(ProgressListener)  // NOLINT(bugprone-throwing-static-initialization)

int main(int argc, char* argv[])
{
    g_temp_dir = fs::temp_directory_path() /
                 fmt::format("cufetch_tests_{}", std::chrono::steady_clock::now().time_since_epoch().count());
    fs::create_directories(g_temp_dir / "xdg-config");
    fs::create_directories(g_temp_dir / "xdg-cache");

    setenv("XDG_CONFIG_HOME", (g_temp_dir / "xdg-config").c_str(), 1);
    setenv("XDG_CACHE_HOME", (g_temp_dir / "xdg-cache").c_str(), 1);
    // It would turn every color tag off
    unsetenv("NO_COLOR");

    // The parser reads g_config: the default config, generated in the throwaway folder
    const fs::path config_dir = g_temp_dir / "config";
    g_config                  = std::make_unique<Config>(config_dir / "config.toml", config_dir);
    g_config->CreateDefaultFile();
    if (!g_config->LoadConfigFile(g_config->GetConfigPath()).ok())
        return 1;

    const int ret = Catch::Session().run(argc, argv);

    g_config.reset();

    std::error_code ec;
    fs::remove_all(g_temp_dir, ec);
    return ret;
}
