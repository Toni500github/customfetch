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

#include <string>
#include <vector>

#include "fmt/ranges.h"
#include "i18n.hpp"
#include "tiny-process-library/process.hpp"

bool read_exec(std::vector<std::string> cmd, std::string& output, bool use_stderr, bool noerror_print)
{
    debug("{} cmd = {}", __func__, cmd);
    TinyProcessLib::Process proc(
        cmd,
        "",
        [&](const char* bytes, size_t n) {
            if (!use_stderr)
                output += std::string(bytes, n);
        },
        [&](const char* bytes, size_t n) {
            if (use_stderr)
                output += std::string(bytes, n);
            else if (!noerror_print)
                error(_("Failed to execute the command: {}"), fmt::join(cmd, " "));
        });

    // Waits for the reader threads too, so the output is complete
    const int exit_status = proc.get_exit_status();
    if (!output.empty() && output.back() == '\n')
        output.pop_back();

    return exit_status == 0;
}
