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

#include "util/term.hpp"

#include <sys/select.h>
#include <termios.h>
#include <unistd.h>

#include <array>
#include <optional>
#include <string_view>

#include "util/strings.hpp"

static struct termios g_orig_termios;

void disable_raw_mode()
{
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &g_orig_termios);
}

void enable_raw_mode()
{
    tcgetattr(STDIN_FILENO, &g_orig_termios);
    atexit(disable_raw_mode);

    struct termios raw = g_orig_termios;
    raw.c_lflag &= ~(ECHO | ICANON);  // Disable echo and canonical mode
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw);
}

int kbhit()
{
    struct timeval tv = { .tv_sec = 0, .tv_usec = 0 };
    fd_set         fds;

    FD_ZERO(&fds);
    FD_SET(STDIN_FILENO, &fds);
    return select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv) > 0;
}

void enable_cursor()
{
    fmt::print("\x1B[?25h\x1B[?7h");
}

std::optional<std::pair<int, int>> get_pos()
{
    struct termios term{}, restore{};
    tcgetattr(STDIN_FILENO, &term);
    restore = term;
    term.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &term);

    write(STDOUT_FILENO, "\033[6n", 4);

    std::array<char, 32> buf{};
    size_t               len = 0;
    char                 ch  = 0;
    while (ch != 'R' && len < buf.size() && read(STDIN_FILENO, &ch, 1) == 1)
        buf[len++] = ch;

    tcsetattr(STDIN_FILENO, TCSANOW, &restore);

    // The answer is ESC[<row>;<column>R
    if (ch != 'R' || len < "\033[1;1R"_len || buf[0] != '\033' || buf[1] != '[')
        return std::nullopt;

    const std::string_view   answer(buf.data() + "\033["_len, len - "\033[R"_len);
    const size_t             semicolon = answer.find(';');
    const std::optional<int> y         = str_to_num<int>(answer.substr(0, semicolon));
    const std::optional<int> x =
        semicolon != std::string_view::npos ? str_to_num<int>(answer.substr(semicolon + 1)) : std::nullopt;
    if (!y || !x)
        return std::nullopt;
    return std::pair{ *y, *x };
}
