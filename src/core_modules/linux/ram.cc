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

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>

#include "core_modules.hh"
#include "util/result.hpp"

static Result<double> read_value(const std::string_view key)
{
    if (!g_meminfo)
        return Err("/proc/meminfo couldn't be opened");

    std::string result;
    char*       line = nullptr;
    size_t      len  = 0;

    while (getline(&line, &len, g_meminfo) != -1)
    {
        if (strncmp(line, key.data(), key.length()) != 0)
            continue;

        // Skip colon and whitespace
        char* value = line + key.length();
        while (isspace(*value))
            value++;

        // Find end of numeric value (stop at first non-digit or '.')
        char* end = value;
        while (*end && (isdigit(*end) || *end == '.'))
            end++;

        if (value != end)
            result.assign(value, end - value);
        break;
    }

    free(line);
    if (fseek(g_meminfo, 0, SEEK_SET) != 0)
        return Err("/proc/meminfo couldn't be rewound");
    if (result.empty())
        return Err("{} not found in /proc/meminfo", key);

    return Ok(std::stod(result) * 1024.0f);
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
