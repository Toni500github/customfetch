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
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core_modules.hh"
#include "fmt/format.h"
#include "json.h"
#include "switch_fnv1a.hpp"
#include "util/exec.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

static json::jobject            g_doc;
static std::vector<std::string> g_dumpsys;
static std::mutex               g_mutex;  // held while either is loaded

static bool assert_doc()
{
    const std::scoped_lock lock(g_mutex);
    if (g_doc.size() <= 0)
    {
        const Result<std::string>& result =
            read_exec({ "/data/data/com.termux/files/usr/libexec/termux-api", "BatteryStatus" });
        if (!result.ok() || !json::jobject::tryparse(result.get().c_str(), g_doc))
            return false;
    }
    return true;
}

static bool assert_dumpsys()
{
    const std::scoped_lock lock(g_mutex);
    if (g_dumpsys.empty())
    {
        const Result<std::string>& result = read_exec({ "/system/bin/dumpsys", "battery" });
        // Without the permission it prints an error instead
        if (!result.ok() || !result.get().starts_with("Current Battery Service state:"))
            return false;
        g_dumpsys = split(result.get(), '\n');
    }
    return true;
}

static Result<std::string> read_value_dumpsys(const std::string_view name)
{
    if (!assert_dumpsys())
        return Err("dumpsys battery failed");

    //   level: 85
    const std::string& key = fmt::format("  {}: ", name);
    for (const std::string& line : g_dumpsys)
    {
        if (line.starts_with(key))
            return Ok(line.substr(key.length()));
    }

    return Err("{} not found in dumpsys battery", name);
}

static Result<int> read_number_dumpsys(const std::string_view name)
{
    const std::string&       value = TRY_GET(read_value_dumpsys(name));
    const std::optional<int> num   = str_to_num<int>(value);
    if (!num)
        return Err("battery {} '{}' isn't a number", name, value);
    return Ok(*num);
}

static Result<std::string> get_status_dumpsys()
{
    std::string status;
    // BatteryManager.BATTERY_STATUS_*
    switch (TRY_GET(read_number_dumpsys("status")))
    {
        case 2:  status = "Charging"; break;
        case 3:  status = "Discharging"; break;
        case 4:  status = "Not charging"; break;
        case 5:  status = "Full"; break;
        default: status = "Unknown";
    }

    for (const std::string_view plug : { "AC", "USB", "Wireless" })
    {
        const Result<std::string>& powered = read_value_dumpsys(fmt::format("{} powered", plug));
        if (powered.ok() && powered.get() == "true")
            return Ok(fmt::format("{} Connected, {}", plug, status));
    }
    return Ok(status);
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
        return get_status_dumpsys();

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
    if (!g_doc.has_key("technology"))
        return Err("no technology in termux-api's BatteryStatus");
    return Ok(g_doc["technology"].as_string());
}

MODFUNC2(int, battery_perc)
{
    if (!assert_doc())
    {
        const int level = TRY_GET(read_number_dumpsys("level"));
        const int scale = TRY_GET(read_number_dumpsys("scale"));
        if (scale <= 0)
            return Err("battery scale is {}", scale);
        return Ok(level * 100 / scale);
    }

    return Ok<int>{ g_doc["percentage"] };
}

MODFUNC2(double, battery_temp)
{
    if (!assert_doc())
        return Ok(TRY_GET(read_number_dumpsys("temperature")) / 10.0);
    return Ok<double>{ g_doc["temperature"] };
}
