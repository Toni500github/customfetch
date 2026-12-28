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

#include <fcntl.h>
#include <unistd.h>

#include <array>
#include <cctype>
#include <fstream>
#include <string>
#include <string_view>

std::string read_by_syspath(const char* path, bool report_error)
{
    const int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
    {
        if (report_error)
            error("Failed to open {}", path);

        return UNKNOWN;
    }

    // One read() gives all of a /sys file, which is a page at most
    std::array<char, 4096> buf;
    const ssize_t          len = read(fd, buf.data(), buf.size());
    close(fd);

    const std::string_view text(buf.data(), len > 0 ? len : 0);
    return std::string(text.substr(0, text.find('\n')));
}

std::string get_file_value(const std::string_view line, const size_t amount)
{
    std::string str(line.substr(amount));
    std::erase(str, '\"');
    std::erase(str, '\'');
    return str;
}

bool read_binary_file(std::ifstream& f, std::string& ret)
{
    if (!f.is_open())
        return false;

    std::string     buffer;
    const size_t    min_string_length = 4;
    std::streambuf* file              = f.rdbuf();

    for (int c = file->sbumpc(); c != std::char_traits<char>::eof(); c = file->sbumpc())
    {
        if (isprint(c))
        {
            buffer += static_cast<char>(c);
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
