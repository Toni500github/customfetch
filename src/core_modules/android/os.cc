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

#include <ctime>
#include <string>

#include "core_modules.hh"
#include "switch_fnv1a.hpp"
#include "util/android.hpp"
#include "util/result.hpp"

MODFUNC(os_name)
{
    return Ok("Android");
}

MODFUNC(os_pretty_name)
{
    const Result<std::string>& codename = os_version_codename(nullptr);
    const std::string&         version  = TRY_GET(os_version_id(nullptr));
    if (!codename.ok())
        return Ok("Android " + version);
    return Ok("Android " + codename.get() + " " + version);
}

MODFUNC(os_name_id)
{
    return Ok("android");
}

MODFUNC(os_version_id)
{
    return Ok(get_android_property("ro.build.version.release"));
}

MODFUNC(os_version_codename)
{
    // ro.build.version.codename is only "REL" on a release
    // https://en.wikipedia.org/wiki/Android_version_history
    const std::string& version = TRY_GET(os_version_id(nullptr));
    switch (fnv1a32::hash(version.substr(0, version.find('.'))))
    {
        case "17"_fnv1a32: return Ok("Cinnamon Bun");
        case "16"_fnv1a32: return Ok("Baklava");
        case "15"_fnv1a32: return Ok("Vanilla Ice Cream");
        case "14"_fnv1a32: return Ok("Upside Down Cake");
        case "13"_fnv1a32: return Ok("Tiramisu");
        case "12"_fnv1a32: return Ok("Snow Cone");
        case "11"_fnv1a32: return Ok("Red Velvet Cake");
        case "10"_fnv1a32: return Ok("Quince Tart");
        case "9"_fnv1a32:  return Ok("Pie");
        case "8"_fnv1a32:  return Ok("Oreo");
        case "7"_fnv1a32:  return Ok("Nougat");
        case "6"_fnv1a32:  return Ok("Marshmallow");
        case "5"_fnv1a32:  return Ok("Lollipop");
        default:           return Err("no known codename for Android {}", version);
    }
}

MODFUNC(os_kernel_name)
{
    return Ok(g_core_state.uname.sysname);
}

MODFUNC(os_kernel_version)
{
    return Ok(g_core_state.uname.release);
}

MODFUNC(os_hostname)
{
    return Ok(g_core_state.uname.nodename);
}

MODFUNC(os_initsys_name)
{
    return Ok("init");
}

MODFUNC(os_initsys_version)
{
    return Err("no init system version on Android");
}

MODFUNC2(unsigned long, os_uptime)
{
    struct std::timespec uptime;
    if (clock_gettime(CLOCK_BOOTTIME, &uptime) != 0)
        return Err("clock_gettime() failed");

    return Ok(static_cast<unsigned long>(uptime.tv_sec));
}
