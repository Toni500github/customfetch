#ifndef DOTENV_H
#define DOTENV_H

#define DOTENV_VERSION "2.0.1"

/**
 * The MIT License (MIT)
 * Copyright (c) 2025 harshfeudal
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to
 * the following conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
 * LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
 * OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
 * WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

#include <string>
#include <string_view>
#include <unordered_map>
#include <cstdio>
#include <cctype>
#include <cstring>

class Dotenv {
public:
    Dotenv() = default;

    /**
     * @brief Loads environment variables from a specified .env file into the object's internal map.
     * 
     * This function reads key-value pairs from the given file and stores them in the object's env_map.
     * If the file cannot be opened, it returns false. Multiple calls merge the contents, with later calls
     * overwriting values for duplicate keys from previous calls.
     * 
     * @param filepath Path to the .env file to load (e.g., ".env").
     * @param ini Read it as GLib's GKeyFile does: a '#' only comments out a whole line, and '$' is plain text.
     * @return bool True if the file was successfully opened and read, false otherwise.
     */
    bool load(const std::string& filepath, const bool ini = false) {
        std::FILE* file = std::fopen(filepath.c_str(), "r");
        if (!file) {
            return false;
        }

        std::string content;
        char buf[4096];
        size_t n;
        do {
            n = std::fread(buf, 1, sizeof(buf), file);
            content.append(buf, n);
        } while (n == sizeof(buf));
        std::fclose(file);

        std::string_view rest = content;
        while (!rest.empty()) {
            const size_t newline = rest.find('\n');
            parse_line(rest.substr(0, newline), ini);
            if (newline == std::string_view::npos) {
                break;
            }
            rest.remove_prefix(newline + 1);
        }

        return true;
    }

    /**
     * @brief Retrieves the value associated with a given key from the loaded environment variables.
     * 
     * If the key exists in the env_map, its value is returned. Otherwise, a default value is returned.
     * This function does not modify the internal state and can be called multiple times after loading.
     * 
     * @param key The key to look up in the environment map.
     * @param default_value Value to return if the key is not found (defaults to an empty string).
     * @return std::string The value associated with the key, or the default_value if not found.
     */
    std::string get(const std::string& key, const std::string& default_value = "") const {
        auto it = env_map.find(key);
        return (it != env_map.end()) ? it->second : default_value;
    }

    void parse_line(std::string_view line, const bool ini = false) {
        line = trim(ini ? line : remove_comments(line));
        if (line.empty() || line.front() == '#') {
            return;
        }

        const size_t equal_pos = line.find('=');
        if (equal_pos == std::string_view::npos) {
            return;
        }

        const std::string_view key = trim(line.substr(0, equal_pos));
        std::string_view raw = trim(line.substr(equal_pos + 1));

        char quote = 0;
        if (raw.size() >= 2 && (raw.front() == '"' || raw.front() == '\'' || raw.front() == '`') && raw.back() == raw.front()) {
            quote = raw.front();
            raw = raw.substr(1, raw.size() - 2);
        }

        std::string value(raw);
        if (quote == '"') {
            process_escapes_in_place(value);
        }
        else if (quote == 0 && !ini && value.find('$') != std::string::npos) {
            expand_variables_in_place(value);
        }

        env_map.insert_or_assign(std::string(key), std::move(value));
    }

    const std::unordered_map<std::string, std::string>& data() const {
        return env_map;
    }

