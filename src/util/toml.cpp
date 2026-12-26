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

#include "util/toml.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "libcufetch/common.hh"

std::string get_str_value(const toml::table& tbl, const std::string_view name, const std::string_view key)
{
    const std::optional<std::string>& ret = tbl[name][key].value<std::string>();
    return ret.value_or(UNKNOWN);
}

std::string get_str_value(const toml::table& tbl, const std::string_view path)
{
    const std::optional<std::string>& ret = tbl.at_path(path).value<std::string>();
    return ret.value_or(UNKNOWN);
}

std::vector<std::string> get_str_array_value(const toml::table& tbl, const std::string_view path)
{
    std::vector<std::string> ret;

    // https://stackoverflow.com/a/78266628
    if (const toml::array* array_it = tbl.at_path(path).as_array())
    {
        array_it->for_each([&ret](auto&& el) {
            if (const toml::value<std::string>* str_elem = el.as_string())
                ret.emplace_back(**str_elem);
        });

        return ret;
    }
    return {};
}

std::vector<std::string> get_str_array_value(const toml::table&     tbl,
                                             const std::string_view name,
                                             const std::string_view value)
{
    std::vector<std::string> ret;

    // https://stackoverflow.com/a/78266628
    if (const toml::array* array_it = tbl[name][value].as_array())
    {
        array_it->for_each([&ret](auto&& el) {
            if (const toml::value<std::string>* str_elem = el.as_string())
                ret.emplace_back(**str_elem);
        });

        return ret;
    }
    return {};
}
