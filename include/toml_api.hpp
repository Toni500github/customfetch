/*
 * Copyright 2026 Toni500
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

#ifndef _TOML_API_HPP_
#define _TOML_API_HPP_

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include "util/paths.hpp"
#include "util/result.hpp"
#include "util/strings.hpp"

#define TOML_HEADER_ONLY 0
#include "fmt/format.h"
#include "toml++.hpp"

enum class ValueType : std::uint8_t
{
    kNone,
    String,
    Bool,
    Int,
    ArrayStr
};

// A value from --override. Only the field of value_type is set
struct override_config_value_t
{
    ValueType   value_type   = ValueType::kNone;
    std::string string_value = "";
    bool        bool_value   = false;
    int         int_value    = 0;

    std::vector<std::string> array_value = {};

    // Written without quotes. `string_value` is the text and `value_type` only a guess at its type, so an
    // option that takes a string gets the text whatever the guess
    bool raw = false;
};

// A TOML table with typed getters and setters, and --override support.
// Keys are dotted paths ("config.data-dir"), which subclasses can prefix with BuildKey()
class TomlAPI
{
public:
    TomlAPI() = default;
    TomlAPI(toml::table tbl) : m_tbl(std::move(tbl)) {}
    virtual ~TomlAPI() = default;

    /**
     * Set a value, creating the tables in its path
     * @param key The key, passed through BuildKey()
     * @param value The value
     **/
    template <typename T>
    void SetValue(const std::string_view key, const T& value)
    {
        SetValueImpl(BuildKey(key), value);
    }

    /**
     * Set a value in a top-level table. Does nothing if the table doesn't exist
     * @param name The table name
     * @param key The key in the table, not passed through BuildKey()
     * @param value The value
     **/
    template <typename T>
    void SetValue(const std::string_view name, const std::string_view key, const T& value)
    {
        toml::table* t = m_tbl[name].as_table();
        if (t)
            t->insert_or_assign(key, value);
    }

    /**
     * Get a value, or its --override
     * @param key The key, passed through BuildKey()
     * @param fallback What to return if the key is missing or has another type
     * @param dont_expand_var Don't pass strings through expand_var()
     **/
    template <typename T>
    T GetValue(const std::string_view key, const T& fallback, bool dont_expand_var = false) const
    {
        return GetValueImpl<T>(BuildKey(key), fallback, dont_expand_var);
    }

    /**
     * Get a value from a top-level table, or its --override
     * @param name The table name
     * @param key The key in the table, not passed through BuildKey()
     * @param fallback What to return if the key is missing or has another type
     * @param dont_expand_var Don't pass strings through expand_var()
     **/
    template <typename T>
    T GetValueFromTable(const std::string_view name,
                        const std::string_view key,
                        const T&               fallback,
                        bool                   dont_expand_var = false) const
    {
        return GetValueIntern(key, m_tbl[name][key].value<T>(), fallback, dont_expand_var);
    }

    /**
     * Override a value, as if it came from --override
     * @param key The full key, e.g. "config.data-dir"
     * @param value A bool, a string or an int
     **/
    template <typename T>
    void OverrideOption(const std::string& key, const T& value)
    {
        override_config_value_t o;
        if constexpr (std::is_same_v<T, bool>)
        {
            o.value_type = ValueType::Bool;
            o.bool_value = value;
        }
        else if constexpr (std::is_convertible_v<T, std::string>)
        {
            o.value_type   = ValueType::String;
            o.string_value = value;
        }
        else if constexpr (std::is_convertible_v<T, int>)
        {
            o.value_type = ValueType::Int;
            o.int_value  = value;
        }

        m_overrides[key] = std::move(o);
    }

    /**
     * Load and parse a TOML file, replacing the current table
     * @param filename The file path
     **/
    Result<> LoadFile(const std::string& filename)
    {
        try
        {
            m_tbl = toml::parse_file(filename);
        }
        catch (const toml::parse_error& err)
        {
            return Err(
                "Parsing toml file '{}' failed:\n"
                "{}\n"
                "\t(error occurred at line {} column {})",
                filename,
                err.description(),
                err.source().begin.line,
                err.source().begin.column);
        }
        return Ok();
    }

    /**
     * Write the table to a file
     * @param tofile The file path
     * @return false on failure
     **/
    bool SaveFile(const std::string& tofile)
    {
        std::stringstream ss;
        ss << m_tbl;
        return SaveFile(ss.str(), tofile);
    }

    /**
     * Write a string to a file. It's written to a temporary file next to `to` first, then renamed over it,
     * so `to` is never left half-written
     * https://github.com/hyprwm/Hyprland/blob/2d2a5bebff72c73cd27db3b9e954b8fa2a7623e8/hyprpm/src/core/DataState.cpp#L24
     * @param str What to write
     * @param to The file path
     * @return false on failure
     **/
    bool SaveFile(const std::string& str, const std::string& to)
    {
        std::error_code ec;
        fs::path        temp = to;
        // Unique per call, since two processes can save the same file at once
        temp += ".tmp" + std::to_string(std::random_device{}());

        {
            std::ofstream of(temp, std::ios::trunc | std::ios::binary);
            if (!of.good())
                return false;
            of << str;
            of.close();
            if (of.fail())
            {
                fs::remove(temp, ec);
                return false;
            }
        }

        fs::rename(temp, to, ec);
        if (ec)
        {
            // Some filesystems can't replace a file by renaming over it
            ec.clear();
            fs::copy_file(temp, to, fs::copy_options::overwrite_existing, ec);
        }
        std::error_code remove_ec;
        fs::remove(temp, remove_ec);
        return !ec;
    }

    /**
     * Escape a string to put it between the double quotes of a TOML string.
     * Used for the templates in texts.hpp
     * @param s The string to escape
     **/
    static std::string EscapeString(const std::string& s)
    {
        // toml++ would print a literal 'string' where it can, which can't go between double quotes
        std::string out;
        out.reserve(s.size());
        for (const char c : s)
        {
            switch (c)
            {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\b': out += "\\b"; break;
                case '\t': out += "\\t"; break;
                case '\n': out += "\\n"; break;
                case '\f': out += "\\f"; break;
                case '\r': out += "\\r"; break;
                default:
                    if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F)
                        out += fmt::format("\\u{:04X}", static_cast<unsigned char>(c));
                    else
                        out += c;
            }
        }
        return out;
    }

    /**
     * Get a sub-table, creating it if it doesn't exist
     * @param parent The table to look in
     * @param key The sub-table's key
     **/
    static toml::table& EnsureTable(toml::table& parent, const std::string_view key)
    {
        if (toml::node* node = parent[key].node())
            if (toml::table* tbl = node->as_table())
                return *tbl;

        auto [it, inserted] = parent.insert(key, toml::table{});
        return *it->second.as_table();
    }

    /**
     * Convert strings to a TOML array
     * @param vec The strings
     **/
    static toml::array VectorToArray(const std::vector<std::string>& vec)
    {
        toml::array ret;
        for (const std::string& str : vec)
            ret.push_back(str);
        return ret;
    }

    /**
     * Override a value from --override
     * @param opt "name=value", with no spaces around the '='. A name without a dot
     *            is in [config]. The value is a TOML array of strings, a quoted string,
     *            or text that the option reads as its type
     * @return An error if `opt` is malformed
     **/
    Result<> OverrideOption(const std::string& opt)
    {
        const size_t pos = opt.find('=');
        if (pos == std::string::npos)
            return Err(
                "Option to override '{}' doesn't have an equal sign '=' for separating name and value\n"
                "See --help for more information",
                opt);

        std::string        name{ opt.substr(0, pos) };
        const std::string& value = opt.substr(pos + 1);

        // usually the user finds incovinient to write "config.foo"
        // for general config options
        if (name.find('.') == name.npos)
            name.insert(0, "config.");

        if (value.size() >= 2 &&
            ((value[0] == '"' && value.back() == '"') || (value[0] == '\'' && value.back() == '\'')))
        {
            m_overrides[name] = { .value_type = ValueType::String, .string_value = value.substr(1, value.size() - 2) };
            return Ok();
        }
        if (value.starts_with('['))
        {
            m_overrides[name] = { .value_type  = ValueType::ArrayStr,
                                  .array_value = TRY_GET(ParseArrayStr(name, value)) };
            return Ok();
        }

        override_config_value_t o{ .value_type = ValueType::String, .string_value = value, .raw = true };
        if (value == "true" || value == "false")
        {
            o.value_type = ValueType::Bool;
            o.bool_value = value == "true";
        }
        else if (const std::optional<int> n = str_to_num<int>(value))
        {
            o.value_type = ValueType::Int;
            o.int_value  = *n;
        }
        m_overrides[name] = std::move(o);
        return Ok();
    }

    /**
     * Get the strings of an array, skipping elements that aren't strings
     * @param value The array's full path, not passed through BuildKey()
     * @param fallback What to return if there's no such array
     **/
    [[nodiscard]] std::vector<std::string> GetValueArrayStr(const std::string_view          value,
                                                            const std::vector<std::string>& fallback) const
    {
        return GetValueArrayStrIntern(value, m_tbl.at_path(value).as_array(), fallback);
    }

    /**
     * Get the strings of an array in a top-level table, skipping elements that aren't strings
     * @param name The table name
     * @param key The array's key in the table
     * @param fallback What to return if there's no such array
     **/
    [[nodiscard]] std::vector<std::string> GetValueArrayStr(const std::string_view          name,
                                                            const std::string_view          key,
                                                            const std::vector<std::string>& fallback) const
    {
        return GetValueArrayStrIntern(fmt::format("{}.{}", name, key), m_tbl[name][key].as_array(), fallback);
    }

    toml::table&                     EnsureTable(const std::string_view key) { return EnsureTable(m_tbl, key); }
    toml::table&                     GetTbl() { return m_tbl; }
    [[nodiscard]] const toml::table& GetTbl() const { return m_tbl; }
    [[nodiscard]] const toml::array* GetValueArray(const std::string_view value) const
    {
        return m_tbl.at_path(value).as_array();
    }

    /**
     * The --override of a key
     * @param key The full key, e.g. "config.ascii-logo"
     * @return Null if it has none
     **/
    [[nodiscard]] const override_config_value_t* GetOverride(const std::string& key) const
    {
        const auto it = m_overrides.find(key);
        return it != m_overrides.end() ? &it->second : nullptr;
    }

