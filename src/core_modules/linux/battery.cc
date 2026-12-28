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

#include <unistd.h>

#include <cstdlib>
#include <filesystem>
#include <optional>
#include <string>

#include "core_modules.hh"
#include "fmt/format.h"
#include "libcufetch/common.hh"
#include "util/files.hpp"
#include "util/paths.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

static std::string read_strip_syspath(const std::string& path)
{
    std::string str = read_by_syspath(path.c_str());
    debug("str = {} || path = {}", str, path);

    // optimization
    if (!str.empty() && str.back() == '\n')
        str.pop_back();
    else if (str != UNKNOWN)
        strip(str);

    return str;
}

static Result<std::string> get_battery_info(const std::string& file)
{
    if (access("/sys/class/power_supply/", F_OK) != 0)
        return Err("no /sys/class/power_supply/");

    for (const auto& dir_entry : fs::directory_iterator{ "/sys/class/power_supply/" })
    {
        const std::string& path = dir_entry.path().string();
        debug("battery path = {}", path);

        if (read_strip_syspath(path + "/type") != "Battery")
            continue;
        if (read_strip_syspath(path + "/scope") == "Device")
            continue;

        debug("battery found yeappyy");
        const std::string& value = read_strip_syspath(fmt::format("{}/{}", path, file));
        if (value == UNKNOWN)
            return Err("the battery reports no {}", file);
        return Ok(value);
    }

    return Err("no battery found");
}

MODFUNC(battery_modelname)
{
    return get_battery_info("model_name");
}

MODFUNC2(int, battery_perc)
{
    const std::string&       perc = TRY_GET(get_battery_info("capacity"));
    const std::optional<int> num  = str_to_num<int>(perc);
    if (!num)
        return Err("battery capacity '{}' isn't a number", perc);
    return Ok(*num);
}

MODFUNC(battery_status)
{
    return get_battery_info("status");
}

MODFUNC(battery_capacity_level)
{
    return get_battery_info("capacity_level");
}

MODFUNC(battery_technology)
{
    return get_battery_info("technology");
}

MODFUNC(battery_vendor)
{
    return get_battery_info("manufacturer");
}

MODFUNC2(double, battery_temp)
{
    const std::string& temp = TRY_GET(get_battery_info("temp"));

    char*        end;
    const double temp_num = std::strtod(temp.c_str(), &end);
    if (end == temp.c_str())
        return Err("battery temp '{}' isn't a number", temp);

    return Ok(temp_num / 10);
}
