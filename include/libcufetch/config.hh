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

#ifndef _CONFIG_HH_
#define _CONFIG_HH_

// Read-only access to the config file, with --override support

#include <string>
#include <unordered_map>

#define TOML_HEADER_ONLY 0
#include "libcufetch/common.hh"
#include "toml++/toml.hpp"

// ------------------------------
// Types
// ------------------------------

// The type of an --override value
enum class ValueType
{
    String,
    Bool,
    Int
};

// A value from --override. Only the field of value_type is set
struct override_config_value_t
{
    ValueType   value_type;
    std::string string_value = "";
    bool        bool_value   = false;
    int         int_value    = 0;
};

// The parsed config file. Config fills it; plugins get it in their start() to read their own options
class EXPORT ConfigBase
{
public:
    /**
     * Get an array of strings from the config. --override doesn't apply to arrays.
     * Elements that aren't strings are skipped
     * @param value The config variable "path" (e.g "config.layout")
     * @param fallback Default value if couldn't retrive value
     **/
    std::vector<std::string> GetValueArrayStr(const std::string_view          value,
                                              const std::vector<std::string>& fallback) const
    {
        std::vector<std::string> ret;

        // https://stackoverflow.com/a/78266628
        if (const toml::array* array_it = m_tbl.at_path(value).as_array())
        {
            array_it->for_each([&ret](auto&& el) {
                if (const toml::value<std::string>* str_elem = el.as_string())
                    ret.push_back((*str_elem)->data());
            });

            return ret;
        }
        else
        {
            return fallback;
        }
    }

    /**
     * Get a string from the config, or its --override
     * @param value The config variable "path" (e.g "config.data-dir")
     * @param fallback Default value if couldn't retrive value
     **/
    std::string GetValueStr(const std::string_view value, const std::string& fallback) const
    {
        return GetValue<std::string>(value, fallback);
    }

    /**
     * Get an integer from the config, or its --override
     * @param value The config variable "path" (e.g "config.offset")
     * @param fallback Default value if couldn't retrive value
     **/
    int GetValueInt(const std::string_view value, const int& fallback) const { return GetValue<int>(value, fallback); }

    /**
     * Get a boolean from the config, or its --override
     * @param value The config variable "path" (e.g "config.wrap-lines")
     * @param fallback Default value if couldn't retrive value
     **/
    bool GetValueBool(const std::string_view value, const bool fallback) const
    {
        return GetValue<bool>(value, fallback);
    }

protected:
    // From OverrideOption(), by full key; checked before the table
    std::unordered_map<std::string, override_config_value_t> m_overrides;

    // Parsed config from LoadConfigFile()
    toml::table m_tbl;

private:
    /**
     * Get a value from the config. An --override of type T wins over the file
     * @param value The config variable "path" (e.g "config.source-path")
     * @param fallback Default value if couldn't retrive value
     **/
    template <typename T>
    T GetValue(const std::string_view value, const T& fallback) const
    {
        const auto& override_pos = m_overrides.find(value.data());

        // user wants a bool (overridable), we found an override matching the name, and the override is a bool.
        if constexpr (std::is_convertible_v<T, bool>)
            if (override_pos != m_overrides.end() && m_overrides.at(value.data()).value_type == ValueType::Bool)
                return m_overrides.at(value.data()).bool_value;

        if constexpr (std::is_convertible_v<T, std::string>)
            if (override_pos != m_overrides.end() && m_overrides.at(value.data()).value_type == ValueType::String)
                return m_overrides.at(value.data()).string_value;

        if constexpr (std::is_convertible_v<T, int>)
            if (override_pos != m_overrides.end() && m_overrides.at(value.data()).value_type == ValueType::Int)
                return m_overrides.at(value.data()).int_value;

        const std::optional<T>& ret = this->m_tbl.at_path(value).value<T>();
        return ret.value_or(fallback);
    }
};

#endif  // _CONFIG_HH_
