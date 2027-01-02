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

#include "util/exec.hpp"

#include <sys/stat.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "fmt/format.h"
#include "fmt/ranges.h"
#include "tiny-process-library/process.hpp"
#include "util/paths.hpp"

Result<std::string> read_exec(const std::vector<std::string>& cmd, bool use_stderr)
{
    debug("{} cmd = {}", __func__, cmd);
    std::string             output;
    TinyProcessLib::Process proc(
        cmd,
        "",
        [&](const char* bytes, size_t n) {
            if (!use_stderr)
                output.append(bytes, n);
        },
        [&](const char* bytes, size_t n) {
            if (use_stderr)
                output.append(bytes, n);
        });

    // Waits for the reader threads too, so the output is complete
    const int exit_status = proc.get_exit_status();
    if (!output.empty() && output.back() == '\n')
        output.pop_back();
    debug("{} exited with {} and printed {:?}", cmd[0], exit_status, output);

    if (exit_status != 0 && output.empty())
        return Err("{} exited with {}", fmt::join(cmd, " "), exit_status);
    return Ok(std::move(output));
}

Result<std::string> read_version_exec(const std::vector<std::string>& cmd, bool use_stderr)
{
    // The resolved path, since on NixOS every file has the same mtime and an update only changes the symlinks
    std::error_code         ec;
    const fs::path&         exe       = fs::canonical(cmd[0].starts_with('/') ? cmd[0] : which(cmd[0]), ec);
    const Result<fs::path>& cache_dir = get_cache_dir();
    struct stat             st;
    if (ec || !cache_dir.ok() || stat(exe.c_str(), &st) != 0)
        return read_exec(cmd, use_stderr);

    // The ctime also changes when a package manager restores an older mtime
    const std::string& stamp = fmt::format("{} {} {} {}", exe.string(), st.st_size, st.st_ctime, fmt::join(cmd, " "));
    // With the flag, since a program can be both the shell (-c) and the terminal (--version)
    const fs::path& path = cache_dir.get() / "versions" / (fs::path(cmd[0]).filename().string() + cmd[1]);

    std::ifstream f(path);
    std::string   line;
    if (std::getline(f, line) && line == stamp)
    {
        debug("version of {} is cached in '{}'", cmd[0], path.string());
        return Ok(std::string(std::istreambuf_iterator<char>(f), {}));
    }

    std::string output = TRY_GET(read_exec(cmd, use_stderr));
    if (output.empty())
        return Ok(std::move(output));

    // Renamed into place, so another customfetch or thread never reads half of it. Without a cache it only runs again
    fs::create_directories(path.parent_path(), ec);
    const std::string& tmp = fmt::format("{}.{}", path.string(), std::random_device{}());
    std::ofstream      out(tmp);
    out << stamp << '\n' << output;
    out.close();
    if (out)
        fs::rename(tmp, path, ec);
    else
        fs::remove(tmp, ec);
    if (!out || ec)
        debug("can't cache the version of {} in '{}'", cmd[0], path.string());

    return Ok(std::move(output));
}