protected:
    // From OverrideOption(), by full key
    std::unordered_map<std::string, override_config_value_t> m_overrides;

    toml::table m_tbl;

    /**
     * Set a value, creating the tables in its path
     * @param key The full key (e.g. "config.data-dir")
     * @param value The value
     **/
    template <typename T>
    void SetValueImpl(const std::string_view key, const T& value)
    {
        toml::table* section = &m_tbl;
        size_t       start   = 0;

        for (;;)
        {
            size_t dot = key.find('.', start);
            if (dot == key.npos)
            {
                section->insert_or_assign(key.substr(start), value);
                return;
            }

            const std::string_view part = key.substr(start, dot - start);
            auto*                  next = section->get(part);
            if (!next || !next->is_table())
            {
                section->insert_or_assign(part, toml::table{});
                next = section->get(part);
            }
            section = next->as_table();
            start   = dot + 1;
        }
    }

    /**
     * Get a value, or its --override
     * @param value The full key (e.g. "config.data-dir")
     * @param fallback What to return if the key is missing or has another type
     * @param dont_expand_var Don't pass strings through expand_var()
     **/
    template <typename T>
    T GetValueImpl(const std::string_view value, const T& fallback, bool dont_expand_var = false) const
    {
        return GetValueIntern(value, m_tbl.at_path(value).value<T>(), fallback, dont_expand_var);
    }

    /**
     * Turn a key into its full path in the table, which subclasses can prefix
     * @param key The key given to GetValue()/SetValue()
     **/
    [[nodiscard]] virtual std::string BuildKey(const std::string_view key) const { return std::string(key); }

