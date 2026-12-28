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
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "fmt/format.h"
#include "utf8/checked.h"
#include "util/width_table.hpp"

std::vector<std::string> split(const std::string_view text, const char delim)
{
    std::string              line;
    std::vector<std::string> vec;
    std::stringstream        ss{ std::string(text) };
    while (std::getline(ss, line, delim))
    {
        vec.push_back(line);
    }

    return vec;
}

static constexpr std::array<std::string_view, 9> binary_prefixes  = { "B",   "KiB", "MiB", "GiB", "TiB",
                                                                      "PiB", "EiB", "ZiB", "YiB" };
static constexpr std::array<std::string_view, 9> decimal_prefixes = { "B",  "kB", "MB", "GB", "TB",
                                                                      "PB", "EB", "ZB", "YB" };

byte_units_t auto_divide_bytes(const double num, const ByteBase base, const std::string_view maxprefix)
{
    const auto& prefixes = base == ByteBase::Binary ? binary_prefixes : decimal_prefixes;
    const auto  divisor  = static_cast<double>(base);

    double size    = num;
    size_t counter = 0;
    while (counter + 1 < prefixes.size() && size >= divisor && prefixes[counter] != maxprefix)
    {
        size /= divisor;
        ++counter;
    }

    return { .unit = std::string(prefixes[counter]), .num_bytes = size };
}

byte_units_t divide_bytes(const double num, const std::string_view prefix)
{
    // GiB
    // 012
    const bool  binary   = prefix.size() == 3 && prefix[1] == 'i';
    const auto& prefixes = binary ? binary_prefixes : decimal_prefixes;

    const auto& it = std::ranges::find(prefixes, prefix);
    if (it == prefixes.end())
        return { .unit = "B", .num_bytes = num };

    const size_t index = std::distance(prefixes.begin(), it);
    const double value = num / std::pow(binary ? 1024.0 : 1000.0, index);

    return { .unit = std::string(prefix), .num_bytes = value };
}

std::string format_bytes(const double num, const ByteBase base, const int decimals, const std::string_view unit)
{
    const byte_units_t& amount = unit.empty() ? auto_divide_bytes(num, base) : divide_bytes(num, unit);
    if (unit.empty())
        return fmt::format("{:.{}f} {}", amount.num_bytes, decimals, amount.unit);
    if (amount.unit != unit)
        return "0";
    return fmt::format("{:.5f}", amount.num_bytes);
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
        input.erase(std::ranges::remove_if(input, [](unsigned char c) { return std::isspace(c); }).begin(),
                    input.end());
    }
}

struct vendor_brand_t
{
    // How the vendor name starts, in lowercase
    std::string_view prefix;

    std::string_view brand;
};

// Vendors whose brand isn't just their name without the legal suffixes. The first match wins
static constexpr auto vendor_brands = std::to_array<vendor_brand_t>({
    { .prefix = "advanced micro devices", .brand = "AMD" },
    { .prefix = "amd", .brand = "AMD" },
    { .prefix = "asustek", .brand = "ASUS" },
    { .prefix = "authenticamd", .brand = "AMD" },
    { .prefix = "biostar", .brand = "Biostar" },
    { .prefix = "centaurhauls", .brand = "VIA" },
    { .prefix = "framework computer", .brand = "Framework" },
    { .prefix = "genuineintel", .brand = "Intel" },
    { .prefix = "giga-byte", .brand = "Gigabyte" },
    { .prefix = "gigabyte", .brand = "Gigabyte" },
    { .prefix = "hewlett packard enterprise", .brand = "HPE" },
    { .prefix = "hewlett packard", .brand = "HP" },
    { .prefix = "hewlett-packard", .brand = "HP" },
    { .prefix = "huawei", .brand = "Huawei" },
    { .prefix = "hygongenuine", .brand = "Hygon" },
    { .prefix = "intel", .brand = "Intel" },
    { .prefix = "lg electronics", .brand = "LG" },
    { .prefix = "matrox", .brand = "Matrox" },
    { .prefix = "mediatek", .brand = "MediaTek" },
    { .prefix = "micro-star", .brand = "MSI" },
    { .prefix = "mtk", .brand = "MediaTek" },
    { .prefix = "qti", .brand = "Qualcomm" },
    { .prefix = "qualcomm", .brand = "Qualcomm" },
    { .prefix = "samsung", .brand = "Samsung" },
    { .prefix = "sapphire", .brand = "Sapphire" },
    { .prefix = "silicon integrated systems", .brand = "SiS" },
    { .prefix = "super micro", .brand = "Supermicro" },
    { .prefix = "via technologies", .brand = "VIA" },
    { .prefix = "zotac", .brand = "ZOTAC" },
});

// In lowercase, without the final dot
static constexpr auto legal_suffixes = std::to_array<std::string_view>(
    { "ag", "co", "co.ltd", "company", "corp", "corporation", "gmbh", "inc", "incorporated", "limited", "llc", "ltd" });

std::string shorten_vendor_name(std::string vendor)
{
    strip(vendor);

    const std::string& lower = str_tolower(vendor);
    for (const auto& [prefix, brand] : vendor_brands)
    {
        // Whole words only: "Intellon Corp." isn't Intel
        if (lower.starts_with(prefix) &&
            (lower.size() == prefix.size() || !std::isalnum(static_cast<unsigned char>(lower[prefix.size()]))))
            return std::string(brand);
    }

    // Notes in pci.ids, e.g. "Acer Incorporated [ALI]", "Dell Inc. (wrong ID)"
    vendor.erase(std::min({ vendor.find(" ["), vendor.find(" ("), vendor.size() }));

    size_t pos;
    while ((pos = vendor.find_last_of(" ,")) != vendor.npos)
    {
        std::string word = str_tolower(vendor.substr(pos + 1));
        if (word.ends_with('.'))
            word.pop_back();
        if (std::ranges::find(legal_suffixes, word) == legal_suffixes.end())
            break;

        vendor.erase(vendor.find_last_not_of(" ,", pos) + 1);
    }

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

size_t str_columns(const std::string_view text)
{
    size_t columns = 0;
    for (auto it = text.begin(); it != text.end();)
    {
        // utf8::next() would throw at each invalid byte, and a logo in an old encoding is full of them
        utf8::utfchar32_t cp = 0;
        if (static_cast<unsigned char>(*it) < 0x80 ||
            utf8::internal::decode_next(it, text.end(), cp) != utf8::internal::UTF8_OK)
        {
            ++it;
            ++columns;
        }
        else
        {
            columns += char_widths[(width_blocks[cp / 256] * 64) + (cp % 256 / 4)] >> (cp % 4 * 2) & 3;
        }
    }
    return columns;
}

std::string str_tolower(std::string str)
{
    for (char& x : str)
        x = static_cast<char>(std::tolower(static_cast<unsigned char>(x)));

    return str;
}

std::string str_toupper(std::string str)
{
    for (char& x : str)
        x = static_cast<char>(std::toupper(static_cast<unsigned char>(x)));

    return str;
}
