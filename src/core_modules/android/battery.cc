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

#include "platform.hpp"
#if CF_ANDROID

#  include <string>
#  include <string_view>
#  include <vector>

#  include "core_modules.hh"
#  include "fmt/format.h"
#  include "json.h"
#  include "libcufetch/common.hh"
#  include "switch_fnv1a.hpp"
#  include "util/exec.hpp"
#  include "util/strings.hpp"

static json::jobject            g_doc;
static std::vector<std::string> g_dumpsys;

static bool assert_doc()
{
    if (g_doc.size() <= 0)
    {
        std::string result;
        if (!read_exec({ "/data/data/com.termux/files/usr/libexec/termux-api", "BatteryStatus" }, result))
            return false;
        if (!json::jobject::tryparse(result.c_str(), g_doc))
            return false;
    }
    return true;
}

static bool assert_dumpsys()
{
    if (g_dumpsys.size() <= 0)
    {
        std::string result;
        if (!read_exec({ "/system/bin/dumpsys", "battery" }, result))
            return false;
        g_dumpsys = split(result, '\n');
        if (g_dumpsys[0] != "Current Battery Service state:")
            return false;
    }
    return true;
}

static Result<std::string> read_value_dumpsys(const std::string_view name, const bool is_status = false)
{
    if (!assert_dumpsys())
        return Err("dumpsys battery failed");

    for (size_t i = 1; i < g_dumpsys.size(); ++i)
    {
        const size_t       pos   = g_dumpsys.at(i).rfind(':');
        const std::string& key   = g_dumpsys.at(i).substr(2, pos);
        const std::string& value = g_dumpsys.at(i).substr(pos + 2);

        if (is_status)
        {
            if (key.find("powered") != key.npos && value == "true")
                return Ok(key);
        }

        else if (key == name)
            return Ok(value);
    }

    return Err("{} not found in dumpsys battery", name);
}

MODFUNC(battery_modelname)
{
    return Err("not available on Android");
}

MODFUNC(battery_vendor)
{
    return Err("not available on Android");
}

MODFUNC(battery_capacity_level)
{
    return Err("not available on Android");
}

MODFUNC(battery_status)
{
    if (!assert_doc())
        return read_value_dumpsys("powered", true);

    std::string charge_status{ str_tolower(g_doc["status"].as_string()) };
    charge_status.at(0) = toupper(charge_status.at(0));
    switch (fnv1a32::hash(g_doc["plugged"].as_string()))
    {
        case "PLUGGED_AC"_fnv1a32:       return Ok("AC Connected, " + charge_status);
        case "PLUGGED_USB"_fnv1a32:      return Ok("USB Connected, " + charge_status);
        case "PLUGGED_WIRELESS"_fnv1a32: return Ok("Wireless Connected, " + charge_status);
        default:                         return Ok(charge_status);
    }
}

MODFUNC(battery_technology)
{
    if (!assert_doc())
        return read_value_dumpsys("technology");
    return Err("not in termux-api's BatteryStatus");
}

MODFUNC(battery_perc)
{
    if (!assert_doc())
    {
        double level = std::stod(TRY_GET(read_value_dumpsys("level")));
        double scale = std::stod(TRY_GET(read_value_dumpsys("scale")));
        if (level > 0 && scale > 0)
            return Ok(fmt::to_string(level * 100 / scale));
    }

    return Ok<std::string>{ g_doc["percentage"] };
}

MODFUNC2(double, battery_temp)
{
    if (!assert_doc())
        return Ok(std::stod(TRY_GET(read_value_dumpsys("temperature"))) / 10);
    return Ok<double>{ g_doc["temperature"] };
}

#endif