private:
    /**
     * Pick the --override of a key if it has one of type T, else the value or the fallback
     * @param key The full key, to look up in m_overrides
     * @param value The value in the table, if any
     * @param fallback What to return without a value
     * @param dont_expand_var Don't pass strings through expand_var()
     **/
    template <typename T>
    T GetValueIntern(const std::string_view  key,
                     const std::optional<T>& value,
                     const T&                fallback,
                     bool                    dont_expand_var = false) const
    {
        const auto& overridePos = m_overrides.find(std::string(key));

        if (overridePos != m_overrides.end())
        {
            const auto& ov = overridePos->second;
            if constexpr (std::is_same<T, bool>())
                if (ov.value_type == ValueType::Bool)
                    return ov.bool_value;
            if constexpr (std::is_same<T, std::string>())
                if (ov.value_type == ValueType::String || ov.raw)
                    return dont_expand_var ? ov.string_value : expand_var(ov.string_value);
            if constexpr (std::is_same<T, int>())
                if (ov.value_type == ValueType::Int)
                    return ov.int_value;
        }

        if constexpr (toml::is_string<T>)
            if (!dont_expand_var)
                return value ? expand_var(value.value()) : expand_var(fallback);
            else
                return value ? value.value() : fallback;
        else
            return value.value_or(fallback);
    }

    /**
     * Parse the value of an array --override, e.g. ["a", 'b']
     * @param name The full key, for the error message
     * @param value The array, as TOML
     * @return The strings, or an error if it isn't an array of strings
     **/
    static Result<std::vector<std::string>> ParseArrayStr(const std::string& name, const std::string& value)
    {
        toml::table tbl;
        try
        {
            tbl = toml::parse("v = " + value);
        }
        catch (const toml::parse_error& err)
        {
            return Err("override value '{}' from '{}' is not a valid array: {}", value, name, err.description());
        }

        std::vector<std::string> ret;
        for (const toml::node& el : *tbl["v"].as_array())
        {
            if (!el.is_string())
                return Err("override value '{}' from '{}' must be an array of strings", value, name);
            ret.push_back(**el.as_string());
        }
        return Ok(std::move(ret));
    }

    /**
     * Get the strings of an array, or its --override
     * @param key The full key, to look up in m_overrides
     * @param array The array in the table, if any
     * @param fallback What to return without an array
     **/
    std::vector<std::string> GetValueArrayStrIntern(const std::string_view          key,
                                                    const toml::array*              array,
                                                    const std::vector<std::string>& fallback) const
    {
        const auto& overridePos = m_overrides.find(std::string(key));
        if (overridePos != m_overrides.end() && overridePos->second.value_type == ValueType::ArrayStr)
            return overridePos->second.array_value;

        std::vector<std::string> ret;

        // https://stackoverflow.com/a/78266628
        if (const toml::array* array_it = array)
        {
            ret.reserve(array_it->size());
            array_it->for_each([&](auto&& el) {
                if (const toml::value<std::string>* str_elem = el.as_string())
                    ret.emplace_back((*str_elem)->data());
            });

            return ret;
        }
        else
        {
            return fallback;
        }
    }
};

#endif  // !_TOML_API_HPP_
