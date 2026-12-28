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

#include <cstdlib>
#include <string>
#include <string_view>

#include "core_modules.hh"
#include "util/result.hpp"

// In bytes, from a line like "MemTotal:       16252632 kB"
static Result<double> read_value(const std::string_view key)
{
    const std::string& meminfo = read_proc_file("/proc/meminfo");
    const size_t       pos     = meminfo.find(key);
    if (pos == std::string::npos)
        return Err("{} not found in /proc/meminfo", key);

    return Ok(std::strtod(meminfo.c_str() + pos + key.length(), nullptr) * 1024);
}

MODFUNC2(double, ram_free)
{
    return read_value("MemAvailable:");
}

MODFUNC2(double, ram_total)
{
    return read_value("MemTotal:");
}

MODFUNC2(double, ram_used)
{
    return Ok(TRY_GET(ram_total(nullptr)) - TRY_GET(ram_free(nullptr)));
}

MODFUNC2(double, swap_free)
{
    return read_value("SwapFree:");
}

MODFUNC2(double, swap_total)
{
    return read_value("SwapTotal:");
}

MODFUNC2(double, swap_used)
{
    return Ok(TRY_GET(swap_total(nullptr)) - TRY_GET(swap_free(nullptr)));
}
