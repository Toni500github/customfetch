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

#include "util/strings.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

bool has_ending(const std::string_view str, const std::string_view ending)
{
    if (ending.length() > str.length())
        return false;
    return (0 == str.compare(str.length() - ending.length(), ending.length(), ending));
}

bool has_start(const std::string_view str, const std::string_view start)
{
    if (start.length() > str.length())
        return false;
    return (str.substr(0, start.size()) == start);
}

std::vector<std::string> split(const std::string_view text, const char delim)
{
    std::string              line;
    std::vector<std::string> vec;
    std::stringstream        ss(text.data());
    while (std::getline(ss, line, delim))
    {
        vec.push_back(line);
    }

    return vec;
}

byte_units_t auto_divide_bytes(const double num, const std::uint16_t base, const std::string_view maxprefix)
{
    double size = num;

    std::array<std::string_view, 9> prefixes;
    if (base == 1024)
        prefixes = { "B", "KiB", "MiB", "GiB", "TiB", "PiB", "EiB", "ZiB", "YiB" };
    else if (base == 1000)
        prefixes = { "B", "kB", "MB", "GB", "TB", "PB", "EB", "ZB", "YB" };
    else
        prefixes = { "B" };

    size_t      counter = 0;
    const auto& max_it  = !maxprefix.empty() ? std::find(prefixes.begin(), prefixes.end(), maxprefix) : prefixes.end();

    while (counter + 1 < prefixes.size() && size >= base)
    {
        if (max_it != prefixes.end() && prefixes[counter] == maxprefix)
            break;
        size /= base;
        ++counter;
    }

    return { prefixes[counter].data(), size };
}

byte_units_t divide_bytes(const double num, const std::string_view prefix)
{
    if (prefix == "B")
        return { "B", num };

    // GiB
    // 012
    const std::uint16_t             base = (prefix.size() == 3 && prefix[1] == 'i') ? 1024 : 1000;
    std::array<std::string_view, 9> prefixes;
    if (base == 1024)
        prefixes = { "B", "KiB", "MiB", "GiB", "TiB", "PiB", "EiB", "ZiB", "YiB" };
    else if (base == 1000)
        prefixes = { "B", "kB", "MB", "GB", "TB", "PB", "EB", "ZB", "YB" };

    const auto& it = std::find(prefixes.begin(), prefixes.end(), prefix);
    if (it == prefixes.end())
        return { "B", num };

    const size_t index = std::distance(prefixes.begin(), it);
    const double value = num / std::pow(static_cast<double>(base), index);

    return { prefix.data(), value };
}

void strip(std::string& input, bool padding_only)
{
    if (input.empty())
        return;

    if (padding_only)
    {
        const char* ws = " \t\n\r\f\v";
        input.erase(input.find_last_not_of(ws) + 1);
        input.erase(0, input.find_first_not_of(ws));
    }
    else
    {
        input.erase(std::remove_if(input.begin(), input.end(), [](unsigned char c) { return std::isspace(c); }),
                    input.end());
    }
}

std::string shorten_vendor_name(std::string vendor)
{
    if (vendor.find("AMD") != vendor.npos || vendor.find("Advanced Micro") != vendor.npos)
        vendor = "AMD";

    size_t pos = 0;
    if ((pos = vendor.rfind("Corporation")) != vendor.npos)
        vendor.erase(pos - 1);

    return vendor;
}

void replace_str(std::string& str, const std::string_view from, const std::string_view to)
{
    size_t start_pos = 0;
    while ((start_pos = str.find(from, start_pos)) != std::string::npos)
    {
        str.replace(start_pos, from.length(), to);
        start_pos += to.length();  // Handles case where 'to' is a substring of 'from'
    }
}

std::string str_tolower(std::string str)
{
    for (char& x : str)
        x = std::tolower(x);

    return str;
}

std::string str_toupper(std::string str)
{
    for (char& x : str)
        x = std::toupper(x);

    return str;
}
