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

#ifndef _UTIL_TOML_HPP_
#define _UTIL_TOML_HPP_

// TOML getters that fall back to UNKNOWN (strings) or empty (arrays) when the key is missing

#include <string>
#include <string_view>
#include <vector>

#include "libcufetch/common.hh"

#undef TOML_HEADER_ONLY
#define TOML_HEADER_ONLY 0
#include "toml++/toml.hpp"

/**
 * Get a string from a table's sub-table
 * @param tbl The table
 * @param name The sub-table's key
 * @param key The string's key in it
 **/
EXPORT std::string get_str_value(const toml::table& tbl, const std::string_view name, const std::string_view key);

/**
 * Get a string from a table
 * @param tbl The table
 * @param path The string's dotted path
 **/
EXPORT std::string get_str_value(const toml::table& tbl, const std::string_view path);

/**
 * Get the strings of an array in a table's sub-table, skipping the other elements
 * @param tbl The table
 * @param name The sub-table's key
 * @param value The array's key in it
 **/
EXPORT std::vector<std::string> get_str_array_value(const toml::table&     tbl,
                                                    const std::string_view name,
                                                    const std::string_view value);

/**
 * Get the strings of an array in a table, skipping the other elements
 * @param tbl The table
 * @param path The array's dotted path
 **/
EXPORT std::vector<std::string> get_str_array_value(const toml::table& tbl, const std::string_view path);

#endif  // _UTIL_TOML_HPP_
