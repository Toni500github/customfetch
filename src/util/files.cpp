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

#include "util/files.hpp"

#include <sys/types.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <fstream>
#include <string>
#include <string_view>

#include "i18n.hpp"

std::string read_by_syspath(const std::string_view path, bool report_error)
{
    std::ifstream f(path.data());
    if (!f.is_open())
    {
        if (report_error)
            error(_("Failed to open {}"), path);

        return UNKNOWN;
    }

    std::string result;
    std::getline(f, result);

    if (!result.empty() && result.back() == '\n')
        result.pop_back();

    return result;
}

bool is_file_image(const unsigned char* bytes)
{
    // clang-format off
    // https://stackoverflow.com/a/49683945
    constexpr std::array<unsigned char, 3> jpeg   = { 0xff, 0xd8, 0xff };
    constexpr std::array<unsigned char, 8> png    = { 0x89, 0x50, 0x4e, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
    constexpr std::array<unsigned char, 6> gif89a = { 0x47, 0x49, 0x46, 0x38, 0x39, 0x61 };
    constexpr std::array<unsigned char, 6> gif87a = { 0x47, 0x49, 0x46, 0x38, 0x37, 0x61 };
    constexpr std::array<unsigned char, 2> bmp    = { 0x42, 0x4D };
    constexpr std::array<unsigned char, 4> tiff_i  = { 0x49, 0x49, 0x2A, 0x00 };
    constexpr std::array<unsigned char, 4> tiff_m  = { 0x4D, 0x4D, 0x00, 0x2A };

    if (std::memcmp(bytes, png.data(),       png.size()) == 0 ||
        std::memcmp(bytes, jpeg.data(),     jpeg.size()) == 0 ||
        std::memcmp(bytes, gif89a.data(), gif89a.size()) == 0 ||
        std::memcmp(bytes, gif87a.data(), gif87a.size()) == 0 ||
        std::memcmp(bytes, tiff_m.data(),   tiff_m.size()) == 0 ||
        std::memcmp(bytes, tiff_i.data(),   tiff_i.size()) == 0 ||
        std::memcmp(bytes, bmp.data(),       bmp.size()) == 0)
        return true;

    return false;
    // clang-format on
}

void get_file_value(u_short& iter_index, const std::string_view line, std::string& str, const size_t& amount)
{
    str = line.substr(amount);
    str.erase(std::remove(str.begin(), str.end(), '\"'), str.end());
    str.erase(std::remove(str.begin(), str.end(), '\''), str.end());
    iter_index++;
}

bool read_binary_file(std::ifstream& f, std::string& ret)
{
    if (!f.is_open())
        return false;

    std::string  buffer;
    char         c;
    const size_t min_string_length = 4;

    while (f.get(c))
    {
        if (isprint(static_cast<unsigned char>(c)))
        {
            buffer += c;
        }
        else
        {
            if (buffer.length() >= min_string_length)
                ret = buffer;

            return true;
        }
    }

    return false;
}