private:
    std::unordered_map<std::string, std::string> env_map;

    static std::string_view remove_comments(std::string_view line) {
        if (line.find('#') == std::string_view::npos) {
            return line;
        }

        bool in_single_quotes = false;
        bool in_double_quotes = false;
        bool in_backticks = false;

        for (size_t i = 0; i < line.length(); ++i) {
            char ch = line[i];
            if (ch == '\'' && !in_double_quotes && !in_backticks) {
                in_single_quotes = !in_single_quotes;
            }
            else if (ch == '"' && !in_single_quotes && !in_backticks) {
                in_double_quotes = !in_double_quotes;
            }
            else if (ch == '`' && !in_single_quotes && !in_double_quotes) {
                in_backticks = !in_backticks;
            }
            else if (ch == '#' && !in_single_quotes && !in_double_quotes && !in_backticks && (i == 0 || is_space(line[i - 1]))) {
                return line.substr(0, i);
            }
        }
        return line;
    }

    void process_escapes_in_place(std::string& str) {
        size_t write_pos = 0;
        for (size_t read_pos = 0; read_pos < str.length(); ++read_pos) {
            if (str[read_pos] == '\\' && read_pos + 1 < str.length()) {
                ++read_pos;
                char ch = str[read_pos];
                if (ch == 'n') str[write_pos++] = '\n';
                else if (ch == 't') str[write_pos++] = '\t';
                else if (ch == 'r') str[write_pos++] = '\r';
                else if (ch == '\\') str[write_pos++] = '\\';
                else str[write_pos++] = ch;
            }
            else {
                str[write_pos++] = str[read_pos];
            }
        }
        str.resize(write_pos);
    }

    void expand_variables_in_place(std::string& value) {
        size_t start_pos = 0;
        while ((start_pos = value.find('$', start_pos)) != std::string::npos) {
            if (start_pos > 0 && value[start_pos - 1] == '\\') {
                value.erase(start_pos - 1, 1);
                start_pos++;
                continue;
            }

            size_t end_pos = start_pos + 1;

            if (end_pos < value.length() && value[end_pos] == '{') {
                end_pos++;
                size_t var_start = end_pos;
                bool has_default = false;

                while (end_pos < value.length() && value[end_pos] != '}' && value[end_pos] != ':') {
                    end_pos++;
                }

                std::string var_name(value.data() + var_start, end_pos - var_start);
                std::string default_value;

                if (end_pos < value.length() && value[end_pos] == ':') {
                    end_pos++;
                    if (end_pos < value.length() && value[end_pos] == '-') {
                        has_default = true;
                        end_pos++;
                        size_t default_start = end_pos;
                        int brace_count = 0;

                        while (end_pos < value.length()) {
                            if (value[end_pos] == '{') brace_count++;
                            if (value[end_pos] == '}') {
                                if (brace_count == 0) break;
                                brace_count--;
                            }
                            end_pos++;
                        }

                        if (end_pos < value.length()) {
                            default_value.assign(value.data() + default_start, end_pos - default_start);
                        }
                    }
                }

                if (end_pos < value.length() && value[end_pos] == '}') {
                    std::string var_value = get(var_name);
                    if (var_value.empty() && has_default) {
                        var_value = default_value;
                        expand_variables_in_place(var_value);
                    }
                    value.replace(start_pos, end_pos - start_pos + 1, var_value);
                    start_pos += var_value.length();
                }
                else {
                    start_pos++;
                }
            }
            else {
                size_t var_end = end_pos;
                while (var_end < value.length() && (std::isalnum(static_cast<unsigned char>(value[var_end])) || value[var_end] == '_')) {
                    var_end++;
                }

                std::string var_name(value.data() + start_pos + 1, var_end - (start_pos + 1));
                std::string var_value;

                if (var_end < value.length() && value[var_end] == ':' && var_end + 1 < value.length() && value[var_end + 1] == '-') {
                    var_end += 2;
                    size_t default_start = var_end;
                    while (var_end < value.length() && value[var_end] != ' ' && value[var_end] != '\t' && value[var_end] != '\n' && value[var_end] != '\r') {
                        var_end++;
                    }
                    std::string default_value(value.data() + default_start, var_end - default_start);
                    var_value = get(var_name);
                    if (var_value.empty()) {
                        var_value = default_value;
                        expand_variables_in_place(var_value);
                    }
                    value.replace(start_pos, var_end - start_pos, var_value);
                    start_pos += var_value.length();
                }
                else {
                    var_value = get(var_name);
                    value.replace(start_pos, var_end - start_pos, var_value);
                    start_pos += var_value.length();
                }
            }
        }
    }

    // std::isspace() in the "C" locale, without a library call per char
    static bool is_space(char ch) {
        return ch == ' ' || (ch >= '\t' && ch <= '\r');
    }

    static std::string_view trim(std::string_view str) {
        while (!str.empty() && is_space(str.front())) {
            str.remove_prefix(1);
        }
        while (!str.empty() && is_space(str.back())) {
            str.remove_suffix(1);
        }
        return str;
    }
};

#endif // DOTENV_H
