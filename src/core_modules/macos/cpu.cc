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

#include <sys/sysctl.h>

#include <cstddef>
#include <cstdint>
#include <ratio>
#include <string>

#include "core_modules.hh"
#include "fmt/format.h"
#include "util/result.hpp"

static bool get_sysctl(const char* name, void* ret, size_t* oldlenp)
{
    return (sysctlbyname(name, ret, oldlenp, NULL, 0) == 0);
}

// In GHz. Apple silicon has none of the hw.cpufrequency* names
static Result<std::string> read_freq(const char* name)
{
    std::uint64_t freq   = 0;
    size_t        length = sizeof(freq);
    if (!get_sysctl(name, &freq, &length) || freq == 0)
        return Err("no {}", name);

    return Ok(fmt::format("{:.2f}", static_cast<double>(freq) / std::giga().num));
}

MODFUNC2(float, cpu_temp)
{
    return Err("not available on macOS yet");
}

MODFUNC(cpu_name)
{
    char   buf[1024];
    size_t len = sizeof(buf);
    if (!get_sysctl("machdep.cpu.brand_string", &buf, &len))
        return Err("sysctl(machdep.cpu.brand_string) failed");
    return Ok(buf);
}

MODFUNC(cpu_name_full)
{
    return cpu_name(cb_info);
}

MODFUNC(cpu_vendor)
{
    char   buf[64] = {};
    size_t len     = sizeof(buf);
    if (get_sysctl("machdep.cpu.vendor", &buf, &len) && buf[0] != '\0')
        return Ok(buf);

    // Missing or empty on Apple silicon
    if (TRY_GET(cpu_name(cb_info)).starts_with("Apple "))
        return Ok("Apple");
    return Err("no machdep.cpu.vendor");
}

MODFUNC(cpu_nproc)
{
    int    nproc = 0;
    size_t len   = sizeof(nproc);
    if (!get_sysctl("hw.logicalcpu_max", &nproc, &len) && !get_sysctl("hw.ncpu", &nproc, &len))
        return Err("sysctl(hw.ncpu) failed");
    return Ok(fmt::to_string(nproc));
}

MODFUNC(cpu_freq_cur)
{
    return read_freq("hw.cpufrequency");
}

MODFUNC(cpu_freq_min)
{
    return read_freq("hw.cpufrequency_min");
}

MODFUNC(cpu_freq_max)
{
    return read_freq("hw.cpufrequency_max");
}

MODFUNC(cpu_freq_bios)
{
    return Err("not available on macOS");
}
